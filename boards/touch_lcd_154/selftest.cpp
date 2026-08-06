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

/* 总线上常驻的四个地址。触摸(0x15)**不在这里** —— 它有独立的自检项，
 * 且释放复位后需要额外时间才应答，把它并进总线判定会让「总线坏」和
 * 「触摸没醒」共用一个 WARN，正是 v0.3.0 分项要解决的问题。 */
static const uint8_t k_expected[] = {
    BSP_I2C_ADDR_DEV0,    // 0x18
    BSP_I2C_ADDR_DEV1,    // 0x40
    BSP_I2C_ADDR_DEV2,    // 0x6A
    BSP_I2C_ADDR_DEV3,    // 0x6B
};

static void test_i2c(void)
{
    /* TP_RST 必须先驱动：v0.2.0 从没碰过这个脚，0x15 一直被摁在复位里扫不到。
     * 等待要给足 —— v0.3.0 只等 100ms，触摸芯片在全总线扫描扫到 0x15 时还没就绪
     * （扫完一轮后单独探 0x15 反而应答了），所以这里加长到 300ms。 */
    pinMode(BSP_PIN_TP_INT, INPUT_PULLUP);
    pinMode(BSP_PIN_TP_RST, OUTPUT);
    digitalWrite(BSP_PIN_TP_RST, LOW);
    delay(20);
    digitalWrite(BSP_PIN_TP_RST, HIGH);
    delay(300);

    Wire.begin(BSP_PIN_I2C_SDA, BSP_PIN_I2C_SCL, BSP_I2C_FREQ);

    bool seen[0x78] = { false };
    int found = 0;
    char list[64] = {0};
    size_t used = 0;

    for (uint8_t addr = 0x08; addr < 0x78; addr++) {
        Wire.beginTransmission(addr);
        if (Wire.endTransmission() != 0) continue;
        seen[addr] = true;
        found++;
        if (used < sizeof(list) - 8) {
            used += snprintf(list + used, sizeof(list) - used, "%02X ", addr);
        }
    }

    /* 逐地址比对，不做字符串包含匹配 —— v0.3.0 用 strstr 找 "18"/"40"/"6A"/"6B"，
     * 四个明明都在列表里却判成 WARN。地址是数，就按数比。
     *
     * 并且**把缺哪个直接打出来**：v0.3.0/v0.4.0 连着两版报 WARN，
     * 消息里只有「几个」没有「哪个」，两轮实机都没能定位。报告不说缺什么，
     * 就等于要人对着代码猜 —— 判读项必须自带诊断信息。 */
    char miss[32] = {0};
    size_t mused = 0;
    for (size_t i = 0; i < sizeof(k_expected); i++) {
        if (seen[k_expected[i]]) continue;
        if (mused < sizeof(miss) - 4) {
            mused += snprintf(miss + mused, sizeof(miss) - mused, "%02X ", k_expected[i]);
        }
    }

    bsp_selftest_report(found == 0 ? BSP_SELFTEST_FAIL
                        : (mused ? BSP_SELFTEST_WARN : BSP_SELFTEST_PASS),
                        "I2C", "%s| %d found, miss:%s",
                        list, found, mused ? miss : "-");

    /* 触摸单独一项：芯片在不在是一回事，驱动写没写是另一回事。
     * 驱动未实现，所以这一项最好也只能是 WARN。 */
    bsp_selftest_report(seen[BSP_I2C_ADDR_TOUCH] ? BSP_SELFTEST_WARN : BSP_SELFTEST_FAIL,
                        "Touch", seen[BSP_I2C_ADDR_TOUCH] ? "0x15 在线, 驱动未实现"
                                                          : "0x15 无应答(复位已释放)");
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
