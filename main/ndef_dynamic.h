/**
 * @file ndef_dynamic.h
 * @brief Dynamic NDEF payload management for NFC card emulation
 * 
 * This module allows setting a custom NDEF message at runtime,
 * typically used for broadcasting TOTP codes via NFC.
 */

#ifndef NDEF_DYNAMIC_H
#define NDEF_DYNAMIC_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>
#include <stdbool.h>

/**
 * @brief Maximum size of the NDEF payload (excluding NDEF record overhead)
 */
#define NDEF_MAX_PAYLOAD_SIZE 200

/**
 * @brief Initialize the dynamic NDEF module
 * 
 * Must be called before any other function in this module.
 */
void ndef_dynamic_init(void);

/**
 * @brief Set a text NDEF record with the given string
 * 
 * Creates an NDEF Text record (TNF=Well-Known, Type='T') with the
 * specified text content. Language code is set to "en".
 * 
 * @param text The text string to encode in the NDEF record
 * @return true on success, false if the text is too long
 */
bool ndef_set_text(const char *text);

/**
 * @brief Set a URI NDEF record
 * 
 * Creates an NDEF URI record (TNF=Well-Known, Type='U') with the
 * specified URI content.
 * 
 * @param uri_prefix URI prefix code (0x00=none, 0x01=http://www., 0x02=https://www., 
 *                   0x03=http://, 0x04=https://, etc.)
 * @param uri The URI string (without the prefix part)
 * @return true on success, false if the URI is too long
 */
bool ndef_set_uri(uint8_t uri_prefix, const char *uri);

/**
 * @brief Set a raw NDEF message
 * 
 * Sets the NDEF file content directly. The buffer should include
 * the 2-byte NLEN header followed by the NDEF message.
 * 
 * @param data Pointer to the NDEF file data (NLEN + NDEF message)
 * @param len Length of the data
 * @return true on success, false if the data is too long
 */
bool ndef_set_raw(const uint8_t *data, uint32_t len);

/**
 * @brief Set a TOTP code as NDEF text
 * 
 * Convenience function that formats a TOTP code as a text NDEF record.
 * 
 * @param totp_code The TOTP code value
 * @param digits Number of digits in the TOTP code
 * @return true on success
 */
bool ndef_set_totp(uint32_t totp_code, int digits);

/**
 * @brief Get a pointer to the current NDEF file buffer
 * 
 * @return Pointer to the NDEF file buffer
 */
const uint8_t* ndef_get_buffer(void);

/**
 * @brief Get the current NDEF file length
 * 
 * @return Length of the current NDEF file
 */
uint32_t ndef_get_length(void);

#ifdef __cplusplus
}
#endif

#endif /* NDEF_DYNAMIC_H */
