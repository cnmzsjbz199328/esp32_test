#include <Arduino.h>
#include "bsp.h"
#include "bsp_pins.h"
#include "audio.h"
#include <math.h>

// 背光 PWM
static const uint8_t  BL_LEDC_CH   = 0;
static const uint32_t BL_LEDC_FREQ = 5000;
static const uint8_t  BL_LEDC_BITS = 8;

static uint8_t s_bl_level = 255;   // 记住亮度，便于 bsp_backlight() 开关后恢复

void bsp_board_init(void)
{
    // 1. 电源锁存 —— 必须最先执行
    pinMode(BSP_PIN_PWR_LATCH, OUTPUT);
    digitalWrite(BSP_PIN_PWR_LATCH, HIGH);

    // 2. 背光（PWM，默认关闭，由 bsp_display_init 打开）
    ledcSetup(BL_LEDC_CH, BL_LEDC_FREQ, BL_LEDC_BITS);
    ledcAttachPin(BSP_PIN_LCD_BL, BL_LEDC_CH);
    ledcWrite(BL_LEDC_CH, 0);

    // 3. 按键
    pinMode(BSP_PIN_BTN_BOOT, INPUT_PULLUP);
    pinMode(BSP_PIN_BTN_PWR,  INPUT_PULLUP);
    pinMode(BSP_PIN_BTN_KEY,  INPUT_PULLUP);

    // 4. 充电状态
    pinMode(BSP_PIN_CHARGE_STAT, INPUT_PULLUP);
}

void bsp_power_off(void)
{
    digitalWrite(BSP_PIN_PWR_LATCH, LOW);
}

void bsp_backlight(bool on)
{
    ledcWrite(BL_LEDC_CH, on ? s_bl_level : 0);
}

void bsp_backlight_brightness(uint8_t level)
{
    s_bl_level = level;
    ledcWrite(BL_LEDC_CH, level);
}

extern "C" {

void bsp_display_set_brightness(uint8_t brightness)
{
    uint8_t duty = static_cast<uint8_t>((uint32_t)brightness * 255 / 100);
    bsp_backlight_brightness(duty);
}

void bsp_audio_set_volume(uint8_t volume)
{
    ::bsp_audio_set_volume(static_cast<int>(volume));
}

}  // extern "C"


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

bool bsp_charge_raw(void)
{
    return digitalRead(BSP_PIN_CHARGE_STAT) == LOW;
}

uint32_t bsp_battery_mv(void)
{
    // 官方用 ADC_ATTEN_DB_12（Arduino 里即 11db，同一档），量程约 0~3.1V
    analogSetPinAttenuation(BSP_PIN_BAT_ADC, ADC_11db);

    uint32_t sum = 0;
    for (int i = 0; i < 16; i++) {
        sum += analogReadMilliVolts(BSP_PIN_BAT_ADC);
    }
    return (uint32_t)((sum / 16.0f) * BSP_BAT_ADC_RATIO);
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

bool bsp_is_charging(void)
{
    // 与官方逻辑一致：满电时不报"充电中"
    if (bsp_battery_level() == 100) return false;
    return digitalRead(BSP_PIN_CHARGE_STAT) == LOW;
}

const char* bsp_version_string(void)
{
    return BSP_VERSION_STRING;
}
