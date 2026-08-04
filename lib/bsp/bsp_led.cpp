#include "bsp_led.h"

#include <FastLED.h>

static CRGB s_leds[BSP_RGB_LED_COUNT];
static bool s_ready = false;

void bsp_led_init(uint8_t brightness)
{
    if (s_ready) return;
    // WS2812B 线序为 GRB，FastLED 的 WS2812B 类型已内置处理
    FastLED.addLeds<WS2812B, BSP_RGB_LED, GRB>(s_leds, BSP_RGB_LED_COUNT);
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

    // 逐颗点亮：数一下实际亮了几颗，可确认 BSP_RGB_LED_COUNT 是否正确
    for (int i = 0; i < BSP_RGB_LED_COUNT; i++) {
        FastLED.clear();
        s_leds[i] = CRGB::White;
        FastLED.show();
        delay(120);
    }

    // 三原色全亮：确认颜色顺序没接反（应依次看到 红、绿、蓝）
    const CRGB order[3] = { CRGB::Red, CRGB::Green, CRGB::Blue };
    for (int c = 0; c < 3; c++) {
        for (int i = 0; i < BSP_RGB_LED_COUNT; i++) s_leds[i] = order[c];
        FastLED.show();
        delay(350);
    }
    bsp_led_clear();
}
