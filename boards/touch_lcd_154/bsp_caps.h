#pragma once

#define BSP_BOARD_ID            "touch_lcd_154"
#define BSP_BOARD_NAME          "Waveshare ESP32-S3-Touch-LCD-1.54"
// v0.3.0 实机自检确认：Flash 16.0MB、PSRAM 8.0MB，与 wiki 一致。
// v0.1.0 此处写的 "ESP32-S3-PICO-1-N8R8"（8MB Flash）无来源且与实机不符，已撤回。
#define BSP_BOARD_MODULE        "ESP32-S3R8 (16MB Flash / 8MB PSRAM)"

#define BSP_BOARD_VER_MAJOR     0
#define BSP_BOARD_VER_MINOR     14
#define BSP_BOARD_VER_PATCH     0

#define BSP_BOARD_API_MAJOR     1
#define BSP_BOARD_MATURITY      "draft"

#define BSP_HAS_DISPLAY         1
#define BSP_HAS_BACKLIGHT       1
#define BSP_UI_REALTIME         1
// v0.14.0 由 0 置 1：touch.cpp 实现了 bsp_touch_init/ready/read/chip_ids/
// int_pulse_test 五个接口，「有此外设**且 bsp_* 接口已实现**」两个条件都满足
// （VERSIONING.md §2.1）。这正是 v0.4.0 起 SOURCES.md §4.5 预告的那次 MINOR ①。
// ⚠️ 置 1 只声称「能用」，不声称「验过」。ChipID@0xA7 仍**没有期望值可判**
//    （寄存器声明书没印），所以自检 Touch 项恒为 WARN —— 与 ES7210/QMI8658 同类。
#define BSP_HAS_TOUCH           1
// v0.9.0 由 0 置 1：audio.cpp / mic.cpp / sdcard.cpp 三套接口已实现。
// 与 BSP_HAS_BATTERY 同一个判据 —— draft 阶段只要求「有外设 + 接口已实现」。
// v0.13.0 实机验证全部通过：**能出声**（听见 1kHz）、**能录音**（电平条随说话起伏）、
//    **能读卡**（6 次冷启动全部 SDHC 29818MB rwOK）。IO7~IO18 十二根线已全部转 [OK]。
//    录音是单独验的 —— 放音那五根线一点都证不到 DIN，两组线不同判据也必须不同。
#define BSP_HAS_AUDIO_OUT       1
#define BSP_HAS_AUDIO_IN        1
#define BSP_HAS_RGB_LED         0
#define BSP_HAS_SDCARD          1
// v0.8.0 由 0 置 1：官方表给出 IO1/2/3，且 bsp_battery_mv/level/charge_raw
// 与 bsp_power_off 均已实现。draft 阶段能力宏只要求「有外设+接口已实现」，
// 实机验证是 verified 的准入条件（VERSIONING.md §4），本板尚未满足。
// v0.13.0：BAT_EN(IO2) 锁存实机证实（拔掉 USB 板子继续跑），BAT_ADC(IO1) 转 [OK]。
// ⚠️ 但 BSP_HAS_BATTERY 仍挡着 verified：BSP_BAT_ADC_RATIO 还是 [REF]（缺万用表）、
//    BSP_PIN_CHARGE_STAT(IO3) 还是 [DOC]（满电时恒报 chg1，无法证伪）。
//    这是本板距离 v1.0.0/verified 的**唯一**缺口，见 hardware_config.md 表下那段。
#define BSP_HAS_BATTERY         1
#define BSP_HAS_PWR_LATCH       1
#define BSP_HAS_WIFI            1
