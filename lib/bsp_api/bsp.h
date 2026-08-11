#pragma once

#include <stdint.h>
#include <stdbool.h>
#include <stdarg.h>

#include "bsp_types.h"
#include "bsp_version.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ── 板级基础与电源 ───────────────────────────────────────── */
void        bsp_board_init(void);
void        bsp_power_off(void);
void        bsp_audio_set_volume(uint8_t volume);
void        bsp_display_set_brightness(uint8_t brightness);
bool        bsp_button_pressed(bsp_btn_t b);  /* 本板没有该键时恒返回 false */

const char* bsp_button_name(bsp_btn_t b);     /* 返回丝印名；没有该键返回 NULL */

/* ── 自检汇报（实现在 lib/bsp_core/selftest.cpp，板级共用） ──
 * 所有自检项必须走 bsp_selftest_report()，不要直接 bsp_ui_printf 打 [PASS] ——
 * 否则计数器统计不到，串口日志末尾的 "N PASS / M WARN / K FAIL" 就会失真，
 * 而那一行正是 EVALUATION.md B2 的判读依据。
 */
void bsp_selftest_begin(void);
void bsp_selftest_report(bsp_selftest_result_t r, const char* name, const char* fmt, ...);
void bsp_selftest_summary(void);   /* 打印汇总行 */
int  bsp_selftest_count(bsp_selftest_result_t r);

/* 板级专属自检项，由各板 selftest.cpp 实现 */
void bsp_selftest_board_specific(void);

/* ── UI抽象层（共享层自检汇报使用，板级做具体实现） ───────── */
void     bsp_ui_init(void);
void     bsp_ui_clear(void);
void     bsp_ui_printf(const char* fmt, ...);              /* 追加一行，自动滚动 */
void     bsp_ui_status(int line, const char* fmt, ...);    /* 定位行覆盖写 */
void     bsp_ui_bar(int slot, uint16_t value, uint16_t max);
void     bsp_ui_flush(void);       /* 墨水屏在此真正刷屏；LCD 上是空实现 */
uint16_t bsp_ui_cols(void);
uint16_t bsp_ui_rows(void);

/* Optional RGB LED surface. Calls are guarded by BSP_HAS_RGB_LED. */
void     bsp_led_init(uint8_t brightness);
void     bsp_led_brightness(uint8_t brightness);
void     bsp_led_set(uint8_t index, uint8_t r, uint8_t g, uint8_t b);
void     bsp_led_all(uint8_t r, uint8_t g, uint8_t b);
void     bsp_led_clear(void);
void     bsp_led_rainbow_step(void);
void     bsp_led_selftest_sweep(void);

#ifdef __cplusplus
}
#endif
