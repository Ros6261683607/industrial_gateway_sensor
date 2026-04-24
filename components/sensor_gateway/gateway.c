#include "gateway.h"
#include "sensors.h"
#include "config.h"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"

#include "esp_log.h"
#include "mqtt_client.h"

static const char *TAG = "GATEWAY";

static esp_mqtt_client_handle_t s_client   = NULL;
static SemaphoreHandle_t        s_ready    = NULL;

/* ── MQTT event handler ──────────────────────────────────────────────────── */

static void mqtt_handler(void *arg, esp_event_base_t base,
                          int32_t id, void *data)
{
    switch ((esp_mqtt_event_id_t)id) {
    case MQTT_EVENT_CONNECTED:
        ESP_LOGI(TAG, "MQTT connected");
        xSemaphoreGive(s_ready);
        break;
    case MQTT_EVENT_DISCONNECTED:
        ESP_LOGW(TAG, "MQTT disconnected");
        break;
    case MQTT_EVENT_ERROR:
        ESP_LOGE(TAG, "MQTT error");
        break;
    default:
        break;
    }
}

/* ── Publish task ────────────────────────────────────────────────────────── */

static void publish_task(void *pv)
{
    sensor_data_t reading;
    char          buf[256];

    for (;;) {
        sensors_read(&reading);

        int len = sensors_to_json(&reading, buf, sizeof(buf));
        if (len > 0) {
            int mid = esp_mqtt_client_publish(
                s_client, MQTT_TOPIC, buf, len, MQTT_QOS, 0);
            ESP_LOGI(TAG, "Published msg_id=%d : %s", mid, buf);
        }

        if (reading.temperature > TEMP_OVERHEAT_THRESH) {
            ESP_LOGW(TAG,
                "\n  +----------------------------------+\n"
                "  |  *** OVERHEAT WARNING ***        |\n"
                "  |  Temperature: %.2f C (> %.0f C)  |\n"
                "  +----------------------------------+",
                reading.temperature, TEMP_OVERHEAT_THRESH);
        }

        vTaskDelay(pdMS_TO_TICKS(PUBLISH_INTERVAL_MS));
    }
}

/* ── Public API ──────────────────────────────────────────────────────────── */

void gateway_start(void)
{
    s_ready = xSemaphoreCreateBinary();

    const esp_mqtt_client_config_t cfg = {
        .broker.address.uri    = MQTT_BROKER_URI,
        .credentials.client_id = MQTT_CLIENT_ID,
    };

    s_client = esp_mqtt_client_init(&cfg);
    esp_mqtt_client_register_event(s_client, ESP_EVENT_ANY_ID, mqtt_handler, NULL);
    esp_mqtt_client_start(s_client);

    ESP_LOGI(TAG, "Waiting for MQTT broker ...");
    if (xSemaphoreTake(s_ready, pdMS_TO_TICKS(15000)) != pdTRUE) {
        ESP_LOGE(TAG, "MQTT connect timeout");
        return;
    }

    xTaskCreate(publish_task, "pub_task", 4096, NULL, 5, NULL);
    ESP_LOGI(TAG, "Publishing every %d s", PUBLISH_INTERVAL_MS / 1000);
}