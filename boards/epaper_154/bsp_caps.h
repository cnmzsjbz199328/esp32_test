#pragma once

#define BSP_BOARD_ID            "epaper_154"
#define BSP_BOARD_NAME          "Waveshare ESP32-S3-ePaper-1.54"
#define BSP_BOARD_MODULE        "ESP32-S3-PICO-1-N8R8"

#define BSP_BOARD_VER_MAJOR     0
#define BSP_BOARD_VER_MINOR     7
#define BSP_BOARD_VER_PATCH     10

#define BSP_BOARD_API_MAJOR     1
#define BSP_BOARD_MATURITY      "draft"

#define BSP_HAS_DISPLAY         1
#define BSP_HAS_EPD_VISIBLE_SMOKE_TEST 1
#define BSP_HAS_BACKLIGHT       0
#define BSP_UI_REALTIME         0
#define BSP_HAS_TOUCH           1
#define BSP_HAS_AUDIO_OUT       1
#define BSP_HAS_AUDIO_IN        1
#define BSP_HAS_RGB_LED         0
#define BSP_HAS_SDCARD          1
#define BSP_HAS_BATTERY         1
#define BSP_HAS_PWR_LATCH       0
#define BSP_HAS_WIFI            1

#define BSP_EPAPER_INTERACTIVE_TEST_APP 1

// BLE v0.4 Capabilities (Discrete Page-Flip, No IMU, No Brightness)
#define BSP_CAP_INPUT_REMOTE_KEY  1
#define BSP_CAP_INPUT_REMOTE_TEXT 1
#define BSP_CAP_CONFIG_WIFI       1
#define BSP_CAP_UI_NAV            1
#define BSP_CAP_APP_DEMO          1

