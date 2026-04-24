#pragma once

/* ── Wi-Fi credentials ───────────────────────────────────────────────────── */
#define WIFI_SSID        "MEED"
#define WIFI_PASSWORD    "12345678"
#define WIFI_MAX_RETRY   5

/* ── MQTT broker (HiveMQ public) ─────────────────────────────────────────── */
#define MQTT_BROKER_URI  "mqtt://broker.hivemq.com:1883"
#define MQTT_TOPIC       "industrial/gateway/sensors/esp32-001"
#define MQTT_CLIENT_ID   "ESP32-GATEWAY-001"
#define MQTT_QOS         1

/* ── Sensor gateway ──────────────────────────────────────────────────────── */
#define DEVICE_ID              "ESP32-GATEWAY-001"
#define PUBLISH_INTERVAL_MS    30000   /* 30 seconds */
#define TEMP_OVERHEAT_THRESH   35.0f   /* °C  */

/* ── Simulated sensor ranges ─────────────────────────────────────────────── */
#define TEMP_MIN   20.0f
#define TEMP_MAX   40.0f
#define HUM_MIN    40.0f
#define HUM_MAX    80.0f
#define PRES_MIN   990.0f
#define PRES_MAX   1020.0f