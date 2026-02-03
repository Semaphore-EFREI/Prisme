/**
 * @file ble_beacon.h
 * @brief BLE Beacon advertising module
 *
 * Handles BLE initialization, advertising configuration, and message broadcasting.
 */

#ifndef BLE_BEACON_H
#define BLE_BEACON_H

#include "esp_err.h"
#include <stdint.h>
#include <stdbool.h>

/** BLE message size: serial_number[4] + cmac[16] + flash_code[4] */
#define BLE_MSG_SIZE 24

/**
 * @brief Initialize BLE subsystem
 * @return ESP_OK on success, error code otherwise
 */
esp_err_t ble_beacon_init(void);

/**
 * @brief Build and broadcast an authenticated BLE message
 *
 * Constructs a message containing:
 *   - Bytes 0-3:   serial_number (big-endian)
 *   - Bytes 4-19:  CMAC(key, flash_code)
 *   - Bytes 20-23: flash_code (big-endian)
 *
 * @param flash_code The 32-bit flash code received from optical sensor
 * @return ESP_OK on success, error code otherwise
 */
esp_err_t ble_beacon_broadcast(uint32_t flash_code);

/**
 * @brief Stop BLE advertising
 * @return ESP_OK on success
 */
esp_err_t ble_beacon_stop(void);

#endif /* BLE_BEACON_H */
