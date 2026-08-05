#pragma once

#define BSP_BOARD_ID            "touch_lcd_154"
#define BSP_BOARD_NAME          "Waveshare ESP32-S3-Touch-LCD-1.54"
// v0.3.0 实机自检确认：Flash 16.0MB、PSRAM 8.0MB，与 wiki 一致。
// v0.1.0 此处写的 "ESP32-S3-PICO-1-N8R8"（8MB Flash）无来源且与实机不符，已撤回。
#define BSP_BOARD_MODULE        "ESP32-S3R8 (16MB Flash / 8MB PSRAM)"

#define BSP_BOARD_VER_MAJOR     0
#define BSP_BOARD_VER_MINOR     3
#define BSP_BOARD_VER_PATCH     0

#define BSP_BOARD_API_MAJOR     1
#define BSP_BOARD_MATURITY      "draft"

#define BSP_HAS_DISPLAY         1
#define BSP_HAS_BACKLIGHT       1
#define BSP_UI_REALTIME         1
// v0.3.0 由 1 降为 0：能力宏置 1 的含义是「有此外设**且 bsp_* 接口已实现**」
// （VERSIONING.md §2.1）。触摸接口一行没写，且 I2C 扫描未找到 CST816，
// 置 1 属于无凭据的能力声明。取证并实现驱动后再改回。见 SOURCES.md §4.5。
#define BSP_HAS_TOUCH           0
#define BSP_HAS_AUDIO_OUT       0
#define BSP_HAS_AUDIO_IN        0
#define BSP_HAS_RGB_LED         0
#define BSP_HAS_SDCARD          0
#define BSP_HAS_BATTERY         0
#define BSP_HAS_PWR_LATCH       0
#define BSP_HAS_WIFI            1
