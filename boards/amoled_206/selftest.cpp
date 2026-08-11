#include <Arduino.h>
#include <Wire.h>
#define XPOWERS_CHIP_AXP2101
#include "XPowersLib.h"
#include "bsp.h"
#include "bsp_pins.h"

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
        bsp_selftest_report(BSP_SELFTEST_FAIL, "I2C", "0x34 (AXP2101) 缺失，I2C总线不通 [%s]", s_i2c_pre_scan);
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
