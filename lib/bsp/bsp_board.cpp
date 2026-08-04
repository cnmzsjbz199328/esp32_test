#include "bsp_board.h"

// 背光 PWM
static const uint8_t  BL_LEDC_CH   = 0;
static const uint32_t BL_LEDC_FREQ = 5000;
static const uint8_t  BL_LEDC_BITS = 8;

static uint8_t s_bl_level = 255;   // 记住亮度，便于 bsp_backlight() 开关后恢复

void bsp_board_init(void)
{
    // 1. 电源锁存 —— 必须最先执行
    pinMode(BSP_PWR_LATCH, OUTPUT);
    digitalWrite(BSP_PWR_LATCH, HIGH);

    // 2. 背光（PWM，默认关闭，由 bsp_display_init 打开）
    ledcSetup(BL_LEDC_CH, BL_LEDC_FREQ, BL_LEDC_BITS);
    ledcAttachPin(BSP_LCD_BL, BL_LEDC_CH);
    ledcWrite(BL_LEDC_CH, 0);

    // 3. 按键
    pinMode(BSP_BTN_BOOT, INPUT_PULLUP);
    pinMode(BSP_BTN_PWR,  INPUT_PULLUP);
    pinMode(BSP_BTN_KEY,  INPUT_PULLUP);

    // 4. 充电状态
    pinMode(BSP_CHARGE_STAT, INPUT_PULLUP);
}

void bsp_power_off(void)
{
    digitalWrite(BSP_PWR_LATCH, LOW);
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

bool bsp_button_pressed(uint8_t pin)
{
    return digitalRead(pin) == LOW;
}

uint32_t bsp_battery_mv(void)
{
    uint32_t sum = 0;
    for (int i = 0; i < 16; i++) {
        sum += analogReadMilliVolts(BSP_BAT_ADC);
    }
    return (uint32_t)((sum / 16.0f) * BSP_BAT_ADC_RATIO);
}

bool bsp_is_charging(void)
{
    return digitalRead(BSP_CHARGE_STAT) == LOW;
}
