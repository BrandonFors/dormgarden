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

#define DEVICE_ID 1

#define TIMESTAMP_SIZE 256

#define SLEEP_PERIOD_US (4ULL*60ULL*60ULL*1000ULL*1000ULL) // 4 hours
#define SNTP_SYNC_WAIT_MS (60000UL)
#define SNTP_SYNC_PERIOD_US (2ULL*60ULL*60ULL*1000ULL*1000ULL) // 2 hours

#define SENSOR_CHARGE_TIME_MS 2000
#define NUM_CALIB_SAMPLES 5
#define CALIB_SAMPLE_PERIOD_MS 1000
#define NUM_MEAS_SAMPLES 10
#define MEAS_SAMPLE_PERIOD_MS 2000
#define MEAS_SAMPLE_PERIOD_US (MEAS_SAMPLE_PERIOD_MS*1000)

#define BUFFER_SIZE 10

static const char *plant_name = "Tradescantia";

typedef struct {
    float measurement;
    time_t time_t_timestamp;
}meas_data_t;


typedef struct {
    meas_data_t buffer[BUFFER_SIZE];
    uint32_t head, tail, size;
} CircularBuffer;

// circular buffer helper functions
int32_t cb_read(CircularBuffer* cb, meas_data_t *meas_data);
void cb_write(CircularBuffer* cb, meas_data_t *meas_data);
int32_t cb_get_size(CircularBuffer* cb);


void app_main(void)
{

    CircularBuffer cb = {.head = 0, .tail = 0, .size = 0};
    uint32_t calib_max = 0;
    uint32_t calib_min = 0;
    meas_data_t meas_data = {0};
    uint64_t wake_start = 0;
    uint64_t wake_end = 0;
    uint64_t wake_diff = 0;
    uint64_t last_sntp_sync = 0;

    my_hal_init();
    hal_set_sleep_period_us(SLEEP_PERIOD_US);
    //brief delay to allow for serial monitor to connect
    hal_delay_ms(2000);

    // print out MAC address for wifi config/debug purposes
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
    for(int32_t i = 0; i < NUM_CALIB_SAMPLES; i++){
        calib_max += probe_sensor_read_mv();
        vTaskDelay(pdMS_TO_TICKS(CALIB_SAMPLE_PERIOD_MS));
    }
    calib_max /= NUM_CALIB_SAMPLES;
    printf("MAX mV: %lu\n", calib_max);

    hal_led_put(0);
    printf("Submerge probe capacitor in water up to the soil line\n");
    // wait for button press
    hal_poll_button();
    // take measurements
    hal_led_put(1);
    for(int32_t i = 0 ; i < NUM_CALIB_SAMPLES; i++){
        calib_min += probe_sensor_read_mv();
        vTaskDelay(pdMS_TO_TICKS(CALIB_SAMPLE_PERIOD_MS));
    }
    calib_min /= NUM_CALIB_SAMPLES;
    printf("MIN mV: %lu\n", calib_min);
    hal_led_put(0);
    probe_sensor_set_pulse(0);

    //wait for another button press to signal that probe is inserted in soil
    printf("Insert probe into soil up to the soil line\n");
    hal_poll_button();
    wifi_com_init();
    if( wifi_sntp_sync_wait_ms(SNTP_SYNC_WAIT_MS) >= 0){
        last_sntp_sync = hal_get_time_us();
    }else{
        printf("SNTP sync failed\n");
    }

    // initialize start of awake period for the purpose of measuring awake time
    wake_start = hal_get_time_us();

    while(1){
        struct tm *tm_local;
        char timestamp[TIMESTAMP_SIZE] = {0};
        uint32_t moisture = 0;
        uint32_t moisture_sum = 0;
        float moisture_pct = 0;
        uint16_t samples_taken = 0;




        // capture measurement sequence start time
        //get local time
        time_t time_t_timestamp = time(NULL);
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

        // attempt to uplink data from previous failed attempts
        int32_t cur_cb_size = cb_get_size(&cb);
        for(uint32_t i = 0; i < cur_cb_size; i++){
            // read previous failure from circular buffer
            int32_t ret = cb_read(&cb, &meas_data);
            // reduntant empty check (should be covered by for loop condition)
            if(ret < 0) break;
            // convert time into human readable text
            tm_local = localtime(&meas_data.time_t_timestamp);
            strftime(timestamp,  sizeof(timestamp), "%Y-%m-%dT%H:%M:%S-05:00", tm_local);

            //rewrite data to the circular buffer if the http request fails again
            printf("Reattempting previous failure\n");
            if(http_dormgarden_plant_log_post(DEVICE_ID,plant_name,timestamp,meas_data.measurement) < 0){
                printf("Failed again, writng back to cb\n");
                cb_write(&cb, &meas_data);
            }
        }

        // uplink new measurement
        tm_local = localtime(&time_t_timestamp);
        // format struct tm into string
        strftime(timestamp,  sizeof(timestamp), "%Y-%m-%dT%H:%M:%S-05:00", tm_local);
        if(http_dormgarden_plant_log_post(DEVICE_ID, plant_name, timestamp, moisture_pct) < 0){
            // write failed attempt to circular buffer
            meas_data.time_t_timestamp = time_t_timestamp;
            meas_data.measurement = moisture_pct;
            printf("Uplink failed, writing to cb\n");
            cb_write(&cb, &meas_data);
        }

        // attempt to make sure that our internal clock is synced with the outside world
        // every SNTP_SYNC_PERIOD_US
        if((int64_t)hal_get_time_us() - (int64_t)last_sntp_sync > SNTP_SYNC_PERIOD_US){
            if(wifi_sntp_sync_wait_ms(SNTP_SYNC_WAIT_MS)>=0){
                last_sntp_sync = hal_get_time_us();
            }else{
                printf("SNTP sync failed\n");
            }
        }

        //disable wifi before going to sleep
        wifi_sta_stop();

        wake_end = hal_get_time_us();
        wake_diff = wake_end - wake_start;

        // sleep for the period minus the time we have spent doing work
        if((int64_t)SLEEP_PERIOD_US - (int64_t)wake_diff > 0){
            hal_set_sleep_period_us(SLEEP_PERIOD_US - wake_diff);
            hal_start_sleep();
        }
        // log wake time immediately after waking up
        wake_start = hal_get_time_us();
        //reinit to wifi before proceeding
        wifi_sta_init(NULL); // already bassed event group through com
    }
}

void cb_write(CircularBuffer* cb, meas_data_t *meas_data) {

    cb->buffer[cb->head] = *meas_data;
    if (cb->size == BUFFER_SIZE) {
        cb->tail = (cb->tail + 1) % BUFFER_SIZE;
    }else{
        cb->size++;
    }
    cb->head = (cb->head + 1) % BUFFER_SIZE;
}

int32_t cb_read(CircularBuffer* cb, meas_data_t *meas_data) {
    if (cb->size == 0) {
        return -1;
    }
    *meas_data = cb->buffer[cb->tail];
    cb->tail = (cb->tail + 1) % BUFFER_SIZE;
    cb->size--;
    return 0;
}

int32_t cb_get_size(CircularBuffer* cb){
    return cb->size;
}
