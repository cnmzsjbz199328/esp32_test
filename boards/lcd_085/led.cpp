#include <Arduino.h>
#include <FastLED.h>
#include "bsp_pins.h"

static CRGB s_leds[BSP_RGB_LED_COUNT];
static bool s_ready = false;

void bsp_led_clear(void);

void bsp_led_init(uint8_t brightness)
{
    if (s_ready) return;
    FastLED.addLeds<WS2812B, BSP_PIN_RGB_LED, GRB>(s_leds, BSP_RGB_LED_COUNT);
    FastLED.setBrightness(brightness);
    s_ready = true;
    bsp_led_clear();
}

void bsp_led_brightness(uint8_t brightness)
{
    FastLED.setBrightness(brightness);
    FastLED.show();
}

void bsp_led_set(uint8_t index, uint8_t r, uint8_t g, uint8_t b)
{
    if (!s_ready || index >= BSP_RGB_LED_COUNT) return;
    s_leds[index] = CRGB(r, g, b);
    FastLED.show();
}

void bsp_led_all(uint8_t r, uint8_t g, uint8_t b)
{
    if (!s_ready) return;
    for (int i = 0; i < BSP_RGB_LED_COUNT; i++) s_leds[i] = CRGB(r, g, b);
    FastLED.show();
}

void bsp_led_clear(void)
{
    if (!s_ready) return;
    FastLED.clear();
    FastLED.show();
}

void bsp_led_rainbow_step(void)
{
    if (!s_ready) return;
    static uint8_t hue = 0;
    fill_rainbow(s_leds, BSP_RGB_LED_COUNT, hue++, 255 / BSP_RGB_LED_COUNT);
    FastLED.show();
}

void bsp_led_selftest_sweep(void)
{
    if (!s_ready) return;

    for (int i = 0; i < BSP_RGB_LED_COUNT; i++) {
        FastLED.clear();
        s_leds[i] = CRGB::White;
        FastLED.show();
        delay(120);
    }

    const CRGB order[3] = { CRGB::Red, CRGB::Green, CRGB::Blue };
    for (int c = 0; c < 3; c++) {
        for (int i = 0; i < BSP_RGB_LED_COUNT; i++) s_leds[i] = order[c];
        FastLED.show();
        delay(350);
    }
    bsp_led_clear();
}
