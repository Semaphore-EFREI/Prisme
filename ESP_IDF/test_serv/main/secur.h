#ifndef SECUR_H
#define SECUR_H

#include "esp_err.h"


// Fonctions publiques
int ecdsa_sign_message(const char *message, unsigned char *signature, size_t *sig_len);
unsigned long Get_Unix_Time(void);
void sntp_init_sync(void);
void init_key(void);
uint32_t totp_generate(int digits, int time_change);


#endif // SECUR_H