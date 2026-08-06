#include "bsp.h"
#include "bsp_pins.h"
#include "display.h"

#include <Wire.h>
#include <string.h>

void test_psram(void);
void test_flash(void);
void test_wifi(void);

uint32_t bsp_battery_adc_mv(void);
uint32_t bsp_battery_mv(void);
int      bsp_battery_level(void);

static void test_display(void)
{
    /* 几何全部是 [REF]/[DOC]，一次都没实机标定过。这里只能校验驱动生效的
     * 宽高与 bsp_pins.h 声明一致；偏移与 RGB 顺序要靠标定图用眼睛判读。 */
    const int w = lcd.width();
    const int h = lcd.height();
    bsp_selftest_report((w == BSP_LCD_W && h == BSP_LCD_H) ? BSP_SELFTEST_PASS : BSP_SELFTEST_FAIL,
                        "LCD", "%dx%d off%d,%d", w, h, BSP_LCD_OFFSET_X, BSP_LCD_OFFSET_Y);
}

/* 总线上稳定常驻的地址。触摸(0x15)**不在这里** —— 它有独立的自检项，
 * 且释放复位后需要额外时间才应答，把它并进总线判定会让「总线坏」和
 * 「触摸没醒」共用一个 WARN，正是 v0.3.0 分项要解决的问题。
 *
 * 0x6A 也不在这里：它曾在 v0.2.0/v0.3.0 的扫描中出现并被标成 [OK]，
 * 但那是**单次开机的一次扫描**，v0.5.0 实机就扫不到了。见 SOURCES.md §4.7。 */
static const uint8_t k_expected[] = {
    BSP_ES8311_ADDR,      // 0x18
    BSP_ES7210_ADDR,      // 0x40
    BSP_QMI8658_ADDR,     // 0x6B
};

#define I2C_SCAN_PASSES 3

static void test_i2c(void)
{
    /* TP_RST 必须先驱动：v0.2.0 从没碰过这个脚，0x15 一直被摁在复位里扫不到。
     * v0.3.0 只等 100ms 仍不够（扫完一轮后单独探 0x15 反而应答），300ms 起效。 */
    pinMode(BSP_PIN_TP_INT, INPUT_PULLUP);
    pinMode(BSP_PIN_TP_RST, OUTPUT);
    digitalWrite(BSP_PIN_TP_RST, LOW);
    delay(20);
    digitalWrite(BSP_PIN_TP_RST, HIGH);
    delay(300);

    Wire.begin(BSP_PIN_I2C_SDA, BSP_PIN_I2C_SCL, BSP_I2C_FREQ);

    /* 扫三遍而不是一遍。0x6A 的教训：一次扫到就当它常驻、直接标 [OK]，
     * 是把单次观测当成了结论。三遍能区分「稳定在线」与「时有时无」，
     * 后者必须被看见 —— 它比干脆不在更危险。 */
    uint8_t hits[0x78] = { 0 };
    for (int pass = 0; pass < I2C_SCAN_PASSES; pass++) {
        for (uint8_t addr = 0x08; addr < 0x78; addr++) {
            Wire.beginTransmission(addr);
            if (Wire.endTransmission() == 0) hits[addr]++;
        }
        delay(20);
    }

    char list[64]  = {0};   // 三遍全中
    char flaky[32] = {0};   // 中了但不是三遍全中，附命中次数
    size_t used = 0, fused = 0;
    int stable = 0;

    for (uint8_t addr = 0x08; addr < 0x78; addr++) {
        if (hits[addr] == 0) continue;
        if (hits[addr] == I2C_SCAN_PASSES) {
            stable++;
            if (used < sizeof(list) - 8) {
                used += snprintf(list + used, sizeof(list) - used, "%02X ", addr);
            }
        } else if (fused < sizeof(flaky) - 8) {
            fused += snprintf(flaky + fused, sizeof(flaky) - fused,
                              "%02X:%d ", addr, hits[addr]);
        }
    }

    char miss[32] = {0};
    size_t mused = 0;
    for (size_t i = 0; i < sizeof(k_expected); i++) {
        if (hits[k_expected[i]] == I2C_SCAN_PASSES) continue;
        if (mused < sizeof(miss) - 4) {
            mused += snprintf(miss + mused, sizeof(miss) - mused, "%02X ", k_expected[i]);
        }
    }

    /* 有 flaky 地址也算 WARN —— 不稳定的器件不该被当成通过 */
    bsp_selftest_report(stable == 0 ? BSP_SELFTEST_FAIL
                        : ((mused || fused) ? BSP_SELFTEST_WARN : BSP_SELFTEST_PASS),
                        "I2C", "%s| miss:%s flaky:%s",
                        list, mused ? miss : "-", fused ? flaky : "-");

    /* 触摸单独一项：芯片在不在是一回事，驱动写没写是另一回事。
     * 驱动未实现，所以这一项最好也只能是 WARN。 */
    const uint8_t tp = hits[BSP_CST816_ADDR];
    bsp_selftest_report(tp ? BSP_SELFTEST_WARN : BSP_SELFTEST_FAIL,
                        "Touch", tp ? "0x15 %d/%d 次应答, 驱动未实现"
                                    : "0x15 无应答(复位已释放)",
                        tp, I2C_SCAN_PASSES);
}

static void test_buttons_idle(void)
{
    /* 三键均低电平有效，空闲应全为 1；有一个是 0 说明粘键或引脚认错。
     * 注意这一项**查不出 KEY/PWR 接反** —— v0.3.0 它报 PASS，而两个键实际是反的。
     * 逻辑键与物理键的对应只能靠 bsp_button_monitor() 逐个按下判读。 */
    const int b = digitalRead(BSP_PIN_BTN_BOOT);
    const int k = digitalRead(BSP_PIN_BTN_KEY);
    const int p = digitalRead(BSP_PIN_BTN_PWR);
    bsp_selftest_report((b && k && p) ? BSP_SELFTEST_PASS : BSP_SELFTEST_WARN,
                        "Btn", "idle B%d K%d P%d", b, k, p);
}

static void test_power(void)
{
    /* 分压比是 [DOC]，所以两个数都打：raw 是 ADC 实测，mV 是按 x3.0 换算的结果。
     * 只打换算值的话，「电池真是这个电压」和「分压比猜错了」分不开 ——
     * 要判读必须能拿 raw 去对万用表量到的电池电压。 */
    const uint32_t raw = bsp_battery_adc_mv();
    const uint32_t mv  = bsp_battery_mv();
    const int      lvl = bsp_battery_level();
    const int      chg = digitalRead(BSP_PIN_CHARGE_STAT);

    bsp_selftest_report((mv >= 3000 && mv <= 4400) ? BSP_SELFTEST_PASS : BSP_SELFTEST_WARN,
                        "Bat", "raw%u x3=%umV %d%% chg%d",
                        (unsigned)raw, (unsigned)mv, lvl, chg);
}

/* 自检项 = 8：PSRAM / Flash / LCD / I2C / Touch / WiFi / Btn / Bat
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
    test_power();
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
