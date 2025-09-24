#ifndef WIFI_H
#define WIFI_H

#include "esp_err.h"

// Configuration WiFi
#define WIFI_SSID "DELL_Baptiste"
#define WIFI_PASS "mechambre"

// Fonctions publiques
void wifi_init_sta(void);


#endif // WIFI_H