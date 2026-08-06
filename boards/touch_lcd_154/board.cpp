#include <Arduino.h>
#include "bsp.h"
#include "bsp_pins.h"

void bsp_board_init(void)
{
    /* 1. BAT_EN 必须最先拉高。官方引脚表 IO2 = BAT_EN，与 0.85 板的电源锁存
     *    同引脚同用途；0.85 上不拉高会在电池供电时立刻断电。本板尚未用电池
     *    实测（USB 供电时这一句无影响），但顺序按最坏情况排。 */
    pinMode(BSP_PIN_BAT_EN, OUTPUT);
    digitalWrite(BSP_PIN_BAT_EN, HIGH);

    /* 2. 背光。官方示例直接 pinMode+digitalWrite，不走 LEDC，这里保持一致 ——
     *    调光属于未证实能力（背光是否 PWM 可调见 docs/SOURCES.md §4.4）。 */
    pinMode(BSP_PIN_LCD_BL, OUTPUT);
    digitalWrite(BSP_PIN_LCD_BL, LOW);

    /* 3. 按键 */
    pinMode(BSP_PIN_BTN_BOOT, INPUT_PULLUP);
    pinMode(BSP_PIN_BTN_KEY,  INPUT_PULLUP);
    pinMode(BSP_PIN_BTN_PWR,  INPUT_PULLUP);

    /* 4. 充电状态 */
    pinMode(BSP_PIN_CHARGE_STAT, INPUT_PULLUP);
}

void bsp_power_off(void)
{
    /* 未实测。USB 供电时锁存断开通常无效果，main.cpp 长按 PWR 后已有相应提示。 */
    digitalWrite(BSP_PIN_BAT_EN, LOW);
}

void bsp_backlight(bool on)
{
    digitalWrite(BSP_PIN_LCD_BL, on ? HIGH : LOW);
}

bool bsp_button_pressed(bsp_btn_t b)
{
    switch (b) {
        case BSP_BTN_BOOT: return digitalRead(BSP_PIN_BTN_BOOT) == LOW;
        case BSP_BTN_A:    return digitalRead(BSP_PIN_BTN_KEY) == LOW;
        case BSP_BTN_PWR:  return digitalRead(BSP_PIN_BTN_PWR) == LOW;
        default:           return false;
    }
}

const char* bsp_button_name(bsp_btn_t b)
{
    switch (b) {
        case BSP_BTN_BOOT: return "BOOT";
        case BSP_BTN_A:    return "KEY";
        case BSP_BTN_PWR:  return "PWR";
        default:           return NULL;
    }
}

/* ── 本板没有的外设：保持空实现，调用点由 bsp_caps.h 的能力宏挡住 ── */
bool bsp_audio_ready(void) { return false; }
void bsp_audio_beep_startup(void) {}
void bsp_audio_tone(uint32_t freq, uint32_t ms, uint8_t amp) {}
void bsp_led_selftest_sweep(void) {}
void bsp_led_rainbow_step(void) {}
void bsp_led_clear(void) {}
void bsp_mic_meter(void) {}
uint32_t bsp_battery_mv(void) { return 0; }
int bsp_battery_level(void) { return 0; }
bool bsp_charge_raw(void) { return digitalRead(BSP_PIN_CHARGE_STAT) == LOW; }

const char* bsp_version_string(void)
{
    return BSP_VERSION_STRING;
}
