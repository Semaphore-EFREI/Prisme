# Composant STSW-ST25R3916 (RFAL) pour ESP-IDF

# Sources RFAL + driver ST25R3916
file(GLOB_RECURSE RFAL_SOURCES
    "${CMAKE_CURRENT_LIST_DIR}/source/*.c"
    "${CMAKE_CURRENT_LIST_DIR}/source/st25r3916/*.c"
    "${CMAKE_CURRENT_LIST_DIR}/platform/**/*.c"
)

idf_component_register(
    SRCS        ${RFAL_SOURCES}
    INCLUDE_DIRS
        "include"
        "source"
        "source/st25r3916"
        "platform"
    REQUIRES
        freertos
        driver
    log
    esp_timer
)

target_compile_definitions(${COMPONENT_LIB} PRIVATE
    ST25R3916
    RFAL_USE_SPI=1
    RFAL_FEATURE_LISTEN_MODE=0
    RFAL_FEATURE_NFCV=1
    RFAL_FEATURE_NFCF=1
    RFAL_FEATURE_NFCB=1
    RFAL_FEATURE_T1T=0
    RFAL_PORTING_ESP_IDF=1
)
