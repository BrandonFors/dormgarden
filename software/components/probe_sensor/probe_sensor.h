#ifndef PROBE_SENSOR_H
#define PROBE_SENSOR_H

#include <stdint.h>

void probe_sensor_init();
uint32_t probe_sensor_read_mv();
void probe_sensor_set_pulse(uint8_t value);

#endif // ADAFRUIT_STEMMA_SOIL_SENSOR_H
