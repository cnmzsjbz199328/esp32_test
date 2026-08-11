#pragma once

/* ── 板级身份与版本 ──────────────────────────────────
 * 版本语义见 docs/VERSIONING.md §3；改动前先读那一节。
 * 每次改这里，同步更新 boards/lcd_085/CHANGELOG.md 并打 tag。
 */
#define BSP_BOARD_ID            "lcd_085"
#define BSP_BOARD_NAME          "Waveshare ESP32-S3-LCD-0.85"
#define BSP_BOARD_MODULE        "ESP32-S3-PICO-1-N8R8"

/* v0.9.0 降级自 v1.0.0/verified 的理由（重构后代码未经实机回归）已在 v0.11.0
 * 消解：11 PASS / 0 WARN / 0 FAIL，见 baseline/selftest_lcd_085.log。
 * 仍停在 draft 的原因换成了另一条 —— BSP_HAS_PWR_LATCH=1 但电池供电下的
 * 断电从未实测（VERSIONING.md §4 verified 准入条件①）。见 CHANGELOG.md [0.11.0]。*/
#define BSP_BOARD_VER_MAJOR     0
#define BSP_BOARD_VER_MINOR     11
#define BSP_BOARD_VER_PATCH     1

/* 本板实现的契约主版本，与 BSP_API_VERSION_MAJOR 不符会编译失败 */
#define BSP_BOARD_API_MAJOR     1

/* 成熟度，取值见 VERSIONING.md §4：draft / verified / stable */
#define BSP_BOARD_MATURITY      "draft"

/* ── 能力声明 ────────────────────────────────────────
 * 置 1 表示「本板有此外设，且 bsp_* 接口已实现」。
 * 对 verified 及以上成熟度，置 1 还意味着该外设已实机验证通过。
 */
#define BSP_HAS_DISPLAY         1
#define BSP_HAS_BACKLIGHT       1
#define BSP_UI_REALTIME         1
#define BSP_HAS_TOUCH           0
#define BSP_HAS_AUDIO_OUT       1
#define BSP_HAS_AUDIO_IN        1
#define BSP_HAS_RGB_LED         1
#define BSP_HAS_SDCARD          1
#define BSP_HAS_BATTERY         1
#define BSP_HAS_PWR_LATCH       1
#define BSP_HAS_WIFI            1

// BLE v0.4 Capabilities (No IMU capability advertised)
#define BSP_CAP_INPUT_REMOTE_KEY  1
#define BSP_CAP_INPUT_REMOTE_TEXT 1
#define BSP_CAP_CONFIG_WIFI       1
#define BSP_CAP_CONFIG_VOLUME     1
#define BSP_CAP_CONFIG_BRIGHTNESS 1
#define BSP_CAP_UI_NAV            1
#define BSP_CAP_APP_DEMO          1

