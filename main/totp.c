#include "totp.h"
#include "config.h"
#include <string.h>
#include <stdint.h>
#include <math.h>
#include <time.h>

#include "mbedtls/md.h"
#include "esp_log.h"

static const char *TAG = "TOTP";

/*
@brief Get the current Unix time
@return The current Unix time as an unsigned long.
*/
unsigned long Get_Unix_Time(void)
{
    time_t now;
    time(&now);
    // ESP_LOGI(TAG, "UNIX time: %ld", (long)now);
    return (unsigned long)now;
}

/*
@brief Generate a TOTP code based on a secret key and the current Unix time.    
@param digits The number of digits in the TOTP code.
@param time_change Time step in seconds.
@return The generated TOTP code.
*/
uint32_t totp_generate(int digits, int time_change)
{
    uint64_t unix_time = Get_Unix_Time();
    uint64_t timestep = unix_time / time_change;
    uint8_t msg[8];
    for (int i = 7; i >= 0; --i) {
        msg[i] = timestep & 0xFF;
        timestep >>= 8;
    }

    // Get TOTP key from config
    const uint8_t *totp_key = config_get_totp_key();

    unsigned char hash[20];
    mbedtls_md_context_t ctx;
    mbedtls_md_init(&ctx);
    mbedtls_md_setup(&ctx, mbedtls_md_info_from_type(MBEDTLS_MD_SHA1), 1);
    mbedtls_md_hmac_starts(&ctx, totp_key, 16);
    mbedtls_md_hmac_update(&ctx, msg, 8);
    mbedtls_md_hmac_finish(&ctx, hash);
    mbedtls_md_free(&ctx);

    int offset = hash[19] & 0x0F;
    uint32_t code = (hash[offset] & 0x7F) << 24 |
                    (hash[offset+1] & 0xFF) << 16 |
                    (hash[offset+2] & 0xFF) << 8 |
                    (hash[offset+3] & 0xFF);

    uint32_t totp = code % (uint32_t)pow(10, digits);
    return totp;
}
