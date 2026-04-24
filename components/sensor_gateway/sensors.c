#include "sensors.h"
#include "config.h"

#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <time.h>

#include "esp_log.h"
#include "esp_timer.h"
#include "esp_random.h"

static const char *TAG = "SENSORS";

/* ── helpers ─────────────────────────────────────────────────────────────── */

/** Return a random float in [lo, hi]. Uses hardware RNG via esp_random(). */
static float rand_float(float lo, float hi)
{
    /* esp_random() yields a 32-bit hardware random number */
    uint32_t r = esp_random();
    float    f = (float)r / (float)UINT32_MAX;   /* [0.0, 1.0] */
    return lo + f * (hi - lo);
}

/** Round to two decimal places (cosmetic). */
static float round2(float v)
{
    return (float)((int)(v * 100 + 0.5f)) / 100.0f;
}

/* ── public API ──────────────────────────────────────────────────────────── */

void sensors_init(void)
{
    /* Nothing to initialise for simulated sensors.
     * Replace this body with real driver init (e.g. BME280 I2C setup). */
    ESP_LOGI(TAG, "Sensor subsystem ready (simulated)");
}

void sensors_read(sensor_data_t *out)
{
    out->temperature = round2(rand_float(TEMP_MIN, TEMP_MAX));
    out->humidity    = round2(rand_float(HUM_MIN,  HUM_MAX));
    out->pressure    = round2(rand_float(PRES_MIN, PRES_MAX));

    ESP_LOGI(TAG, "Read → T=%.2f°C  H=%.2f%%  P=%.2fhPa",
             out->temperature, out->humidity, out->pressure);
}

int sensors_to_json(const sensor_data_t *data, char *buf, size_t buf_len)
{
    /* Build an ISO-8601 timestamp from system time.
     * After SNTP sync this will be wall-clock UTC; before sync it is
     * seconds since boot (epoch = 1970-01-01). */
    time_t    now = time(NULL);
    struct tm tm_info;
    gmtime_r(&now, &tm_info);

    char ts[32];
    strftime(ts, sizeof(ts), "%Y-%m-%dT%H:%M:%SZ", &tm_info);

    int n = snprintf(buf, buf_len,
        "{"
        "\"timestamp\":\"%s\","
        "\"device_id\":\"%s\","
        "\"temperature\":%.2f,"
        "\"humidity\":%.2f,"
        "\"pressure\":%.2f"
        "}",
        ts,
        DEVICE_ID,
        data->temperature,
        data->humidity,
        data->pressure
    );

    if (n < 0 || (size_t)n >= buf_len) {
        ESP_LOGE(TAG, "JSON buffer too small (need %d, have %zu)", n, buf_len);
        return -1;
    }
    return n;
}