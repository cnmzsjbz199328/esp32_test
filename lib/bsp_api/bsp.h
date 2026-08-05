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
bool        bsp_button_pressed(bsp_btn_t b);  /* 本板没有该键时恒返回 false */
const char* bsp_button_name(bsp_btn_t b);     /* 返回丝印名；没有该键返回 NULL */

/* ── UI抽象层（共享层自检汇报使用，板级做具体实现） ───────── */
void     bsp_ui_init(void);
void     bsp_ui_clear(void);
void     bsp_ui_printf(const char* fmt, ...);              /* 追加一行，自动滚动 */
void     bsp_ui_status(int line, const char* fmt, ...);    /* 定位行覆盖写 */
void     bsp_ui_bar(int slot, uint16_t value, uint16_t max);
void     bsp_ui_flush(void);       /* 墨水屏在此真正刷屏；LCD 上是空实现 */
uint16_t bsp_ui_cols(void);
uint16_t bsp_ui_rows(void);

#ifdef __cplusplus
}
#endif
