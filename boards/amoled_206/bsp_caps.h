#pragma once

#define BSP_BOARD_ID            "amoled_206"
#define BSP_BOARD_NAME          "Waveshare ESP32-S3-Touch-AMOLED-2.06"
#define BSP_BOARD_MODULE        "ESP32-S3R8"

#define BSP_BOARD_VER_MAJOR     0
#define BSP_BOARD_VER_MINOR     5
#define BSP_BOARD_VER_PATCH     0

#define BSP_BOARD_API_MAJOR     1
#define BSP_BOARD_MATURITY      "draft"

#define BSP_HAS_DISPLAY         1
#define BSP_HAS_BACKLIGHT       0
#define BSP_DISPLAY_BOOT_CALIBRATION 0
#define BSP_UI_REALTIME         1
// v0.3.0 由 1 降为 0。v0.2.0 已取证触摸控制器为 FT3168 (I2C 0x38, SDA15/SCL14/INT38/RST9)，
// 但能力宏 =1 的含义是「有此外设**且 bsp_* 接口已实现**」（VERSIONING.md §2.1），
// 而本板目录下只有 board.cpp，没有任何 bsp_touch_* 实现。
// 同 touch_lcd_154：实机确认 0x15 上有芯片，能力宏照样是 0。**有外设不等于有支持。**
#define BSP_HAS_TOUCH           0
#define BSP_HAS_AUDIO_OUT       0
#define BSP_HAS_AUDIO_IN        0
#define BSP_HAS_RGB_LED         0
#define BSP_HAS_SDCARD          0
#define BSP_HAS_BATTERY         0
#define BSP_HAS_PWR_LATCH       0
#define BSP_HAS_WIFI            1
