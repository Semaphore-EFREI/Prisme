#ifndef AES_H
#define AES_H

#include "esp_err.h"

/*
@brief AES-128 ECB encryption
@param input: pointer to input data (must be multiple of 16 bytes)
@param output: pointer to output buffer (must be at least as large as input)
@param length: length of input data in bytes (must be multiple of 16)
@return ESP_OK on success, error code otherwise
*/
esp_err_t aes_encrypt(const uint8_t *input, uint8_t *output, size_t length);

/*
@brief SHA-1 hash function
@param input: pointer to input data
@param ilen: length of input data in bytes
@param output: pointer to output buffer (must be at least 20 bytes)
@return ESP_OK on success, error code otherwise
*/
esp_err_t hashSHA1(const uint8_t *input, size_t ilen, uint8_t output[20]);
#endif // AES_H