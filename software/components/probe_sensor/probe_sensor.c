#include <stdint.h>
#include "probe_sensor.h"
#include "hal.h"

static const char *TAG = "PROBE_SENSOR";


// this sensor needs ~30 seconds of warm up before an adc measurement can be taken

void probe_sensor_init()
{
    // do nothing
}

//turn pwm pulse on (1) or off (0)
void probe_sensor_set_pulse(uint8_t value){
    if(value){
        hal_pwm_on();
    }else{
        hal_pwm_off();
    }
}

uint32_t probe_sensor_read_mv()
{
    return hal_adc_read_voltage_mv();
}
