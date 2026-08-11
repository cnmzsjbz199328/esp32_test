#include <Arduino.h>
#include <stdarg.h>
#include <string.h>
#include "Arduino_GFX_Library.h"
#include "bsp.h"
#include "bsp_pins.h"

static uint16_t s_ui_line = 0;
static Arduino_DataBus *s_bus = NULL;
static Arduino_GFX *s_gfx = NULL;
static bool s_gfx_ready = false;

static bool amoled_init_gfx(bool verbose);
static void ui_draw_line(uint16_t line, const char* text);
static void ui_print_to_display(const char* text);

static const uint16_t UI_BG       = BLACK;
static const uint16_t UI_FG       = WHITE;
static const uint16_t UI_PASS     = GREEN;
static const uint16_t UI_WARN     = YELLOW;
static const uint16_t UI_FAIL     = RED;
static const uint16_t UI_BAR_BG   = 0x4208;  // RGB565 dark grey
static const uint16_t UI_BAR_FG   = 0x07E0;  // RGB565 green
static const uint8_t  UI_TEXT_W   = 6;
static const uint8_t  UI_TEXT_H   = 8;

void bsp_board_init(void) {}
void bsp_power_off(void) {}
bool bsp_button_pressed(bsp_btn_t b) { return false; }
const char* bsp_button_name(bsp_btn_t b) { return NULL; }

void bsp_ui_init(void)
{
    if (amoled_init_gfx(false)) {
        s_gfx->fillScreen(BLACK);
        s_gfx->setTextSize(1);
        s_gfx->setTextColor(UI_FG, UI_BG);
        s_gfx->setCursor(0, 0);
    }
}

void bsp_ui_clear(void)
{
    s_ui_line = 0;
    if (s_gfx_ready) {
        s_gfx->fillScreen(UI_BG);
        s_gfx->setTextSize(1);
        s_gfx->setTextColor(UI_FG, UI_BG);
        s_gfx->setCursor(0, 0);
    }
    Serial.println("[ui] clear");
}

void bsp_ui_printf(const char* fmt, ...)
{
    char buf[160];
    va_list args;
    va_start(args, fmt);
    vsnprintf(buf, sizeof(buf), fmt, args);
    va_end(args);
    Serial.print(buf);
    ui_print_to_display(buf);
}

void bsp_ui_status(int line, const char* fmt, ...)
{
    char buf[160];
    va_list args;
    va_start(args, fmt);
    vsnprintf(buf, sizeof(buf), fmt, args);
    va_end(args);

    if (!s_gfx_ready) return;

    const int y = line * UI_TEXT_H;
    if (y < 0 || y >= s_gfx->height()) return;
    s_gfx->fillRect(0, y, s_gfx->width(), UI_TEXT_H, UI_BG);
    ui_draw_line(line, buf);
}

void bsp_ui_bar(int slot, uint16_t value, uint16_t max)
{
    if (!s_gfx_ready || max == 0) return;

    const int margin = 10;
    const int bar_h = 10;
    const int y = s_gfx->height() - 18 - slot * 14;
    const int outer_w = s_gfx->width() - margin * 2;
    int w = (int)((uint32_t)value * outer_w / max);
    if (w < 0) w = 0;
    if (w > outer_w) w = outer_w;

    s_gfx->fillRect(margin, y, outer_w, bar_h, UI_BAR_BG);
    s_gfx->fillRect(margin, y, w, bar_h, UI_BAR_FG);
}

void bsp_touch_draw_point(uint16_t x, uint16_t y)
{
    if (!s_gfx_ready) return;
    if (x >= (uint16_t)s_gfx->width() || y >= (uint16_t)s_gfx->height()) return;
    s_gfx->fillCircle(x, y, 5, CYAN);
}

void bsp_ui_flush(void)
{
    Serial.flush();
}
uint16_t bsp_ui_cols(void)
{
    return s_gfx_ready ? s_gfx->width() / UI_TEXT_W : 50;
}

uint16_t bsp_ui_rows(void)
{
    return s_gfx_ready ? s_gfx->height() / UI_TEXT_H : 30;
}

void test_flash(void);
void test_psram(void);
void test_wifi(void);
void test_i2c_pre_power(void);
void test_pmic_read_only(void);
void test_pmic_enable_rails(void);
void test_touch(void);
void test_touch_int(void);

static void test_usb_serial(void)
{
    bsp_selftest_report(BSP_SELFTEST_PASS, "USB", "CDC/JTAG serial alive");
}

void bsp_selftest_board_specific(void)
{
    test_flash();
    test_psram();
    test_wifi();
    test_usb_serial();
    test_i2c_pre_power();
    test_pmic_read_only();
    test_pmic_enable_rails();
    test_touch();
    test_touch_int();
}

static bool amoled_init_gfx(bool verbose)
{
    if (s_gfx) {
        return s_gfx_ready;
    }

    s_bus = new Arduino_ESP32QSPI(
        BSP_PIN_AMOLED_CS,
        BSP_PIN_AMOLED_SCK,
        BSP_PIN_AMOLED_D0,
        BSP_PIN_AMOLED_D1,
        BSP_PIN_AMOLED_D2,
        BSP_PIN_AMOLED_D3
    );

    s_gfx = new Arduino_CO5300(
        s_bus,
        BSP_PIN_AMOLED_RST /* rst */,
        0 /* rotation */,
        false /* ips */,
        410 /* width */,
        502 /* height */,
        22 /* col_offset1 */,
        0 /* row_offset1 */,
        0 /* col_offset2 */,
        0 /* row_offset2 */
    );

    if (!s_gfx->begin(20000000)) {
        s_gfx_ready = false;
        if (verbose) {
            Serial.println("[amoled] gfx->begin() failed!");
        }
    } else {
        s_gfx_ready = true;
        if (verbose) {
            Serial.println("[amoled] gfx->begin() OK (20MHz QSPI)");
        }
    }

    return s_gfx_ready;
}

static uint16_t ui_color_for_line(const char* text)
{
    if (strncmp(text, "[PASS]", 6) == 0) return UI_PASS;
    if (strncmp(text, "[WARN]", 6) == 0) return UI_WARN;
    if (strncmp(text, "[FAIL]", 6) == 0) return UI_FAIL;
    return UI_FG;
}

static void ui_draw_line(uint16_t line, const char* text)
{
    if (!s_gfx_ready) return;

    const int y = line * UI_TEXT_H;
    if (y >= s_gfx->height()) return;

    s_gfx->setTextSize(1);
    s_gfx->setTextColor(ui_color_for_line(text), UI_BG);
    s_gfx->setCursor(0, y);
    s_gfx->print(text);
    s_gfx->setTextColor(UI_FG, UI_BG);
}

static void ui_newline(void)
{
    s_ui_line++;
    if (s_ui_line < bsp_ui_rows()) return;

    /* Minimal scroll: clear and keep the next lines visible. Selftest output is
     * short on this 410x502 panel, so this only protects future long logs. */
    s_gfx->fillScreen(UI_BG);
    s_gfx->setCursor(0, 0);
    s_ui_line = 0;
}

static void ui_print_to_display(const char* text)
{
    if (!s_gfx_ready) return;

    const size_t max_chars = bsp_ui_cols() > 0 ? bsp_ui_cols() : 50;
    const char* p = text;
    while (*p) {
        char line[160];
        size_t used = 0;

        while (p[used] && p[used] != '\n' && used < sizeof(line) - 1 && used < max_chars) {
            line[used] = p[used];
            used++;
        }
        line[used] = '\0';

        s_gfx->fillRect(0, s_ui_line * UI_TEXT_H, s_gfx->width(), UI_TEXT_H, UI_BG);
        ui_draw_line(s_ui_line, line);

        p += used;
        if (*p == '\n') {
            p++;
            ui_newline();
        } else if (*p != '\0') {
            ui_newline();
        }
    }
}

void bsp_display_calibration_pattern(void)
{
    if (!amoled_init_gfx(true)) return;

    Serial.println("[amoled] 提示：即将运行 5 组屏幕判读图案...");

    // 试次 1：全屏纯红 -> 纯绿 -> 纯蓝
    Serial.println("[pattern 1/5] 全屏 RGB 刷屏");
    s_gfx->fillScreen(RED);   delay(1500);
    s_gfx->fillScreen(GREEN); delay(1500);
    s_gfx->fillScreen(BLUE);  delay(1500);

    // 试次 2：四角 20px 方块 + 中心十字
    Serial.println("[pattern 2/5] 四角 20px 方块 + 中心十字");
    s_gfx->fillScreen(BLACK);
    const int w = s_gfx->width();
    const int h = s_gfx->height();
    s_gfx->fillRect(0, 0, 20, 20, RED);
    s_gfx->fillRect(w - 20, 0, 20, 20, GREEN);
    s_gfx->fillRect(0, h - 20, 20, 20, BLUE);
    s_gfx->fillRect(w - 20, h - 20, 20, 20, YELLOW);
    s_gfx->drawFastHLine(0, h / 2, w, WHITE);
    s_gfx->drawFastVLine(w / 2, 0, h, WHITE);
    delay(2000);

    // 试次 3：四边 2px 边框线
    Serial.println("[pattern 3/5] 四边 2px 边框");
    s_gfx->fillScreen(BLACK);
    s_gfx->drawRect(0, 0, w, h, WHITE);
    s_gfx->drawRect(1, 1, w - 2, h - 2, WHITE);
    delay(2000);

    // 试次 4：顶部/左侧 RGB 渐变条
    Serial.println("[pattern 4/5] 顶部横向/左侧纵向 RGB 渐变");
    s_gfx->fillScreen(BLACK);
    for (int x = 0; x < w; x++) {
        uint8_t r = (x * 255) / w;
        uint16_t color = s_gfx->color565(r, 0, 255 - r);
        s_gfx->drawFastVLine(x, 0, 30, color);
    }
    for (int y = 0; y < h; y++) {
        uint8_t g = (y * 255) / h;
        uint16_t color = s_gfx->color565(0, g, 255 - g);
        s_gfx->drawFastHLine(0, y, 30, color);
    }
    delay(2000);

    // 试次 5：阳性对照 + 终态网格保留
    Serial.println("[pattern 5/5] 阳性对照与终态留屏");
    s_gfx->fillScreen(BLACK);
    s_gfx->drawRect(0, 0, w, h, WHITE);
    s_gfx->drawRect(1, 1, w - 2, h - 2, WHITE);
    s_gfx->fillRect(0, 0, 20, 20, RED);
    s_gfx->fillRect(w - 20, 0, 20, 20, GREEN);
    s_gfx->fillRect(0, h - 20, 20, 20, BLUE);
    s_gfx->fillRect(w - 20, h - 20, 20, 20, YELLOW);
    s_gfx->drawFastHLine(0, h / 2, w, WHITE);
    s_gfx->drawFastVLine(w / 2, 0, h, WHITE);
    s_gfx->fillRect(w / 4, h / 2 - 20, w / 2, 40, MAGENTA);
    Serial.println("[amoled] 5 组图案演示完成，终态网格已保留在屏幕");
}

bool bsp_audio_ready(void) { return false; }
void bsp_audio_beep_startup(void) {}
void bsp_audio_tone(uint32_t freq, uint32_t ms) {}
void bsp_led_selftest_sweep(void) {}
void bsp_led_rainbow_step(void) {}
void bsp_led_clear(void) {}
void bsp_button_monitor(void) {}
void bsp_mic_meter(void) {}
uint32_t bsp_battery_mv(void) { return 0; }
int bsp_battery_level(void) { return 0; }
bool bsp_charge_raw(void) { return false; }

const char* bsp_version_string(void)
{
    return BSP_VERSION_STRING;
}
