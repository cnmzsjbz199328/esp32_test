#include "bsp_selftest.h"
#include "bsp_board.h"
#include "bsp_display.h"
#include "bsp_audio.h"
#include "bsp_led.h"
#include "bsp_mic.h"

#include <Wire.h>
#include <SD_MMC.h>
#include <WiFi.h>

// ---------------------------------------------------------------------------
// 结果输出：同一行同时写串口和屏幕
// ---------------------------------------------------------------------------
enum res_t { R_PASS, R_FAIL, R_WARN, R_SKIP };

static int s_line = 0;
static int s_pass = 0, s_fail = 0, s_warn = 0;

static void report(res_t r, const char* name, const char* detail)
{
    const char* tag;
    uint16_t color;
    switch (r) {
        case R_PASS: tag = "PASS"; color = TFT_GREEN;    s_pass++; break;
        case R_FAIL: tag = "FAIL"; color = TFT_RED;      s_fail++; break;
        case R_WARN: tag = "WARN"; color = TFT_YELLOW;   s_warn++; break;
        default:     tag = "SKIP"; color = TFT_DARKGREY;           break;
    }

    Serial.printf("[%s] %-10s %s\n", tag, name, detail);

    // 屏幕：128x128 / 6x8 字体 = 21 列 x 16 行
    if (s_line < 15) {
        lcd.setTextColor(color, TFT_BLACK);
        lcd.setCursor(0, s_line * 8);
        lcd.printf("%-4s%-9s", tag, name);
        s_line++;
    }
}

// ---------------------------------------------------------------------------
// 各检测项
// ---------------------------------------------------------------------------
static void test_psram(void)
{
    size_t sz = ESP.getPsramSize();
    char buf[64];
    snprintf(buf, sizeof(buf), "%u bytes (%.1f MB)", (unsigned)sz, sz / 1048576.0);
    // 注意：8MB 模组实际可用约 8386231 字节（少量被保留），不要拿 8*1024*1024 卡
    if (sz >= 7u * 1024 * 1024) {
        report(R_PASS, "PSRAM", buf);
    } else if (sz > 0) {
        report(R_WARN, "PSRAM", buf);   // 认出来了但明显偏小，多半 memory_type 配错
    } else {
        report(R_FAIL, "PSRAM", "0 — 检查 board_build.arduino.memory_type=qio_opi");
    }
}

static void test_flash(void)
{
    uint32_t sz = ESP.getFlashChipSize();
    char buf[64];
    snprintf(buf, sizeof(buf), "%u bytes (%.1f MB)", (unsigned)sz, sz / 1048576.0);
    report(sz >= 8u * 1024 * 1024 ? R_PASS : R_WARN, "Flash", buf);
}

static void test_i2c(void)
{
    Wire.begin(BSP_I2C_SDA, BSP_I2C_SCL, BSP_I2C_FREQ);

    int found = 0;
    bool es8311 = false, es7210 = false;
    char list[96] = {0};
    size_t used = 0;

    for (uint8_t addr = 0x08; addr < 0x78; addr++) {
        Wire.beginTransmission(addr);
        if (Wire.endTransmission() != 0) continue;

        found++;
        const char* who = "?";
        if (addr == 0x18 || addr == 0x19)              { es8311 = true; who = "ES8311"; }
        else if (addr >= 0x40 && addr <= 0x43)         { es7210 = true; who = "ES7210"; }
        Serial.printf("       0x%02X  %s\n", addr, who);

        if (used < sizeof(list) - 8) {
            used += snprintf(list + used, sizeof(list) - used, "%02X ", addr);
        }
    }

    if (found == 0) {
        report(R_FAIL, "I2C", "总线上没有任何设备 — 检查 SDA=42 / SCL=41");
    } else if (es8311) {
        report(R_PASS, "I2C", list);    // 至少放音编解码器在线
    } else {
        report(R_WARN, "I2C", list);
    }
    Serial.printf("       ES8311(放音)=%s  ES7210(麦克风)=%s\n",
                  es8311 ? "found" : "MISSING", es7210 ? "found" : "MISSING");
}

static void test_sdcard(void)
{
    if (!SD_MMC.setPins(BSP_SD_CLK, BSP_SD_CMD, BSP_SD_D0, BSP_SD_D1, BSP_SD_D2, BSP_SD_D3)) {
        report(R_FAIL, "SD", "setPins 失败 — 引脚不合法");
        return;
    }
    if (!SD_MMC.begin()) {
        report(R_WARN, "SD", "挂载失败（未插卡？）");
        return;
    }
    uint8_t type = SD_MMC.cardType();
    if (type == CARD_NONE) {
        report(R_WARN, "SD", "未检测到卡");
    } else {
        char buf[64];
        snprintf(buf, sizeof(buf), "type=%u size=%lluMB", type, SD_MMC.cardSize() / 1048576ULL);
        report(R_PASS, "SD", buf);
    }
    SD_MMC.end();
}

static void test_wifi(void)
{
    WiFi.mode(WIFI_STA);
    WiFi.disconnect();
    int n = WiFi.scanNetworks();
    char buf[64];
    if (n > 0) {
        snprintf(buf, sizeof(buf), "扫到 %d 个 AP，最强 %d dBm", n, WiFi.RSSI(0));
        report(R_PASS, "WiFi", buf);
    } else {
        report(R_WARN, "WiFi", "扫不到 AP — 天线未接？");
    }
    WiFi.scanDelete();
    WiFi.mode(WIFI_OFF);
}

// 无需人工干预：读三个按键的空闲电平。上拉生效时应全为 1；
// 若某个恒为 0，说明引脚号错了或该脚被别的功能占用。
static void test_buttons_idle(void)
{
    int b = digitalRead(BSP_BTN_BOOT);
    int k = digitalRead(BSP_BTN_KEY);
    int p = digitalRead(BSP_BTN_PWR);

    char buf[64];
    snprintf(buf, sizeof(buf), "idle BOOT=%d KEY=%d PWR=%d (未按下应全为 1)", b, k, p);
    report((b && k && p) ? R_PASS : R_WARN, "Buttons", buf);
}

static void test_power(void)
{
    const uint32_t mv  = bsp_battery_mv();
    const int      lvl = bsp_battery_level();
    const int      raw = digitalRead(BSP_CHARGE_STAT);   // 原始电平，不经"满电即 false"的过滤

    char buf[96];
    snprintf(buf, sizeof(buf), "%u mV  %d%%  charging=%d (GPIO%d raw=%d)",
             (unsigned)mv, lvl, bsp_is_charging(), BSP_CHARGE_STAT, raw);

    // 满电时 bsp_is_charging() 恒为 false（官方逻辑），此时该项无法验证充电检测，
    // 必须看 raw 电平才知道 GPIO3 到底有没有在工作
    Serial.printf("       充电检测：raw=%d（0=充电中）%s\n", raw,
                  lvl == 100 ? "  ← 电池已满，此项无法证伪，需放电后复测" : "");

    // 分压系数已由官方 BSP 确认(×3.0)，但未接电池时读数无意义 —— 用范围粗判
    if (mv >= 3000 && mv <= 4400) {
        report(R_PASS, "Battery", buf);
    } else {
        report(R_WARN, "Battery", buf);   // 超出锂电正常范围，多半没接电池
    }
}

static void test_led(void)
{
    bsp_led_init();
    char buf[64];
    snprintf(buf, sizeof(buf), "GPIO%d x%d，稍后跑灯（请看）",
             BSP_RGB_LED, BSP_RGB_LED_COUNT);
    report(R_PASS, "RGB LED", buf);
}

// ---------------------------------------------------------------------------
void bsp_selftest(void)
{
    s_line = 0;
    s_pass = s_fail = s_warn = 0;

    lcd.fillScreen(TFT_BLACK);
    lcd.setTextSize(1);
    lcd.setTextColor(TFT_WHITE, TFT_BLACK);

    Serial.println("\n===== BSP SELFTEST: Waveshare ESP32-S3-LCD-0.85 =====");

    report(R_PASS, "LCD", "GC9107 已初始化（几何见标定图）");
    test_psram();
    test_flash();
    test_i2c();
    test_sdcard();
    test_wifi();
    test_buttons_idle();
    test_power();
    // 音频：初始化成功与否可自动判定；真正有没有声音只能靠耳朵
    if (bsp_audio_init()) {
        report(R_PASS, "Audio", "ES8311+I2S 初始化成功，即将播放提示音（请听）");
    } else {
        report(R_FAIL, "Audio", "ES8311 或 I2S 初始化失败");
    }
    test_led();

    if (bsp_mic_init()) {
        report(R_PASS, "Mic", "ES7210 初始化成功，进电平表后对着说话验证");
    } else {
        report(R_FAIL, "Mic", "ES7210 初始化失败");
    }

    Serial.printf("===== 结果: %d PASS / %d WARN / %d FAIL =====\n", s_pass, s_warn, s_fail);

    lcd.setCursor(0, 15 * 8);
    lcd.setTextColor(s_fail ? TFT_RED : TFT_GREEN, TFT_BLACK);
    lcd.printf("P%d W%d F%d", s_pass, s_warn, s_fail);
}

// ---------------------------------------------------------------------------
// 实时按键监视器
// ---------------------------------------------------------------------------
struct btn_view_t {
    uint8_t     pin;
    const char* name;
    bool        down;       // 当前是否按下
    bool        seen;       // 自开机以来是否被按到过
};

static btn_view_t s_btns[] = {
    { BSP_BTN_BOOT, "BOOT", false, false },
    { BSP_BTN_KEY,  "KEY ", false, false },
    { BSP_BTN_PWR,  "PWR ", false, false },
};

static const int BTN_ROW_Y = 30;     // 三行按键状态的起始 y
static const int BTN_ROW_H = 22;

static void draw_btn_row(const btn_view_t& b, int idx)
{
    const int y = BTN_ROW_Y + idx * BTN_ROW_H;

    lcd.setTextSize(1);
    lcd.setTextColor(TFT_WHITE, TFT_BLACK);
    lcd.setCursor(4, y + 4);
    lcd.print(b.name);

    // 状态方块：按下=亮绿，松开=暗灰
    lcd.fillRect(46, y, 46, 16, b.down ? TFT_GREEN : TFT_DARKGREY);

    // 曾经按到过的标记
    lcd.setTextColor(b.seen ? TFT_GREEN : TFT_DARKGREY, TFT_BLACK);
    lcd.setCursor(100, y + 4);
    lcd.print(b.seen ? "*" : " ");
}

void bsp_mic_meter(void)
{
    static uint32_t last = 0;
    static uint16_t peak_hold = 0;

    if (!bsp_mic_ready()) return;
    if (millis() - last < 50) return;
    last = millis();

    const uint16_t peak = bsp_mic_peak_level();
    if (peak > peak_hold) peak_hold = peak;
    else                  peak_hold = (uint16_t)(peak_hold * 0.9f);   // 缓慢回落

    const int y = 100;          // 避开上方三行按键状态（30/52/74，每行高 16）
    const int w = lcd.width();
    const int bar  = (int)((uint32_t)peak      * w / 32768);
    const int hold = (int)((uint32_t)peak_hold * w / 32768);

    lcd.fillRect(0, y, w, 10, TFT_BLACK);
    lcd.fillRect(0, y, bar, 10, peak > 8000 ? TFT_RED : TFT_GREEN);
    if (hold > 1) lcd.drawFastVLine(hold - 1, y, 10, TFT_YELLOW);   // 峰值保持线

    lcd.setTextSize(1);
    lcd.setTextColor(TFT_DARKGREY, TFT_BLACK);
    lcd.setCursor(4, y - 10);
    lcd.printf("MIC %5u ", peak);
}

void bsp_button_monitor(void)
{
    static bool     inited = false;
    static uint32_t last   = 0;

    if (!inited) {
        inited = true;
        lcd.fillScreen(TFT_BLACK);
        lcd.setTextSize(1);
        lcd.setTextColor(TFT_CYAN, TFT_BLACK);
        lcd.setCursor(4, 6);
        lcd.print("BUTTON MONITOR");
        lcd.setTextColor(TFT_DARKGREY, TFT_BLACK);
        lcd.setCursor(4, 16);
        lcd.print("press any key");
        for (int i = 0; i < 3; i++) draw_btn_row(s_btns[i], i);

        Serial.println("\n--- 实时按键监视：随时按，按下会立刻打印 ---");
        Serial.printf("空闲电平 BOOT=%d KEY=%d PWR=%d（未按下应全为 1）\n",
                      digitalRead(BSP_BTN_BOOT), digitalRead(BSP_BTN_KEY), digitalRead(BSP_BTN_PWR));
    }

    if (millis() - last < 20) return;    // 20ms 采样，兼作消抖
    last = millis();

    for (int i = 0; i < 3; i++) {
        bool now = bsp_button_pressed(s_btns[i].pin);
        if (now == s_btns[i].down) continue;         // 无变化则不重绘

        s_btns[i].down = now;
        if (now) s_btns[i].seen = true;
        draw_btn_row(s_btns[i], i);
        Serial.printf("%s (GPIO%-2d) %s\n", s_btns[i].name, s_btns[i].pin,
                      now ? "按下" : "松开");
    }
}
