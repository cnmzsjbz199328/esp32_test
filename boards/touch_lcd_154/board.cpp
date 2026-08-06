#include <Arduino.h>
#include <math.h>
#include "bsp.h"
#include "bsp_pins.h"

void bsp_board_init(void)
{
    /* 1. BAT_EN 必须最先拉高。官方引脚表 IO2 = BAT_EN，与 0.85 板的电源锁存
     *    同引脚同用途；0.85 上不拉高会在电池供电时立刻断电。本板尚未用电池
     *    实测（USB 供电时这一句无影响），但顺序按最坏情况排。 */
    pinMode(BSP_PIN_BAT_EN, OUTPUT);
    digitalWrite(BSP_PIN_BAT_EN, HIGH);

    /* 2. 背光。仍是 pinMode+digitalWrite，不走 LEDC —— 但 v0.11.1 起**理由变了**：
     *    不是「不知道能不能 PWM」，是**已知能、选择不做**。
     *    原理图已证硬件支持调光：GPIO46 → R8 10K → Q1 (DMG1012T-7) 栅极，
     *    这是标准的 MOSFET 栅极驱动，接 LEDC 即可调光（docs/SOURCES.md §4.4）。
     *    保持开关式是为了与官方示例一致；要不要上 LEDC 是产品决定，
     *    等实机回归时一起做。
     *    ⚠️ 理由变了注释就得变，否则下一个人会以为这事还没查过 —— 那才是真的漂移。 */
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

/* ── 本板没有的外设：保持空实现，调用点由 bsp_caps.h 的能力宏挡住 ──
 * v0.9.0 起音频与录音不再在此列 —— 实现分别在 audio.cpp / mic.cpp。
 * 本板没有 RGB 灯（官方引脚表里没有 WS2812 那一行），LED 三个仍是空实现。 */
void bsp_led_selftest_sweep(void) {}
void bsp_led_rainbow_step(void) {}
void bsp_led_clear(void) {}

/* ── 电池 ──────────────────────────────────────────────────
 * 分压比是 [DOC]（沿用 0.85 的 x3.0，本板未标定）。bsp_battery_adc_mv()
 * 单独暴露 ADC 原始读数，供自检打印 —— 只看换算后的值无法区分
 * 「电池真是这个电压」和「分压比猜错了」。
 */
uint32_t bsp_battery_adc_mv(void)
{
    analogSetPinAttenuation(BSP_PIN_BAT_ADC, ADC_11db);
    uint32_t sum = 0;
    for (int i = 0; i < 16; i++) sum += analogReadMilliVolts(BSP_PIN_BAT_ADC);
    return sum / 16;
}

uint32_t bsp_battery_mv(void)
{
    return (uint32_t)(bsp_battery_adc_mv() * BSP_BAT_ADC_RATIO);
}

int bsp_battery_level(void)
{
    static float last_v     = 0.0f;
    static int   last_level = 0;

    const float v = bsp_battery_mv() / 1000.0f;

    // 0.1V 迟滞：电压没明显变化就不重算档位，避免边界抖动
    if (fabsf(v - last_v) < 0.1f) return last_level;
    last_v = v;

    if      (v < 3.52f) last_level = 1;
    else if (v < 3.64f) last_level = 20;
    else if (v < 3.76f) last_level = 40;
    else if (v < 3.88f) last_level = 60;
    else if (v < 4.00f) last_level = 80;
    else                last_level = 100;

    return last_level;
}

bool bsp_charge_raw(void) { return digitalRead(BSP_PIN_CHARGE_STAT) == LOW; }

const char* bsp_version_string(void)
{
    return BSP_VERSION_STRING;
}
