#include <stdio.h>
#include <string.h>
#include "sdkconfig.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/gpio.h"

#include "esp_system.h"
#include "esp_log.h"
#include "nvs_flash.h"

#include "esp_bt.h"
#include "esp_gap_ble_api.h"
#include "esp_bt_main.h"

#include "AES.h"

#define Photo_Pin GPIO_NUM_4
#define Photo_Frequency 20 // in ms
#define Photo_Length 32 // number of consecutive HIGH readings to validate a detection
uint32_t Photo_msg = 0;

static const char *TAG = "BLE_BEACON";
const char *my_device_name = "SEMA";




// Exemple de message signé (user_id 4B + ts 4B + signature 64B = 72B)
uint8_t msg_to_hash[4] = {
    0x01, 0x02, 0x03, 0x04 // user_id
};
uint8_t aes_encrypted[16] ={
    0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00
};
uint8_t send_msg[24] = {
    0x00, 0x00, 0x00, 0x00, // user_id + ts
    0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00
};

// Advertising data config
static esp_ble_adv_data_t adv_data = {
    .set_scan_rsp = false,
    .include_name = true, 
    .include_txpower = false,
    .min_interval = 0x20,
    .max_interval = 0x40,
    .appearance = 0x00,
    .manufacturer_len = sizeof(send_msg),
    .p_manufacturer_data = send_msg,
    .service_data_len = 0,
    .p_service_data = NULL,
    .flag = (ESP_BLE_ADV_FLAG_GEN_DISC | ESP_BLE_ADV_FLAG_BREDR_NOT_SPT),
};

// Advertising params
static esp_ble_adv_params_t adv_params = {
    .adv_int_min       = 0x20,
    .adv_int_max       = 0x40,
    .adv_type          = ADV_TYPE_NONCONN_IND, // broadcast sans connexion
    .own_addr_type     = BLE_ADDR_TYPE_PUBLIC,
    .channel_map       = ADV_CHNL_ALL,
    .adv_filter_policy = ADV_FILTER_ALLOW_SCAN_ANY_CON_ANY,
};

static void gap_event_handler(esp_gap_ble_cb_event_t event, esp_ble_gap_cb_param_t *param)
{
    switch (event) {
    case ESP_GAP_BLE_ADV_DATA_SET_COMPLETE_EVT:
        ESP_LOGI(TAG, "Advertising data set, start advertising");
        esp_ble_gap_start_advertising(&adv_params);
        break;
    case ESP_GAP_BLE_ADV_START_COMPLETE_EVT:
        if (param->adv_start_cmpl.status == ESP_BT_STATUS_SUCCESS) {
            ESP_LOGI(TAG, "Advertising started");
        } else {
            ESP_LOGE(TAG, "Advertising start failed: %d", param->adv_start_cmpl.status);
        }
        break;
    default:
        break;
    }
}

void update_advertising(void) {
    esp_ble_adv_data_t adv_data = {
        .set_scan_rsp = false,
        .include_name = false,
        .manufacturer_len = sizeof(aes_encrypted),
        .p_manufacturer_data = aes_encrypted,
        .flag = (ESP_BLE_ADV_FLAG_GEN_DISC | ESP_BLE_ADV_FLAG_BREDR_NOT_SPT),
    };

    // // stop pub actuelle
    // esp_ble_gap_stop_advertising();

    // // config avec nouvelle donnée
    // esp_ble_gap_config_adv_data(&adv_data);
}

void app_main(void)
{


    esp_err_t ret;

    // Init NVS
    ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    // Init BT controller
    esp_bt_controller_mem_release(ESP_BT_MODE_CLASSIC_BT);
    esp_bt_controller_config_t bt_cfg = BT_CONTROLLER_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_bt_controller_init(&bt_cfg));
    ESP_ERROR_CHECK(esp_bt_controller_enable(ESP_BT_MODE_BLE));

    // Init Bluedroid
    ESP_ERROR_CHECK(esp_bluedroid_init());
    ESP_ERROR_CHECK(esp_bluedroid_enable());

    esp_ble_gap_set_device_name(my_device_name);

    // Register GAP callback
    ESP_ERROR_CHECK(esp_ble_gap_register_callback(gap_event_handler));

    // Configurer le pin en entrée
    gpio_reset_pin(Photo_Pin);
    gpio_set_direction(Photo_Pin, GPIO_MODE_INPUT);
    gpio_pulldown_en(Photo_Pin);

    ESP_ERROR_CHECK(esp_ble_gap_config_adv_data(&adv_data));
    // Boucle principale : lecture série 32 bits sur Photo_Pin
    for (;;) {
        // Attendre un front montant (début du message)
  
        while (gpio_get_level(Photo_Pin) == 0) {
            vTaskDelay(1);
        }
        Photo_msg = 0;
        ESP_LOGI(TAG, "signal detected");
        // Lecture des 32 bits
        vTaskDelay(Photo_Frequency/2 / portTICK_PERIOD_MS); // attendre la demi période du bit
        
        if (gpio_get_level(Photo_Pin) != 1) {
            ESP_LOGW(TAG, "START Bit error 1");
            continue;
        }
        vTaskDelay(Photo_Frequency / portTICK_PERIOD_MS); // attendre la période du bit
        if (gpio_get_level(Photo_Pin) != 0) {
            ESP_LOGW(TAG, "START Bit error 2");
            continue;
        }
        for (int i = 0; i < 32; i++) {
            vTaskDelay(Photo_Frequency / portTICK_PERIOD_MS); // attendre la période du bit
            int bit = gpio_get_level(Photo_Pin);
            Photo_msg = (Photo_msg << 1) | (bit & 0x1);
        }
        vTaskDelay(Photo_Frequency / portTICK_PERIOD_MS); // attendre la période du bit
        if (gpio_get_level(Photo_Pin) != 0) {
            ESP_LOGW(TAG, "END Bit error 1");
            continue;
        }
        vTaskDelay(Photo_Frequency / portTICK_PERIOD_MS); // attendre la période du bit
        if (gpio_get_level(Photo_Pin) != 1) {
            ESP_LOGW(TAG, "END Bit error 2");
            continue;
        }

        ESP_LOGI(TAG, "Photo_msg reçu: 0x%08X", Photo_msg);

        msg_to_hash[3] = (Photo_msg >> 0) & 0xFF;
        msg_to_hash[2] = (Photo_msg >> 8) & 0xFF;
        msg_to_hash[1] = (Photo_msg >> 16) & 0xFF;
        msg_to_hash[0] = (Photo_msg >> 24) & 0xFF;

        // Calculer le hachage SHA-1
        uint8_t sha1_hash[20];
        if (hashSHA1(msg_to_hash, sizeof(msg_to_hash), sha1_hash) != ESP_OK) {
            ESP_LOGE(TAG, "Erreur lors du calcul du hachage SHA-1");
        } else {
            ESP_LOGI(TAG, "Hachage SHA-1 calculé avec succès");
            ESP_LOGI(TAG, "SHA-1:");
            for (int i = 0; i < 20; i++) {
                printf("%02X", sha1_hash[i]);
            }
        }
        //Tronquer le hachage à 16 octets pour AES-128
        uint8_t truncated_hash[16];
        for (int i = 0; i < 16; i++) {
            truncated_hash[i] = sha1_hash[i];
        }
        printf("\n");
        ESP_LOGI(TAG, "Truncated SHA-1 (16 bytes):");
        for (int i = 0; i < 16; i++) {
            printf("%02X", truncated_hash[i]);
        }
        printf("\n");
        // Chiffrer le hachage avec AES-128
        
        if (aes_encrypt(truncated_hash, aes_encrypted, sizeof(truncated_hash)) != ESP_OK) {
            ESP_LOGE(TAG, "Erreur lors du chiffrement AES");
        } else {
            ESP_LOGI(TAG, "Chiffrement AES-128 effectué avec succès");
            ESP_LOGI(TAG, "AES-128 Encrypted:");
            for (int i = 0; i < 16; i++) {
                printf("%02X", aes_encrypted[i]);
            }
            printf("\n");
        }
        
        for (int i = 0; i < 4; i++) {
            send_msg[i] = msg_to_hash[i];
        }
        for (int i = 0; i < 16; i++) {
            send_msg[4 + i] = aes_encrypted[i];
        }
        ESP_ERROR_CHECK(esp_ble_gap_stop_advertising());
        update_advertising();
        ESP_ERROR_CHECK(esp_ble_gap_config_adv_data(&adv_data));
        ESP_LOGI(TAG, "BLE beacon initialized, broadcasting...");
    }
}
