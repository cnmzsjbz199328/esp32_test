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

static void test_i2c(void)
{
    digitalWrite(BSP_PIN_TOUCH_RST, LOW);
    delay(20);
    digitalWrite(BSP_PIN_TOUCH_RST, HIGH);
    delay(100);

    const i2c_port_t port = I2C_NUM_0;
    i2c_config_t conf = {};
    conf.mode = I2C_MODE_MASTER;
    conf.sda_io_num = (gpio_num_t)BSP_PIN_I2C_SDA;
    conf.scl_io_num = (gpio_num_t)BSP_PIN_I2C_SCL;
    conf.sda_pullup_en = GPIO_PULLUP_ENABLE;
    conf.scl_pullup_en = GPIO_PULLUP_ENABLE;
    conf.master.clk_speed = BSP_I2C_FREQ;

    if (i2c_param_config(port, &conf) != ESP_OK ||
        i2c_driver_install(port, conf.mode, 0, 0, 0) != ESP_OK) {
        bsp_selftest_report(BSP_SELFTEST_FAIL, "I2C", "driver init failed");
        return;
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

    char list[80] = {0};
    char miss[24] = {0};
    size_t used = 0;
    size_t mused = 0;
    int stable = 0;

    for (uint8_t addr = 0x08; addr < 0x78; addr++) {
        if (hits[addr] != 3) continue;
        stable++;
        if (used < sizeof(list) - 5) {
            used += snprintf(list + used, sizeof(list) - used, "%02X ", addr);
        }
    }

    for (size_t i = 0; i < sizeof(expected); i++) {
        if (hits[expected[i]] == 3) continue;
        if (mused < sizeof(miss) - 5) {
            mused += snprintf(miss + mused, sizeof(miss) - mused, "%02X ", expected[i]);
        }
    }

    bsp_selftest_report(stable == 0 ? BSP_SELFTEST_FAIL : (mused ? BSP_SELFTEST_WARN : BSP_SELFTEST_PASS),
                        "I2C", "%s| miss:%s", used ? list : "-", mused ? miss : "-");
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
