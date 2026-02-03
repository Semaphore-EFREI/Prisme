#ifndef CONFIG_H
#define CONFIG_H

#include <stdint.h>
#include <stdbool.h>
#include <time.h>

// UART timestamp packet format:
// Magic (2) + Unix time (8) = 10 bytes
#define CONFIG_TIME_PACKET_SIZE  10
#define CONFIG_MAGIC_0           0xCF
#define CONFIG_MAGIC_1           0x01
#define CONFIG_UART_TIMEOUT_MS   5000  // Default timeout for UART timestamp

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Initialize configuration with compile-time keys
 */
void config_init(void);

/**
 * @brief Wait for Unix timestamp via UART at boot
 * @param timeout_ms Timeout in milliseconds (0 = wait forever)
 * @return true if valid timestamp received, false on timeout
 */
bool config_wait_uart_time(uint32_t timeout_ms);

/**
 * @brief Get the CMAC key (compile-time constant)
 * @return Pointer to 16-byte key
 */
const uint8_t* config_get_cmac_key(void);

/**
 * @brief Get the beacon ID (compile-time constant)
 * @return Pointer to 8-byte beacon ID
 */
const uint8_t* config_get_beacon_id(void);

/**
 * @brief Get the serial number (compile-time constant)
 * @return Serial number as uint32_t
 */
uint32_t config_get_serial_number(void);

/**
 * @brief Get the TOTP key (compile-time constant)
 * @return Pointer to 16-byte key
 */
const uint8_t* config_get_totp_key(void);

/**
 * @brief Set the system time (Unix timestamp)
 * @param unix_time Unix timestamp in seconds
 */
void config_set_time(time_t unix_time);

#ifdef __cplusplus
}
#endif

#endif // CONFIG_H
