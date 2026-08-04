/**
 * bsp_selftest.h — 板级自检
 *
 * 目的：把"这个引脚/这个外设到底通不通"一次性问清楚，避免每个新项目
 *      都重新踩一遍基础坑。结果同时输出到串口和屏幕。
 *
 * 用法：
 *     bsp_board_init();
 *     bsp_display_init();
 *     bsp_selftest();            // 自动项
 *     bsp_selftest_buttons();    // 交互项：按提示逐个按键
 */
#pragma once

#include <Arduino.h>

/** 跑一遍全部自动检测项（PSRAM/Flash/I2C/SD/WiFi/电池），结果打印到串口+屏幕。 */
void bsp_selftest(void);

/** 交互式按键测试：屏幕提示按 BOOT/KEY/PWR，全部按到即通过。 */
void bsp_selftest_buttons(void);
