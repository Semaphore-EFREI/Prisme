#ifndef AES_H
#define AES_H

#include "esp_err.h"
/*
@brief AES-128 CMAC computation
@param key: pointer to 128-bit (16 bytes) key
@param input: pointer to input data
@param input_len: length of input data in bytes
@param output: pointer to output buffer (must be at least 16 bytes)
@return ESP_OK on success, error code otherwise
*/
esp_err_t aes_cmac(const uint8_t key[16], const uint8_t *input, size_t input_len, uint8_t output[16]);

#endif // AES_H