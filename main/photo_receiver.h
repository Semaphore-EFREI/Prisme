/**
 * @file photo_receiver.h
 * @brief Optical signal receiver module
 *
 * Receives 32-bit serial data from a photo sensor using a simple
 * bit-banged protocol with start/stop framing.
 */

#ifndef PHOTO_RECEIVER_H
#define PHOTO_RECEIVER_H

#include "esp_err.h"
#include "driver/gpio.h"
#include <stdint.h>
#include <stdbool.h>

/** Default GPIO pin for photo sensor */
#define PHOTO_DEFAULT_PIN    GPIO_NUM_3

/** Bit timing in milliseconds */
#define PHOTO_BIT_PERIOD_MS  20

/** Number of data bits */
#define PHOTO_DATA_BITS      28

/**
 * @brief Initialize the photo receiver
 * @param gpio_pin GPIO pin connected to the photo sensor
 * @return ESP_OK on success
 */
esp_err_t photo_receiver_init(gpio_num_t gpio_pin);

/**
 * @brief Wait for and receive a 32-bit optical code
 *
 * Blocks until a valid frame is received. The protocol expects:
 * - Start condition: HIGH then LOW
 * - 32 data bits (MSB first)
 * - End condition: LOW then HIGH
 *
 * @param[out] data Pointer to store the received 32-bit value
 * @return ESP_OK on success, ESP_ERR_INVALID_CRC on framing error
 */
esp_err_t photo_receiver_read(uint32_t *data);

/**
 * @brief Check if a signal is currently being received
 * @return true if photo pin is HIGH
 */
bool photo_receiver_signal_present(void);

#endif /* PHOTO_RECEIVER_H */
