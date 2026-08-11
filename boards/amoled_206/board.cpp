#include <Arduino.h>
#include <stdarg.h>
#include "Arduino_GFX_Library.h"
#include "bsp.h"
#include "bsp_pins.h"

static uint16_t s_ui_line = 0;
static Arduino_DataBus *s_bus = NULL;
static Arduino_GFX *s_gfx = NULL;
static bool s_gfx_ready = false;

static bool amoled_init_gfx(bool verbose);

void bsp_board_init(void) {}
void bsp_power_off(void) {}
bool bsp_button_pressed(bsp_btn_t b) { return false; }
const char* bsp_button_name(bsp_btn_t b) { return NULL; }

void bsp_ui_init(void)
{
    if (amoled_init_gfx(false)) {
        s_gfx->fillScreen(BLACK);
    }
}

void bsp_ui_clear(void)
{
    s_ui_line = 0;
    if (s_gfx_ready) {
        s_gfx->fillScreen(BLACK);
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
    s_ui_line++;
}

void bsp_ui_status(int line, const char* fmt, ...) {}
void bsp_ui_bar(int slot, uint16_t value, uint16_t max) {}
void bsp_ui_flush(void)
{
    Serial.flush();
}
uint16_t bsp_ui_cols(void) { return 50; }
uint16_t bsp_ui_rows(void) { return 30; }

void test_flash(void);
void test_psram(void);
void test_wifi(void);
void test_i2c_pre_power(void);
void test_pmic_read_only(void);
void test_pmic_enable_rails(void);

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
