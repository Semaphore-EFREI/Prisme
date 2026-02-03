#pragma once

#include <stdint.h>
#include <stdbool.h>
#include "driver/gpio.h"
#include "driver/spi_master.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

// Import des définitions RFAL (RFAL_FEATURE_* ...)
// rfal_defConfig.h définit aussi des macros par défaut pour les fonctions plateforme.
// On l'inclut en premier pour récupérer les RFAL_FEATURE_*, puis on annule ces macros.
#include "rfal_defConfig.h"

/* Annule les macros de substitution afin de déclarer de vraies fonctions */
#ifdef platformDelay
#undef platformDelay
#endif
#ifdef platformGetSysTick
#undef platformGetSysTick
#endif
#ifdef platformTimerCreate
#undef platformTimerCreate
#endif
#ifdef platformTimerIsExpired
#undef platformTimerIsExpired
#endif
#ifdef platformTimerDestroy
#undef platformTimerDestroy
#endif
#ifdef platformTimerGetRemaining
#undef platformTimerGetRemaining
#endif
#ifdef platformLog
#undef platformLog
#endif
#ifdef platformErrorHandle
#undef platformErrorHandle
#endif
#ifdef platformIrqST25RPinInitialize
#undef platformIrqST25RPinInitialize
#endif
#ifdef platformProtectST25RIrqStatus
#undef platformProtectST25RIrqStatus
#endif
#ifdef platformUnprotectST25RIrqStatus
#undef platformUnprotectST25RIrqStatus
#endif
#ifdef platformIrqST25RSetCallback
#undef platformIrqST25RSetCallback
#endif
#ifdef platformLedsInitialize
#undef platformLedsInitialize
#endif
#ifdef platformLedOn
#undef platformLedOn
#endif
#ifdef platformLedOff
#undef platformLedOff
#endif
#ifdef platformLedToggle
#undef platformLedToggle
#endif
#ifdef platformProtectWorker
#undef platformProtectWorker
#endif
#ifdef platformUnprotectWorker
#undef platformUnprotectWorker
#endif

#ifdef __cplusplus
extern "C" {
#endif

// Brochage par défaut (surchargeable via sdkconfig)
#ifndef CONFIG_ST25R_SCLK_GPIO
#define CONFIG_ST25R_SCLK_GPIO   10
#endif
#ifndef CONFIG_ST25R_MOSI_GPIO
#define CONFIG_ST25R_MOSI_GPIO   11
#endif
#ifndef CONFIG_ST25R_MISO_GPIO
#define CONFIG_ST25R_MISO_GPIO   13
#endif
#ifndef CONFIG_ST25R_CS_GPIO
#define CONFIG_ST25R_CS_GPIO     12
#endif
#ifndef CONFIG_ST25R_IRQ_GPIO
#define CONFIG_ST25R_IRQ_GPIO    9
#endif
#ifndef CONFIG_ST25R_EN_GPIO
#define CONFIG_ST25R_EN_GPIO     -1
#endif
#ifndef CONFIG_ST25R_SPI_HOST
#define CONFIG_ST25R_SPI_HOST    SPI2_HOST
#endif
#ifndef CONFIG_ST25R_SPI_FREQ_HZ
#define CONFIG_ST25R_SPI_FREQ_HZ 8000000
#endif

// Types de timer légers
typedef uint64_t platformTimer;

// Init plateforme (SPI/GPIO/IRQ)
void (platformInit)(void);

// SPI
void (platformSpiSelect)(void);
void (platformSpiDeselect)(void);
void (platformSpiTxRx)(const uint8_t *tx, uint8_t *rx, uint16_t len);

// Delais/Timers
void (platformDelay)(uint32_t ms);
platformTimer (platformTimerCreate)(uint16_t timeMs);
bool (platformTimerIsExpired)(platformTimer t);
void (platformTimerDestroy)(platformTimer t);
uint32_t (platformTimerGetRemaining)(platformTimer t);
uint32_t (platformGetSysTick)(void);
void (platformLog)(const char *fmt, ...);
void (platformErrorHandle)(void);

// IRQ ST25R3916
void (platformIrqST25RPinInitialize)(void);
void (platformIrqST25RSetCallback)(void (*cb)(void));

// Sections critiques (comm/irq)
void (platformProtectST25RComm)(void);
void (platformUnprotectST25RComm)(void);
void (platformProtectST25RIrqStatus)(void);
void (platformUnprotectST25RIrqStatus)(void);

// Protection du worker RFAL (sécurise l'exécution du worker sur plateformes multi-tâches)
void (platformProtectWorker)(void);
void (platformUnprotectWorker)(void);

// GPIO helper
static inline bool platformGpioIsHigh(gpio_num_t port, gpio_num_t pin)
{
    (void)port; // non utilisé sur ESP-IDF
    return gpio_get_level(pin) == 1;
}

// Compat macros utilisées par le driver
#ifndef ST25R_INT_PORT
#define ST25R_INT_PORT 0
#endif
#ifndef ST25R_INT_PIN
#define ST25R_INT_PIN  ((gpio_num_t)CONFIG_ST25R_IRQ_GPIO)
#endif

// Certains toolchains Xtensa définissent un macro BR qui entre en conflit
// avec des noms de champs RFAL (ex: rfal_nfcDep.h). On le neutralise ici.
#ifdef BR
#undef BR
#endif

// LEDs (no-op par défaut) : définir des inlines seulement si aucune macro n'existe
#ifndef platformLedsInitialize
static inline void platformLedsInitialize(void) {}
#endif
#ifndef platformLedOn
static inline void platformLedOn(int port, int pin) { (void)port; (void)pin; }
#endif
#ifndef platformLedOff
static inline void platformLedOff(int port, int pin) { (void)port; (void)pin; }
#endif
#ifndef platformLedToggle
static inline void platformLedToggle(int port, int pin) { (void)port; (void)pin; }
#endif

#ifdef __cplusplus
}
#endif
