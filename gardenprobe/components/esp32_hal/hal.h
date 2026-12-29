#ifndef HAL_H
#define HAL_H
#include <stdint.h>

#define I2C_FREQ 100000

#define STEMMA_SENSOR_ADDR 0x36

void my_hal_init();

//General
void hal_delay_us(uint32_t us);
void hal_delay_ms(uint32_t ms);
uint32_t hal_get_time_ms();
uint64_t hal_get_time_us();

// LED
void hal_led_put(uint8_t value);

// BUTTON
void hal_poll_button();

// PWM
void hal_pwm_on();
void hal_pwm_off();

// ADC
uint32_t hal_adc_read_voltage_mv();

// SLEEP
void hal_set_sleep_period_us(uint64_t us);
void hal_start_sleep();

#endif /* HAL_H */
