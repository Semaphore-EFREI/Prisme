/*
 * Exemple NFC basé sur RFAL (ST25R3916) avec logs de debug étendus.
 *
 * Résumé du flux:
 * - Initialisation plateforme + RFAL, configuration des IRQ ST25R (EON/EOF).
 * - Tâche str25r_listen_irq:
 *     - détecte les transitions de champ externe (EON/EOF) via IRQ ou polling.
 *     - sur EON: démarre l'émulation de carte NFC-A (Listen Mode) avec UID 7o.
 *     - gère l'activation ISO-DEP (RATS -> ATS) pour T4T lorsque le lecteur envoie un RATS.
 *     - sur EOF: arrête proprement le Listen Mode.
 * - La fonction deep_sleep() montre comment dormir sur IRQ GPIO (non utilisée ici).
 *
 * Pré-requis build RFAL:
 * - RFAL_FEATURE_LISTEN_MODE=1
 * - RFAL_FEATURE_ISO_DEP=1 et RFAL_FEATURE_ISO_DEP_LISTEN=1
 */

// FreeRTOS / ESP-IDF
#include <stdio.h>                 // Fonctions standard C (snprintf, etc.)
#include <string.h>                // memcpy/memset
#include "freertos/FreeRTOS.h"     // Définitions FreeRTOS de base
#include "freertos/task.h"         // API des tâches FreeRTOS
#include "freertos/queue.h"        // Files FreeRTOS pour notifier depuis ISR
#include "driver/gpio.h"           // API GPIO ESP-IDF (lecture niveau IRQ)
#include "esp_log.h"               // Journalisation ESP-IDF
#include "sdkconfig.h"             // Configuration générée (pins, options)
#include "esp_sleep.h"             // Veille et réveil ESP-IDF

// RFAL (ST25R3916)
#include "rfal_platform.h"         // Couche plateforme (SPI, délais, IRQ)
// Haut niveau (conserve pour types utilitaires)
#include "rfal_nfc.h"              // Types NFC (listens devices, etc.)


static const char *TAG = "example"; // Tag de log pour ce module

// ...existing code...
void my_notify_cb(rfalNfcState state) {
    ESP_LOGI("example", "notifyCb: NFC state changed to %d", state);
    if (state == RFAL_NFC_STATE_ACTIVATED) {
        ESP_LOGI("example", "Tag activé, prêt pour DATAEXCHANGE !");

        uint8_t rxBuf[256];
        uint8_t *rxData = NULL;
        uint16_t rxLen = 0;
        uint16_t *rvdLen = NULL;
        uint8_t txBuf[256];
        size_t txLen = 0;

        // Message NDEF minimal (URL)
        uint8_t ndef_msg[] = {
            0xC1,

            0xFF, 0xFF,
            0xFF, 0xFF,
            0xFF, 0xFF,
            
            0x03, 0x0E,
            0xD1, 0x01,
            0x0A, 0x54,

            0x02,
            0x65, 0x6E,
            0x74, 0x65, 0x73, 0x74, 0x31, 0x32, 0x33
        };

        // Boucle d'échange APDU
        for (;;) {
            rfalNfcWorker();
            rfalNfcState curState = rfalNfcGetState();
            if (curState != RFAL_NFC_STATE_DATAEXCHANGE)
                break;
            ReturnCode rc = rfalNfcDataExchange(&txBuf[0], txLen, &rxBuf[0], sizeof(rxBuf), &rxLen, 1000);
        }
    }
}
// ...existing code...

void EmulateNFC(void *arg){
    (void)arg;

    rfalLmConfPA configPA = {
        .nfcidLen = RFAL_NFCID1_DOUBLE_LEN, // Longueur NFCID3 (7 octets)
        .nfcid = {0x02, 0xFE, 0x7A, 0x00, 0x00, 0x00, 0x01}, // NFCID3 (7 octets)
        .SENS_RES = {0x44, 0x00}, // SENS_RES (2 octets)
        .SEL_RES = 0x20 // SEL_RES (SAK) (1 octet)
    };
    rfalLmConfPF configPF = {
        .SC = {0x12, 0xFC}, // System Code (2 octets)
        .SENSF_RES = {0x40, 0x01, 0xFE} // SENSF_RES (3 octets)
    };
    rfalWakeUpConfig configWakeUp = {
        .period = 10, // Période de réveil (en ms)
        .irqTout = true
    };
    rfalNfcDiscoverParam param = {
        .compMode = RFAL_COMPLIANCE_MODE_NFC,
        .techs2Find = RFAL_NFC_LISTEN_TECH_A,                   // Écouter NFC-A
        .techs2Bail = RFAL_NFC_TECH_NONE,                       // Ne pas abandonner
        .totalDuration = 1000,                                  // Durée totale (ms)
        .notifyCb = my_notify_cb,                               // Callback de notification
        .devLimit = 1,                                          // Limite 1 device
        .maxBR = RFAL_BR_KEEP,                                  // Débit max (garder le débit actuel)
        .nfcid3 = {0x02, 0xFE, 0x7A, 0x00, 0x00, 0x00, 0x01},   // NFCID3 (7 octets)
        .GB = {0x00, 0x00, 0x00, 0x00},                         // Generic Block (4 octets)
        .GBLen = 4,                                             // Longueur Generic Block (4 octets)
        .isoDepFS = RFAL_ISODEP_FSXI_256,                       // Taille max trame ISO-DEP
        .nfcDepLR = RFAL_NFCDEP_LR_254,                         // Taille max trame NFC-DEP
        .lmConfigPA = configPA,                                 // Configuration NFC-A
        .lmConfigPF = configPF,                                 // Configuration NFC-F
        .wakeupEnabled = false,                                 // Activer le réveil
        .wakeupConfigDefault = true,                            // Configuration de réveil par défaut
        .wakeupConfig = configWakeUp,                           // Configuration de réveil
        .wakeupPollBefore = false,                              // Ne pas interroger avant le réveil
        .wakeupNPolls = 1                                       // Nombre de sondes avant le réveil
    };

    // Code pour émuler une carte NFC-A
    if (rfalNfcDiscover(&param) != RFAL_ERR_NONE) {
        ESP_LOGE(TAG, "rfalNfcDiscover failed");
        vTaskDelete(NULL);
        return;
    }
    rfalNfcState state = rfalNfcGetState();
    ESP_LOGI(TAG, "rfalNfcGetState changed: %d", rfalNfcGetState());
    void (*notifyCb)(rfalNfcState state) = param.notifyCb;
    ESP_LOGI(TAG, "notifyCb changed : %d", notifyCb);
    ReturnCode exchangeStatus = rfalNfcDataExchangeGetStatus();
    ESP_LOGI(TAG, "Exchange Status : %d", exchangeStatus);

    for (;;){
        // IMPORTANT: avancer la machine d'état RFAL à chaque tour
        rfalNfcWorker();
        if (state != rfalNfcGetState()){
            state = rfalNfcGetState();
            ESP_LOGI(TAG, "rfalNfcGetState changed: %d", state);
        }
        if (param.notifyCb != notifyCb){
            notifyCb = param.notifyCb;
            ESP_LOGI(TAG, "notifyCb changed : %d", param.notifyCb);
        }
        if (exchangeStatus != rfalNfcDataExchangeGetStatus()){
            exchangeStatus = rfalNfcDataExchangeGetStatus();
            ESP_LOGI(TAG, "Exchange Status : %d", exchangeStatus);
        }
        

        
        
    }
}



void app_main(void)
{
    // Au boot (y compris sortie de deep sleep), afficher la cause
    esp_sleep_wakeup_cause_t cause_boot = esp_sleep_get_wakeup_cause();
    ESP_LOGI(TAG, "Boot, cause réveil=%d", (int)cause_boot);
    platformInit();
    rfalNfcInitialize();
    // Lancer la task1 qui utilise demo_ce (T4T)
    xTaskCreate(EmulateNFC, "task1", 4096, NULL, 10, NULL);

    // Ne pas entrer en deep sleep: on reste en écoute pour émuler NFC-A
}

