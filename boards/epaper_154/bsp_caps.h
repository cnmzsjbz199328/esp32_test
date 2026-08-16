#pragma once

#define BSP_BOARD_ID            "epaper_154"
#define BSP_BOARD_NAME          "Waveshare ESP32-S3-ePaper-1.54"
#define BSP_BOARD_MODULE        "ESP32-S3-PICO-1-N8R8"

#define BSP_BOARD_VER_MAJOR     0
#define BSP_BOARD_VER_MINOR     9
#define BSP_BOARD_VER_PATCH     0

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

// v0.8.0: 由 1 降为 0。该应用是 setup() 里的 while(true)，只在触摸翻页等待
// 时服务 ecp_ble_loop()，每页刷新期间（两次全刷，各约 1.755s）BLE 完全不被
// 服务，导致 BLE 协议回归测试间歇性超时（见 baseline/BLE_PROTOCOL_V0_4_EPAPER_154_REGRESSION_20260815.md）。
// 关闭后走与其它板一致的常驻 loop()：自检只跑一次，BLE 全程可用。
// 代码本身保留，需要时可临时置回 1 做人工目视自检。
#define BSP_EPAPER_INTERACTIVE_TEST_APP 0

// src/main.cpp 里 BSP_DISPLAY_BOOT_CALIBRATION 未定义时默认值是 1（给了
// amoled_206 那种正常做法）；这块板此前一直靠 BSP_EPAPER_INTERACTIVE_TEST_APP=1
// 把 main.cpp:93 的整段 #if 短路掉，从没显式表过态。关掉交互 app 后这条默认值
// 露出来了：epd_visible_smoke_test() 会在每次开机时跑一遍，里面有 15 秒触摸
// 等待窗口（ui.cpp epd_wait_right_touch）+ delay(3000)，BLE 因此还是要等
// 快 18 秒才起来。同 amoled_206（bsp_caps.h:16 的注释）一样的理由：正常开机
// 不该停在人工目视诊断图案上，显式关掉。
#define BSP_DISPLAY_BOOT_CALIBRATION 0

// BLE v0.4 Capabilities (Discrete Page-Flip, No IMU, No Brightness)
#define BSP_CAP_INPUT_REMOTE_KEY  1
#define BSP_CAP_INPUT_REMOTE_TEXT 1
#define BSP_CAP_CONFIG_WIFI       1
#define BSP_CAP_UI_NAV            1
#define BSP_CAP_APP_DEMO          1

// Settings screen + BLE remote control (docs/BLE_INPUT_AND_UI_ROADMAP.md
// Phase 4), same shared src/main.cpp switch amoled_206/lcd_085 use. Unlike
// those boards, this one has BSP_UI_REALTIME=0, so src/main.cpp calls the
// bsp_interactive_test_* hooks from a spot outside the BSP_UI_REALTIME guard
// -- see that file's loop() comment. boards/epaper_154/interactive_test.cpp
// is written to only ever call bsp_ui_flush() (a ~1.7-3.5s blocking full
// panel refresh) in direct response to a state change, never on a timer --
// the watchdog-starvation history that got BSP_EPAPER_INTERACTIVE_TEST_APP
// disabled below is exactly the failure mode this must not repeat.
#define BSP_INTERACTIVE_LAUNCHER 1

