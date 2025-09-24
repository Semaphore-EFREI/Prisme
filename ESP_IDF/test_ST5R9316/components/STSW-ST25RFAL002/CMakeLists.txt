# Composant STSW-ST25R3916 (RFAL) pour ESP-IDF

# Sources RFAL + driver ST25R3916
# Note: utilisez CONFIGURE_DEPENDS pour que CMake re-scanne les fichiers lorsqu'ils changent
file(GLOB_RECURSE RFAL_CORE_SOURCES
    "${CMAKE_CURRENT_LIST_DIR}/source/*.c"
    "${CMAKE_CURRENT_LIST_DIR}/source/st25r3916/*.c"
)

# Ajout explicite de la couche plateforme (évite les problèmes de GLOB et garantit l'édition de liens)
set(RFAL_SOURCES
    ${RFAL_CORE_SOURCES}
    "${CMAKE_CURRENT_LIST_DIR}/platform/rfal_platform_esp32s3.c"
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
    RFAL_FEATURE_LISTEN_MODE=1
    RFAL_FEATURE_ISO_DEP=1
    RFAL_FEATURE_ISO_DEP_LISTEN=1
    RFAL_FEATURE_NFCA=1
    RFAL_FEATURE_NFCV=1
    RFAL_FEATURE_NFCF=1
    RFAL_FEATURE_NFCB=1
    RFAL_FEATURE_WAKEUP_MODE=0
    RFAL_FEATURE_T1T=0
    RFAL_PORTING_ESP_IDF=1
)
