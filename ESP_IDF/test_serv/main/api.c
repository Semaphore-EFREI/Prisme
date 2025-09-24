#include "api.h"
#include <stdio.h>
#include <string.h>
#include "esp_http_client.h"
#include "esp_log.h"
#include "cJSON.h"




// Fonction de callback (privée au module)
static esp_err_t _http_event_handler(esp_http_client_event_t *evt)
{
    switch(evt->event_id) {
        case HTTP_EVENT_ERROR:
            printf("HTTP_EVENT_ERROR\n");
            break;
        case HTTP_EVENT_ON_CONNECTED:
            printf("HTTP_EVENT_ON_CONNECTED\n");
            break;
        case HTTP_EVENT_ON_DATA:
            printf("HTTP_EVENT_ON_DATA, len=%d\n", evt->data_len);
            if (!esp_http_client_is_chunked_response(evt->client)) {
                printf("%.*s", evt->data_len, (char*)evt->data);
            }
            break;
        case HTTP_EVENT_ON_FINISH:
            printf("HTTP_EVENT_ON_FINISH\n");
            break;
        default:
            break;
    }
    return ESP_OK;
}

void https_init(void)
{
    // Initialisation si nécessaire
    printf("HTTPS Client initialisé\n");
}

esp_err_t https_post_request()
{
    // URL de base (doit être définie quelque part, par exemple en haut du fichier)
    char full_url[256];
    snprintf(full_url, sizeof(full_url), "%s/beacon/auth/token", url);

    esp_http_client_config_t config = {
        .url = full_url,
        .event_handler = _http_event_handler,
        .transport_type = HTTP_TRANSPORT_OVER_SSL,
        .cert_pem = rootCACertificate,
    };

    esp_http_client_handle_t client = esp_http_client_init(&config);

    // Exemple de données JSON à envoyer
    cJSON *json = cJSON_CreateObject();
    cJSON_AddStringToObject(json, "beaconId", "3E4D6A92-CBCD-4B3E-B3C7-9693B11BD769");
    cJSON_AddNumberToObject(json, "timestamp", 1747584812520);
    cJSON_AddStringToObject(json, "signature", "d7bc0548faa4073276b7106d14de842236635318890c906f7f475d83fb0359d0");
    char *json_data = cJSON_PrintUnformatted(json);

    esp_http_client_set_method(client, HTTP_METHOD_POST);
    esp_http_client_set_header(client, "Content-Type", "application/json");
    esp_http_client_set_post_field(client, json_data, strlen(json_data));
    esp_err_t err = esp_http_client_perform(client);

    if (err == ESP_OK) {
        int code = esp_http_client_get_status_code(client);
        printf("POST Status = %d\n", code); 
        if (code == 200) {
            printf("Données envoyées avec succès\n");
            // Traiter la réponse si nécessaire
            char *response_buf = malloc(2048);
            if (response_buf) {
                int content_length = esp_http_client_read_response(client, response_buf, 2047);
                if (content_length >= 0) {
                    response_buf[content_length] = '\0';
                    printf("Réponse serveur : %s\n", response_buf);
                } else {
                    printf("Erreur lors de la lecture de la réponse, code: %d\n", content_length);
                }
                free(response_buf);
            } else {
                printf("Erreur d'allocation mémoire pour la réponse\n");
            }
        } else {
            printf("Erreur lors de l'envoi des données, code HTTP: %d\n", code);
        }
    }
    cJSON_Delete(json);
    free(json_data);
    esp_http_client_cleanup(client);
    return err;
}
