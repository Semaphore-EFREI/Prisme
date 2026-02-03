#include "rfal_platform.h"
#include "esp_log.h"
#include "esp_intr_alloc.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <stdarg.h>

static const char *TAG = "rfal_platform";

static spi_device_handle_t s_dev;
static SemaphoreHandle_t s_comm_mutex;
static SemaphoreHandle_t s_irq_mutex;
static SemaphoreHandle_t s_worker_mutex;
static void (*s_irq_cb)(void) = NULL;
static SemaphoreHandle_t s_irq_sem;
static TaskHandle_t s_irq_task;

static void rfal_irq_task(void *arg)
{
    (void)arg;
    for (;;) {
        if (xSemaphoreTake(s_irq_sem, portMAX_DELAY) == pdTRUE) {
            // Appeler le callback RFAL en contexte tâche (jamais en ISR)
            if (s_irq_cb) {
                s_irq_cb();
            }
        }
    }
}

void platformInit(void)
{
    // Mutex
    s_comm_mutex = xSemaphoreCreateMutex();
    s_irq_mutex  = xSemaphoreCreateMutex();
    s_worker_mutex = xSemaphoreCreateMutex();

    // SPI bus
    spi_bus_config_t buscfg = {
        .mosi_io_num = CONFIG_ST25R_MOSI_GPIO,
        .miso_io_num = CONFIG_ST25R_MISO_GPIO,
        .sclk_io_num = CONFIG_ST25R_SCLK_GPIO,
        .quadwp_io_num = -1,
        .quadhd_io_num = -1,
        .max_transfer_sz = 512+8
    };
    esp_err_t err = spi_bus_initialize(CONFIG_ST25R_SPI_HOST, &buscfg, SPI_DMA_CH_AUTO);
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) {
        ESP_LOGE(TAG, "spi_bus_initialize failed: %d", err);
    }

    spi_device_interface_config_t devcfg = {
        .clock_speed_hz = CONFIG_ST25R_SPI_FREQ_HZ,
        .mode = 0,
        .spics_io_num = CONFIG_ST25R_CS_GPIO, // CS manuel pour garder la sélection entre transactions
        .queue_size = 3,
        .cs_ena_posttrans = 0,
    };
    err = spi_bus_add_device(CONFIG_ST25R_SPI_HOST, &devcfg, &s_dev);
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) {
        ESP_LOGE(TAG, "spi_bus_add_device failed: %d", err);
    }

    // CS et EN pins
    gpio_config_t cs = {
        .pin_bit_mask = 1ULL << CONFIG_ST25R_CS_GPIO,
        .mode = GPIO_MODE_OUTPUT,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .intr_type = GPIO_INTR_DISABLE
    };
    gpio_config(&cs);
    gpio_set_level(CONFIG_ST25R_CS_GPIO, 1);

    // EN pin optionnelle
    if (CONFIG_ST25R_EN_GPIO >= 0) {
        gpio_config_t io = {
            .pin_bit_mask = 1ULL << CONFIG_ST25R_EN_GPIO,
            .mode = GPIO_MODE_OUTPUT,
            .pull_down_en = GPIO_PULLDOWN_DISABLE,
            .pull_up_en = GPIO_PULLUP_DISABLE,
            .intr_type = GPIO_INTR_DISABLE
        };
        gpio_config(&io);
        gpio_set_level(CONFIG_ST25R_EN_GPIO, 1); // enable
    }

    // Tâche et sémaphore IRQ
    if (s_irq_sem == NULL) {
        s_irq_sem = xSemaphoreCreateBinary();
    }
    if (s_irq_task == NULL) {
        // Pile généreuse car le callback réalise des accès SPI via RFAL
        xTaskCreate(rfal_irq_task, "rfal_irq", 4096, NULL, configMAX_PRIORITIES - 2, &s_irq_task);
    }
}

void platformSpiSelect(void)
{
    gpio_set_level(CONFIG_ST25R_CS_GPIO, 0);
}

void platformSpiDeselect(void)
{
    gpio_set_level(CONFIG_ST25R_CS_GPIO, 1);
}

void platformSpiTxRx(const uint8_t *tx, uint8_t *rx, uint16_t len)
{
    spi_transaction_t t = {
        .length = len * 8,
        .tx_buffer = tx,
        .rx_buffer = rx,
    };
    esp_err_t err = spi_device_transmit(s_dev, &t);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "spi_device_transmit failed: %d", err);
    }
}

void platformDelay(uint32_t ms)
{
    vTaskDelay(pdMS_TO_TICKS(ms));
}

platformTimer platformTimerCreate(uint16_t timeMs)
{
    return esp_timer_get_time() + ((uint64_t)timeMs) * 1000ULL;
}

bool platformTimerIsExpired(platformTimer t)
{
    return esp_timer_get_time() >= t;
}

void platformTimerDestroy(platformTimer t)
{
    (void)t;
}

static void IRAM_ATTR st25r_gpio_isr(void *arg)
{
    (void)arg;
    // Réveiller la tâche pour gérer l'IRQ hors ISR
    BaseType_t hpw = pdFALSE;
    if (s_irq_sem) {
        xSemaphoreGiveFromISR(s_irq_sem, &hpw);
    }
    if (hpw == pdTRUE) {
        portYIELD_FROM_ISR();
    }
}

void platformIrqST25RPinInitialize(void)
{
    gpio_config_t io = {
        .pin_bit_mask = 1ULL << CONFIG_ST25R_IRQ_GPIO,
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_POSEDGE
    };
    gpio_config(&io);
    gpio_install_isr_service(0);
    gpio_isr_handler_add(CONFIG_ST25R_IRQ_GPIO, st25r_gpio_isr, NULL);

    // S'assurer que sémaphore et tâche sont prêts
    if (s_irq_sem == NULL) {
        s_irq_sem = xSemaphoreCreateBinary();
    }
    if (s_irq_task == NULL) {
        xTaskCreate(rfal_irq_task, "rfal_irq", 4096, NULL, configMAX_PRIORITIES - 2, &s_irq_task);
    }
}

void platformIrqST25RSetCallback(void (*cb)(void))
{
    s_irq_cb = cb;
}

void platformProtectST25RComm(void)
{
    if (s_comm_mutex) xSemaphoreTake(s_comm_mutex, portMAX_DELAY);
}

void platformUnprotectST25RComm(void)
{
    if (s_comm_mutex) xSemaphoreGive(s_comm_mutex);
}

void platformProtectST25RIrqStatus(void)
{
    if (s_irq_mutex) xSemaphoreTake(s_irq_mutex, portMAX_DELAY);
}

void platformUnprotectST25RIrqStatus(void)
{
    if (s_irq_mutex) xSemaphoreGive(s_irq_mutex);
}

void platformProtectWorker(void)
{
    if (s_worker_mutex) xSemaphoreTake(s_worker_mutex, portMAX_DELAY);
}

void platformUnprotectWorker(void)
{
    if (s_worker_mutex) xSemaphoreGive(s_worker_mutex);
}

// Helpers attendus par RFAL via macros
uint32_t platformGetSysTick(void)
{
    return (uint32_t)(esp_timer_get_time() / 1000ULL);
}

uint32_t platformTimerGetRemaining(platformTimer t)
{
    uint64_t now = esp_timer_get_time();
    if (now >= t) return 0;
    uint64_t us = t - now;
    return (uint32_t)(us / 1000ULL);
}

void platformLog(const char *fmt, ...)
{
    va_list args; va_start(args, fmt);
    char buf[256];
    vsnprintf(buf, sizeof(buf), fmt, args);
    va_end(args);
    ESP_LOGI(TAG, "%s", buf);
}

void platformErrorHandle(void)
{
    ESP_LOGE(TAG, "RFAL platform error");
}
