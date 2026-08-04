/**
 * bsp_led.h — WS2812B RGB 灯环（GPIO48 × 8）
 *
 * 引脚与数量来自官方 ESP-IDF `bsp_led.h` 与 Arduino `03_ws2812b_example`
 * 两个独立来源，互相印证。
 *
 * 用法：
 *     bsp_led_init();
 *     bsp_led_all(0, 32, 0);      // 全部暗绿
 *     bsp_led_set(0, 255, 0, 0);  // 第 0 颗红
 */
#pragma once

#include <Arduino.h>
#include "bsp_pins.h"

/** 初始化灯带并全部熄灭。默认亮度 32/255（8 颗全亮很刺眼且耗电）。 */
void bsp_led_init(uint8_t brightness = 32);

/** 全局亮度 0~255。 */
void bsp_led_brightness(uint8_t brightness);

/** 设置单颗颜色，index 0~BSP_RGB_LED_COUNT-1。 */
void bsp_led_set(uint8_t index, uint8_t r, uint8_t g, uint8_t b);

/** 所有灯设为同一颜色。 */
void bsp_led_all(uint8_t r, uint8_t g, uint8_t b);

/** 全部熄灭。 */
void bsp_led_clear(void);

/** 彩虹跑马灯，每调用一次前进一步。放在 loop() 里即可。 */
void bsp_led_rainbow_step(void);

/** 自检用：红→绿→蓝各闪一遍，用于人眼确认灯珠数量和颜色顺序。 */
void bsp_led_selftest_sweep(void);
