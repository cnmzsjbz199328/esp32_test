#pragma once

#define BSP_BOARD_ID            "esp32_wroom32_audio"
#define BSP_BOARD_NAME          "ESP32-WROOM-32 Audio Bridge"
#define BSP_BOARD_MODULE        "ESP32-D0WD-V3 (WROOM-32, module silkscreen not yet confirmed)"

#define BSP_BOARD_VER_MAJOR     0
#define BSP_BOARD_VER_MINOR     1
#define BSP_BOARD_VER_PATCH     0

#define BSP_BOARD_API_MAJOR     1
#define BSP_BOARD_MATURITY      "draft"

// No screen. This board's value is Classic Bluetooth (SPP/A2DP Source),
// not yet implemented -- see docs/bringup_log.md for the staged plan.
#define BSP_HAS_DISPLAY         0
#define BSP_UI_REALTIME         0
#define BSP_HAS_TOUCH           0
#define BSP_HAS_AUDIO_OUT       0   // Classic BT A2DP not implemented yet; do not set 1 just because the radio exists
#define BSP_HAS_AUDIO_IN        0
#define BSP_HAS_RGB_LED         0
#define BSP_HAS_SDCARD          0
#define BSP_HAS_BATTERY         0
#define BSP_HAS_PWR_LATCH       0
#define BSP_HAS_WIFI            1   // stock ESP32 WiFi radio, exercised by shared test_wifi()
