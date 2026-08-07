#include <Arduino.h>
#include <driver/i2c.h>

#include "bsp.h"
#include "bsp_pins.h"

void test_flash(void);
void test_psram(void);
void test_wifi(void);

static void test_epd_control(void)
{
    const int pwr = digitalRead(BSP_PIN_EPD_PWR_EN);
    const int rst = digitalRead(BSP_PIN_EPD_RST);
    const int cs = digitalRead(BSP_PIN_EPD_CS);
    const int busy = digitalRead(BSP_PIN_EPD_BUSY);

    bsp_selftest_report((pwr && rst && cs) ? BSP_SELFTEST_WARN : BSP_SELFTEST_FAIL,
                        "EPD", "pwr%d rst%d cs%d busy%d no-refresh", pwr, rst, cs, busy);
}

static void reset_touch_official_timing(void)
{
    digitalWrite(BSP_PIN_TOUCH_RST, HIGH);
    delay(100);
    digitalWrite(BSP_PIN_TOUCH_RST, LOW);
    delay(100);
    digitalWrite(BSP_PIN_TOUCH_RST, HIGH);
    delay(100);
}

static uint8_t probe_i2c_expected(uint32_t freq, bool vbat_on, char* list, size_t list_len)
{
    digitalWrite(BSP_PIN_BAT_CTRL, vbat_on ? HIGH : LOW);
    delay(50);
    reset_touch_official_timing();

    const i2c_port_t port = I2C_NUM_0;
    i2c_config_t conf = {};
    conf.mode = I2C_MODE_MASTER;
    conf.sda_io_num = (gpio_num_t)BSP_PIN_I2C_SDA;
    conf.scl_io_num = (gpio_num_t)BSP_PIN_I2C_SCL;
    conf.sda_pullup_en = GPIO_PULLUP_ENABLE;
    conf.scl_pullup_en = GPIO_PULLUP_ENABLE;
    conf.master.clk_speed = freq;

    if (i2c_param_config(port, &conf) != ESP_OK ||
        i2c_driver_install(port, conf.mode, 0, 0, 0) != ESP_OK) {
        snprintf(list, list_len, "drvfail");
        return 0;
    }

    const uint8_t expected[] = {
        BSP_TOUCH_I2C_ADDR,
        BSP_RTC_I2C_ADDR,
        BSP_SHTC3_I2C_ADDR,
    };

    uint8_t hits[0x78] = {0};
    for (int pass = 0; pass < 3; pass++) {
        for (size_t i = 0; i < sizeof(expected); i++) {
            const uint8_t addr = expected[i];
            i2c_cmd_handle_t cmd = i2c_cmd_link_create();
            i2c_master_start(cmd);
            i2c_master_write_byte(cmd, (addr << 1) | I2C_MASTER_WRITE, true);
            i2c_master_stop(cmd);
            if (i2c_master_cmd_begin(port, cmd, pdMS_TO_TICKS(20)) == ESP_OK) hits[addr]++;
            i2c_cmd_link_delete(cmd);
        }
        delay(20);
    }
    i2c_driver_delete(port);

    size_t used = 0;
    for (size_t i = 0; i < sizeof(expected); i++) {
        const uint8_t addr = expected[i];
        if (hits[addr] != 3) continue;
        if (used < list_len - 5) {
            used += snprintf(list + used, list_len - used, "%s%02X", used ? " " : "", addr);
        }
    }
    if (used == 0) snprintf(list, list_len, "-");

    return (uint8_t)((hits[BSP_TOUCH_I2C_ADDR] == 3 ? 1 : 0) |
                     (hits[BSP_RTC_I2C_ADDR] == 3 ? 2 : 0) |
                     (hits[BSP_SHTC3_I2C_ADDR] == 3 ? 4 : 0));
}

static void append_miss(char* miss, size_t miss_len, uint8_t mask)
{
    size_t mused = 0;
    if (!(mask & 1) && mused < miss_len - 5) mused += snprintf(miss + mused, miss_len - mused, "%s%02X", mused ? " " : "", BSP_TOUCH_I2C_ADDR);
    if (!(mask & 2) && mused < miss_len - 5) mused += snprintf(miss + mused, miss_len - mused, "%s%02X", mused ? " " : "", BSP_RTC_I2C_ADDR);
    if (!(mask & 4) && mused < miss_len - 5) mused += snprintf(miss + mused, miss_len - mused, "%s%02X", mused ? " " : "", BSP_SHTC3_I2C_ADDR);
    if (mused == 0) snprintf(miss, miss_len, "-");
}

static void test_i2c(void)
{
    char off100[24] = {0};
    char on100[24] = {0};
    char on400[24] = {0};

    const uint8_t m_off100 = probe_i2c_expected(100000, false, off100, sizeof(off100));
    const uint8_t m_on100 = probe_i2c_expected(100000, true, on100, sizeof(on100));
    const uint8_t m_on400 = probe_i2c_expected(BSP_I2C_FREQ, true, on400, sizeof(on400));

    Serial.printf("[probe] I2C vbat0 100k: %s\n", off100);
    Serial.printf("[probe] I2C vbat1 100k: %s\n", on100);
    Serial.printf("[probe] I2C vbat1 400k: %s\n", on400);

    const uint8_t best = (m_on400 == 7 || m_on400 >= m_on100) ? m_on400 : m_on100;
    char miss[24] = {0};
    append_miss(miss, sizeof(miss), best);

    bsp_selftest_report(best == 0 ? BSP_SELFTEST_FAIL : (best == 7 ? BSP_SELFTEST_PASS : BSP_SELFTEST_WARN),
                        "I2C", "%s| miss:%s", best == m_on400 ? on400 : on100, miss);
}

static void test_buttons_idle(void)
{
    const int boot = digitalRead(BSP_PIN_BTN_BOOT);
    const int pwr = digitalRead(BSP_PIN_BAT_KEY);
    bsp_selftest_report((boot && pwr) ? BSP_SELFTEST_PASS : BSP_SELFTEST_WARN,
                        "Btn", "idle BOOT%d PWR%d", boot, pwr);
}

void bsp_selftest_board_specific(void)
{
    test_psram();
    test_flash();
    test_epd_control();
    test_i2c();
    test_wifi();
    test_buttons_idle();
}
