#include "bsp.h"
#include "bsp_pins.h"
#include "display.h"
#include "audio.h"
#include "mic.h"
#include "sdcard.h"
#include "imu.h"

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

/* ── 音频 ──────────────────────────────────────────────────
 * I2S 六个引脚全是 [DOC]。**「初始化成功」不等于引脚对**：
 * i2s_driver_install / i2s_set_pin 只校验 GPIO 编号合法，不校验那头接着什么；
 * ES8311 的应答走的是 I2C（已知好使），与 I2S 六根线一根都不沾。
 * 所以这一项即使全绿，也只证明「编解码器在 I2C 上活着、I2S 装得上」——
 * 引脚对不对的唯一判据是**能不能听见那声 1kHz**。
 *
 * v0.12.0：那声 1kHz 实机听见了，IO7/8/9/10/12 已转 [OK]。
 * **但本项仍然恒为 WARN，且这不再是「还没验过」的意思。**
 * 上面那段推理一个字都没变：这段代码在运行时依旧判不出 I2S 接没接对。
 * 把它改成 PASS 只会让下一次真的接错时报出一个绿色的假象 ——
 * 那正是 v0.9.0 说的「拿一个记忆里的期望值去判 PASS/FAIL，
 * 就是那个错误的 [OK] 换个形式再犯一次」。
 * WARN 在这里的含义是「机器判不了，得靠耳朵」，不是「没做」。 */
static void test_audio(void)
{
    /* main.cpp 的 setup() 已经初始化过一次，这里再调是幂等的（s_ready 直接返回 true）。
     * 保留这一句是为了让自检不依赖调用方做过什么 —— 单独跑自检也要能得出结论。 */
    const bool ok = bsp_audio_init(16000, 75);

    uint8_t id1 = 0, id2 = 0;
    bsp_audio_chip_id(&id1, &id2);

    if (!ok) {
        bsp_selftest_report(BSP_SELFTEST_FAIL, "Audio", "ES8311 @0x%02X 初始化失败",
                            BSP_ES8311_ADDR);
        return;
    }

    /* 真正发一声。判读靠耳朵，不靠这行字。 */
    bsp_audio_tone(1000, 300, 40);

    /* v0.11.0：chip-id 从「打印」升级为「判定」—— 期望值来自 ES8311 手册
     * REGISTER 0XFD/0XFE，见 bsp_pins.h。对不上说明 0x18 上应答的不是 ES8311，
     * 那是身份问题，比「没听见声音」严重，所以单独报 FAIL 而不是并进 WARN。 */
    if (id1 != BSP_ES8311_CHIP_ID1 || id2 != BSP_ES8311_CHIP_ID2) {
        bsp_selftest_report(BSP_SELFTEST_FAIL, "Audio",
                            "id %02X%02X != 期望 %02X%02X (非 ES8311?)",
                            id1, id2, BSP_ES8311_CHIP_ID1, BSP_ES8311_CHIP_ID2);
        return;
    }

    bsp_selftest_report(BSP_SELFTEST_WARN, "Audio", "ES8311 id %02X%02X 确认, 已发声, 需耳朵确认",
                        id1, id2);
}

static void test_mic(void)
{
    if (!bsp_mic_init(24)) {
        bsp_selftest_report(BSP_SELFTEST_FAIL, "Mic", "ES7210 @0x%02X 初始化失败",
                            BSP_ES7210_ADDR);
        return;
    }

    /* 采一次峰值。全 0 说明 I2S 输入侧（DIN=IO11）没数据 —— 那是引脚
     * 或时钟的问题，与 ES7210 寄存器写没写进去无关，值得单独看见。
     *
     * v0.12.0 实机：peak 在 10~83 之间，非 0。**这不足以让 IO11 转 [OK]** ——
     * 底噪与串扰同样是非 0，「有数据」证不到「传的是麦克风拾到的声音」。
     * 判据仍是 hardware_config.md §7 那条：屏幕底部(y=200)的电平条随说话起伏。 */
    const uint16_t peak = bsp_mic_peak_level();
    bsp_selftest_report(peak ? BSP_SELFTEST_WARN : BSP_SELFTEST_FAIL,
                        "Mic", peak ? "ES7210 peak%u, 需对麦确认" : "ES7210 已配置但无数据",
                        peak);
}

/* ── SD ────────────────────────────────────────────────────
 * 挂不上 = WARN 而不是 FAIL：这一层区分不了「没插卡」和「引脚错」。
 * 报 FAIL 会让「没插卡」这个完全正常的状态污染末行计数。 */
static void test_sd(void)
{
    if (!bsp_sd_init()) {
        bsp_selftest_report(BSP_SELFTEST_WARN, "SD", "挂载失败(未插卡?)");
        return;
    }

    const uint64_t mb = bsp_sd_size_mb();
    const bool     rw = bsp_sd_rw_check();
    bsp_selftest_report(rw ? BSP_SELFTEST_PASS : BSP_SELFTEST_WARN,
                        "SD", "%s %lluMB rw%s", bsp_sd_type(),
                        (unsigned long long)mb, rw ? "OK" : "失败");
    bsp_sd_deinit();
}

/* ── IMU ───────────────────────────────────────────────────
 * **本项是全板唯一同时具备两条独立判据的外设项**，而且两条都不需要人判读。
 *
 *   ① 身份 —— WHO_AM_I 必须是 0x05（QMI8658C Datasheet Table 23，v0.16.0 入档）。
 *   ② 链路 —— 静止时三轴模长必须是 1g（物理常量，不在任何手册里）。
 *
 * **手册来了也不撤掉 ②。** 两条判据管的是不同的失效模式：
 *   身份对、模长错 → 芯片没换，是配置或读取错了；
 *   身份错、模长对 → 0x6B 上换成了别的加速度计，它也会测重力。
 * 把 ② 当成「① 的临时替代品」而在 ① 到位后删掉，是这一版最容易犯的错。
 *
 * ② 的强度在于不可能蒙对：寄存器映射错、量程换算错、器件没在工作、读到噪声，
 * 四种错法没有一种能让模长落在 1g，换个姿态更不会还是 1g。
 * v0.15.0 实机两个姿态分别读到 0.99g / 0.97g，正是如此。
 *
 * ⚠️ **只判 0x00，不判 0x01。** REVISION_ID 的手册自相矛盾 —— Table 20 作 0x68、
 * Table 23 作 0x79，实机是 0x7C。三个数，拿它判会让正常板子报 FAIL。
 * 它仍然打印出来供排障，但不参与判定。见 SOURCES.md §4.12。
 *
 * ⚠️ 判读前提是**板子静止**。手持晃动时模长会偏离，本项会如实报 WARN ——
 * 那不是故障，是这一项在正确地说「这次读数不可信」。
 */
static void test_imu(void)
{
    if (!bsp_imu_init()) {
        bsp_selftest_report(BSP_SELFTEST_FAIL, "IMU", "0x%02X 初始化失败",
                            BSP_QMI8658_ADDR);
        return;
    }

    uint8_t id0 = 0, id1 = 0;
    bsp_imu_chip_ids(&id0, &id1);

    /* 身份对不上说明 0x6B 上应答的不是 QMI8658C。那是身份问题，比「模长不对」
     * 严重 —— 后者可能只是板子在动，前者说明硬件根本不是我们以为的东西。
     * 所以单独报 FAIL 并提前返回，与 test_audio() 对 ES8311 的处理一致。 */
    if (id0 != BSP_QMI8658_CHIP_ID) {
        bsp_selftest_report(BSP_SELFTEST_FAIL, "IMU",
                            "WHO_AM_I %02X != 期望 %02X (非 QMI8658C?)",
                            id0, BSP_QMI8658_CHIP_ID);
        return;
    }

    const uint32_t mg = bsp_imu_accel_mg(16);
    if (mg == 0) {
        bsp_selftest_report(BSP_SELFTEST_FAIL, "IMU", "身份已确认但读不到数据");
        return;
    }

    /* ±15% 的窗口：留给零偏、温漂与桌面轻微振动，同时窄到足以排除
     * 「量程差一档」（差一档是 2 倍，不是 15%）与「读到的根本不是加速度」。 */
    const bool ok = (mg >= 850 && mg <= 1150);
    bsp_selftest_report(ok ? BSP_SELFTEST_PASS : BSP_SELFTEST_WARN,
                        "IMU", "QMI8658C 确认(rev%02X) |a|=%umg%s",
                        id1, (unsigned)mg,
                        ok ? " 重力自洽" : " 偏离1g(板子在动?)");
}

/* 自检项 = 12：PSRAM / Flash / LCD / I2C / Touch / WiFi / Btn / Bat / Audio / Mic / SD / IMU
 * v0.2.0 是 6 项，v0.3.0 把 I2C 总线与触摸拆成两项 —— 混在一起时
 * 「总线好但触摸不在」和「总线坏」会报出同一个 WARN，分不出来。
 * v0.9.0 补上音频/录音/SD 三项，与 0.85 的 11 项持平（那边多 LED、少 Touch）。
 * v0.15.0 补上 IMU，本板升到 12 项。
 *
 * 音频必须排在电池之后、SD 之前：test_audio() 里那声 1kHz 会阻塞 300ms，
 * 排在前面会让人以为板子卡住了。
 *
 * IMU 排在最后：bsp_imu_accel_mg() 要采 16 次、每次间隔 5ms，约阻塞 100ms，
 * 而且它是全场唯一要求**板子别动**的一项 —— 放在末尾，人看完前 11 项
 * 再撒手也来得及。 */
void bsp_selftest_board_specific(void)
{
    test_psram();
    test_flash();
    test_display();
    test_i2c();
    test_wifi();
    test_buttons_idle();
    test_power();
    test_audio();
    test_mic();
    test_sd();
    test_imu();
}

/* main.cpp 的 loop() 无条件调用（BSP_UI_REALTIME 内）。
 * 麦克风没初始化成功时直接返回，屏幕上就不会出现那条电平条。 */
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

    /* 带衰减的峰值保持：瞬时值在 50ms 刷新率下几乎看不见冲高 */
    bsp_ui_bar(0, peak_hold, 32768);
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
