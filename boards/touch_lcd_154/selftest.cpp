#include "bsp.h"
#include "bsp_pins.h"
#include "display.h"

#include <Wire.h>
#include <string.h>

void test_psram(void);
void test_flash(void);
void test_wifi(void);

static void test_display(void)
{
    /* 几何全部是 [REF]/[DOC]，一次都没实机标定过。这里只能校验驱动生效的
     * 宽高与 bsp_pins.h 声明一致；偏移与 RGB 顺序要靠标定图用眼睛判读。 */
    const int w = lcd.width();
    const int h = lcd.height();
    bsp_selftest_report((w == BSP_LCD_W && h == BSP_LCD_H) ? BSP_SELFTEST_PASS : BSP_SELFTEST_FAIL,
                        "LCD", "%dx%d off%d,%d", w, h, BSP_LCD_OFFSET_X, BSP_LCD_OFFSET_Y);
}

static void test_i2c(void)
{
    /* v0.2.0 这一项报 WARN 且只扫到 18/40/6A/6B，没有 CST816。当时怀疑是
     * 复位脚一直被摁着 —— 本版在扫描前先把 TP_RST 拉高释放复位，用来区分
     * 「触摸芯片不在这条总线上」和「它还在复位里」。 */
    pinMode(BSP_PIN_TP_INT, INPUT_PULLUP);
    pinMode(BSP_PIN_TP_RST, OUTPUT);
    digitalWrite(BSP_PIN_TP_RST, LOW);
    delay(20);
    digitalWrite(BSP_PIN_TP_RST, HIGH);
    delay(100);          // CST816 上电到就绪需要几十 ms

    Wire.begin(BSP_PIN_I2C_SDA, BSP_PIN_I2C_SCL, BSP_I2C_FREQ);

    int found = 0;
    char list[64] = {0};
    size_t used = 0;

    for (uint8_t addr = 0x08; addr < 0x78; addr++) {
        Wire.beginTransmission(addr);
        if (Wire.endTransmission() != 0) continue;
        found++;
        if (used < sizeof(list) - 8) {
            used += snprintf(list + used, sizeof(list) - used, "%02X ", addr);
        }
    }

    /* 四个已知地址全在才算 PASS；少一个说明总线或器件出了问题。
     * 触摸另有一项单独判读，这里不掺进来。 */
    bool all_known = strstr(list, "18") && strstr(list, "40")
                  && strstr(list, "6A") && strstr(list, "6B");
    bsp_selftest_report(found == 0 ? BSP_SELFTEST_FAIL
                        : (all_known ? BSP_SELFTEST_PASS : BSP_SELFTEST_WARN),
                        "I2C", "%s(%d found)", list, found);

    /* 触摸单独一项：CST816 常见地址是 0x15，扫到才算有戏。
     * 驱动未实现，所以最好也只能是 WARN。 */
    Wire.beginTransmission(0x15);
    const bool tp = (Wire.endTransmission() == 0);
    bsp_selftest_report(tp ? BSP_SELFTEST_WARN : BSP_SELFTEST_FAIL,
                        "Touch", tp ? "0x15 在线, 驱动未实现"
                                    : "0x15 无应答(复位已释放)");
}

static void test_buttons_idle(void)
{
    /* 三键均低电平有效，空闲应全为 1；有一个是 0 说明粘键或引脚认错。
     * 本板引脚全是 [REF]，这一项恰好也是 GPIO4/5 是否真是按键的第一道验证。 */
    const int b = digitalRead(BSP_PIN_BTN_BOOT);
    const int k = digitalRead(BSP_PIN_BTN_KEY);
    const int p = digitalRead(BSP_PIN_BTN_PWR);
    bsp_selftest_report((b && k && p) ? BSP_SELFTEST_PASS : BSP_SELFTEST_WARN,
                        "Btn", "idle B%d K%d P%d", b, k, p);
}

/* 自检项 = 7：PSRAM / Flash / LCD / I2C / Touch / WiFi / Btn
 * v0.2.0 是 6 项，本版把 I2C 总线与触摸拆成两项 —— 混在一起时
 * 「总线好但触摸不在」和「总线坏」会报出同一个 WARN，分不出来。
 * 比 0.85 的 11 项少是因为音频/SD 的引脚尚未取证，不是漏写。 */
void bsp_selftest_board_specific(void)
{
    test_psram();
    test_flash();
    test_display();
    test_i2c();
    test_wifi();
    test_buttons_idle();
}

struct btn_view_t {
    bsp_btn_t   btn;
    const char* name;
    bool        down;
};

/* 打丝印名而非 GPIO 号 —— 要确认的正是「逻辑 ID ↔ 物理键」的对应关系 */
static btn_view_t s_btns[] = {
    { BSP_BTN_BOOT, "BOOT", false },
    { BSP_BTN_A,    "KEY",  false },
    { BSP_BTN_PWR,  "PWR",  false },
};

void bsp_button_monitor(void)
{
    static uint32_t last = 0;
    if (millis() - last < 20) return;
    last = millis();

    for (size_t i = 0; i < sizeof(s_btns) / sizeof(s_btns[0]); i++) {
        const bool now = bsp_button_pressed(s_btns[i].btn);
        if (now == s_btns[i].down) continue;
        s_btns[i].down = now;
        bsp_ui_printf("Btn %-4s %s\n", s_btns[i].name, now ? "DOWN" : "UP");
    }
}
