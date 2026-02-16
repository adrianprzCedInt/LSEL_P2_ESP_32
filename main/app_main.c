/* MQTT (over TCP) Example

   This example code is in the Public Domain (or CC0 licensed, at your option.)

   Unless required by applicable law or agreed to in writing, this
   software is distributed on an "AS IS" BASIS, WITHOUT WARRANTIES OR
   CONDITIONS OF ANY KIND, either express or implied.
*/

#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <stdlib.h>
#include <inttypes.h>
#include "esp_system.h"
#include "nvs_flash.h"
#include "esp_event.h"
#include "esp_netif.h"
#include "protocol_examples_common.h"

#include "esp_log.h"
#include "mqtt_client.h"



#define SECTOR 2
#define N 5

static const char *TAG = "mqtt_example";
static esp_mqtt_client_handle_t mqtt_client;


float humedad[N] = {0};
float temperatura[N] = {0};
float nitrogeno[N] = {0};
float fosforo[N] = {0};
float potasio[N] = {0};

int idx_h=0, idx_t=0, idx_n=0, idx_p=0, idx_k=0;
int cnt_h=0, cnt_t=0, cnt_n=0, cnt_p=0, cnt_k=0;
  

float promedio(float *array, int count) {
    float suma = 0;
    for (int i = 0; i < count; i++)
        suma += array[i];
    return (count > 0) ? suma / count : 0;
}



static void filtrar_datos(esp_mqtt_event_handle_t event)
{
    char topic[event->topic_len + 1];
    memcpy(topic, event->topic, event->topic_len);
    topic[event->topic_len] = '\0';

    char data[event->data_len + 1];
    memcpy(data, event->data, event->data_len);
    data[event->data_len] = '\0';

    float valor = strtof(data, NULL);

    if (strcmp(topic, "LSEL/sensores/2/humedad") == 0) {
        humedad[idx_h] = valor;
        idx_h = (idx_h + 1) % N;
        if (cnt_h < N) cnt_h++;
    }
    else if (strcmp(topic, "LSEL/sensores/2/temperatura") == 0) {
        temperatura[idx_t] = valor;
        idx_t = (idx_t + 1) % N;
        if (cnt_t < N) cnt_t++;
    }
    else if (strcmp(topic, "LSEL/sensores/2/nitrogeno") == 0) {
        nitrogeno[idx_n] = valor;
        idx_n = (idx_n + 1) % N;
        if (cnt_n < N) cnt_n++;
    }
    else if (strcmp(topic, "LSEL/sensores/2/fosforo") == 0) {
        fosforo[idx_p] = valor;
        idx_p = (idx_p + 1) % N;
        if (cnt_p < N) cnt_p++;
    }
    else if (strcmp(topic, "LSEL/sensores/2/potasio") == 0) {
        potasio[idx_k] = valor;
        idx_k = (idx_k + 1) % N;
        if (cnt_k < N) cnt_k++;
    }

    float promN = promedio(nitrogeno, cnt_n);
    float promP = promedio(fosforo, cnt_p);
    float promK = promedio(potasio, cnt_k);

    float INP = (promN + promP + promK) / 3.0;

    printf("\n----- TABLA -----\n");
    printf("Sector: %d\n", SECTOR);
    printf("Humedad: %.2f %%\n", promedio(humedad, cnt_h));
    printf("Temperatura: %.2f °C\n", promedio(temperatura, cnt_t));
    printf("INP: %.2f mg/kg\n", INP);
    printf("-----------------\n");
}


static void log_error_if_nonzero(const char *message, int error_code)
{
    if (error_code != 0) {
        ESP_LOGE(TAG, "Last error %s: 0x%x", message, error_code);
    }
}

/*
 * @brief Event handler registered to receive MQTT events
 *
 *  This function is called by the MQTT client event loop.
 *
 * @param handler_args user data registered to the event.
 * @param base Event base for the handler(always MQTT Base in this example).
 * @param event_id The id for the received event.
 * @param event_data The data for the event, esp_mqtt_event_handle_t.
 */
static void mqtt_event_handler(void *handler_args, esp_event_base_t base, int32_t event_id, void *event_data)
{
    ESP_LOGD(TAG, "Event dispatched from event loop base=%s, event_id=%" PRIi32 "", base, event_id);
    esp_mqtt_event_handle_t event = event_data;
    esp_mqtt_client_handle_t client = event->client;
    int msg_id;
    switch ((esp_mqtt_event_id_t)event_id) {
    case MQTT_EVENT_CONNECTED:
        ESP_LOGI(TAG, "MQTT_EVENT_CONNECTED");
        msg_id = esp_mqtt_client_publish(client, "/topic/qos1", "data_3", 0, 1, 0);
        ESP_LOGI(TAG, "sent publish successful, msg_id=%d", msg_id);

        msg_id = esp_mqtt_client_subscribe(client, "/topic/qos0", 0);
        ESP_LOGI(TAG, "sent subscribe successful, msg_id=%d", msg_id);

        msg_id = esp_mqtt_client_subscribe(client, "/topic/qos1", 1);
        ESP_LOGI(TAG, "sent subscribe successful, msg_id=%d", msg_id);



        // Added - Subscribed to all topics in LSEL/sensores/2/+
        msg_id = esp_mqtt_client_subscribe(client, "LSEL/sensores/2/+", 1);
        ESP_LOGI(TAG, "Subscribed to LSEL/sensores/2/+, msg_id=%d", msg_id);



        msg_id = esp_mqtt_client_unsubscribe(client, "/topic/qos1");
        ESP_LOGI(TAG, "sent unsubscribe successful, msg_id=%d", msg_id);
        break;
    case MQTT_EVENT_DISCONNECTED:
        ESP_LOGI(TAG, "MQTT_EVENT_DISCONNECTED");
        break;

    case MQTT_EVENT_SUBSCRIBED:
        ESP_LOGI(TAG, "MQTT_EVENT_SUBSCRIBED, msg_id=%d", event->msg_id);
        msg_id = esp_mqtt_client_publish(client, "/topic/qos0", "data", 0, 0, 0);
        ESP_LOGI(TAG, "sent publish successful, msg_id=%d", msg_id);
        break;
    case MQTT_EVENT_UNSUBSCRIBED:
        ESP_LOGI(TAG, "MQTT_EVENT_UNSUBSCRIBED, msg_id=%d", event->msg_id);
        break;
    case MQTT_EVENT_PUBLISHED:
        ESP_LOGI(TAG, "MQTT_EVENT_PUBLISHED, msg_id=%d", event->msg_id);
        break;
    case MQTT_EVENT_DATA:
        ESP_LOGI(TAG, "MQTT_EVENT_DATA");
        printf("TOPIC=%.*s\r\n", event->topic_len, event->topic); 
        printf("DATA=%.*s\r\n", event->data_len, event->data);

        filtrar_datos(event);   // 👈 

        break;
    case MQTT_EVENT_ERROR:
        ESP_LOGI(TAG, "MQTT_EVENT_ERROR");
        if (event->error_handle->error_type == MQTT_ERROR_TYPE_TCP_TRANSPORT) {
            log_error_if_nonzero("reported from esp-tls", event->error_handle->esp_tls_last_esp_err);
            log_error_if_nonzero("reported from tls stack", event->error_handle->esp_tls_stack_err);
            log_error_if_nonzero("captured as transport's socket errno",  event->error_handle->esp_transport_sock_errno);
            ESP_LOGI(TAG, "Last errno string (%s)", strerror(event->error_handle->esp_transport_sock_errno));

        }
        break;
    default:
        ESP_LOGI(TAG, "Other event id:%d", event->event_id);
        break;
    }
}

static void mqtt_app_start(void)
{
    esp_mqtt_client_config_t mqtt_cfg = {
        .broker.address.uri = CONFIG_BROKER_URL,
        .broker.address.port = 1885,
        .credentials.username = "Jose Maria Gutierrez (Guti)",
    };
#if CONFIG_BROKER_URL_FROM_STDIN
    char line[128];

    if (strcmp(mqtt_cfg.broker.address.uri, "FROM_STDIN") == 0) {
        int count = 0;
        printf("Please enter url of mqtt broker\n");
        while (count < 128) {
            int c = fgetc(stdin);
            if (c == '\n') {
                line[count] = '\0';
                break;
            } else if (c > 0 && c < 127) {
                line[count] = c;
                ++count;
            }
            vTaskDelay(10 / portTICK_PERIOD_MS);
        }
        mqtt_cfg.broker.address.uri = line;
        printf("Broker url: %s\n", line);
    } else {
        ESP_LOGE(TAG, "Configuration mismatch: wrong broker url");
        abort();
    }
#endif /* CONFIG_BROKER_URL_FROM_STDIN */

    esp_mqtt_client_handle_t client = esp_mqtt_client_init(&mqtt_cfg);
    esp_mqtt_client_handle_t mqtt_client = client;
    /* The last argument may be used to pass data to the event handler, in this example mqtt_event_handler */
    esp_mqtt_client_register_event(client, ESP_EVENT_ANY_ID, mqtt_event_handler, NULL);
    esp_mqtt_client_start(client);
}

void app_main(void)
{
    ESP_LOGI(TAG, "[APP] Startup..");
    ESP_LOGI(TAG, "[APP] Free memory: %" PRIu32 " bytes", esp_get_free_heap_size());
    ESP_LOGI(TAG, "[APP] IDF version: %s", esp_get_idf_version());

    esp_log_level_set("*", ESP_LOG_INFO);
    esp_log_level_set("mqtt_client", ESP_LOG_VERBOSE);
    esp_log_level_set("mqtt_example", ESP_LOG_VERBOSE);
    esp_log_level_set("transport_base", ESP_LOG_VERBOSE);
    esp_log_level_set("esp-tls", ESP_LOG_VERBOSE);
    esp_log_level_set("transport", ESP_LOG_VERBOSE);
    esp_log_level_set("outbox", ESP_LOG_VERBOSE);

    ESP_ERROR_CHECK(nvs_flash_init());
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());

    /* This helper function configures Wi-Fi or Ethernet, as selected in menuconfig.
     * Read "Establishing Wi-Fi or Ethernet Connection" section in
     * examples/protocols/README.md for more information about this function.
     */
    ESP_ERROR_CHECK(example_connect());

    mqtt_app_start();
}


typedef struct {
    uint8_t sector;        // ID del sector
    float humedad;         // %
    float temperatura;     // °C
    float eINP;            // índice nutricional
} sector_data_t;

sector_data_t datos = {
    .sector = 2,
    .humedad = 0.0f,
    .temperatura = 0.0f,
    .eINP = 0.0f
};


