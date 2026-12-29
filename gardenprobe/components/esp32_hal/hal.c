#include <stdint.h>
#include <stdatomic.h>

#include "board.h"
#include "freertos/FreeRTOS.h"

#include "driver/spi_master.h"
#include "driver/ledc.h"
#include "esp_adc/adc_oneshot.h"
#include "esp_adc/adc_cali.h"
#include "esp_adc/adc_cali_scheme.h"
#include "driver/gpio.h"
#include "rom/ets_sys.h"
#include "esp_err.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "esp_sleep.h"

#include "hal.h"

static const char *TAG = "HAL";

static ledc_timer_config_t timer_config;
static ledc_channel_config_t channel_config;

#define LED_PIN 1
#define BUTTON_PIN 9

#define PWM_PIN 3
#define TIMER_FREQ 1000000
#define PWM_DUTY ((1U << 3) >> 1) // 50% duty

//max adc reading
#define MAX_READ (1U << 12) - 1
#define VREF 1.1f
#define GAIN 0.25

static adc_oneshot_unit_handle_t adc_handle;
static adc_cali_handle_t adc_cali_handle;

volatile atomic_int_fast32_t button_pressed = 0;



void IRAM_ATTR gpio_isr_handler(void *args){
    atomic_store(&button_pressed,1);
}

void my_hal_init(){
    //get rid of buffering for stdout
    setvbuf(stdout, NULL, _IONBF, 0);
    //configure led gpio
    gpio_reset_pin(LED_PIN);
    gpio_set_direction(LED_PIN, GPIO_MODE_OUTPUT);
    gpio_set_level(LED_PIN,1);


    // set up BOOT button to be used for user input
    gpio_reset_pin(BUTTON_PIN);
    gpio_set_direction(BUTTON_PIN, GPIO_MODE_INPUT);
    gpio_set_intr_type(BUTTON_PIN, GPIO_INTR_POSEDGE);
    gpio_pullup_en(BUTTON_PIN);

    gpio_install_isr_service(0);
    gpio_isr_handler_add(BUTTON_PIN, gpio_isr_handler, NULL);



    // create a configuration for the timer of the ledc
    timer_config = (ledc_timer_config_t){
      .speed_mode = LEDC_LOW_SPEED_MODE,
      .duty_resolution = LEDC_TIMER_3_BIT,
      .timer_num = LEDC_TIMER_2,
      .freq_hz = TIMER_FREQ,
      .clk_cfg = LEDC_AUTO_CLK,
    };

    ESP_LOGI(TAG, "Configuring LEDC Timer");
    ESP_ERROR_CHECK(ledc_timer_config(&timer_config));

    //create a configuration for the channel of the ledc
    channel_config = (ledc_channel_config_t){
      .gpio_num = PWM_PIN,
      .speed_mode = LEDC_LOW_SPEED_MODE,
      .channel = LEDC_CHANNEL_2,
      .timer_sel = LEDC_TIMER_2,
      .duty = 0,
      .hpoint = 0,
    };

    ESP_LOGI(TAG, "Configuring LEDC Channel");
    ESP_ERROR_CHECK(ledc_channel_config(&channel_config));

    ledc_fade_func_install(0);

    adc_oneshot_unit_init_cfg_t adc_unit_config = {
        .unit_id = ADC_UNIT_1,
        .ulp_mode = ADC_ULP_MODE_DISABLE,
    };
    ESP_ERROR_CHECK(adc_oneshot_new_unit(&adc_unit_config, &adc_handle));

    adc_oneshot_chan_cfg_t adc_config = {
        .bitwidth = ADC_BITWIDTH_12,
        .atten = ADC_ATTEN_DB_12,
    };
    ESP_ERROR_CHECK(adc_oneshot_config_channel(adc_handle, ADC_CHANNEL_0, &adc_config));

    adc_cali_curve_fitting_config_t calib_config = {
        .unit_id = ADC_UNIT_1,
        .chan = ADC_CHANNEL_0,
        .atten = ADC_ATTEN_DB_12,
        .bitwidth = ADC_BITWIDTH_12
    };

    ESP_ERROR_CHECK(adc_cali_create_scheme_curve_fitting(&calib_config, &adc_cali_handle));


    gpio_set_level(LED_PIN,0);

}


void hal_delay_us(uint32_t us){
    ets_delay_us(us);
}

void hal_delay_ms(uint32_t ms){
    if(pdMS_TO_TICKS(ms) != 0){
        vTaskDelay(pdMS_TO_TICKS(ms));
    }else{
        ets_delay_us(ms * 1000);
    }
}

uint32_t hal_get_time_ms(){
    return (uint32_t)(esp_timer_get_time() / 1000);
}

uint64_t hal_get_time_us(){
    return esp_timer_get_time();
}

void hal_led_put(uint8_t value){
    gpio_set_level(LED_PIN, value);
}

void hal_poll_button(){
    //reset button_pressed value and then pool until button is pressed
    atomic_store(&button_pressed, 0);
    while(!atomic_load(&button_pressed)) hal_delay_ms(50);
}

void hal_pwm_on(){
    ledc_set_duty_and_update(LEDC_LOW_SPEED_MODE,LEDC_CHANNEL_2,PWM_DUTY,0);
}

void hal_pwm_off(){
    ledc_set_duty_and_update(LEDC_LOW_SPEED_MODE,LEDC_CHANNEL_2,0,0);
}

uint32_t hal_adc_read_voltage_mv(){
    int adc_raw = 0;
    int milivolts = 0;

    ESP_ERROR_CHECK(adc_oneshot_read(adc_handle, ADC_CHANNEL_0, &adc_raw));
    ESP_ERROR_CHECK(adc_cali_raw_to_voltage(adc_cali_handle, adc_raw, &milivolts));
    return milivolts;
}

void hal_set_sleep_period_us(uint64_t us){
    esp_sleep_enable_timer_wakeup(us);
    esp_sleep_set_console_uart_handling_mode(ESP_SLEEP_ALWAYS_FLUSH_UART);
}

void hal_start_sleep(){
    fflush(stdout);
    esp_light_sleep_start();
}
