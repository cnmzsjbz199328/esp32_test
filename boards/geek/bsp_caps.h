#pragma once

#define BSP_BOARD_ID            "geek"
#define BSP_BOARD_NAME          "Waveshare ESP32-S3-GEEK"
#define BSP_BOARD_MODULE        "ESP32-S3-PICO-1-N8R8"

#define BSP_BOARD_VER_MAJOR     0
#define BSP_BOARD_VER_MINOR     7
#define BSP_BOARD_VER_PATCH     1

#define BSP_BOARD_API_MAJOR     1
#define BSP_BOARD_MATURITY      "draft"

#define BSP_HAS_DISPLAY         1
// v0.3.0 由 1 降为 0。原理图与示例都证实板载 LCD_BL(GPIO7) 与 TF 卡座确实存在，
// 引脚也都是 [REF] —— 但 board.cpp 整片是空桩，一个 bsp_backlight* / bsp_sd_* 都没有。
// 能力宏 =1 的含义是「有此外设**且** bsp_* 接口已实现」（VERSIONING.md §2.1）：
// **有外设不等于有支持**，取证到位也不等于有支持（SOURCE_HARVESTING.md §4.7）。
// 同 amoled_206 v0.3.0 的 BSP_HAS_TOUCH。驱动写出来时再各自升回 1（MINOR ①）。
#define BSP_HAS_BACKLIGHT       0
#define BSP_UI_REALTIME         1
#define BSP_HAS_TOUCH           0
#define BSP_HAS_AUDIO_OUT       0
#define BSP_HAS_AUDIO_IN        0
#define BSP_HAS_RGB_LED         0
#define BSP_HAS_SDCARD          0
#define BSP_HAS_BATTERY         0
#define BSP_HAS_PWR_LATCH       0
#define BSP_HAS_WIFI            1

// BLE v0.4 Capabilities (Display & WiFi Base, No Volume, No Brightness, No IMU)
#define BSP_CAP_INPUT_REMOTE_KEY  1
#define BSP_CAP_INPUT_REMOTE_TEXT 1
#define BSP_CAP_CONFIG_WIFI       1
#define BSP_CAP_UI_NAV            1
#define BSP_CAP_APP_DEMO          1

// Settings screen + BLE remote control (docs/BLE_INPUT_AND_UI_ROADMAP.md
// Phase 5, deliberately scoped down -- see boards/geek/interactive_test.cpp's
// file header). Same shared src/main.cpp switch amoled_206/lcd_085/
// epaper_154/touch_lcd_154 use, and the same trap applies here: this board's
// bsp_button_monitor() is the ONLY place that services the serial-driven
// visible-boundary probe suite (board.cpp's geek_probe_poll()) and the
// existing BOOT->calibration-pattern trigger. bsp_interactive_test_active()
// being permanently true would make src/main.cpp's loop() return before ever
// reaching bsp_button_monitor() -- same failure class the PWR-power-off fix
// addressed, but worse here since it would silently kill this board's only
// hardware-verification tool. Fixed by having interactive_test.cpp's own
// bsp_interactive_test_step() call bsp_button_monitor() itself, every tick,
// unconditionally -- see that file.
#define BSP_INTERACTIVE_LAUNCHER 1

