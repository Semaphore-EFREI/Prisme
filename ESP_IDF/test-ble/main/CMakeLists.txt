idf_component_register(SRCS "example_ble_server_throughput.c" "AES.c"
                    REQUIRES bt nvs_flash driver mbedtls
                    INCLUDE_DIRS ".")
