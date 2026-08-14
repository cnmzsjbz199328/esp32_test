#define LGFX_USE_V1
#include <LovyanGFX.hpp>
#include "bsp_pins.h"
#include "bsp.h"

#if defined(BSP_HOST_SIM)
#include <lgfx/v1/platforms/sdl/Panel_sdl.hpp>

// Real board.cpp (which owns the backlight GPIO/ledc) isn't part of this
// build, so it never gets to define bsp_backlight — the host build has no
// backlight to drive.
void bsp_backlight(bool) {}

// Host stand-in for the real board: same BspLGFX interface, but the panel
// is an SDL window instead of the GC9107 over SPI. Everything below that
// draws through `lcd.*` is unchanged either way.
class BspLGFX : public lgfx::LGFX_Device {
    lgfx::Panel_sdl _panel;
public:
    BspLGFX() {
        auto cfg = _panel.config();
        cfg.memory_width  = BSP_LCD_MEM_W;
        cfg.memory_height = BSP_LCD_MEM_H;
        cfg.panel_width   = BSP_LCD_W;
        cfg.panel_height  = BSP_LCD_H;
        cfg.offset_x      = BSP_LCD_OFFSET_X;
        cfg.offset_y      = BSP_LCD_OFFSET_Y;
        _panel.config(cfg);
        _panel.setScaling(3, 3); // 128x128 panel is tiny on a desktop monitor
        setPanel(&_panel);
    }
};

#else

void bsp_backlight(bool on);

class BspLGFX : public lgfx::LGFX_Device {
    lgfx::Panel_GC9107 _panel;
    lgfx::Bus_SPI      _bus;
public:
    BspLGFX() {
        {
            auto cfg = _bus.config();
            cfg.spi_host   = BSP_LCD_SPI_HOST;
            cfg.spi_mode   = 0;
            cfg.freq_write = BSP_LCD_SPI_FREQ;
            cfg.pin_sclk   = BSP_PIN_LCD_SCLK;
            cfg.pin_mosi   = BSP_PIN_LCD_MOSI;
            cfg.pin_miso   = BSP_PIN_LCD_MISO;
            cfg.pin_dc     = BSP_PIN_LCD_DC;
            _bus.config(cfg);
            _panel.setBus(&_bus);
        }
        {
            auto cfg = _panel.config();
            cfg.pin_cs        = BSP_PIN_LCD_CS;
            cfg.pin_rst       = BSP_PIN_LCD_RST;
            cfg.memory_width  = BSP_LCD_MEM_W;
            cfg.memory_height = BSP_LCD_MEM_H;
            cfg.panel_width   = BSP_LCD_W;
            cfg.panel_height  = BSP_LCD_H;
            cfg.offset_x      = BSP_LCD_OFFSET_X;
            cfg.offset_y      = BSP_LCD_OFFSET_Y;
            cfg.invert        = BSP_LCD_INVERT;
            cfg.rgb_order     = BSP_LCD_RGB_ORDER;
            _panel.config(cfg);
        }
        setPanel(&_panel);
    }
};

#endif

extern BspLGFX lcd;
BspLGFX lcd;

void bsp_display_init(uint8_t rotation)
{
    bsp_backlight(true);
    lcd.init();
    lcd.setRotation(rotation);
    lcd.fillScreen(TFT_BLACK);
}

void bsp_display_calibration_pattern(void)
{
    static const uint16_t ruler[4] = { TFT_RED, TFT_GREEN, TFT_BLUE, TFT_YELLOW };

    lcd.fillScreen(TFT_BLACK);

    const int w = lcd.width();
    const int h = lcd.height();
    const int len = w - 48;

    for (int i = 0; i < 4; i++) {
        lcd.drawFastHLine(24,         i, len, ruler[i]);
        lcd.drawFastHLine(24, h - 1 - i, len, ruler[i]);
        lcd.drawFastVLine(i,         24, len, ruler[i]);
        lcd.drawFastVLine(w - 1 - i, 24, len, ruler[i]);
    }

    lcd.fillRect(8, 8, 10, 10, TFT_WHITE);
    lcd.drawFastHLine(0, h / 2, w, TFT_WHITE);
    lcd.drawFastVLine(w / 2, 0, h, TFT_WHITE);
}

/* ── UI 接口在 0.85 板级上的基础实现 ───────── */
static int s_ui_line = 0;

void bsp_ui_init(void)
{
    bsp_display_init(0);
    bsp_ui_clear();
}

void bsp_ui_clear(void)
{
    lcd.fillScreen(TFT_BLACK);
    lcd.setCursor(0, 0);
    lcd.setTextSize(1);
    s_ui_line = 0;
}

void bsp_ui_printf(const char* fmt, ...)
{
    char buf[128];
    va_list args;
    va_start(args, fmt);
    vsnprintf(buf, sizeof(buf), fmt, args);
    va_end(args);

    lcd.print(buf);
    /* 同时打到串口，与 touch_lcd_154 同一处理（见该板 display.cpp 注释）。
     * 本板的理由更硬：屏只有 128x128，1 倍字号下 21 列 x 16 行，自检 11 行
     * 里但凡有一行折行，末行 "N PASS / M WARN / K FAIL" 就被顶出屏幕 ——
     * 而那行是 EVALUATION.md B2 的判读锚点、B3 逐行 diff 的对照物。
     * 只镜像 bsp_ui_printf：bsp_ui_status() 是 500ms 一次的刷新行，
     * 镜像它会把日志淹掉。 */
#if defined(BSP_HOST_SIM)
    printf("%s", buf);
#else
    Serial.print(buf);
#endif
}

void bsp_ui_status(int line, const char* fmt, ...)
{
    char buf[128];
    va_list args;
    va_start(args, fmt);
    vsnprintf(buf, sizeof(buf), fmt, args);
    va_end(args);

    int y = line * 8;
    lcd.fillRect(0, y, lcd.width(), 8, TFT_BLACK);
    lcd.setCursor(0, y);
    lcd.print(buf);
}

void bsp_ui_bar(int slot, uint16_t value, uint16_t max)
{
    int y = 100 + slot * 10;
    int w = (int)((float)value / max * (lcd.width() - 20));
    if (w < 0) w = 0;
    if (w > lcd.width() - 20) w = lcd.width() - 20;

    lcd.fillRect(10, y, lcd.width() - 20, 8, TFT_DARKGREY);
    lcd.fillRect(10, y, w, 8, TFT_GREEN);
}

void bsp_ui_flush(void)
{
    // LCD 实时刷新，空实现
}

uint16_t bsp_ui_cols(void)
{
    return lcd.width() / 6;
}

uint16_t bsp_ui_rows(void)
{
    return lcd.height() / 8;
}
