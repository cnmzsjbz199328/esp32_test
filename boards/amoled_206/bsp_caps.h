#pragma once

#define BSP_BOARD_ID            "amoled_206"
#define BSP_BOARD_NAME          "Waveshare ESP32-S3-Touch-AMOLED-2.06"
#define BSP_BOARD_MODULE        "ESP32-S3R8"

#define BSP_BOARD_VER_MAJOR     0
#define BSP_BOARD_VER_MINOR     6
#define BSP_BOARD_VER_PATCH     0

#define BSP_BOARD_API_MAJOR     1
#define BSP_BOARD_MATURITY      "draft"

#define BSP_HAS_DISPLAY         1
#define BSP_HAS_BACKLIGHT       0
#define BSP_DISPLAY_BOOT_CALIBRATION 0
#define BSP_UI_REALTIME         1
// v0.6.0：补入 FT3168 最小 bsp_touch_* 轮询接口后置 1。坐标方向仍需实机手指判读。
#define BSP_HAS_TOUCH           1
#define BSP_HAS_AUDIO_OUT       0
#define BSP_HAS_AUDIO_IN        0
#define BSP_HAS_RGB_LED         0
#define BSP_HAS_SDCARD          0
#define BSP_HAS_BATTERY         0
#define BSP_HAS_PWR_LATCH       0
#define BSP_HAS_WIFI            1
#define BSP_UI_STATUS_LINE      12
