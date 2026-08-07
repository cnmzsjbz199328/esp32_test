#include <Arduino.h>
#include <SPI.h>
#include <stdarg.h>
#include "bsp.h"
#include "bsp_pins.h"

void geek_external_retest(void);

static const uint32_t LCD_SPI_HZ = 20000000;
static const uint8_t  BL_LEDC_CH = 0;

struct lcd_geom_t {
    const char* name;
    uint8_t madctl;
    uint16_t w;
    uint16_t h;
    uint16_t off_x;
    uint16_t off_y;
    uint8_t map;
};

static const lcd_geom_t LCD_GEOMS[] = {
    { "visible 320x240", BSP_LCD_MADCTL, 320, 240, 0, 0, 0 },
};

static int s_ui_line = 0;
static bool s_boot_down = false;
static uint8_t s_geom = 0;

static void lcd_cmd(uint8_t cmd)
{
    digitalWrite(BSP_PIN_LCD_CS, LOW);
    digitalWrite(BSP_PIN_LCD_DC, LOW);
    SPI.transfer(cmd);
    digitalWrite(BSP_PIN_LCD_CS, HIGH);
}

static void lcd_data(uint8_t data)
{
    digitalWrite(BSP_PIN_LCD_CS, LOW);
    digitalWrite(BSP_PIN_LCD_DC, HIGH);
    SPI.transfer(data);
    digitalWrite(BSP_PIN_LCD_CS, HIGH);
}

static void lcd_data16(uint16_t data)
{
    digitalWrite(BSP_PIN_LCD_CS, LOW);
    digitalWrite(BSP_PIN_LCD_DC, HIGH);
    SPI.transfer(data >> 8);
    SPI.transfer(data & 0xff);
    digitalWrite(BSP_PIN_LCD_CS, HIGH);
}

static const lcd_geom_t& lcd_geom(void)
{
    return LCD_GEOMS[s_geom];
}

static void lcd_window_raw(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1)
{
    lcd_cmd(0x2A);
    lcd_data16(x0);
    lcd_data16(x1);
    lcd_cmd(0x2B);
    lcd_data16(y0);
    lcd_data16(y1);
    lcd_cmd(0x2C);
}

static void lcd_window_native(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1)
{
    const lcd_geom_t& g = lcd_geom();
    lcd_window_raw(x0 + g.off_x, y0 + g.off_y, x1 + g.off_x, y1 + g.off_y);
}

static void lcd_fill_raw(uint16_t w, uint16_t h, uint16_t color)
{
    digitalWrite(BSP_PIN_LCD_CS, LOW);
    digitalWrite(BSP_PIN_LCD_DC, HIGH);
    for (uint32_t i = 0; i < (uint32_t)w * h; i++) {
        SPI.transfer(color >> 8);
        SPI.transfer(color & 0xff);
    }
    digitalWrite(BSP_PIN_LCD_CS, HIGH);
}

static void lcd_clear_gram(void)
{
    lcd_window_raw(0, 0, 319, 239);
    lcd_fill_raw(320, 240, 0x0000);
}

static void lcd_raw_gram_pattern(void)
{
    lcd_cmd(0x36);
    lcd_data(BSP_LCD_MADCTL);
    lcd_window_raw(0, 0, BSP_LCD_MEM_W - 1, BSP_LCD_MEM_H - 1);
    digitalWrite(BSP_PIN_LCD_CS, LOW);
    digitalWrite(BSP_PIN_LCD_DC, HIGH);
    for (uint16_t y = 0; y < BSP_LCD_MEM_H; y++) {
        for (uint16_t x = 0; x < BSP_LCD_MEM_W; x++) {
            uint16_t color;
            if (x < BSP_LCD_MEM_W / 2 && y < BSP_LCD_MEM_H / 2) {
                color = 0xF800;
            } else if (x >= BSP_LCD_MEM_W / 2 && y < BSP_LCD_MEM_H / 2) {
                color = 0x07E0;
            } else if (x < BSP_LCD_MEM_W / 2) {
                color = 0x001F;
            } else {
                color = 0xFFFF;
            }
            if ((x % 40) == 0 || (y % 40) == 0) color = 0xFFE0;
            SPI.transfer(color >> 8);
            SPI.transfer(color & 0xff);
        }
    }
    digitalWrite(BSP_PIN_LCD_CS, HIGH);
}

static void lcd_raw_swapped_pattern(void)
{
    lcd_cmd(0x36);
    lcd_data(BSP_LCD_MADCTL);
    lcd_window_raw(0, 0, BSP_LCD_MEM_H - 1, BSP_LCD_MEM_W - 1);
    digitalWrite(BSP_PIN_LCD_CS, LOW);
    digitalWrite(BSP_PIN_LCD_DC, HIGH);
    for (uint16_t y = 0; y < BSP_LCD_MEM_W; y++) {
        for (uint16_t x = 0; x < BSP_LCD_MEM_H; x++) {
            uint16_t color;
            if (x < BSP_LCD_MEM_H / 2 && y < BSP_LCD_MEM_W / 2) {
                color = 0xF800;
            } else if (x >= BSP_LCD_MEM_H / 2 && y < BSP_LCD_MEM_W / 2) {
                color = 0x07E0;
            } else if (x < BSP_LCD_MEM_H / 2) {
                color = 0x001F;
            } else {
                color = 0xFFFF;
            }
            if ((x % 40) == 0 || (y % 40) == 0) color = 0xFFE0;
            SPI.transfer(color >> 8);
            SPI.transfer(color & 0xff);
        }
    }
    digitalWrite(BSP_PIN_LCD_CS, HIGH);
}

static void lcd_fill(uint16_t color)
{
    const lcd_geom_t& g = lcd_geom();
    lcd_window_native(0, 0, g.w - 1, g.h - 1);
    lcd_fill_raw(g.w, g.h, color);
}

static void lcd_pixel_native(uint16_t x, uint16_t y, uint16_t color)
{
    lcd_window_native(x, y, x, y);
    digitalWrite(BSP_PIN_LCD_CS, LOW);
    digitalWrite(BSP_PIN_LCD_DC, HIGH);
    SPI.transfer(color >> 8);
    SPI.transfer(color & 0xff);
    digitalWrite(BSP_PIN_LCD_CS, HIGH);
}

/* ── 可视窗口探针（R2 复测）───────────────────────────────
 * 三版的演进与每一版否掉了什么，见函数体内注释。 */
void geek_lcd_width_probe(void)
{
    /* 第六版：**四条外侧带子各用一种颜色**，消除方位歧义。
     *
     * v5 的结果是「四条绿带都贴边，但有一条外侧带露出 1px」——
     * 而观察者报的方位（下方）与照片上看到的位置（左侧竖带外沿）**对不上**：
     * 板子在手里转过向，双方的「上下左右」不是同一套。
     *
     * ⚠️ **方位歧义会把修正打到错误的那条边上**，而且改完还「看起来对了」——
     * 因为四条边里总有一条会因此变得更宽，症状消失，错误留下。
     *
     * 解法不是约定拿板子的姿势（那要求人记住一个约定，而约定会被忘记），
     * 而是**让证据自己携带身份**：四条外侧带各一种颜色，看见什么颜色就唯一
     * 确定是哪条边，与板子怎么拿完全无关。内侧四条统一用绿，只作贴边参考。
     *
     * 前五版：v1 否掉「320 宽」；v2 粗定横向；v3 的 1px 线结论被 v4 推翻并整批作废；
     * v4 定死 raw-x 右边界 279；v5 四边同测，暴露出还有一条边多 1px。 */
    struct band_t { uint16_t a0, a1, color; const char* name; };

    lcd_cmd(0x36);
    lcd_data(BSP_LCD_MADCTL);
    lcd_window_raw(0, 0, 319, 239);
    lcd_fill_raw(320, 240, 0x0000);

    /* raw-x 两条边（带子沿 raw-y 画中段 [80,160]） */
    const band_t xb[] = {
        {  30,  39, 0xF800, "红   x[30,39]   看见 => raw-x 低端边界 < 40" },
        {  40,  49, 0x07E0, "绿   x[40,49]   内侧参考" },
        { 270, 279, 0x07E0, "绿   x[270,279] 内侧参考" },
        { 280, 289, 0x001F, "蓝   x[280,289] 看见 => raw-x 高端边界 > 279" },
    };
    for (size_t i = 0; i < sizeof(xb) / sizeof(xb[0]); i++) {
        lcd_window_raw(xb[i].a0, 80, xb[i].a1, 160);
        lcd_fill_raw((uint16_t)(xb[i].a1 - xb[i].a0 + 1), 81, xb[i].color);
        Serial.printf("[probe] %s\n", xb[i].name);
    }

    /* raw-y 两条边（带子沿 raw-x 画中段 [120,200]） */
    const band_t yb[] = {
        {  42,  51, 0xFFE0, "黄   y[42,51]   看见 => raw-y 低端边界 < 52" },
        {  52,  61, 0x07E0, "绿   y[52,61]   内侧参考" },
        { 177, 186, 0x07E0, "绿   y[177,186] 内侧参考" },
        { 187, 196, 0xF81F, "品红 y[187,196] 看见 => raw-y 高端边界 > 186" },
    };
    for (size_t i = 0; i < sizeof(yb) / sizeof(yb[0]); i++) {
        lcd_window_raw(120, yb[i].a0, 200, yb[i].a1);
        lcd_fill_raw(81, (uint16_t)(yb[i].a1 - yb[i].a0 + 1), yb[i].color);
        Serial.printf("[probe] %s\n", yb[i].name);
    }

    Serial.println("[probe] 只问一句：**除了绿色，还看见什么颜色？** 红/蓝/黄/品红各对应一条边");
    Serial.println("[probe] 一种都没有 => 可视 raw = x[40,279] y[52,186] = 240x135");
}

static void lcd_pixel(uint16_t x, uint16_t y, uint16_t color)
{
    const lcd_geom_t& g = lcd_geom();
    if (x >= g.w || y >= g.h) return;

    uint16_t nx = x;
    uint16_t ny = y;
    switch (g.map) {
        case 1:
            nx = y;
            ny = 239 - x;
            break;
        case 2:
            nx = 134 - y;
            ny = x;
            break;
        default:
            break;
    }
    lcd_pixel_native(nx, ny, color);
}

static void lcd_hline(uint16_t x, uint16_t y, uint16_t w, uint16_t color)
{
    for (uint16_t i = 0; i < w; i++) {
        lcd_pixel(x + i, y, color);
    }
}

static void lcd_vline(uint16_t x, uint16_t y, uint16_t h, uint16_t color)
{
    for (uint16_t i = 0; i < h; i++) {
        lcd_pixel(x, y + i, color);
    }
}

static void lcd_rect(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint16_t color)
{
    for (uint16_t yy = 0; yy < h; yy++) {
        lcd_hline(x, y + yy, w, color);
    }
}

static void lcd_init(void)
{
    pinMode(BSP_PIN_LCD_CS, OUTPUT);
    pinMode(BSP_PIN_LCD_DC, OUTPUT);
    pinMode(BSP_PIN_LCD_RST, OUTPUT);
    digitalWrite(BSP_PIN_LCD_CS, HIGH);
    digitalWrite(BSP_PIN_LCD_RST, LOW);
    delay(20);
    digitalWrite(BSP_PIN_LCD_RST, HIGH);
    delay(20);

    SPI.begin(BSP_PIN_LCD_SCLK, BSP_PIN_LCD_MISO, BSP_PIN_LCD_MOSI, BSP_PIN_LCD_CS);
    SPI.beginTransaction(SPISettings(LCD_SPI_HZ, MSBFIRST, SPI_MODE0));

    lcd_cmd(0x36); lcd_data(lcd_geom().madctl);
    lcd_cmd(0x3A); lcd_data(0x05);
    lcd_cmd(0xB2); lcd_data(0x0C); lcd_data(0x0C); lcd_data(0x00); lcd_data(0x33); lcd_data(0x33);
    lcd_cmd(0xB7); lcd_data(0x35);
    lcd_cmd(0xBB); lcd_data(0x19);
    lcd_cmd(0xC0); lcd_data(0x2C);
    lcd_cmd(0xC2); lcd_data(0x01);
    lcd_cmd(0xC3); lcd_data(0x12);
    lcd_cmd(0xC4); lcd_data(0x20);
    lcd_cmd(0xC6); lcd_data(0x0F);
    lcd_cmd(0xD0); lcd_data(0xA4); lcd_data(0xA1);
    lcd_cmd(0xE0);
    const uint8_t pvgam[] = {0xD0,0x04,0x0D,0x11,0x13,0x2B,0x3F,0x54,0x4C,0x18,0x0D,0x0B,0x1F,0x23};
    for (uint8_t v : pvgam) lcd_data(v);
    lcd_cmd(0xE1);
    const uint8_t nvgam[] = {0xD0,0x04,0x0C,0x11,0x13,0x2C,0x3F,0x44,0x51,0x2F,0x1F,0x1F,0x20,0x23};
    for (uint8_t v : nvgam) lcd_data(v);
    if (BSP_LCD_INVERT) lcd_cmd(0x21);
    lcd_cmd(0x11);
    delay(120);
    lcd_cmd(0x29);
}

void bsp_board_init(void)
{
    ledcSetup(BL_LEDC_CH, 5000, 8);
    ledcAttachPin(BSP_PIN_LCD_BL, BL_LEDC_CH);
    ledcWrite(BL_LEDC_CH, 140);

    pinMode(BSP_PIN_BTN_BOOT, INPUT_PULLUP);
}

void bsp_power_off(void) {}
bool bsp_button_pressed(bsp_btn_t b)
{
    return b == BSP_BTN_BOOT && digitalRead(BSP_PIN_BTN_BOOT) == LOW;
}

const char* bsp_button_name(bsp_btn_t b)
{
    return b == BSP_BTN_BOOT ? "BOOT" : NULL;
}

void bsp_ui_init(void)
{
    lcd_init();
    lcd_clear_gram();
    lcd_fill(0x0000);
}

void bsp_ui_clear(void)
{
    s_ui_line = 0;
    lcd_clear_gram();
    lcd_fill(0x0000);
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
void bsp_ui_flush(void) {}
uint16_t bsp_ui_cols(void) { return 40; }
uint16_t bsp_ui_rows(void) { return 30; }

void bsp_display_calibration_pattern(void)
{
    lcd_cmd(0x36);
    lcd_data(lcd_geom().madctl);
    Serial.printf("[lcd] geom %u %s\n", s_geom, lcd_geom().name);

    static const uint16_t c[] = { 0xF800, 0x07E0, 0x001F, 0xFFE0 };
    const lcd_geom_t& g = lcd_geom();
    lcd_clear_gram();
    lcd_fill(0x0000);
    for (int i = 0; i < 4; i++) {
        lcd_hline(8, i, g.w - 16, c[i]);
        lcd_hline(8, g.h - 1 - i, g.w - 16, c[i]);
        lcd_vline(i, 8, g.h - 16, c[i]);
        lcd_vline(g.w - 1 - i, 8, g.h - 16, c[i]);
    }
    lcd_rect(8, 8, 14, 14, 0xF800);
    lcd_rect(g.w - 22, 8, 14, 14, 0x07E0);
    lcd_rect(8, g.h - 22, 14, 14, 0x001F);
    lcd_rect(g.w - 22, g.h - 22, 14, 14, 0xFFFF);
    lcd_hline(0, g.h / 2, g.w, 0xFFFF);
    lcd_vline(g.w / 2, 0, g.h, 0xFFFF);
}

bool bsp_audio_ready(void) { return false; }
void bsp_audio_beep_startup(void) {}
void bsp_audio_tone(uint32_t freq, uint32_t ms) {}
void bsp_led_selftest_sweep(void) {}
void bsp_led_rainbow_step(void) {}
void bsp_led_clear(void) {}
void bsp_button_monitor(void)
{
    static uint32_t last = 0;
    if (millis() - last < 20) return;
    last = millis();

    const bool now = bsp_button_pressed(BSP_BTN_BOOT);
    if (now == s_boot_down) return;
    s_boot_down = now;
    Serial.printf("[btn] BOOT %s\n", now ? "DOWN" : "UP");
    if (now) {
        bsp_display_calibration_pattern();
        geek_external_retest();
    }
}
void bsp_mic_meter(void) {}
uint32_t bsp_battery_mv(void) { return 0; }
int bsp_battery_level(void) { return 0; }
bool bsp_charge_raw(void) { return false; }

const char* bsp_version_string(void)
{
    return BSP_VERSION_STRING;
}
