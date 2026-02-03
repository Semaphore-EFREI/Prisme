/**
 * @file ble_beacon.c
 * @brief BLE Beacon advertising module implementation
 */

#include "ble_beacon.h"
#include "config.h"
#include "AES.h"

#include <string.h>
#include "esp_log.h"
#include "esp_bt.h"
#include "esp_gap_ble_api.h"
#include "esp_bt_main.h"
#include "nvs_flash.h"
#include "esp_timer.h"

static const char *TAG = "BLE_BEACON";
static const char *DEVICE_NAME = "SEMA";

/* BLE auto-off timeout: 45 seconds in microseconds */
#define BLE_TIMEOUT_US (45 * 1000 * 1000ULL)

static uint8_t cmac_result[16] = {0};
static uint8_t adv_msg[BLE_MSG_SIZE] = {0};
static esp_timer_handle_t ble_timer = NULL;
static bool ble_advertising = false;

/* Advertising data - keep minimal to fit in 31-byte limit */
static esp_ble_adv_data_t adv_data = {
    .set_scan_rsp        = false,
    .include_name        = false,  /* Disable name to save space for payload */
    .include_txpower     = false,
    .min_interval        = 0x20,
    .max_interval        = 0x40,
    .appearance          = 0x00,
    .manufacturer_len    = BLE_MSG_SIZE,
    .p_manufacturer_data = adv_msg,
    .service_data_len    = 0,
    .p_service_data      = NULL,
    .flag                = ESP_BLE_ADV_FLAG_BREDR_NOT_SPT,  /* Minimal flags */
};

static esp_ble_adv_params_t adv_params = {
    .adv_int_min       = 0x20,
    .adv_int_max       = 0x40,
    .adv_type          = ADV_TYPE_NONCONN_IND,
    .own_addr_type     = BLE_ADDR_TYPE_PUBLIC,
    .channel_map       = ADV_CHNL_ALL,
    .adv_filter_policy = ADV_FILTER_ALLOW_SCAN_ANY_CON_ANY,
};

/**
 * @brief Timer callback - stops advertising after timeout
 */
static void ble_timeout_callback(void *arg)
{
    ESP_LOGI(TAG, "Timeout - stopping advertising for power saving");
    esp_ble_gap_stop_advertising();
    ble_advertising = false;
}

static void gap_event_handler(esp_gap_ble_cb_event_t event, esp_ble_gap_cb_param_t *param)
{
    switch (event) {
    case ESP_GAP_BLE_ADV_DATA_SET_COMPLETE_EVT:
        ESP_LOGD(TAG, "Advertising data set");
        /* Only start advertising if we're supposed to be active */
        if (ble_advertising) {
            esp_ble_gap_start_advertising(&adv_params);
        }
        break;
    case ESP_GAP_BLE_ADV_START_COMPLETE_EVT:
        if (param->adv_start_cmpl.status == ESP_BT_STATUS_SUCCESS) {
            ESP_LOGI(TAG, "Advertising started");
        } else {
            ESP_LOGE(TAG, "Advertising start failed: %d", param->adv_start_cmpl.status);
        }
        break;
    case ESP_GAP_BLE_ADV_STOP_COMPLETE_EVT:
        ESP_LOGI(TAG, "Advertising stopped");
        break;
    default:
        break;
    }
}

esp_err_t ble_beacon_init(void)
{
    esp_err_t ret;

    ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    if (ret != ESP_OK) return ret;

    esp_bt_controller_mem_release(ESP_BT_MODE_CLASSIC_BT);
    esp_bt_controller_config_t bt_cfg = BT_CONTROLLER_INIT_CONFIG_DEFAULT();
    ret = esp_bt_controller_init(&bt_cfg);
    if (ret != ESP_OK) return ret;

    ret = esp_bt_controller_enable(ESP_BT_MODE_BLE);
    if (ret != ESP_OK) return ret;

    ret = esp_bluedroid_init();
    if (ret != ESP_OK) return ret;

    ret = esp_bluedroid_enable();
    if (ret != ESP_OK) return ret;

    esp_ble_gap_set_device_name(DEVICE_NAME);

    ret = esp_ble_gap_register_callback(gap_event_handler);
    if (ret != ESP_OK) return ret;

    /* Create auto-off timer (one-shot) */
    esp_timer_create_args_t timer_args = {
        .callback = ble_timeout_callback,
        .name = "ble_timeout"
    };
    ret = esp_timer_create(&timer_args, &ble_timer);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to create BLE timer");
        return ret;
    }

    /* Don't start advertising yet - wait for first flash */
    ESP_LOGI(TAG, "BLE beacon initialized (idle, waiting for flash)");
    return ESP_OK;
}

esp_err_t ble_beacon_broadcast(uint32_t flash_code)
{
    /* Build CMAC input: flash_code[4] (big-endian) */
    uint8_t cmac_input[4];
    cmac_input[0] = (flash_code >> 24) & 0xFF;
    cmac_input[1] = (flash_code >> 16) & 0xFF;
    cmac_input[2] = (flash_code >> 8) & 0xFF;
    cmac_input[3] = (flash_code >> 0) & 0xFF;

    if (aes_cmac(config_get_cmac_key(), cmac_input, sizeof(cmac_input), cmac_result) != ESP_OK) {
        ESP_LOGE(TAG, "CMAC computation failed");
        return ESP_FAIL;
    }

    /* Build message: serial_number[4] + cmac[16] + flash_code[4] */
    uint32_t serial = config_get_serial_number();
    adv_msg[0] = (serial >> 24) & 0xFF;
    adv_msg[1] = (serial >> 16) & 0xFF;
    adv_msg[2] = (serial >> 8) & 0xFF;
    adv_msg[3] = (serial >> 0) & 0xFF;
    memcpy(adv_msg + 4, cmac_result, 16);
    adv_msg[20] = cmac_input[0];
    adv_msg[21] = cmac_input[1];
    adv_msg[22] = cmac_input[2];
    adv_msg[23] = cmac_input[3];

    /* Log the advertising data */
    ESP_LOGI(TAG, "BLE Payload (%d bytes):", BLE_MSG_SIZE);
    ESP_LOGI(TAG, "  Serial Number: %lu (0x%08lX)", (unsigned long)serial, (unsigned long)serial);
    ESP_LOGI(TAG, "  CMAC:");
    ESP_LOG_BUFFER_HEX(TAG, cmac_result, 16);
    ESP_LOGI(TAG, "  Flash Code: %lu (0x%08lX)", (unsigned long)flash_code, (unsigned long)flash_code);
    ESP_LOGI(TAG, "  Full payload:");


    ESP_LOG_BUFFER_HEX(TAG, adv_msg, BLE_MSG_SIZE);

    /* Stop current advertising to update data */
    esp_ble_gap_stop_advertising();

    /* Reset the auto-off timer (or start it if first flash) */
    esp_timer_stop(ble_timer);  /* Stop if already running */
    esp_timer_start_once(ble_timer, BLE_TIMEOUT_US);

    /* Mark advertising as active */
    ble_advertising = true;

    /* Update advertising data - this will trigger gap_event_handler to start advertising */
    esp_err_t ret = esp_ble_gap_config_adv_data(&adv_data);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to update advertising data");
        return ret;
    }

    ESP_LOGI(TAG, "Broadcasting flash_code: 0x%08lX", (unsigned long)flash_code);
    return ESP_OK;
}

esp_err_t ble_beacon_stop(void)
{
    esp_timer_stop(ble_timer);
    ble_advertising = false;
    return esp_ble_gap_stop_advertising();
}
