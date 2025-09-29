# Récupère tous les fichiers C du dossier courant
file(GLOB MAIN_SRCS "ndef_payload.c" "main.c" "demo_polling.c" "*.c")

# Enregistre le composant avec toutes les sources C trouvées
idf_component_register(
    SRCS ${MAIN_SRCS}
    PRIV_REQUIRES spi_flash driver cJSON STSW-ST25RFAL002
    INCLUDE_DIRS "."
)
add_compile_definitions(
    RFAL_FEATURE_LISTEN_MODE=1
    RFAL_FEATURE_ISO_DEP=1
    RFAL_FEATURE_ISO_DEP_LISTEN=1
)