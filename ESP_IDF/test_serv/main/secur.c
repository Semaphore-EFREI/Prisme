
#include "secur.h"
#include <string.h>
#include <stdint.h>

#include "mbedtls/ecdsa.h"
#include "mbedtls/ecp.h"
#include "mbedtls/ctr_drbg.h"
#include "mbedtls/entropy.h"
#include "mbedtls/pk.h"
#include "mbedtls/md.h"
#include <math.h>
#include "time.h"
#include "esp_sntp.h"

// Fonction : signature ECDSA d'une chaîne avec une clé privée (format PEM)
// Retourne la taille de la signature, -1 en cas d'erreur

const char *private_key_pem = 
    "-----BEGIN PRIVATE KEY-----\n"
    "MIGHAgEAMBMGByqGSM49AgEGCCqGSM49AwEHBG0wawIBAQQgGsWesTeXdqsBIVzl\n"
    "oMOlIOYRUriHuON1Guwyq/eYfhKhRANCAAQAuOBf7uSAGalKi5XDbXtmq0OmNyOA\n"
    "jDp1Dzc6ykgsrw1T1B9QVo9L1ENVNFuVTmiFl81Wa+PUzXyKi4gnEwF0\n"
    "-----END PRIVATE KEY-----\n";
const char *public_key_pem = 
    "-----BEGIN PUBLIC KEY-----\n"
    "MFkwEwYHKoZIzj0CAQYIKoZIzj0DAQcDQgAEALjgX+7kgBmpSouVw217ZqtDpjcj\n"
    "gIw6dQ83OspILK8NU9QfUFaPS9RDVTRblU5ohZfNVmvj1M18iouIJxMBdA==\n"
    "-----END PUBLIC KEY-----\n";

uint8_t key[16]; // Clé secrète pour TOTP, par exemple
size_t key_len = sizeof(key);

/*
@brief ECDSA signature of a message using a private key in PEM format.
@param message The message to sign.
@param private_key_pem The private key in PEM format.
@param signature The buffer to hold the generated signature.
@param sig_len Pointer to hold the length of the generated signature.
@return 0 on success, -1 on error.
*/
int ecdsa_sign_message(const char *message, unsigned char *signature, size_t *sig_len)
{
    int ret = -1;
    mbedtls_ecdsa_context ecdsa;
    mbedtls_pk_context pk;
    mbedtls_ctr_drbg_context ctr_drbg;
    mbedtls_entropy_context entropy;
    const char *pers = "ecdsa_sign";
    size_t msg_len = strlen(message);

    mbedtls_ecdsa_init(&ecdsa);
    mbedtls_pk_init(&pk);
    mbedtls_ctr_drbg_init(&ctr_drbg);
    mbedtls_entropy_init(&entropy);

    if (mbedtls_ctr_drbg_seed(&ctr_drbg, mbedtls_entropy_func, &entropy, (const unsigned char *)pers, strlen(pers)) != 0){
        printf("Failed to seed CTR_DRBG\n");
        goto cleanup;
    }    
    

    // Charger la clé privée PEM

    if (mbedtls_pk_parse_key(&pk, (const unsigned char *)private_key_pem, strlen(private_key_pem)+1, NULL, 0, mbedtls_ctr_drbg_random, &ctr_drbg) != 0){
        printf("Failed to parse private key\n");
        goto cleanup;
    }
    

    if (!mbedtls_pk_can_do(&pk, MBEDTLS_PK_ECKEY)){
        printf("Key type not supported\n");
        goto cleanup;
    }

    // Copier la clé dans le contexte ECDSA
    if (mbedtls_ecdsa_from_keypair(&ecdsa, mbedtls_pk_ec(pk)) != 0){
        printf("Failed to copy key to ECDSA context\n");
        goto cleanup;
    }

    // Calculer le hash du message (SHA-256)
    unsigned char hash[32];
    mbedtls_md(mbedtls_md_info_from_type(MBEDTLS_MD_SHA256), (const unsigned char *)message, msg_len, hash);

    // Signer le hash (API ESP-IDF/mbedTLS : signature, taille max, taille réelle, RNG, contexte RNG)
    size_t actual_sig_len = 0;
    if (mbedtls_ecdsa_write_signature(&ecdsa, MBEDTLS_MD_SHA256, hash, sizeof(hash), signature, 72, &actual_sig_len, mbedtls_ctr_drbg_random, &ctr_drbg) != 0){
        printf("Failed to write signature\n");
        goto cleanup;
    }
    if (sig_len) *sig_len = actual_sig_len;

    ret = 0; // succès

cleanup:
    mbedtls_ecdsa_free(&ecdsa);
    mbedtls_pk_free(&pk);
    mbedtls_ctr_drbg_free(&ctr_drbg);
    mbedtls_entropy_free(&entropy);
    return ret;
}

/*
@brief initialize SNTP and synchronize time
*/
void sntp_init_sync(void)
{
    sntp_setoperatingmode(SNTP_OPMODE_POLL);
    sntp_setservername(0, "pool.ntp.org");
    esp_sntp_init();
    if (sntp_get_sync_status() == SNTP_SYNC_STATUS_COMPLETED) {
        printf("NTP synchronisé !\n");
    }else {
        printf("NTP non synchronisé !\n");
    }
}
/*
@brief Get the current Unix time
@return The current Unix time as an unsigned long.
*/
unsigned long Get_Unix_Time(void)
{
    time_t now;
    time(&now);
    return (unsigned long)now;
}

/*
@brief Generate a TOTP code based on a secret key and the current Unix time.    
@param digits The number of digits in the TOTP code.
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

    unsigned char hash[20];
    mbedtls_md_context_t ctx;
    mbedtls_md_init(&ctx);
    mbedtls_md_setup(&ctx, mbedtls_md_info_from_type(MBEDTLS_MD_SHA1), 1);
    mbedtls_md_hmac_starts(&ctx, key, key_len);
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

/*
@brief Generate a random key for TOTP
*/
void init_key(void) {
    esp_fill_random(key, (size_t)sizeof(key));
    printf("Generated key (hex): ");
    for (size_t i = 0; i < key_len; i++) {
        printf("%02x", key[i]);
    }
    printf("\n");

    // Conversion en base32
    const char base32_alphabet[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ234567";
    char base32[40] = {0};
    int index = 0, bits = 0, buffer = 0;
    for (size_t i = 0; i < key_len; i++) {
        buffer = (buffer << 8) | key[i];
        bits += 8;
        while (bits >= 5) {
            base32[index++] = base32_alphabet[(buffer >> (bits - 5)) & 0x1F];
            bits -= 5;
        }
    }
    if (bits > 0) {
        base32[index++] = base32_alphabet[(buffer << (5 - bits)) & 0x1F];
    }
    base32[index] = '\0';
    printf("Generated key (base32): %s\n", base32);
}
