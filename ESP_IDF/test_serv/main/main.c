/*
 * SPDX-FileCopyrightText: 2010-2022 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: CC0-1.0
 */

#include <stdio.h>
#include <inttypes.h>
#include "sdkconfig.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/event_groups.h"
#include "esp_chip_info.h"
#include "esp_flash.h"
#include "esp_system.h"
#include "esp_wifi.h"
#include "esp_event.h"
#include "nvs_flash.h"
#include "driver/gpio.h"


#include "wifi.h"
#include "api.h"
#include "secur.h"
// ST25R3916 RFAL
#include "rfal_platform.h"
#include "st25r3916.h"
#include "rfal_nfc.h"


void app_main(void)
{
    // Définir la broche de la LED (GPIO2 pour la plupart des cartes ESP32)
    #define BLINK_GPIO 2
    // Initialiser le NVS (Non-Volatile Storage)
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);
    //Initialiser le WiFi
    printf("Démarrage de l'initialisation WiFi");
    wifi_init_sta();

    vTaskDelay(5000 / portTICK_PERIOD_MS);
    sntp_init_sync();
    init_key();
    // Configurer la broche de la LED
    
    gpio_reset_pin(BLINK_GPIO);
    gpio_set_direction(BLINK_GPIO, GPIO_MODE_OUTPUT);

    https_post_request();

    // Init plateforme RFAL (SPI/GPIO/IRQ)
    platformInit();
    // Optionnel: initialiser le driver ST25R3916 pour vérifier la communication
    ReturnCode r = st25r3916Initialize();
    printf("ST25R3916 init: %u\n", (unsigned)r);
    const char *message = "Hello, world!";
    unsigned char *signature = malloc(72);
    size_t sig_len = 0;
    while (1) {

        printf("TOTP: %u\n", (unsigned int)totp_generate(8, 5));
        vTaskDelay(1000 / portTICK_PERIOD_MS);
        printf("Heure système : %lu\n", Get_Unix_Time());
    }
}
