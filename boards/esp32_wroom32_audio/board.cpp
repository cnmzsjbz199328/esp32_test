#include <Arduino.h>
#include <stdarg.h>
#include "bsp.h"
#include "bsp_pins.h"

static bool s_boot_down = false;

void bsp_board_init(void)
{
    pinMode(BSP_PIN_BTN_BOOT, INPUT_PULLUP);
    pinMode(BSP_PIN_LED, OUTPUT);
    digitalWrite(BSP_PIN_LED, LOW);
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

/* 无屏板：UI 抽象层全部转发串口，cols/rows 给一个固定的"虚拟终端"尺寸供
 * 共享层 bsp_selftest_report() 走 bsp_ui_printf() 时排版参考。 */
void bsp_ui_init(void) {}
void bsp_ui_clear(void) { Serial.println("[ui] clear"); }

void bsp_ui_printf(const char* fmt, ...)
{
    char buf[160];
    va_list args;
    va_start(args, fmt);
    vsnprintf(buf, sizeof(buf), fmt, args);
    va_end(args);
    Serial.print(buf);
}

void bsp_ui_status(int line, const char* fmt, ...) { (void)line; (void)fmt; }
void bsp_ui_bar(int slot, uint16_t value, uint16_t max) { (void)slot; (void)value; (void)max; }
void bsp_ui_flush(void) {}
uint16_t bsp_ui_cols(void) { return 80; }
uint16_t bsp_ui_rows(void) { return 24; }

/* 心跳 + LED blink：本板第一批 bring-up 唯一能不靠额外硬件就人眼判读的项。
 * BSP_PIN_LED 是 [DOC] 常见约定，若实测不亮，改这里的引脚并回填 bsp_pins.h。 */
void bsp_button_monitor(void)
{
    static uint32_t last_blink = 0;
    static bool led_on = false;
    if (millis() - last_blink >= 500) {
        last_blink = millis();
        led_on = !led_on;
        digitalWrite(BSP_PIN_LED, led_on ? HIGH : LOW);
    }

    static uint32_t last_poll = 0;
    if (millis() - last_poll < 20) return;
    last_poll = millis();

    const bool now = bsp_button_pressed(BSP_BTN_BOOT);
    if (now == s_boot_down) return;
    s_boot_down = now;
    Serial.printf("[btn] BOOT %s\n", now ? "DOWN" : "UP");
}

void bsp_mic_meter(void) {}

const char* bsp_version_string(void)
{
    return BSP_VERSION_STRING;
}
