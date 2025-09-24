list(APPEND COMPONENT_REQUIRES arduino)
idf_component_register(SRCS "main.c" "wifi.c" "api.c" "secur.c"
                       PRIV_REQUIRES spi_flash driver esp_wifi esp_event nvs_flash esp_http_client cJSON mbedtls STSW-ST25RFAL002
                       INCLUDE_DIRS "")

