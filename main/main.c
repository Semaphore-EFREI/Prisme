/**
 * @file main.c
 * @brief SEMA Beacon Firmware - Main Application
 *
 * This firmware runs on ESP32-S3 and implements a dual-mode beacon:
 * - NFC: Broadcasts a rotating TOTP code via card emulation (ST25R3916)
 * - BLE: Reads optical signals from a photo sensor and broadcasts authenticated
 *        messages using CMAC signatures
 *
 * Architecture:
 * - Core 0: BLE task (protocol core, better BLE stack integration)
 * - Core 1: NFC task + TOTP task (application core)
 *
 * @note Requires provisioning via provision_beacon.py to set cryptographic keys
 */

#include <stdio.h>
#include <string.h>
#include <time.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "nvs_flash.h"

#include "config.h"
#include "ble_beacon.h"
#include "photo_receiver.h"
#include "ndef_dynamic.h"
#include "rfal_platform.h"
#include "demo.h"
#include "demo_ce.h"
#include "totp.h"
#include "wifi.h"

/* FreeRTOS task configuration */
#define NFC_TASK_STACK_SIZE      4096
#define BLE_TASK_STACK_SIZE      4096
#define TOTP_TASK_STACK_SIZE     4096
#define NFC_TASK_PRIORITY        5
#define BLE_TASK_PRIORITY        5
#define TOTP_TASK_PRIORITY       6

/* TOTP generation parameters */
#define TOTP_DIGITS              6
#define TOTP_TIME_STEP_SEC       5
#define TOTP_UPDATE_INTERVAL_MS  500

static const char *TAG_MAIN = "main";
static const char *TAG_NFC  = "NFC";
static const char *TAG_BLE  = "BLE";
static const char *TAG_TOTP = "TOTP";

static volatile bool nfc_ready = false;
static uint32_t last_totp_code = 0;

/**
 * @brief TOTP generation task
 */
static void totp_task(void *pvParameters)
{
    ESP_LOGI(TAG_TOTP, "Task started (interval: %d ms)", TOTP_UPDATE_INTERVAL_MS);
    
    while (!nfc_ready) {
        vTaskDelay(pdMS_TO_TICKS(100));
    }
    
    for (;;) {
        uint32_t code = totp_generate(TOTP_DIGITS, TOTP_TIME_STEP_SEC);
        
        if (code != last_totp_code) {
            if (ndef_set_totp(code, TOTP_DIGITS)) {
                demoCeUpdateNdef();
                ESP_LOGI(TAG_TOTP, "Updated: %0*lu", TOTP_DIGITS, (unsigned long)code);
                last_totp_code = code;
            } else {
                ESP_LOGE(TAG_TOTP, "Failed to update");
            }
        }
        
        vTaskDelay(pdMS_TO_TICKS(TOTP_UPDATE_INTERVAL_MS));
    }
}

/**
 * @brief NFC card emulation task
 */
static void nfc_task(void *pvParameters)
{
    ESP_LOGI(TAG_NFC, "Initializing");

    ndef_dynamic_init();
    platformInit();

    if (!demoIni()) {
        ESP_LOGE(TAG_NFC, "Init failed - check ST25R3916 wiring");
        while (true) {
            vTaskDelay(pdMS_TO_TICKS(1000));
        }
    }

    nfc_ready = true;
    ESP_LOGI(TAG_NFC, "Card emulation running");
    
    for (;;) {
        demoCycle();
        vTaskDelay(pdMS_TO_TICKS(1));
    }
}

/**
 * @brief BLE beacon task with optical signal reception
 */
static void ble_task(void *pvParameters)
{
    ESP_LOGI(TAG_BLE, "Initializing");

    if (ble_beacon_init() != ESP_OK) {
        ESP_LOGE(TAG_BLE, "BLE init failed");
        vTaskDelete(NULL);
        return;
    }

    if (photo_receiver_init(PHOTO_DEFAULT_PIN) != ESP_OK) {
        ESP_LOGE(TAG_BLE, "Photo receiver init failed");
        vTaskDelete(NULL);
        return;
    }

    ESP_LOGI(TAG_BLE, "Ready");

    for (;;) {
        uint32_t flash_code;
        
        if (photo_receiver_read(&flash_code) == ESP_OK) {
            ble_beacon_broadcast(flash_code);
        }
    }
}

/**
 * @brief Application entry point
 */
void app_main(void)
{
    vTaskDelay(pdMS_TO_TICKS(500));

    // Initialize NVS (required for WiFi)
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    wifi_init_sta();
    vTaskDelay(5000 / portTICK_PERIOD_MS);
    sntp_init_sync();
    
    ESP_LOGI(TAG_MAIN, "========================================");
    ESP_LOGI(TAG_MAIN, "SEMA Beacon starting");
    ESP_LOGI(TAG_MAIN, "========================================");
    ESP_LOGI(TAG_MAIN, "Unix time: %ld", (long)Get_Unix_Time());

    config_init();

    ESP_LOGI(TAG_MAIN, "Creating tasks");

    xTaskCreatePinnedToCore(nfc_task, "nfc", NFC_TASK_STACK_SIZE, NULL, NFC_TASK_PRIORITY, NULL, 1);
    xTaskCreatePinnedToCore(totp_task, "totp", TOTP_TASK_STACK_SIZE, NULL, TOTP_TASK_PRIORITY, NULL, 1);
    xTaskCreatePinnedToCore(ble_task, "ble", BLE_TASK_STACK_SIZE, NULL, BLE_TASK_PRIORITY, NULL, 0);

    ESP_LOGI(TAG_MAIN, "Tasks created");
}
