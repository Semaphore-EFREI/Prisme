#include "AES.h"

#include <string.h>
#include "esp_err.h"
#include "mbedtls/aes.h"
#include "mbedtls/sha1.h"
#include "mbedtls/platform.h"


esp_err_t aes_encrypt(const uint8_t *input, uint8_t *output, size_t length) {
    if (!input || !output || length == 0 || length % 16 != 0) {
        return ESP_ERR_INVALID_ARG;
    }

    int ret;
    mbedtls_aes_context aes;
    mbedtls_aes_init(&aes);

    // Clé AES 128 bits (16 octets) - à définir selon vos besoins
    const unsigned char key[16] = {
        0x2b, 0x7e, 0x15, 0x16,
        0x28, 0xae, 0xd2, 0xa6,
        0xab, 0xf7, 0x97, 0x45,
        0x4c, 0x9b, 0x67, 0x5f
    };

    // Configuration de la clé pour le chiffrement
    if ((ret = mbedtls_aes_setkey_enc(&aes, key, 128)) != 0) {
        mbedtls_aes_free(&aes);
        return ESP_FAIL;
    }

    // Chiffrement bloc par bloc (16 octets)
    for (size_t i = 0; i < length; i += 16) {
        if ((ret = mbedtls_aes_crypt_ecb(&aes, MBEDTLS_AES_ENCRYPT, input + i, output + i)) != 0) {
            mbedtls_aes_free(&aes);
            return ESP_FAIL;
        }
    }

    mbedtls_aes_free(&aes);
    return ESP_OK;
}


esp_err_t hashSHA1(const uint8_t *input, size_t ilen, uint8_t output[20]) {
    if (!input || !output) {
        return ESP_ERR_INVALID_ARG;
    }

    mbedtls_sha1_context ctx;
    mbedtls_sha1_init(&ctx);
    mbedtls_sha1_starts(&ctx);
    mbedtls_sha1_update(&ctx, input, ilen);
    mbedtls_sha1_finish(&ctx, output);
    mbedtls_sha1_free(&ctx);

    return ESP_OK;
}