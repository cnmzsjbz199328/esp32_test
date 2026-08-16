#pragma once

#define BSP_BOARD_ID            "amoled_206"
#define BSP_BOARD_NAME          "Waveshare ESP32-S3-Touch-AMOLED-2.06"
#define BSP_BOARD_MODULE        "ESP32-S3R8"

#define BSP_BOARD_VER_MAJOR     0
#define BSP_BOARD_VER_MINOR     18
#define BSP_BOARD_VER_PATCH     5

#define BSP_BOARD_API_MAJOR     1
#define BSP_BOARD_MATURITY      "draft"

#define BSP_HAS_DISPLAY         1
#define BSP_HAS_BACKLIGHT       0
#define BSP_DISPLAY_BOOT_CALIBRATION 1
#define BSP_UI_REALTIME         1
// v0.6.0：补入 FT3168 最小 bsp_touch_* 轮询接口后置 1；v0.7.0 实机确认坐标跟手与 TP_INT。
#define BSP_HAS_TOUCH           1
// v0.13.0 置 1（接口已实现）；v0.14.0 实机确认放音听得见、拾音 peak 随声音变化。
#define BSP_HAS_AUDIO_OUT       1
#define BSP_HAS_AUDIO_IN        1
#define BSP_HAS_RGB_LED         0
#define BSP_HAS_SDCARD          1
#define BSP_HAS_BATTERY         0
#define BSP_HAS_PWR_LATCH       0
#define BSP_HAS_WIFI            1
#define BSP_HAS_IMU             1
#define BSP_UI_STATUS_LINE      12
// Renamed from BSP_AMOLED_INTERACTIVE_TESTS in v0.18.5: src/main.cpp is
// shared code compiled for every board, so the enabling macro's name being
// AMOLED-specific was misleading once lcd_085 needed the same launcher
// switch. Pure rename, zero behavior change for this board.
#define BSP_INTERACTIVE_LAUNCHER 1

// BLE v0.4 Capabilities
#define BSP_CAP_INPUT_REMOTE_KEY  1
#define BSP_CAP_INPUT_REMOTE_IMU  1
#define BSP_CAP_INPUT_REMOTE_TEXT 1
#define BSP_CAP_CONFIG_WIFI       1
#define BSP_CAP_CONFIG_VOLUME     1
#define BSP_CAP_UI_NAV            1
#define BSP_CAP_APP_DEMO          1

