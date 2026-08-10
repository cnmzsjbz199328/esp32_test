#pragma once

#include <Arduino.h>
#include "bsp_pins.h"

#ifdef __cplusplus
extern "C" {
#endif

void bsp_led_init(uint8_t brightness = 16);
void bsp_led_brightness(uint8_t brightness);
void bsp_led_set(uint8_t index, uint8_t r, uint8_t g, uint8_t b);
void bsp_led_all(uint8_t r, uint8_t g, uint8_t b);
void bsp_led_clear(void);
void bsp_led_rainbow_step(void);
void bsp_led_selftest_sweep(void);

#ifdef __cplusplus
}
#endif
