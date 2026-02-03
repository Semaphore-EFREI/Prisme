#ifndef WIFI_H
#define WIFI_H

#include "esp_err.h"

// Configuration WiFi
#define WIFI_SSID "Pixel_9277"
#define WIFI_PASS "soixantequatre"

// Fonctions publiques
void wifi_init_sta(void);
void sntp_init_sync(void);

#endif // WIFI_H