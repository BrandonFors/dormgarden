#include <stdio.h>
#include <string.h>
#include <stdint.h>

#include "esp_log.h"
#include "freertos/FreeRTOS.h"

#include "hal.h"
#include "probe_sensor.h"
#include "wifi_com.h"
#include "wifi_sta.h"
#include "esp_netif_sntp.h"

#include "http_weather.h"
#include "http_dormgarden.h"
#include <time.h>

#define SLEEP_PERIOD_US 900*1000*1000 // 15 minutes
#define SNTP_SYNC_WAIT_MS 60000
#define SENSOR_CHARGE_TIME_MS 2000

#define NUM_CALIB_SAMPLES 5
#define CALIB_SAMPLE_PERIOD 1000
#define NUM_MEAS_SAMPLES 10
#define MEAS_SAMPLE_PERIOD_MS 2000


void app_main(void)
{

    uint32_t calib_max = 0;
    uint32_t calib_min = 0;
    my_hal_init();
    hal_set_sleep_period_us(SLEEP_PERIOD_US);
    //brief delay to allow for serial monitor to connect
    hal_delay_ms(2000);
    wifi_sta_print_mac();

    // Turn on probe pwm
    hal_led_put(1);
    probe_sensor_set_pulse(1);
    vTaskDelay(pdMS_TO_TICKS(SENSOR_CHARGE_TIME_MS));
    hal_led_put(0);

    // Initialization proceedure, samples capacitance using air and water as max and min
    printf("Hold the gardenprobe in the air, keeping fingers clear of the probe capacitor\n");
    // wait for button press
    hal_poll_button();
    // take measurements
    hal_led_put(1);
    for(int i = 0; i < NUM_CALIB_SAMPLES; i++){
        calib_max += probe_sensor_read_mv();
        vTaskDelay(pdMS_TO_TICKS(CALIB_SAMPLE_PERIOD));
    }
    calib_max /= NUM_CALIB_SAMPLES;
    printf("MAX mV: %lu\n", calib_max);

    hal_led_put(0);
    printf("Submerge probe capacitor in water up to the soil line\n");
    // wait for button press
    hal_poll_button();
    // take measurements
    hal_led_put(1);
    for(int i = 0 ; i < NUM_CALIB_SAMPLES; i++){
        calib_min += probe_sensor_read_mv();
        vTaskDelay(pdMS_TO_TICKS(CALIB_SAMPLE_PERIOD));
    }
    calib_min /= NUM_CALIB_SAMPLES;
    printf("MIN mV: %lu\n", calib_min);
    hal_led_put(0);
    probe_sensor_set_pulse(0);

    //wait for another button press to signal that probe is inserted in soil
    printf("Insert probe into soil up to the soil line\n");
    hal_poll_button();
    wifi_com_init();

    while(1){
        uint32_t moisture = 0;
        uint32_t moisture_sum = 0;
        float moisture_pct = 0;
        uint16_t samples_taken = 0;

        // start up pwm for sensor
        hal_led_put(1);
        probe_sensor_set_pulse(1);
        vTaskDelay(pdMS_TO_TICKS(SENSOR_CHARGE_TIME_MS));

        while(samples_taken < NUM_MEAS_SAMPLES){
            moisture = probe_sensor_read_mv();
            moisture_sum += moisture;
            samples_taken++;
            vTaskDelay(pdMS_TO_TICKS(MEAS_SAMPLE_PERIOD_MS));
            printf("Moisture sample: %lu\n", moisture);
        }
        probe_sensor_set_pulse(0);
        hal_led_put(0);
        moisture = moisture_sum / NUM_MEAS_SAMPLES;
        printf("Moisture AVG: %lu\n", moisture);
        moisture_pct = (1-((float)(moisture - calib_min))/((float)(calib_max-calib_min)))*100;
        if(moisture_pct < 0.0 ) moisture_pct = 0.0;
        if(moisture_pct > 100.0) moisture_pct = 100.0;
        printf("Moisture Pct: %f\n",moisture_pct);
        http_dormgarden_plant_log_post("Tradescantia", moisture_pct);

        //wait 5 seconds for response to come back
        vTaskDelay(pdMS_TO_TICKS(5000));

        //disable wifi before going to sleep
        wifi_sta_stop();
        hal_start_sleep();

        //reinit to wifi before proceeding
        wifi_sta_init(NULL); // already bassed event group through com
    }
}
