/**
 * @file photo_receiver.c
 * @brief Optical signal receiver module implementation
 */

#include "photo_receiver.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"

static const char *TAG = "PHOTO_RX";
static gpio_num_t photo_pin = PHOTO_DEFAULT_PIN;

esp_err_t photo_receiver_init(gpio_num_t gpio_pin)
{
    photo_pin = gpio_pin;
    
    gpio_reset_pin(photo_pin);
    gpio_set_direction(photo_pin, GPIO_MODE_INPUT);
    gpio_pulldown_en(photo_pin);
    
    ESP_LOGI(TAG, "Photo receiver initialized on GPIO %d", photo_pin);
    return ESP_OK;
}

bool photo_receiver_signal_present(void)
{
    return gpio_get_level(photo_pin) != 0;
}

esp_err_t photo_receiver_read(uint32_t *data)
{
    if (data == NULL) {
        return ESP_ERR_INVALID_ARG;
    }

    /* Wait for rising edge (start of transmission) */
    while (gpio_get_level(photo_pin) == 0) {
        vTaskDelay(1);
    }
    
    ESP_LOGI(TAG, "Signal detected");
    
    /* Sample in middle of first start bit */
    vTaskDelay(PHOTO_BIT_PERIOD_MS / 2 / portTICK_PERIOD_MS);
    
    /* Verify start condition: HIGH */
    if (gpio_get_level(photo_pin) != 1) {
        ESP_LOGW(TAG, "Start bit error (expected HIGH)");
        return ESP_ERR_INVALID_CRC;
    }
    
    /* Move to second start bit */
    vTaskDelay(PHOTO_BIT_PERIOD_MS / portTICK_PERIOD_MS);
    
    /* Verify start condition: LOW */
    if (gpio_get_level(photo_pin) != 0) {
        ESP_LOGW(TAG, "Start bit error (expected LOW)");
        return ESP_ERR_INVALID_CRC;
    }
    
    /* Read data bits */
    uint32_t result = 0;
    for (int i = 0; i < PHOTO_DATA_BITS; i++) {
        vTaskDelay(PHOTO_BIT_PERIOD_MS / portTICK_PERIOD_MS);
        int bit = gpio_get_level(photo_pin);
        result = (result << 1) | (bit & 0x1);
    }
    
    /* Verify end condition: LOW */
    vTaskDelay(PHOTO_BIT_PERIOD_MS / portTICK_PERIOD_MS);
    if (gpio_get_level(photo_pin) != 0) {
        ESP_LOGW(TAG, "End bit error (expected LOW)");
        return ESP_ERR_INVALID_CRC;
    }
    
    /* Verify end condition: HIGH */
    vTaskDelay(PHOTO_BIT_PERIOD_MS / portTICK_PERIOD_MS);
    if (gpio_get_level(photo_pin) != 1) {
        ESP_LOGW(TAG, "End bit error (expected HIGH)");
        return ESP_ERR_INVALID_CRC;
    }
    
    *data = result;
    ESP_LOGI(TAG, "Received: 0x%08lX", (unsigned long)result);
    return ESP_OK;
}
