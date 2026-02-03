#include "AES.h"

#include <string.h>
#include "esp_err.h"
// #include "mbedtls/aes.h"
// #include "mbedtls/sha1.h"
#include "mbedtls/cmac.h"
#include "mbedtls/platform.h"

esp_err_t aes_cmac(const uint8_t key[16], const uint8_t *input, size_t input_len, uint8_t output[16]) {
    if (!key || !input || !output) {
        return ESP_ERR_INVALID_ARG;
    }

    const mbedtls_cipher_info_t *cipher_info;
    cipher_info = mbedtls_cipher_info_from_type(MBEDTLS_CIPHER_AES_128_ECB);
    if (cipher_info == NULL) {
        return ESP_FAIL;
    }

    int ret = mbedtls_cipher_cmac(cipher_info, key, 128, input, input_len, output);
    if (ret != 0) {
        return ESP_FAIL;
    }

    return ESP_OK;
}