idf_component_register(SRCS  "main.c" "demo_ce.c"
                       PRIV_REQUIRES spi_flash driver cJSON STSW-ST25RFAL002
                       INCLUDE_DIRS ".")
add_compile_definitions(
    RFAL_FEATURE_LISTEN_MODE=1
    RFAL_FEATURE_ISO_DEP=1
    RFAL_FEATURE_ISO_DEP_LISTEN=1
)