#include <Arduino.h>
#include <Wire.h>
#include <string.h>
#define XPOWERS_CHIP_AXP2101
#include "XPowersLib.h"
#include "bsp.h"
#include "bsp_pins.h"
#include "touch.h"
#include "imu.h"
#include "sdcard.h"
#include "audio.h"

static XPowersAXP2101 s_pmic;
static bool s_pmic_ready = false;
static char s_i2c_pre_scan[128] = {0};
static char s_i2c_post_scan[128] = {0};

static int i2c_scan_bus(char* list, size_t list_size)
{
    // 拉高 TP_RST (GPIO 9)，使触摸芯片出复位状态
    pinMode(BSP_PIN_TOUCH_RST, OUTPUT);
    digitalWrite(BSP_PIN_TOUCH_RST, HIGH);
    delay(10);

    Wire.begin(BSP_PIN_I2C_SDA, BSP_PIN_I2C_SCL);
    size_t used = 0;
    int found = 0;
    list[0] = '\0';

    for (uint8_t addr = 0x08; addr < 0x78; addr++) {
        Wire.beginTransmission(addr);
        if (Wire.endTransmission() == 0) {
            found++;
            if (used < list_size - 6) {
                used += snprintf(list + used, list_size - used, "%02X ", addr);
            }
        }
    }
    return found;
}

// 阶段 2：I2C 普查（PMIC 开轨前）
void test_i2c_pre_power(void)
{
    int found = i2c_scan_bus(s_i2c_pre_scan, sizeof(s_i2c_pre_scan));
    
    // 检查 0x34 (AXP2101) 是否在总线上（PMIC 自身带电，必须出现）
    bool has_axp = (strstr(s_i2c_pre_scan, "34") != NULL);

    if (!has_axp) {
        pinMode(BSP_PIN_I2C_SDA, INPUT_PULLUP);
        pinMode(BSP_PIN_I2C_SCL, INPUT_PULLUP);
        delay(2);
        const int sda = digitalRead(BSP_PIN_I2C_SDA);
        const int scl = digitalRead(BSP_PIN_I2C_SCL);
        bsp_selftest_report(BSP_SELFTEST_FAIL, "I2C", "0x34 missing scan[%s] SDA=%d SCL=%d",
                            s_i2c_pre_scan, sda, scl);
    } else {
        bsp_selftest_report(BSP_SELFTEST_PASS, "I2C", "预扫 %d 器件: %s", found, s_i2c_pre_scan);
    }
}

// 阶段 3a：AXP2101 只读测试（芯片 ID / ADC 使能 / VBUS 读数）
void test_pmic_read_only(void)
{
    Wire.begin(BSP_PIN_I2C_SDA, BSP_PIN_I2C_SCL);
    if (!s_pmic.begin(Wire, AXP2101_SLAVE_ADDRESS, BSP_PIN_I2C_SDA, BSP_PIN_I2C_SCL)) {
        bsp_selftest_report(BSP_SELFTEST_FAIL, "PMIC", "AXP2101 0x34 通讯失败");
        s_pmic_ready = false;
        return;
    }

    s_pmic_ready = true;
    uint8_t chip_id = s_pmic.getChipID();

    // 使能 5 路 ADC 测量
    s_pmic.enableTemperatureMeasure();
    s_pmic.enableBattDetection();
    s_pmic.enableVbusVoltageMeasure();
    s_pmic.enableBattVoltageMeasure();
    s_pmic.enableSystemVoltageMeasure();

    uint16_t vbus = s_pmic.getVbusVoltage();
    uint16_t vbat = s_pmic.getBattVoltage();
    uint16_t vsys = s_pmic.getSystemVoltage();

    // 判读：插着 USB 时 VBUS 应该在 4000mV~5500mV 范围
    bool vbus_ok = (vbus >= 4000 && vbus <= 5500);

    bsp_selftest_report(vbus_ok ? BSP_SELFTEST_PASS : BSP_SELFTEST_WARN,
                        "PMIC", "ID=0x%02X VBUS=%umV VBAT=%umV SYS=%umV",
                        chip_id, vbus, vbat, vsys);
}

// 阶段 3b：AXP2101 开轨序列与二次 I2C 扫描对比
void test_pmic_enable_rails(void)
{
    if (!s_pmic_ready) {
        bsp_selftest_report(BSP_SELFTEST_FAIL, "PMIC-R", "AXP2101 未就绪，跳过");
        return;
    }

    // 执行官方 Demo 初始化与中断配置
    s_pmic.disableIRQ(XPOWERS_AXP2101_ALL_IRQ);
    s_pmic.setChargeTargetVoltage(XPOWERS_AXP2101_CHG_VOL_4V2);
    s_pmic.clearIrqStatus();
    s_pmic.enableIRQ(XPOWERS_AXP2101_PKEY_SHORT_IRQ);

    // 开启供电后再次扫描 I2C
    int found_post = i2c_scan_bus(s_i2c_post_scan, sizeof(s_i2c_post_scan));
    bsp_selftest_report(BSP_SELFTEST_PASS, "I2C-PWR", "开轨后扫 %d 器件: %s", found_post, s_i2c_post_scan);
}

void test_touch(void)
{
    if (strstr(s_i2c_post_scan, "38") == NULL && strstr(s_i2c_pre_scan, "38") == NULL) {
        bsp_selftest_report(BSP_SELFTEST_FAIL, "Touch", "FT3168 0x%02X 未扫描到", BSP_TOUCH_I2C_ADDR);
        return;
    }

    if (!bsp_touch_init()) {
        bsp_selftest_report(BSP_SELFTEST_FAIL, "Touch", "FT3168 0x%02X 初始化/读写失败", BSP_TOUCH_I2C_ADDR);
        return;
    }

    const uint8_t id = bsp_touch_device_id();
    uint8_t raw[7] = {0};
    if (!bsp_touch_raw(raw)) {
        bsp_selftest_report(BSP_SELFTEST_FAIL, "Touch", "FT3168 raw 读失败");
        return;
    }

    if (id != BSP_FT3168_DEVICE_ID) {
        bsp_selftest_report(BSP_SELFTEST_FAIL, "Touch", "id %02X != 期望 %02X", id, BSP_FT3168_DEVICE_ID);
        return;
    }

    bsp_selftest_report(BSP_SELFTEST_WARN, "Touch", "FT3168 id%02X raw n%u, 需手指确认坐标",
                        id, raw[0] & 0x0F);
}

void test_touch_int(void)
{
    if (!bsp_touch_ready()) {
        bsp_selftest_report(BSP_SELFTEST_FAIL, "TpInt", "Touch 未就绪，跳过");
        return;
    }

    const int idle = digitalRead(BSP_PIN_TOUCH_INT);
    uint16_t low = 0;
    uint16_t edges = 0;
    int last = idle;
    const uint32_t until = millis() + 900;
    while (millis() < until) {
        const int v = digitalRead(BSP_PIN_TOUCH_INT);
        if (v == LOW) low++;
        if (v != last) {
            edges++;
            last = v;
        }
        delay(2);
    }
    bsp_selftest_report(BSP_SELFTEST_WARN,
                        "TpInt", "IO%d idle=%d low%u edge%u, 采样窗内触摸可见变化",
                        BSP_PIN_TOUCH_INT, idle, low, edges);
}

void test_imu(void)
{
    if (strstr(s_i2c_post_scan, "6B") == NULL && strstr(s_i2c_pre_scan, "6B") == NULL) {
        bsp_selftest_report(BSP_SELFTEST_FAIL, "IMU", "QMI8658 0x%02X 未扫描到", BSP_QMI8658_ADDR);
        return;
    }

    if (!bsp_imu_init()) {
        bsp_selftest_report(BSP_SELFTEST_FAIL, "IMU", "QMI8658 0x%02X 初始化失败", BSP_QMI8658_ADDR);
        return;
    }

    uint8_t id0 = 0, id1 = 0;
    if (!bsp_imu_chip_ids(&id0, &id1)) {
        bsp_selftest_report(BSP_SELFTEST_FAIL, "IMU", "WHOAMI 读取失败");
        return;
    }
    if (id0 != BSP_QMI8658_CHIP_ID) {
        bsp_selftest_report(BSP_SELFTEST_FAIL, "IMU", "WHOAMI %02X != 期望 %02X",
                            id0, BSP_QMI8658_CHIP_ID);
        return;
    }

    bsp_imu_raw_t raw;
    if (!bsp_imu_read(&raw)) {
        bsp_selftest_report(BSP_SELFTEST_FAIL, "IMU", "身份确认但 raw 读失败");
        return;
    }

    const uint32_t mg = bsp_imu_accel_mg(16);
    const bool gravity_ok = (mg >= 850 && mg <= 1150);
    bsp_selftest_report(gravity_ok ? BSP_SELFTEST_PASS : BSP_SELFTEST_WARN,
                        "IMU", "QMI8658 id%02X rev%02X |a|=%umg raw %d,%d,%d",
                        id0, id1, (unsigned)mg, raw.ax, raw.ay, raw.az);
}

static uint8_t bcd_to_u8(uint8_t v)
{
    return (uint8_t)(((v >> 4) * 10) + (v & 0x0F));
}

static bool bcd_in_range(uint8_t v, uint8_t max)
{
    return (v & 0x0F) <= 9 && ((v >> 4) & 0x0F) <= 9 && bcd_to_u8(v) <= max;
}

static bool pcf_read(uint8_t reg, uint8_t* out, size_t len)
{
    Wire.begin(BSP_PIN_I2C_SDA, BSP_PIN_I2C_SCL, BSP_I2C_FREQ);
    Wire.beginTransmission(BSP_PCF85063_ADDR);
    Wire.write(reg);
    if (Wire.endTransmission(false) != 0) return false;
    if (Wire.requestFrom((int)BSP_PCF85063_ADDR, (int)len) != (int)len) return false;
    for (size_t i = 0; i < len; i++) out[i] = Wire.read();
    return true;
}

static bool pcf_write_reg(uint8_t reg, uint8_t value)
{
    Wire.begin(BSP_PIN_I2C_SDA, BSP_PIN_I2C_SCL, BSP_I2C_FREQ);
    Wire.beginTransmission(BSP_PCF85063_ADDR);
    Wire.write(reg);
    Wire.write(value);
    return Wire.endTransmission() == 0;
}

void test_rtc(void)
{
    if (strstr(s_i2c_post_scan, "51") == NULL && strstr(s_i2c_pre_scan, "51") == NULL) {
        bsp_selftest_report(BSP_SELFTEST_FAIL, "RTC", "PCF85063 0x%02X 未扫描到", BSP_PCF85063_ADDR);
        return;
    }

    uint8_t a[7] = {0};
    uint8_t b[7] = {0};
    if (!pcf_read(BSP_PCF85063_SEC_REG, a, sizeof(a))) {
        bsp_selftest_report(BSP_SELFTEST_FAIL, "RTC", "time read-fail");
        return;
    }
    delay(1100);
    if (!pcf_read(BSP_PCF85063_SEC_REG, b, sizeof(b))) {
        bsp_selftest_report(BSP_SELFTEST_FAIL, "RTC", "time read2-fail");
        return;
    }

    uint8_t ram_old = 0;
    uint8_t ram_new = 0;
    const bool ram_ok = pcf_read(BSP_PCF85063_RAM_REG, &ram_old, 1) &&
                        pcf_write_reg(BSP_PCF85063_RAM_REG, (uint8_t)(ram_old ^ 0xA5)) &&
                        pcf_read(BSP_PCF85063_RAM_REG, &ram_new, 1) &&
                        pcf_write_reg(BSP_PCF85063_RAM_REG, ram_old) &&
                        ram_new == (uint8_t)(ram_old ^ 0xA5);

    const uint8_t sec_a = a[0] & 0x7F;
    const uint8_t sec_b = b[0] & 0x7F;
    const bool os = (a[0] & 0x80) || (b[0] & 0x80);
    const bool valid = bcd_in_range(sec_a, 59) && bcd_in_range(sec_b, 59) &&
                       bcd_in_range(a[1] & 0x7F, 59) && bcd_in_range(b[1] & 0x7F, 59) &&
                       bcd_in_range(a[2] & 0x3F, 23) && bcd_in_range(b[2] & 0x3F, 23) &&
                       bcd_in_range(a[3] & 0x3F, 31) && bcd_in_range(b[3] & 0x3F, 31) &&
                       bcd_in_range(a[5] & 0x1F, 12) && bcd_in_range(b[5] & 0x1F, 12) &&
                       bcd_in_range(a[6], 99) && bcd_in_range(b[6], 99);
    const uint8_t sa = bcd_to_u8(sec_a);
    const uint8_t sb = bcd_to_u8(sec_b);
    const uint8_t delta = (uint8_t)((sb + 60 - sa) % 60);

    Serial.printf("[probe] RTC raw %02X %02X %02X %02X %02X %02X %02X -> %02X %02X %02X %02X %02X %02X %02X delta%u os%d ram%s\n",
                  a[0], a[1], a[2], a[3], a[4], a[5], a[6],
                  b[0], b[1], b[2], b[3], b[4], b[5], b[6],
                  delta, os ? 1 : 0, ram_ok ? "OK" : "BAD");

    if (!valid) {
        bsp_selftest_report(BSP_SELFTEST_WARN, "RTC", "bcd-invalid raw%02X%02X%02X", b[2], b[1], b[0]);
        return;
    }

    const bool tick_ok = (delta >= 1 && delta <= 3);
    bsp_selftest_report((tick_ok && ram_ok && !os) ? BSP_SELFTEST_PASS : BSP_SELFTEST_WARN,
                        "RTC", "%02u:%02u:%02u d%02u m%02u y%02u +%us os%d ram%s",
                        bcd_to_u8(b[2] & 0x3F), bcd_to_u8(b[1] & 0x7F), sb,
                        bcd_to_u8(b[3] & 0x3F), bcd_to_u8(b[5] & 0x1F), bcd_to_u8(b[6]),
                        delta, os ? 1 : 0, ram_ok ? "OK" : "BAD");
}

void test_sd(void)
{
    if (!bsp_sd_init()) {
        bsp_selftest_report(BSP_SELFTEST_WARN, "SD", "mount failed (no card?)");
        return;
    }

    const uint64_t mb = bsp_sd_size_mb();
    const bool rw = bsp_sd_rw_check();
    bsp_selftest_report(rw ? BSP_SELFTEST_PASS : BSP_SELFTEST_WARN,
                        "SD", "%s %lluMB rw%s", bsp_sd_type(),
                        (unsigned long long)mb, rw ? "OK" : "FAIL");
    bsp_sd_deinit();
}

/* ── Audio / Mic ───────────────────────────────────────────
 * v0.14.0 实机已确认「听得见、peak 随声音变化」，引脚也据此升了 [OK]，
 * **但这两项仍然恒为 WARN，且这不再是「还没验过」的意思。**
 * 这段代码在运行时判不出 I2S 六根线接没接对：chip-id 只证明 I2C 上那颗是 ES8311，
 * peak 非 0 底噪和串扰也做得到。把它改成 PASS 只会在下一次真的接错时
 * 报出一个绿色的假象。WARN 在这里的含义是「机器判不了，得靠耳朵」。 */
void test_audio(void)
{
    uint8_t id1 = 0, id2 = 0;
    if (!bsp_audio_ready() && !bsp_audio_init(BSP_I2S_RATE, 65)) {
        bsp_selftest_report(BSP_SELFTEST_FAIL, "Audio", "ES8311 init-fail");
        return;
    }
    bsp_audio_chip_id(&id1, &id2);
    bsp_audio_tone(1000, 350, 28);
    const bool id_ok = (id1 == BSP_ES8311_CHIP_ID1 && id2 == BSP_ES8311_CHIP_ID2);
    bsp_selftest_report(id_ok ? BSP_SELFTEST_WARN : BSP_SELFTEST_FAIL,
                        "Audio", "ES8311 id%02X%02X 1k tone, 需听感确认",
                        id1, id2);
}

void test_mic(void)
{
    if (!bsp_mic_ready() && !bsp_mic_init(24)) {
        bsp_selftest_report(BSP_SELFTEST_FAIL, "Mic", "ES7210 init-fail");
        return;
    }
    uint16_t peak = 0;
    for (uint8_t i = 0; i < 12; i++) {
        const uint16_t p = bsp_mic_peak_level();
        if (p > peak) peak = p;
        delay(40);
    }
    bsp_selftest_report(peak ? BSP_SELFTEST_WARN : BSP_SELFTEST_FAIL,
                        "Mic", "ES7210 peak%u, 需说话/敲击确认", peak);
}
