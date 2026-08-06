#include "bsp.h"
#include "bsp_pins.h"
#include "display.h"
#include "audio.h"
#include "led.h"
#include "mic.h"
#include "sdcard.h"

#include <Wire.h>
#include <WiFi.h>

void test_psram(void);
void test_flash(void);
void test_wifi(void);

uint32_t bsp_battery_mv(void);
int bsp_battery_level(void);

static void test_i2c(void)
{
    Wire.begin(BSP_PIN_I2C_SDA, BSP_PIN_I2C_SCL, BSP_I2C_FREQ);
    int found = 0;
    bool es8311 = false, es7210 = false;
    char list[96] = {0};
    size_t used = 0;

    for (uint8_t addr = 0x08; addr < 0x78; addr++) {
        Wire.beginTransmission(addr);
        if (Wire.endTransmission() != 0) continue;
        found++;
        if (addr == BSP_ES8311_ADDR)      es8311 = true;
        else if (addr == BSP_ES7210_ADDR) es7210 = true;
        if (used < sizeof(list) - 8) {
            used += snprintf(list + used, sizeof(list) - used, "%02X ", addr);
        }
    }

    /* 两颗编解码器都在线才算 PASS —— 少一颗音频链路就是断的 */
    if (found == 0) {
        bsp_selftest_report(BSP_SELFTEST_FAIL, "I2C", "empty");
    } else if (es8311 && es7210) {
        bsp_selftest_report(BSP_SELFTEST_PASS, "I2C", "%s", list);
    } else {
        bsp_selftest_report(BSP_SELFTEST_WARN, "I2C", "%s(%s%s missing)", list,
                            es8311 ? "" : "ES8311 ", es7210 ? "" : "ES7210");
    }
}

static void test_display(void)
{
    /* 几何参数是 0.85 历史上最容易错的地方（偏移 32 行），实机标定过，
     * 这里只校验驱动实际生效的宽高与 bsp_pins.h 声明一致 */
    const int w = lcd.width();
    const int h = lcd.height();
    bsp_selftest_report((w == BSP_LCD_W && h == BSP_LCD_H) ? BSP_SELFTEST_PASS : BSP_SELFTEST_FAIL,
                        "LCD", "%dx%d off%d,%d", w, h, BSP_LCD_OFFSET_X, BSP_LCD_OFFSET_Y);
}

static void test_buttons_idle(void)
{
    /* 三键均低电平有效，空闲应全为 1；有一个是 0 说明粘键或引脚认错 */
    const int b = digitalRead(BSP_PIN_BTN_BOOT);
    const int k = digitalRead(BSP_PIN_BTN_KEY);
    const int p = digitalRead(BSP_PIN_BTN_PWR);
    bsp_selftest_report((b && k && p) ? BSP_SELFTEST_PASS : BSP_SELFTEST_WARN,
                        "Btn", "idle B%d K%d P%d", b, k, p);
}

static void test_power(void)
{
    const uint32_t mv = bsp_battery_mv();
    const int lvl = bsp_battery_level();
    const int raw = digitalRead(BSP_PIN_CHARGE_STAT);
    bsp_selftest_report((mv >= 3000 && mv <= 4400) ? BSP_SELFTEST_PASS : BSP_SELFTEST_WARN,
                        "Bat", "%umV %d%% raw%d", (unsigned)mv, lvl, raw);
}

/* 自检项计数基线 = 11（对照 baseline/，重构不得减少）：
 * PSRAM / Flash / I2C / LCD / SD / WiFi / Btn / Bat / Audio / LED / Mic */
void bsp_selftest_board_specific(void)
{
    test_psram();
    test_flash();
    test_i2c();
    test_display();

    /* 三个分支与 v0.9.3 逐字相同，只是挪到了 sdcard.cpp 后面 */
    switch (bsp_sd_init()) {
        case BSP_SD_ERR_PINS:
            bsp_selftest_report(BSP_SELFTEST_FAIL, "SD", "setPins failed");
            break;
        case BSP_SD_ERR_MOUNT:
            bsp_selftest_report(BSP_SELFTEST_WARN, "SD", "mount failed");
            break;
        case BSP_SD_OK:
            bsp_selftest_report(BSP_SELFTEST_PASS, "SD", "%llu MB", bsp_sd_size_mb());
            bsp_sd_deinit();
            break;
    }

    test_wifi();
    test_buttons_idle();
    test_power();

    bsp_selftest_report(bsp_audio_ready() ? BSP_SELFTEST_PASS : BSP_SELFTEST_FAIL,
                        "Audio", "ES8311 @0x%02X", BSP_ES8311_ADDR);

    /* 跑灯要靠眼睛判读，这里只汇报灯珠数量与驱动就绪，颜色顺序看实物 */
    bsp_led_init();
    bsp_led_selftest_sweep();
    bsp_selftest_report(BSP_SELFTEST_PASS, "LED", "%d x WS2812B", BSP_RGB_LED_COUNT);

    bsp_selftest_report(bsp_mic_ready() ? BSP_SELFTEST_PASS : BSP_SELFTEST_FAIL,
                        "Mic", "ES7210 @0x%02X", BSP_ES7210_ADDR);
}

struct btn_view_t {
    bsp_btn_t   btn;
    const char* name;
    bool        down;
};

/* 丝印名而非 GPIO 号 —— B5 要确认的正是「逻辑 ID ↔ 物理键」的对应关系，
 * 打 GPIO 号会让人对着代码点头而不是对着板子按 */
static btn_view_t s_btns[] = {
    { BSP_BTN_BOOT, "BOOT", false },
    { BSP_BTN_A,    "KEY",  false },
    { BSP_BTN_PWR,  "PWR",  false },
};

void bsp_mic_meter(void)
{
    static uint32_t last = 0;
    static uint16_t peak_hold = 0;

    if (!bsp_mic_ready()) return;
    if (millis() - last < 50) return;
    last = millis();

    const uint16_t peak = bsp_mic_peak_level();
    if (peak > peak_hold) peak_hold = peak;
    else                  peak_hold = (uint16_t)(peak_hold * 0.9f);

    /* 显示带衰减的峰值保持，瞬时值在 50ms 刷新率下几乎看不见冲高 */
    bsp_ui_bar(0, peak_hold, 32768);
}

void bsp_button_monitor(void)
{
    static uint32_t last = 0;
    if (millis() - last < 20) return;
    last = millis();

    for (size_t i = 0; i < sizeof(s_btns) / sizeof(s_btns[0]); i++) {
        const bool now = bsp_button_pressed(s_btns[i].btn);
        if (now == s_btns[i].down) continue;
        s_btns[i].down = now;
        /* 按下与抬起都打印：只打 DOWN 的话，粘键和误触分不出来 */
        bsp_ui_printf("Btn %-4s %s\n", s_btns[i].name, now ? "DOWN" : "UP");
    }
}
