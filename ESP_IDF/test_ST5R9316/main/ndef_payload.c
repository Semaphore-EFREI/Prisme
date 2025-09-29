// Fournit un NDEF par défaut pour la carte émulée (T4T) en surchargeant les symboles faibles
// déclarés dans demo_ce.c: demoNdefFile / demoNdefFileLen.
// Format attendu: [NLEN(2 octets BE)] + [NDEF Message]
// NDEF Message (Short Record): D1 01 <PLEN> 55 <URI_PREFIX> <payload>

#include <stdint.h>

// NDEF URI: "https://example.org"
// - Type: Well-known 'U' (0x55)
// - URI prefix code 0x04 = "https://"
// - Payload string: "example.org"
// Calculs: payloadLen = 1 (prefix) + 11 = 12 (0x0C)
//          NLEN = 1 (HDR) + 1 (T-Len) + 1 (P-Len) + 1 (Type) + payloadLen = 16 (0x0010)
static const uint8_t s_ndef_file[] = {
    0x00, 0x10,        // NLEN = 16 bytes
    0xD1,              // MB|ME|SR, TNF=Well-known (0x01)
    0x01,              // Type Length = 1
    0x0C,              // Payload Length = 12
    0x55,              // Type = 'U' (URI)
    0x04,              // URI Prefix = "https://"
    'e','x','a','m','p','l','e','.','o','r','g'
};

// Surcharge des symboles faibles fournis par demo_ce.c
const uint8_t *demoNdefFile = s_ndef_file;
uint32_t demoNdefFileLen = sizeof(s_ndef_file);
