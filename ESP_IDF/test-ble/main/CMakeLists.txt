idf_component_register(SRCS "main.c" "AES.c"
                    REQUIRES bt nvs_flash driver mbedtls
                    INCLUDE_DIRS ".")
