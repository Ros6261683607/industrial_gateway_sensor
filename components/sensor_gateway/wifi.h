#pragma once

#include "esp_err.h"

/**
 * @brief Connect to Wi‑Fi using credentials from config.h
 * @return ESP_OK on success, ESP_FAIL on failure
 */
esp_err_t wifi_connect(void);