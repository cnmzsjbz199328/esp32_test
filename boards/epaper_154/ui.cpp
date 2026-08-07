#include <Arduino.h>
#include <stdarg.h>
#include <string.h>
#include "bsp.h"
#include "bsp_pins.h"

/* 
 * 墨水屏 (ePaper) UI 抽象层实现
 * 墨水屏刷新以秒计，且带有严重闪烁与残影问题。
 * 因此在 UI 抽象层中：
 * 1. 所有 printf / status / bar 操作仅在内存/缓冲区累积。
 * 2. bsp_ui_flush() 是唯一触发真正物理刷屏 (Full/Partial Refresh) 的出口。
 * 3. 针对 BSP_UI_REALTIME=0，跳过任何高频实时绘制逻辑。
 */

static char s_frame_buf[16][32];
static int  s_row_count = 0;

void bsp_ui_init(void)
{
    bsp_ui_clear();
}

void bsp_ui_clear(void)
{
    memset(s_frame_buf, 0, sizeof(s_frame_buf));
    s_row_count = 0;
}

void bsp_ui_printf(const char* fmt, ...)
{
    char buf[128];
    if (s_row_count >= 16) return;

    va_list args;
    va_start(args, fmt);
    vsnprintf(buf, sizeof(buf), fmt, args);
    va_end(args);

    Serial.print(buf);
    snprintf(s_frame_buf[s_row_count], sizeof(s_frame_buf[0]), "%s", buf);
    s_row_count++;
}

void bsp_ui_status(int line, const char* fmt, ...)
{
    if (line < 0 || line >= 16) return;
    va_list args;
    va_start(args, fmt);
    vsnprintf(s_frame_buf[line], sizeof(s_frame_buf[0]), fmt, args);
    va_end(args);
}

void bsp_ui_bar(int slot, uint16_t value, uint16_t max)
{
    // 墨水屏实时 ProgressBar 无效，仅打印数字比例
    bsp_ui_status(10 + slot, "Bar %d: %u/%u", slot, value, max);
}

void bsp_ui_flush(void)
{
    // 在此处调用真实 GxEPD2 / 墨水屏驱动的 display.display(true) 刷屏
    // 实现在刷新完成后再统一输出
}

uint16_t bsp_ui_cols(void) { return 30; }
uint16_t bsp_ui_rows(void) { return 16; }
