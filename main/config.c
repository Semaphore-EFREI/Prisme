#include "config.h"
#include <string.h>
#include <sys/time.h>
#include "esp_log.h"
#include "driver/uart.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "CONFIG";

// UART0 is used for USB-UART on ESP32-S3
#define CONFIG_UART_NUM     UART_NUM_0
#define CONFIG_UART_BAUD    115200
#define CONFIG_RX_BUF_SIZE  256  // Must be >= UART_FIFO_LEN (128)

// ============================================================================
// Compile-time keys (set via CMake/environment variables)
// ============================================================================

// CMAC key - set via -DCONFIG_CMAC_KEY="..." or use default
#ifndef CONFIG_CMAC_KEY
#define CONFIG_CMAC_KEY  0x2b,0x7e,0x15,0x16,0x28,0xae,0xd2,0xa6,0xab,0xf7,0x97,0x45,0x4c,0x9b,0x67,0x5f
#endif

// Beacon ID - set via -DCONFIG_BEACON_ID="..." or use default
#ifndef CONFIG_BEACON_ID
#define CONFIG_BEACON_ID  0x01,0x02,0x03,0x04,0x05,0x06,0x07,0x08
#endif

// TOTP key - set via -DCONFIG_TOTP_KEY="..." or use default
#ifndef CONFIG_TOTP_KEY
#define CONFIG_TOTP_KEY  0x32,0xf1,0xad,0x99,0x6b,0xaa,0xc0,0x66,0x3f,0x3f,0xc9,0x51,0x18,0x66,0xe8,0x92
#endif

// Serial number - set via -DCONFIG_SERIAL_NUMBER=XXXXX or use default
#ifndef CONFIG_SERIAL_NUMBER
#define CONFIG_SERIAL_NUMBER  00000
#endif

// ============================================================================
// Configuration storage (compile-time initialized)
// ============================================================================

// CMAC key for BLE authentication (128 bits / 16 bytes)
static const uint8_t g_cmac_key[16] = { CONFIG_CMAC_KEY };

// Beacon ID (64 bits / 8 bytes)
static const uint8_t g_beacon_id[8] = { CONFIG_BEACON_ID };

// TOTP secret key (128 bits / 16 bytes)
static const uint8_t g_totp_key[16] = { CONFIG_TOTP_KEY };

// Serial number (32-bit)
static const uint32_t g_serial_number = CONFIG_SERIAL_NUMBER;

// ============================================================================
// Implementation
// ============================================================================

void config_init(void)
{
    ESP_LOGI(TAG, "Configuration initialized (compile-time keys)");
    ESP_LOGI(TAG, "CMAC Key: %02X%02X%02X%02X...", 
             g_cmac_key[0], g_cmac_key[1], g_cmac_key[2], g_cmac_key[3]);
    ESP_LOGI(TAG, "Beacon ID: %02X%02X%02X%02X%02X%02X%02X%02X",
             g_beacon_id[0], g_beacon_id[1], g_beacon_id[2], g_beacon_id[3],
             g_beacon_id[4], g_beacon_id[5], g_beacon_id[6], g_beacon_id[7]);
    ESP_LOGI(TAG, "TOTP Key: %02X%02X%02X%02X...",
             g_totp_key[0], g_totp_key[1], g_totp_key[2], g_totp_key[3]);
}

const uint8_t* config_get_cmac_key(void)
{
    return g_cmac_key;
}

const uint8_t* config_get_beacon_id(void)
{
    return g_beacon_id;
}

uint32_t config_get_serial_number(void)
{
    return g_serial_number;
}

const uint8_t* config_get_totp_key(void)
{
    return g_totp_key;
}

void config_set_time(time_t unix_time)
{
    struct timeval tv = {
        .tv_sec = unix_time,
        .tv_usec = 0
    };
    settimeofday(&tv, NULL);
    ESP_LOGI(TAG, "System time set to: %ld", (long)unix_time);
}

// ============================================================================
// UART Timestamp Reception
// ============================================================================

/**
 * @brief Initialize UART for timestamp reception
 */
static void uart_init_config(void)
{
    uart_config_t uart_config = {
        .baud_rate = CONFIG_UART_BAUD,
        .data_bits = UART_DATA_8_BITS,
        .parity    = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1,
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
        .source_clk = UART_SCLK_DEFAULT,
    };

    // Configure UART parameters
    ESP_ERROR_CHECK(uart_param_config(CONFIG_UART_NUM, &uart_config));
    
    // Install driver if not already installed
    if (!uart_is_driver_installed(CONFIG_UART_NUM)) {
        ESP_ERROR_CHECK(uart_driver_install(CONFIG_UART_NUM, CONFIG_RX_BUF_SIZE, 0, 0, NULL, 0));
    }
}

/**
 * @brief Parse timestamp packet received via UART
 * Format: CF 01 [8 bytes big-endian Unix timestamp]
 */
static bool parse_time_packet(const uint8_t *packet, size_t len)
{
    if (len < CONFIG_TIME_PACKET_SIZE) {
        return false;
    }

    // Verify magic header (CF 01 for timestamp)
    if (packet[0] != CONFIG_MAGIC_0 || packet[1] != CONFIG_MAGIC_1) {
        return false;
    }

    // Unix time (8 bytes, big-endian)
    uint64_t unix_time = 0;
    for (int i = 0; i < 8; i++) {
        unix_time = (unix_time << 8) | packet[2 + i];
    }

    // Apply system time
    config_set_time((time_t)unix_time);

    ESP_LOGI(TAG, "Timestamp received via UART: %llu", (unsigned long long)unix_time);
    return true;
}

bool config_wait_uart_time(uint32_t timeout_ms)
{
    uart_init_config();

    ESP_LOGI(TAG, "Waiting for UART timestamp (%lu ms timeout)...", (unsigned long)timeout_ms);
    ESP_LOGI(TAG, "Format: CF 01 [TIME:8] (10 bytes total)");

    uint8_t rx_buffer[CONFIG_TIME_PACKET_SIZE + 8];
    size_t rx_index = 0;
    TickType_t start_time = xTaskGetTickCount();
    TickType_t timeout_ticks = pdMS_TO_TICKS(timeout_ms);

    // Flush any pending data
    uart_flush_input(CONFIG_UART_NUM);

    while (1) {
        // Check timeout
        if (timeout_ms > 0) {
            TickType_t elapsed = xTaskGetTickCount() - start_time;
            if (elapsed >= timeout_ticks) {
                ESP_LOGW(TAG, "Timeout - no timestamp received");
                return false;
            }
        }

        // Read available data
        int len = uart_read_bytes(CONFIG_UART_NUM, rx_buffer + rx_index, 
                                   CONFIG_TIME_PACKET_SIZE - rx_index, pdMS_TO_TICKS(100));
        
        if (len > 0) {
            rx_index += len;

            // Look for magic header
            size_t magic_pos = 0;
            bool found_magic = false;
            for (size_t i = 0; i + 1 < rx_index; i++) {
                if (rx_buffer[i] == CONFIG_MAGIC_0 && rx_buffer[i + 1] == CONFIG_MAGIC_1) {
                    magic_pos = i;
                    found_magic = true;
                    break;
                }
            }

            // If magic found but not at start, shift buffer
            if (found_magic && magic_pos > 0) {
                memmove(rx_buffer, rx_buffer + magic_pos, rx_index - magic_pos);
                rx_index -= magic_pos;
            }

            // If no magic found and buffer has data, keep looking
            if (!found_magic && rx_index >= 2) {
                rx_buffer[0] = rx_buffer[rx_index - 1];
                rx_index = 1;
            }

            // Check if we have a complete packet
            if (rx_index >= CONFIG_TIME_PACKET_SIZE) {
                if (parse_time_packet(rx_buffer, rx_index)) {
                    // Send acknowledgment
                    const char *ack = "TIME_OK\n";
                    uart_write_bytes(CONFIG_UART_NUM, ack, strlen(ack));
                    return true;
                } else {
                    rx_index = 0;
                }
            }
        }
    }
}
