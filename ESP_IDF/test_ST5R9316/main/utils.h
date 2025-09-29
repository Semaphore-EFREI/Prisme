#ifndef UTILS_H
#define UTILS_H

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include <string.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Simple wrappers used across demos */
#ifndef ST_MEMCPY
#define ST_MEMCPY(dst, src, len)    memcpy((dst), (src), (len))
#endif

#ifndef ST_MEMSET
#define ST_MEMSET(dst, val, len)    memset((dst), (val), (len))
#endif

#ifndef ST_BYTECMP
#define ST_BYTECMP(a, b, len)       memcmp((a), (b), (len))
#endif

#ifndef MIN
#define MIN(a,b)                    (( (a) ) < ( (b) ) ? (a) : (b))
#endif

#ifndef MAX
#define MAX(a,b)                    (( (a) ) > ( (b) ) ? (a) : (b))
#endif

/* Reverse a byte array in-place */
static inline void REVERSE_BYTES(uint8_t *buf, size_t len)
{
    size_t i = 0, j = (len > 0 ? len - 1 : 0);
    while (i < j) {
        uint8_t tmp = buf[i];
        buf[i] = buf[j];
        buf[j] = tmp;
        i++; j--;
    }
}

/* Convert a byte array to hex string (uppercase), returns pointer to static buffer */
static inline const char* hex2Str(const uint8_t* data, size_t len)
{
    /* Static buffer large enough for typical prints; adjust if needed */
    static char out[1024];
    static const char* hexdig = "0123456789ABCDEF";
    size_t maxLen = (sizeof(out) - 1) / 2; /* two chars per byte */
    if (len > maxLen) len = maxLen;
    for (size_t i = 0; i < len; i++) {
        out[2*i]     = hexdig[(data[i] >> 4) & 0xF];
        out[2*i + 1] = hexdig[(data[i]     ) & 0xF];
    }
    out[2*len] = '\0';
    return out;
}

#ifdef __cplusplus
}
#endif

#endif /* UTILS_H */
