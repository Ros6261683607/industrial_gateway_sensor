/**
 * Industrial Sensor Gateway — ESP32 firmware
 * Framework : ESP-IDF  (via PlatformIO)
 *
 * Flow:
 *   1. Connect to Wi-Fi
 *   2. Connect to HiveMQ MQTT broker
 *   3. Every PUBLISH_INTERVAL_MS:
 *        a. Read simulated sensors
 *        b. Serialise to JSON
 *        c. Publish to MQTT topic
 *        d. Print OVERHEAT WARNING if temperature > 35 °C
 */

#include <stdio.h>
#include <string.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"

#include "esp_log.h"
#include "esp_event.h"
#include "mqtt_client.h"

#include "config.h"
#include "wifi.h"
#include "sensors.h"

static const char *TAG = "GATEWAY";

/* ── MQTT state ──────────────────────────────────────────────────────────── */

static esp_mqtt_client_handle_t s_mqtt_client = NULL;
static SemaphoreHandle_t        s_mqtt_ready  = NULL;   /* given when CONNECTED */

/* ── MQTT event handler ───────────────────────────────────────────────────── */

static void mqtt_event_handler(void *handler_args,
                                esp_event_base_t base,
                                int32_t event_id,
                                void *event_data)
{
    esp_mqtt_event_handle_t event = (esp_mqtt_event_handle_t)event_data;

    switch ((esp_mqtt_event_id_t)event_id) {

    case MQTT_EVENT_CONNECTED:
        ESP_LOGI(TAG, "MQTT connected to %s", MQTT_BROKER_URI);
        xSemaphoreGive(s_mqtt_ready);
        break;

    case MQTT_EVENT_DISCONNECTED:
        ESP_LOGW(TAG, "MQTT disconnected — will auto-reconnect");
        break;

    case MQTT_EVENT_PUBLISHED:
        ESP_LOGD(TAG, "MQTT publish acknowledged (msg_id=%d)", event->msg_id);
        break;

    case MQTT_EVENT_ERROR:
        ESP_LOGE(TAG, "MQTT error type: %d", event->error_handle->error_type);
        break;

    default:
        break;
    }
}

/* ── MQTT initialisation ─────────────────────────────────────────────────── */

static esp_err_t mqtt_start(void)
{
    s_mqtt_ready = xSemaphoreCreateBinary();
    if (!s_mqtt_ready) return ESP_ERR_NO_MEM;

    const esp_mqtt_client_config_t mqtt_cfg = {
        .broker.address.uri = MQTT_BROKER_URI,
        .credentials.client_id = MQTT_CLIENT_ID,
        /* Keepalive / reconnect defaults are fine for HiveMQ public broker */
    };

    s_mqtt_client = esp_mqtt_client_init(&mqtt_cfg);
    if (!s_mqtt_client) return ESP_FAIL;

    ESP_ERROR_CHECK(esp_mqtt_client_register_event(
        s_mqtt_client, ESP_EVENT_ANY_ID, mqtt_event_handler, NULL));
    ESP_ERROR_CHECK(esp_mqtt_client_start(s_mqtt_client));

    /* Block until broker confirms CONNACK */
    if (xSemaphoreTake(s_mqtt_ready, pdMS_TO_TICKS(15000)) != pdTRUE) {
        ESP_LOGE(TAG, "MQTT connection timed out");
        return ESP_ERR_TIMEOUT;
    }
    return ESP_OK;
}

/* ── Sensor publish task ─────────────────────────────────────────────────── */

static void sensor_publish_task(void *pvParameters)
{
    sensor_data_t reading;
    char          json_buf[256];

    ESP_LOGI(TAG, "Sensor publish task started — interval %d ms", PUBLISH_INTERVAL_MS);

    for (;;) {
        /* Read sensors */
        sensors_read(&reading);

        /* Build JSON payload */
        int len = sensors_to_json(&reading, json_buf, sizeof(json_buf));
        if (len < 0) {
            ESP_LOGE(TAG, "JSON serialisation failed — skipping publish");
            vTaskDelay(pdMS_TO_TICKS(PUBLISH_INTERVAL_MS));
            continue;
        }

        /* Publish */
        int msg_id = esp_mqtt_client_publish(
            s_mqtt_client,
            MQTT_TOPIC,
            json_buf,
            len,
            MQTT_QOS,
            0   /* retain = false */
        );

        if (msg_id < 0) {
            ESP_LOGE(TAG, "Publish failed (msg_id=%d)", msg_id);
        } else {
            ESP_LOGI(TAG, "Published msg_id=%d → %s", msg_id, json_buf);
        }

        /* ── Overheat alert ───────────────────────────────────────────────── */
        if (reading.temperature > TEMP_OVERHEAT_THRESH) {
            ESP_LOGW(TAG,
                "╔══════════════════════════════════════╗\n"
                "║   OVERHEAT WARNING                   ║\n"
                "║   Temperature: %.2f°C (>%.0f°C)        ║\n"
                "╚══════════════════════════════════════╝",
                reading.temperature, TEMP_OVERHEAT_THRESH);
        }

        vTaskDelay(pdMS_TO_TICKS(PUBLISH_INTERVAL_MS));
    }
}

/* ── app_main ────────────────────────────────────────────────────────────── */

void app_main(void)
{
    ESP_LOGI(TAG, "=== Industrial Sensor Gateway booting ===");

    /* 1. Initialise sensor subsystem */
    sensors_init();

    /* 2. Connect to Wi-Fi */
    if (wifi_connect() != ESP_OK) {
        ESP_LOGE(TAG, "Wi-Fi failed — halting");
        return;
    }

    /* 3. Connect to MQTT broker */
    if (mqtt_start() != ESP_OK) {
        ESP_LOGE(TAG, "MQTT failed — halting");
        return;
    }

    /* 4. Start sensor publish task
     *    Stack: 4 KB  Priority: 5 (above idle, below high-priority system tasks) */
    xTaskCreate(
        sensor_publish_task,
        "sensor_pub",
        4096,
        NULL,
        5,
        NULL
    );

    ESP_LOGI(TAG, "Gateway running — publishing every %d s",
             PUBLISH_INTERVAL_MS / 1000);
}