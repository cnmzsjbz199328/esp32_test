#include <Arduino.h>
#include <WiFi.h>
#include <stdarg.h>
#include "bsp.h"

/* ===========================================================================
 * 自检汇报与计数
 *
 * 计数器放共享层而不是板级：串口日志末尾那行 "N PASS / M WARN / K FAIL"
 * 是回归比对的锚点（EVALUATION.md B2），每块板都要，且与硬件无关。
 * 重构期间这套计数整体丢失过，导致「11 PASS」这类声明无从核对。
 * ======================================================================== */

static int s_pass = 0;
static int s_warn = 0;
static int s_fail = 0;

void bsp_selftest_begin(void)
{
    s_pass = s_warn = s_fail = 0;
}

void bsp_selftest_report(bsp_selftest_result_t r, const char* name, const char* fmt, ...)
{
    const char* tag;
    switch (r) {
        case BSP_SELFTEST_PASS: tag = "PASS"; s_pass++; break;
        case BSP_SELFTEST_WARN: tag = "WARN"; s_warn++; break;
        default:                tag = "FAIL"; s_fail++; break;
    }

    char detail[96];
    va_list args;
    va_start(args, fmt);
    vsnprintf(detail, sizeof(detail), fmt, args);
    va_end(args);

    bsp_ui_printf("[%s] %-6s %s\n", tag, name, detail);
}

int bsp_selftest_count(bsp_selftest_result_t r)
{
    switch (r) {
        case BSP_SELFTEST_PASS: return s_pass;
        case BSP_SELFTEST_WARN: return s_warn;
        default:                return s_fail;
    }
}

void bsp_selftest_summary(void)
{
    bsp_ui_printf("%d PASS / %d WARN / %d FAIL\n", s_pass, s_warn, s_fail);
}

/* ===========================================================================
 * 与板级引脚无关的通用检测项
 * ======================================================================== */

void test_psram(void)
{
    const size_t sz = ESP.getPsramSize();
    if (sz >= 7u * 1024 * 1024) {
        bsp_selftest_report(BSP_SELFTEST_PASS, "PSRAM", "%u B (%.1fMB)",
                            (unsigned)sz, sz / 1048576.0);
    } else if (sz > 0) {
        bsp_selftest_report(BSP_SELFTEST_WARN, "PSRAM", "%u B", (unsigned)sz);
    } else {
        bsp_selftest_report(BSP_SELFTEST_FAIL, "PSRAM", "0 B");
    }
}

void test_flash(void)
{
    const uint32_t sz = ESP.getFlashChipSize();
    bsp_selftest_report(sz >= 8u * 1024 * 1024 ? BSP_SELFTEST_PASS : BSP_SELFTEST_WARN,
                        "Flash", "%.1fMB", sz / 1048576.0);
}

void test_wifi(void)
{
    WiFi.mode(WIFI_STA);
    WiFi.disconnect();
    const int n = WiFi.scanNetworks();
    if (n > 0) {
        bsp_selftest_report(BSP_SELFTEST_PASS, "WiFi", "%d APs, RSSI %d", n, WiFi.RSSI(0));
    } else {
        bsp_selftest_report(BSP_SELFTEST_WARN, "WiFi", "scan empty");
    }
    WiFi.scanDelete();
    WiFi.mode(WIFI_OFF);
}
