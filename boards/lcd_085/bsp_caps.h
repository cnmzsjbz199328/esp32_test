#pragma once

/* ── 板级身份与版本 ──────────────────────────────────
 * 版本语义见 docs/VERSIONING.md §3；改动前先读那一节。
 * 每次改这里，同步更新 boards/lcd_085/CHANGELOG.md 并打 tag。
 */
#define BSP_BOARD_ID            "lcd_085"
#define BSP_BOARD_NAME          "Waveshare ESP32-S3-LCD-0.85"
#define BSP_BOARD_MODULE        "ESP32-S3-PICO-1-N8R8"

/* 降级自 v1.0.0/verified：引脚参数未变，但重构后的代码未经实机回归。
 * 见 CHANGELOG.md [0.9.0] 与 VERSIONING.md §4（draft 对应 v0.x.y）。*/
#define BSP_BOARD_VER_MAJOR     0
#define BSP_BOARD_VER_MINOR     10
#define BSP_BOARD_VER_PATCH     0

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
