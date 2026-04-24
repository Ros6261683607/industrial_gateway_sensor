#pragma once

#include <stdint.h>
#include <stddef.h>          // ← add this line

typedef struct {
    float temperature;
    float humidity;
    float pressure;
} sensor_data_t;

void sensors_init(void);
void sensors_read(sensor_data_t *out);
int sensors_to_json(const sensor_data_t *data, char *buf, size_t buf_len);