// Adaptation ESP-IDF de l'ancien main STM32 HAL
// Point d'entrée: app_main(), exécute l'init NFC puis la boucle de traitement.

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "rfal_platform.h"  // platformInit()
#include "demo.h"        // demoIni(), demoCycle()

static const char *TAG = "main";

void app_main(void)
{
    ESP_LOGI(TAG, "Initialisation de la démo NFC (émulation)");

    // Important: initialiser la plateforme (SPI, GPIO, IRQ) avant tout appel RFAL
    platformInit();

    if (!demoIni()) {
        ESP_LOGE(TAG, "demoIni() a échoué — vérifiez le câblage ST25R3916 et la config.");
        // Boucle d'erreur simple
        while (true) {
            vTaskDelay(pdMS_TO_TICKS(1000));
        }
    }

    ESP_LOGI(TAG, "Démarrage de la boucle demoCycle() (émulation NFC)");
    for (;;) {
        demoCycle();
        // petit yield pour laisser tourner l'OS
        vTaskDelay(pdMS_TO_TICKS(1));
    }
}
