/**
 * bsp_board.h — 板级基础设施：电源锁存、背光、按键、电池
 *
 * ⚠️ bsp_board_init() 必须是 setup() 的第一句：
 *    它负责拉高电源锁存 GPIO2，晚了会在电池供电时直接断电。
 */
#pragma once

#include <Arduino.h>
#include "bsp_pins.h"

/** 电源锁存 + 背光引脚 + 按键上拉。setup() 第一句就调它。 */
void bsp_board_init(void);

/** 主动关机（拉低锁存）。仅电池供电时有效，插着 USB 不会断电。 */
void bsp_power_off(void);

/** 背光开关。 */
void bsp_backlight(bool on);

/** 背光亮度 0~255（LEDC PWM）。调用后 bsp_backlight() 仍可整体开关。 */
void bsp_backlight_brightness(uint8_t level);

/** 按键是否按下（低电平有效，已做上拉）。pin 用 BSP_BTN_* 。 */
bool bsp_button_pressed(uint8_t pin);

/**
 * 电池电压（毫伏）。已乘 BSP_BAT_ADC_RATIO（=3.0，官方 BSP 确认值）。
 * 未接电池时读到的是悬空/残留电平，数值无意义。
 */
uint32_t bsp_battery_mv(void);

/**
 * 电量百分比 0~100。分档曲线取自官方 bsp_power_manager.c：
 * <3.52V=1, <3.64=20, <3.76=40, <3.88=60, <4.00=80, 否则 100。
 * 内部带 0.1V 迟滞，避免读数在档位边界反复跳。
 */
int bsp_battery_level(void);

/**
 * 是否正在充电（BSP_CHARGE_STAT 低电平）。
 * 与官方一致：电量已满(100%)时即使引脚为低也返回 false。
 */
bool bsp_is_charging(void);
