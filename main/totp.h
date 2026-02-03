#ifndef TOTP_H
#define TOTP_H

#include <stdint.h>

/**
 * @brief Get the current Unix time
 * @return The current Unix time as an unsigned long.
 */
unsigned long Get_Unix_Time(void);

/**
 * @brief Generate a TOTP code based on a secret key and the current Unix time.    
 * @param digits The number of digits in the TOTP code.
 * @param time_change Time step in seconds (typically 30).
 * @return The generated TOTP code.
 */
uint32_t totp_generate(int digits, int time_change);

#endif // TOTP_H
