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

/**
 * 实时按键监视器 —— 在 loop() 里反复调用（内部自带节流，可直接每轮调）。
 *
 * 屏幕常驻显示 BOOT / KEY / PWR 三个键：按住时方块变亮绿、松开变暗，
 * 右侧 "*" 表示这个键自开机以来被按到过。随时按随时有反馈，不限时间窗口。
 * 状态变化时同步打印到串口。
 */
void bsp_button_monitor(void);

/**
 * 麦克风电平条 —— 在 loop() 里反复调用（自带节流）。
 * 屏幕底部画一条电平柱：安静时几乎不动，对着麦克风说话应明显冲高。
 * 这是验证 ES7210 录音通路的唯一可靠办法（初始化成功不代表真收到声音）。
 */
void bsp_mic_meter(void);
