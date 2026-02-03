/**
 * @file ndef_dynamic.c
 * @brief Dynamic NDEF payload management for NFC card emulation
 */

#include "ndef_dynamic.h"
#include "config.h"
#include <string.h>
#include <stdio.h>

// Buffer for the dynamic NDEF file (NLEN + NDEF message)
#define NDEF_FILE_MAX_SIZE (NDEF_MAX_PAYLOAD_SIZE + 20)
static uint8_t s_ndef_buffer[NDEF_FILE_MAX_SIZE];
static uint32_t s_ndef_len = 0;

// Default NDEF: Text record with "00000000000" (6-digit TOTP + 5-digit serial number)
static const uint8_t s_default_ndef[] = {
    0x00, 0x12,        // NLEN = 18 bytes
    0xD1,              // MB|ME|SR, TNF=Well-known (0x01)
    0x01,              // Type Length = 1
    0x0E,              // Payload Length = 14 (1 + 2 + 11)
    0x54,              // Type = 'T' (Text)
    0x02,              // Status byte: UTF-8, language length = 2
    'e', 'n',          // Language code "en"
    '0', '0', '0', '0', '0', '0',  // 6-digit TOTP placeholder
    '0', '0', '0', '0', '0'        // 5-digit serial number placeholder
};

// Override weak symbols from demo_ce.c
const uint8_t *demoNdefFile = s_ndef_buffer;
uint32_t demoNdefFileLen = 0;

/**
 * @brief Initialize the dynamic NDEF module
 */
void ndef_dynamic_init(void)
{
    // Copy default NDEF to buffer
    memcpy(s_ndef_buffer, s_default_ndef, sizeof(s_default_ndef));
    s_ndef_len = sizeof(s_default_ndef);
    
    // Update the external length variable
    demoNdefFileLen = s_ndef_len;
}

/**
 * @brief Set a text NDEF record with the given string
 */
bool ndef_set_text(const char *text)
{
    if (text == NULL) {
        return false;
    }
    
    size_t text_len = strlen(text);
    // Payload = status byte (1) + language code (2) + text
    size_t payload_len = 1 + 2 + text_len;
    
    if (payload_len > 255) {
        // Short record can only hold payload up to 255 bytes
        return false;
    }
    
    // NDEF message length = header (1) + type_len (1) + payload_len (1) + type (1) + payload
    size_t ndef_msg_len = 1 + 1 + 1 + 1 + payload_len;
    
    if (ndef_msg_len + 2 > NDEF_FILE_MAX_SIZE) {
        return false;
    }
    
    uint8_t *p = s_ndef_buffer;
    
    // NLEN (2 bytes, big-endian)
    *p++ = (ndef_msg_len >> 8) & 0xFF;
    *p++ = ndef_msg_len & 0xFF;
    
    // NDEF record header: MB=1, ME=1, CF=0, SR=1, IL=0, TNF=0x01 (Well-Known)
    *p++ = 0xD1;
    
    // Type length
    *p++ = 0x01;
    
    // Payload length (short record)
    *p++ = (uint8_t)payload_len;
    
    // Type: 'T' for Text
    *p++ = 0x54;
    
    // Payload: status byte + language code + text
    *p++ = 0x02;  // UTF-8, language code length = 2
    *p++ = 'e';
    *p++ = 'n';
    memcpy(p, text, text_len);
    p += text_len;
    
    s_ndef_len = (uint32_t)(p - s_ndef_buffer);
    demoNdefFileLen = s_ndef_len;
    
    return true;
}

/**
 * @brief Set a URI NDEF record
 */
bool ndef_set_uri(uint8_t uri_prefix, const char *uri)
{
    if (uri == NULL) {
        return false;
    }
    
    size_t uri_len = strlen(uri);
    // Payload = prefix (1) + uri
    size_t payload_len = 1 + uri_len;
    
    if (payload_len > 255) {
        return false;
    }
    
    // NDEF message length = header (1) + type_len (1) + payload_len (1) + type (1) + payload
    size_t ndef_msg_len = 1 + 1 + 1 + 1 + payload_len;
    
    if (ndef_msg_len + 2 > NDEF_FILE_MAX_SIZE) {
        return false;
    }
    
    uint8_t *p = s_ndef_buffer;
    
    // NLEN (2 bytes, big-endian)
    *p++ = (ndef_msg_len >> 8) & 0xFF;
    *p++ = ndef_msg_len & 0xFF;
    
    // NDEF record header: MB=1, ME=1, CF=0, SR=1, IL=0, TNF=0x01 (Well-Known)
    *p++ = 0xD1;
    
    // Type length
    *p++ = 0x01;
    
    // Payload length (short record)
    *p++ = (uint8_t)payload_len;
    
    // Type: 'U' for URI
    *p++ = 0x55;
    
    // Payload: URI prefix + URI string
    *p++ = uri_prefix;
    memcpy(p, uri, uri_len);
    p += uri_len;
    
    s_ndef_len = (uint32_t)(p - s_ndef_buffer);
    demoNdefFileLen = s_ndef_len;
    
    return true;
}

/**
 * @brief Set a raw NDEF message
 */
bool ndef_set_raw(const uint8_t *data, uint32_t len)
{
    if (data == NULL || len > NDEF_FILE_MAX_SIZE) {
        return false;
    }
    
    memcpy(s_ndef_buffer, data, len);
    s_ndef_len = len;
    demoNdefFileLen = s_ndef_len;
    
    return true;
}

/**
 * @brief Set a TOTP code as NDEF text with serial number
 * Format: XXXXXXSSSSS (TOTP digits + 5-digit serial number)
 */
bool ndef_set_totp(uint32_t totp_code, int digits)
{
    char totp_text[32];
    uint32_t serial = config_get_serial_number();
    
    // Format TOTP with leading zeros + 5-digit serial number
    switch (digits) {
        case 4:
            snprintf(totp_text, sizeof(totp_text), "%04lu%05lu", (unsigned long)totp_code, (unsigned long)serial);
            break;
        case 6:
            snprintf(totp_text, sizeof(totp_text), "%06lu%05lu", (unsigned long)totp_code, (unsigned long)serial);
            break;
        case 8:
            snprintf(totp_text, sizeof(totp_text), "%08lu%05lu", (unsigned long)totp_code, (unsigned long)serial);
            break;
        default:
            snprintf(totp_text, sizeof(totp_text), "%lu%05lu", (unsigned long)totp_code, (unsigned long)serial);
            break;
    }
    
    return ndef_set_text(totp_text);
}

/**
 * @brief Get a pointer to the current NDEF file buffer
 */
const uint8_t* ndef_get_buffer(void)
{
    return s_ndef_buffer;
}

/**
 * @brief Get the current NDEF file length
 */
uint32_t ndef_get_length(void)
{
    return s_ndef_len;
}
