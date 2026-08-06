#pragma once

#define BSP_BOARD_ID            "touch_lcd_154"
#define BSP_BOARD_NAME          "Waveshare ESP32-S3-Touch-LCD-1.54"
// v0.3.0 实机自检确认：Flash 16.0MB、PSRAM 8.0MB，与 wiki 一致。
// v0.1.0 此处写的 "ESP32-S3-PICO-1-N8R8"（8MB Flash）无来源且与实机不符，已撤回。
#define BSP_BOARD_MODULE        "ESP32-S3R8 (16MB Flash / 8MB PSRAM)"

#define BSP_BOARD_VER_MAJOR     0
#define BSP_BOARD_VER_MINOR     8
#define BSP_BOARD_VER_PATCH     0

#define BSP_BOARD_API_MAJOR     1
#define BSP_BOARD_MATURITY      "draft"

#define BSP_HAS_DISPLAY         1
#define BSP_HAS_BACKLIGHT       1
#define BSP_UI_REALTIME         1
// 维持 0。v0.4.0 已确认 0x15 上有触摸芯片，但能力宏置 1 的含义是
// 「有此外设**且 bsp_* 接口已实现**」（VERSIONING.md §2.1），而 bsp.h 里
// 至今没有任何触摸接口。写完驱动再改回 1，那是 MINOR ①。见 SOURCES.md §4.5。
#define BSP_HAS_TOUCH           0
#define BSP_HAS_AUDIO_OUT       0
#define BSP_HAS_AUDIO_IN        0
#define BSP_HAS_RGB_LED         0
#define BSP_HAS_SDCARD          0
// v0.8.0 由 0 置 1：官方表给出 IO1/2/3，且 bsp_battery_mv/level/charge_raw
// 与 bsp_power_off 均已实现。draft 阶段能力宏只要求「有外设+接口已实现」，
// 实机验证是 verified 的准入条件（VERSIONING.md §4），本板尚未满足。
#define BSP_HAS_BATTERY         1
#define BSP_HAS_PWR_LATCH       1
#define BSP_HAS_WIFI            1
