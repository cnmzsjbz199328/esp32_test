#include <Arduino.h>
#include <stdarg.h>
#include <string.h>
#include "Arduino_GFX_Library.h"
#include "bsp.h"
#include "bsp_pins.h"
#include "audio.h"

static uint16_t s_ui_line = 0;
static Arduino_DataBus *s_bus = NULL;
static Arduino_GFX *s_gfx = NULL;
static bool s_gfx_ready = false;
static bool s_amoled_te_ready = false;

static bool amoled_init_gfx(bool verbose);
static void ui_draw_line(uint16_t line, const char* text);
static void ui_print_to_display(const char* text);
static bool ui_try_draw_semantic_line(const char* text);
static void ui_draw_dashboard_frame(void);
static void ui_draw_title(const char* version);
static void ui_draw_test_tile(uint8_t index, const char* tag, const char* name);
static void ui_draw_summary_line(int pass, int warn, int fail);
static void ui_draw_touch_status(const char* text);
static int  ui_safe_left_for_y(int y);

static const uint16_t UI_BG       = BLACK;
static const uint16_t UI_FG       = WHITE;
static const uint16_t UI_PASS     = GREEN;
static const uint16_t UI_WARN     = YELLOW;
static const uint16_t UI_FAIL     = RED;
static const uint16_t UI_DIM      = 0x7BEF;  // RGB565 mid grey
static const uint16_t UI_PANEL    = 0x1082;  // RGB565 near black
static const uint16_t UI_BAR_BG   = 0x4208;  // RGB565 dark grey
static const uint16_t UI_BAR_FG   = 0x07E0;  // RGB565 green
static const uint8_t  UI_TEXT_W   = 6;
static const uint8_t  UI_TEXT_H   = 8;
static const uint8_t  UI_SAFE_X   = 38;
static const uint8_t  UI_SAFE_Y   = 58;
static const uint8_t  UI_CORNER_R = 78;
static uint8_t s_ui_test_count = 0;

#define XPOWERS_CHIP_AXP2101
#include "XPowersLib.h"

static XPowersAXP2101 s_pmic;
static bool s_pmic_inited = false;

void bsp_board_init(void)
{
    pinMode(BSP_PIN_BTN_BOOT, INPUT_PULLUP);
    pinMode(BSP_PIN_SYS_OUT, INPUT_PULLUP);
    Wire.begin(BSP_PIN_I2C_SDA, BSP_PIN_I2C_SCL);
    if (s_pmic.begin(Wire, AXP2101_SLAVE_ADDRESS, BSP_PIN_I2C_SDA, BSP_PIN_I2C_SCL)) {
        s_pmic_inited = true;
        // Sequence per official demo (docs/refs/demo/axp2101_demo_init.cpp):
        // ack/clear PEK IRQ status before anything else, or the PMIC's
        // own power-on-key watchdog can read the boot as unacknowledged
        // and cut system power again.
        s_pmic.disableIRQ(XPOWERS_AXP2101_ALL_IRQ);
        s_pmic.setChargeTargetVoltage(XPOWERS_AXP2101_CHG_VOL_4V2);
        s_pmic.clearIrqStatus();
        s_pmic.enableIRQ(XPOWERS_AXP2101_PKEY_SHORT_IRQ);

        s_pmic.enableTemperatureMeasure();
        s_pmic.enableBattDetection();
        s_pmic.enableVbusVoltageMeasure();
        s_pmic.enableBattVoltageMeasure();
        s_pmic.enableSystemVoltageMeasure();
    }
}

void bsp_power_off(void)
{
    if (s_pmic_inited) {
        s_pmic.shutdown();
    }
}

bool bsp_button_pressed(bsp_btn_t b)
{
    switch (b) {
        case BSP_BTN_BOOT:
            return digitalRead(BSP_PIN_BTN_BOOT) == LOW;
        case BSP_BTN_PWR:
            if (s_pmic_inited) {
                // BSP_PIN_SYS_OUT (bsp_pins.h) is documented as "PWR key / PMIC
                // IRQ/STATUS 关联" — it's the PMIC's shared open-drain IRQ/status
                // line, not a debounced dedicated button pin. With the PMIC live,
                // reading it as a level double-counts the same PEK event
                // isPekeyShortPressIrq() already reports, and can stay asserted
                // independent of that flag's own clear — which is what made the
                // app's long-press-to-shutdown logic fire a couple seconds into
                // every boot. Only isPekeyShortPressIrq() is used once the PMIC
                // is up; it's read-and-cleared here so it behaves as an edge, not
                // a sticky level.
                bool pressed = s_pmic.isPekeyShortPressIrq();
                if (pressed) {
                    s_pmic.clearIrqStatus();
                }
                return pressed;
            }
            return digitalRead(BSP_PIN_SYS_OUT) == LOW;
        default:
            return false;
    }
}

const char* bsp_button_name(bsp_btn_t b)
{
    switch (b) {
        case BSP_BTN_BOOT: return "BOOT";
        case BSP_BTN_PWR:  return "PWR";
        default:           return NULL;
    }
}

extern "C" {
void bsp_display_set_brightness(uint8_t brightness)
{
    // CO5300 brightness control is not wired yet; do not advertise
    // BSP_CAP_CONFIG_BRIGHTNESS until this drives the panel API.
    (void)brightness;
}

void bsp_audio_set_volume(uint8_t volume)
{
    ::bsp_audio_set_volume(static_cast<int>(volume));
}
}  // extern "C"


void bsp_ui_init(void)
{
    if (amoled_init_gfx(false)) {
        s_gfx->fillScreen(BLACK);
        s_gfx->setTextSize(1);
        s_gfx->setTextColor(UI_FG, UI_BG);
        s_gfx->setCursor(UI_SAFE_X, UI_SAFE_Y);
    }
}

void bsp_ui_clear(void)
{
    s_ui_line = 0;
    s_ui_test_count = 0;
    if (s_gfx_ready) {
        ui_draw_dashboard_frame();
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

    if (strncmp(buf, "TP ", 3) == 0) {
        ui_draw_touch_status(buf);
        return;
    }

    const int y = UI_SAFE_Y + line * UI_TEXT_H;
    if (y < 0 || y >= s_gfx->height()) return;
    s_gfx->fillRect(UI_SAFE_X, y, s_gfx->width() - UI_SAFE_X * 2, UI_TEXT_H, UI_BG);
    ui_draw_line(line, buf);
}

void bsp_ui_bar(int slot, uint16_t value, uint16_t max)
{
    if (!s_gfx_ready || max == 0) return;

    const int margin = UI_SAFE_X;
    const int bar_h = 10;
    const int y = s_gfx->height() - UI_SAFE_Y - bar_h - slot * 14;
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

Arduino_GFX* bsp_amoled_gfx(void)
{
    return s_gfx_ready ? s_gfx : NULL;
}

// The CO5300 scans its GRAM continuously.  Start moving-object updates on the
// panel's TE edge so a write cannot begin at an arbitrary scan line.
bool bsp_amoled_wait_vsync(void)
{
    if (!s_amoled_te_ready) return false;

    const uint32_t deadline = micros() + 20000; // one 50/60 Hz frame, bounded
    while (digitalRead(BSP_PIN_AMOLED_TE) != LOW) {
        if ((int32_t)(micros() - deadline) >= 0) {
            s_amoled_te_ready = false; // disconnected/stuck TE must not stall animation
            return false;
        }
    }
    while (digitalRead(BSP_PIN_AMOLED_TE) == LOW) {
        if ((int32_t)(micros() - deadline) >= 0) {
            s_amoled_te_ready = false;
            return false;
        }
    }
    return true;
}

void bsp_ui_flush(void)
{
    Serial.flush();
}
uint16_t bsp_ui_cols(void)
{
    return s_gfx_ready ? (s_gfx->width() - UI_SAFE_X * 2) / UI_TEXT_W : 50;
}

uint16_t bsp_ui_rows(void)
{
    return s_gfx_ready ? (s_gfx->height() - UI_SAFE_Y * 2) / UI_TEXT_H : 30;
}

void test_flash(void);
void test_psram(void);
void test_wifi(void);
void test_i2c_pre_power(void);
void test_pmic_read_only(void);
void test_pmic_enable_rails(void);
void test_touch(void);
void test_touch_int(void);
void test_imu(void);
void test_rtc(void);
void test_sd(void);
void test_audio(void);
void test_mic(void);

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
    test_imu();
    test_rtc();
    test_sd();
    test_audio();
    test_mic();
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

    // 40 MHz QSPI halves per-transfer time vs. 20 MHz, shrinking the window
    // during which the panel scan line can cross an in-progress pixel burst.
    // If the display shows corruption or init fails, drop back to 20000000.
#define BSP_AMOLED_QSPI_HZ  40000000
    if (!s_gfx->begin(BSP_AMOLED_QSPI_HZ)) {
        s_gfx_ready = false;
        if (verbose) {
            Serial.println("[amoled] gfx->begin() failed!");
        }
    } else {
        s_gfx_ready = true;
        // Arduino_GFX leaves TE disabled in its CO5300 init table.  Enable a
        // frame TE pulse and make the routed LCD_TE pin available to clients.
        s_bus->beginWrite();
        s_bus->writeC8D8(0x35 /* TEON */, 0x00 /* frame pulse */);
        s_bus->endWrite();
        pinMode(BSP_PIN_AMOLED_TE, INPUT);
        s_amoled_te_ready = true;
        if (verbose) {
            Serial.println("[amoled] gfx->begin() OK (40MHz QSPI)");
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

    const int y = UI_SAFE_Y + line * UI_TEXT_H;
    if (y >= s_gfx->height()) return;

    s_gfx->setTextSize(1);
    s_gfx->setTextColor(ui_color_for_line(text), UI_BG);
    s_gfx->setCursor(UI_SAFE_X, y);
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
    s_gfx->setCursor(UI_SAFE_X, UI_SAFE_Y);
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

        if (ui_try_draw_semantic_line(line)) {
            p += used;
            if (*p == '\n') p++;
            continue;
        }

        const int y = UI_SAFE_Y + s_ui_line * UI_TEXT_H;
        s_gfx->fillRect(UI_SAFE_X, y, s_gfx->width() - UI_SAFE_X * 2, UI_TEXT_H, UI_BG);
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

static void ui_center_text(int y, const char* text, uint8_t size, uint16_t color)
{
    if (!s_gfx_ready || !text) return;
    const int w = (int)strlen(text) * UI_TEXT_W * size;
    const int safe_x = ui_safe_left_for_y(y);
    const int x = (s_gfx->width() - w) / 2;
    s_gfx->setTextSize(size);
    s_gfx->setTextColor(color, UI_BG);
    s_gfx->setCursor(x < safe_x ? safe_x : x, y);
    s_gfx->print(text);
    s_gfx->setTextColor(UI_FG, UI_BG);
}

static int ui_safe_left_for_y(int y)
{
    if (!s_gfx_ready) return UI_SAFE_X;
    if (y < UI_CORNER_R) {
        const int t = UI_CORNER_R - y;
        return UI_SAFE_X + (t * t) / UI_CORNER_R;
    }
    const int h = s_gfx->height();
    if (y > h - UI_CORNER_R) {
        const int t = y - (h - UI_CORNER_R);
        return UI_SAFE_X + (t * t) / UI_CORNER_R;
    }
    return UI_SAFE_X;
}

static uint16_t ui_color_for_tag(const char* tag)
{
    if (strcmp(tag, "PASS") == 0) return UI_PASS;
    if (strcmp(tag, "WARN") == 0) return UI_WARN;
    if (strcmp(tag, "FAIL") == 0) return UI_FAIL;
    return UI_DIM;
}

static void ui_draw_dashboard_frame(void)
{
    if (!s_gfx_ready) return;
    s_gfx->fillScreen(UI_BG);
    s_gfx->drawRoundRect(16, 22, s_gfx->width() - 32, s_gfx->height() - 44, 42, UI_PANEL);
    s_gfx->drawFastHLine(UI_SAFE_X, 108, s_gfx->width() - UI_SAFE_X * 2, UI_PANEL);
    s_gfx->setTextSize(1);
    s_gfx->setTextColor(UI_FG, UI_BG);
    s_gfx->setCursor(UI_SAFE_X, UI_SAFE_Y);
}

static void ui_draw_title(const char* version)
{
    if (!s_gfx_ready) return;
    char short_version[24] = "SELFTEST";
    const char* v = strstr(version ? version : "", " v");
    if (v) {
        size_t i = 1;
        while (v[i] && v[i] != ' ' && i < sizeof(short_version) - 10) {
            short_version[i - 1] = v[i];
            i++;
        }
        short_version[i - 1] = '\0';
        strncat(short_version, " SELFTEST", sizeof(short_version) - strlen(short_version) - 1);
    }

    s_gfx->fillRect(UI_SAFE_X, UI_SAFE_Y - 4, s_gfx->width() - UI_SAFE_X * 2, 42, UI_BG);
    ui_center_text(UI_SAFE_Y, "AMOLED", 2, UI_FG);
    ui_center_text(UI_SAFE_Y + 25, short_version, 1, UI_DIM);
}

static void ui_draw_test_tile(uint8_t index, const char* tag, const char* name)
{
    if (!s_gfx_ready || !tag || !name) return;

    const int cols = 3;
    const int tile_w = 100;
    const int tile_h = 32;
    const int gap_x = 14;
    const int gap_y = 6;
    const int grid_w = cols * tile_w + (cols - 1) * gap_x;
    const int x0 = (s_gfx->width() - grid_w) / 2;
    const int y0 = 116;
    const int col = index % cols;
    if (index >= 14) index = 14;
    const int row = index / cols;
    const int x = x0 + col * (tile_w + gap_x);
    const int y = y0 + row * (tile_h + gap_y);
    const uint16_t color = ui_color_for_tag(tag);

    s_gfx->fillRoundRect(x, y, tile_w, tile_h, 10, UI_PANEL);
    s_gfx->drawRoundRect(x, y, tile_w, tile_h, 10, color);
    s_gfx->fillCircle(x + 18, y + 16, 9, color);
    s_gfx->setTextSize(1);
    s_gfx->setTextColor(UI_BG, color);
    s_gfx->setCursor(x + 15, y + 12);
    s_gfx->print(tag[0]);

    char label[10];
    size_t n = 0;
    while (name[n] && n < sizeof(label) - 1) {
        label[n] = name[n];
        n++;
    }
    label[n] = '\0';
    s_gfx->setTextColor(UI_FG, UI_PANEL);
    s_gfx->setCursor(x + 34, y + 12);
    s_gfx->print(label);
    s_gfx->setTextColor(UI_FG, UI_BG);
}

static void ui_draw_summary_line(int pass, int warn, int fail)
{
    if (!s_gfx_ready) return;

    const int y = 330;
    s_gfx->fillRect(UI_SAFE_X, y - 8, s_gfx->width() - UI_SAFE_X * 2, 74, UI_BG);
    ui_center_text(y - 6, "SELFTEST", 1, UI_DIM);

    const int cx = s_gfx->width() / 2;
    const int r = 22;
    const int gap = 74;
    struct Badge { int x; int n; const char* label; uint16_t color; };
    const Badge badges[] = {
        { cx - gap, pass, "PASS", UI_PASS },
        { cx,       warn, "WARN", UI_WARN },
        { cx + gap, fail, "FAIL", UI_FAIL },
    };

    for (size_t i = 0; i < sizeof(badges) / sizeof(badges[0]); i++) {
        char num[8];
        snprintf(num, sizeof(num), "%d", badges[i].n);
        s_gfx->drawCircle(badges[i].x, y + 28, r, badges[i].color);
        s_gfx->setTextSize(2);
        s_gfx->setTextColor(badges[i].color, UI_BG);
        s_gfx->setCursor(badges[i].x - (int)strlen(num) * 6, y + 21);
        s_gfx->print(num);
        s_gfx->setTextSize(1);
        s_gfx->setCursor(badges[i].x - 12, y + 56);
        s_gfx->print(badges[i].label);
    }
    s_gfx->setTextColor(UI_FG, UI_BG);
}

static void ui_draw_touch_status(const char* text)
{
    if (!s_gfx_ready || !text) return;
    const int x = UI_SAFE_X;
    const int y = s_gfx->height() - 56;
    const int w = s_gfx->width() - UI_SAFE_X * 2;
    s_gfx->fillRoundRect(x, y, w, 28, 12, UI_PANEL);
    s_gfx->drawRoundRect(x, y, w, 28, 12, CYAN);
    s_gfx->setTextSize(1);
    s_gfx->setTextColor(CYAN, UI_PANEL);
    s_gfx->setCursor(x + 14, y + 10);
    s_gfx->print(text);
    s_gfx->setTextColor(UI_FG, UI_BG);
}

static bool ui_try_draw_semantic_line(const char* text)
{
    if (!text || !*text) return true;

    if (strncmp(text, "amoled_206 ", 11) == 0) {
        ui_draw_dashboard_frame();
        ui_draw_title(text);
        return true;
    }

    int pass = 0, warn = 0, fail = 0;
    if (sscanf(text, "%d PASS / %d WARN / %d FAIL", &pass, &warn, &fail) == 3) {
        ui_draw_summary_line(pass, warn, fail);
        return true;
    }

    char tag[5] = {0};
    char name[16] = {0};
    if (sscanf(text, "[%4[^]]] %15s", tag, name) == 2) {
        ui_draw_test_tile(s_ui_test_count++, tag, name);
        return true;
    }

    return false;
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

void bsp_led_selftest_sweep(void) {}
void bsp_led_rainbow_step(void) {}
void bsp_led_clear(void) {}
void bsp_button_monitor(void) {}
uint32_t bsp_battery_mv(void) { return 0; }
int bsp_battery_level(void) { return 0; }
bool bsp_charge_raw(void) { return false; }

const char* bsp_version_string(void)
{
    return BSP_VERSION_STRING;
}
