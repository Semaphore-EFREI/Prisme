# Récupère tous les fichiers C du dossier courant
# file(GLOB MAIN_SRCS "demo_ce.c" "ndef_payload.c" "main.c" "demo_polling.c" "*.c")
file(GLOB MAIN_SRCS "main.c" "*.c")

# Enregistre le composant avec toutes les sources C trouvées
idf_component_register(
    SRCS ${MAIN_SRCS}
    PRIV_REQUIRES spi_flash driver STSW-ST25RFAL002 mbedtls bt nvs_flash driver esp_wifi
    INCLUDE_DIRS "."
)
add_compile_definitions(
    RFAL_FEATURE_LISTEN_MODE=1
    RFAL_FEATURE_ISO_DEP=1
    RFAL_FEATURE_ISO_DEP_LISTEN=1
)

# ============================================================================
# Configuration keys (set via environment variables or use defaults)
# Usage: CMAC_KEY="0x2b,0x7e,..." BEACON_ID="0x01,..." TOTP_KEY="0x32,..." idf.py build
# ============================================================================

# CMAC key for BLE authentication (16 bytes)
if(DEFINED ENV{CMAC_KEY})
    add_compile_definitions(CONFIG_CMAC_KEY=$ENV{CMAC_KEY})
    message(STATUS "Using CMAC_KEY from environment")
else()
    add_compile_definitions(
        CONFIG_CMAC_KEY=0x2b,0x7e,0x15,0x16,0x28,0xae,0xd2,0xa6,0xab,0xf7,0x97,0x45,0x4c,0x9b,0x67,0x5f
    )
    message(STATUS "Using default CMAC_KEY")
endif()

# Beacon ID (8 bytes)
if(DEFINED ENV{BEACON_ID})
    add_compile_definitions(CONFIG_BEACON_ID=$ENV{BEACON_ID})
    message(STATUS "Using BEACON_ID from environment")
else()
    add_compile_definitions(
        CONFIG_BEACON_ID=0x01,0x02,0x03,0x04,0x05,0x06,0x07,0x08
    )
    message(STATUS "Using default BEACON_ID")
endif()

# TOTP secret key (16 bytes)
if(DEFINED ENV{TOTP_KEY})
    add_compile_definitions(CONFIG_TOTP_KEY=$ENV{TOTP_KEY})
    message(STATUS "Using TOTP_KEY from environment")
else()
    add_compile_definitions(
        CONFIG_TOTP_KEY=0x32,0xf1,0xad,0x99,0x6b,0xaa,0xc0,0x66,0x3f,0x3f,0xc9,0x51,0x18,0x66,0xe8,0x92
    )
    message(STATUS "Using default TOTP_KEY")
endif()

# Serial number (5 digits max 99999)
if(DEFINED ENV{SERIAL_NUMBER})
    add_compile_definitions(CONFIG_SERIAL_NUMBER=$ENV{SERIAL_NUMBER})
    message(STATUS "Using SERIAL_NUMBER from environment: $ENV{SERIAL_NUMBER}")
else()
    add_compile_definitions(CONFIG_SERIAL_NUMBER=00000)
    message(STATUS "Using default SERIAL_NUMBER: 00000")
endif()

# Full rebuild with custom keys
# CMAC_KEY="0x11,0x22,0x33,0x44,0x55,0x66,0x77,0x88,0x99,0xaa,0xbb,0xcc,0xdd,0xee,0xff,0x00" \
# BEACON_ID="0xAA,0xBB,0xCC,0xDD,0xEE,0xFF,0x11,0x22" \
# TOTP_KEY="0x12,0x34,0x56,0x78,0x9a,0xbc,0xde,0xf0,0x12,0x34,0x56,0x78,0x9a,0xbc,0xde,0xf0" \
# idf.py fullclean build