#include <Arduino.h>
#include <driver/i2c.h>
#include <driver/gpio.h>

#include "bsp.h"
#include "bsp_pins.h"

void test_flash(void);
void test_psram(void);
void test_wifi(void);
bool bsp_epd_last_refresh_attempted(void);
bool bsp_epd_last_refresh_ok(void);
uint32_t bsp_epd_last_busy_ms(void);
const char* bsp_epd_last_detail(void);

static bool s_i2c_driver_installed = false;

static void test_epd_control(void)
{
    const int pwr = digitalRead(BSP_PIN_EPD_PWR_EN);
    const int rst = digitalRead(BSP_PIN_EPD_RST);
    const int cs = digitalRead(BSP_PIN_EPD_CS);
    const int busy = digitalRead(BSP_PIN_EPD_BUSY);

    if (!pwr || !rst || !cs) {
        bsp_selftest_report(BSP_SELFTEST_FAIL, "EPD", "pwr%d rst%d cs%d busy%d", pwr, rst, cs, busy);
        return;
    }
    if (!bsp_epd_last_refresh_attempted()) {
        bsp_selftest_report(BSP_SELFTEST_WARN, "EPD", "pwr%d rst%d cs%d busy%d no-refresh", pwr, rst, cs, busy);
        return;
    }

    bsp_selftest_report(bsp_epd_last_refresh_ok() ? BSP_SELFTEST_WARN : BSP_SELFTEST_FAIL,
                        "EPD", "pwr%d rst%d cs%d busy%d %s %lums vis?",
                        pwr, rst, cs, busy, bsp_epd_last_detail(),
                        (unsigned long)bsp_epd_last_busy_ms());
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

static void delete_i2c_driver_if_needed(void)
{
    if (!s_i2c_driver_installed) return;
    i2c_driver_delete(I2C_NUM_0);
    s_i2c_driver_installed = false;
}

static bool print_i2c_line_state(const char* phase)
{
    pinMode(BSP_PIN_I2C_SDA, INPUT);
    pinMode(BSP_PIN_I2C_SCL, INPUT);
    delay(5);
    const int raw_sda = digitalRead(BSP_PIN_I2C_SDA);
    const int raw_scl = digitalRead(BSP_PIN_I2C_SCL);

    pinMode(BSP_PIN_I2C_SDA, INPUT_PULLUP);
    pinMode(BSP_PIN_I2C_SCL, INPUT_PULLUP);
    delay(5);
    const int pu_sda = digitalRead(BSP_PIN_I2C_SDA);
    const int pu_scl = digitalRead(BSP_PIN_I2C_SCL);

    Serial.printf("[probe] I2C lines %-16s raw SDA%d SCL%d | pu SDA%d SCL%d\n",
                  phase, raw_sda, raw_scl, pu_sda, pu_scl);
    return pu_sda == HIGH && pu_scl == HIGH;
}

static esp_err_t install_i2c(uint32_t freq)
{
    const i2c_port_t port = I2C_NUM_0;
    delete_i2c_driver_if_needed();

    i2c_config_t conf = {};
    conf.mode = I2C_MODE_MASTER;
    conf.sda_io_num = (gpio_num_t)BSP_PIN_I2C_SDA;
    conf.scl_io_num = (gpio_num_t)BSP_PIN_I2C_SCL;
    conf.sda_pullup_en = GPIO_PULLUP_ENABLE;
    conf.scl_pullup_en = GPIO_PULLUP_ENABLE;
    conf.master.clk_speed = freq;

    esp_err_t err = i2c_param_config(port, &conf);
    if (err != ESP_OK) return err;
    err = i2c_driver_install(port, conf.mode, 0, 0, 0);
    if (err == ESP_OK) s_i2c_driver_installed = true;
    return err;
}

static bool i2c_probe_addr(uint8_t addr, TickType_t timeout)
{
    i2c_cmd_handle_t cmd = i2c_cmd_link_create();
    i2c_master_start(cmd);
    i2c_master_write_byte(cmd, (addr << 1) | I2C_MASTER_WRITE, true);
    i2c_master_stop(cmd);
    const bool ok = i2c_master_cmd_begin(I2C_NUM_0, cmd, timeout) == ESP_OK;
    i2c_cmd_link_delete(cmd);
    return ok;
}

static void scan_i2c_all(uint32_t freq, const char* label)
{
    char found[128] = {0};
    size_t used = 0;

    if (!print_i2c_line_state(label)) {
        Serial.printf("[probe] I2C scan %-12s skip bus-low\n", label);
        return;
    }

    const esp_err_t err = install_i2c(freq);
    if (err != ESP_OK) {
        Serial.printf("[probe] I2C scan %-12s drvfail %s\n", label, esp_err_to_name(err));
        return;
    }

    for (uint8_t addr = 0x03; addr <= 0x77; addr++) {
        if (!i2c_probe_addr(addr, pdMS_TO_TICKS(10))) continue;
        if (used < sizeof(found) - 5) {
            used += snprintf(found + used, sizeof(found) - used, "%s%02X", used ? " " : "", addr);
        }
    }
    delete_i2c_driver_if_needed();

    if (used == 0) snprintf(found, sizeof(found), "-");
    Serial.printf("[probe] I2C scan %-12s %s\n", label, found);
}

static void i2c_bus_unwedge(void)
{
    delete_i2c_driver_if_needed();

    gpio_config_t cfg = {};
    cfg.pin_bit_mask = (1ULL << BSP_PIN_I2C_SDA) | (1ULL << BSP_PIN_I2C_SCL);
    cfg.mode = GPIO_MODE_INPUT_OUTPUT_OD;
    cfg.pull_up_en = GPIO_PULLUP_ENABLE;
    cfg.pull_down_en = GPIO_PULLDOWN_DISABLE;
    cfg.intr_type = GPIO_INTR_DISABLE;
    gpio_config(&cfg);

    gpio_set_level((gpio_num_t)BSP_PIN_I2C_SDA, 1);
    gpio_set_level((gpio_num_t)BSP_PIN_I2C_SCL, 1);
    delay(5);

    for (int i = 0; i < 16; i++) {
        gpio_set_level((gpio_num_t)BSP_PIN_I2C_SCL, 0);
        delayMicroseconds(8);
        gpio_set_level((gpio_num_t)BSP_PIN_I2C_SCL, 1);
        delayMicroseconds(8);
    }

    gpio_set_level((gpio_num_t)BSP_PIN_I2C_SDA, 0);
    delayMicroseconds(8);
    gpio_set_level((gpio_num_t)BSP_PIN_I2C_SCL, 1);
    delayMicroseconds(8);
    gpio_set_level((gpio_num_t)BSP_PIN_I2C_SDA, 1);
    delay(5);

    Serial.printf("[probe] I2C unwedge done SDA%d SCL%d\n",
                  gpio_get_level((gpio_num_t)BSP_PIN_I2C_SDA),
                  gpio_get_level((gpio_num_t)BSP_PIN_I2C_SCL));
}

static uint8_t probe_i2c_expected(uint32_t freq, bool vbat_on, char* list, size_t list_len)
{
    digitalWrite(BSP_PIN_BAT_CTRL, vbat_on ? HIGH : LOW);
    delay(50);
    reset_touch_official_timing();

    const esp_err_t err = install_i2c(freq);
    if (err != ESP_OK) {
        snprintf(list, list_len, "drvfail:%s", esp_err_to_name(err));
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
            if (i2c_probe_addr(addr, pdMS_TO_TICKS(20))) hits[addr]++;
        }
        delay(20);
    }
    delete_i2c_driver_if_needed();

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

    print_i2c_line_state("boot");
    digitalWrite(BSP_PIN_EPD_PWR_EN, HIGH);
    delay(50);
    print_i2c_line_state("epd_pwr_on");
    digitalWrite(BSP_PIN_BAT_CTRL, LOW);
    delay(50);
    print_i2c_line_state("vbat_off");
    digitalWrite(BSP_PIN_BAT_CTRL, HIGH);
    delay(50);
    print_i2c_line_state("vbat_on");
    reset_touch_official_timing();
    print_i2c_line_state("touch_reset");

    const uint8_t m_off100 = probe_i2c_expected(100000, false, off100, sizeof(off100));
    const uint8_t m_on100 = probe_i2c_expected(100000, true, on100, sizeof(on100));
    const uint8_t m_on400 = probe_i2c_expected(BSP_I2C_FREQ, true, on400, sizeof(on400));

    Serial.printf("[probe] I2C vbat0 100k: %s\n", off100);
    Serial.printf("[probe] I2C vbat1 100k: %s\n", on100);
    Serial.printf("[probe] I2C vbat1 400k: %s\n", on400);

    digitalWrite(BSP_PIN_BAT_CTRL, HIGH);
    reset_touch_official_timing();
    scan_i2c_all(100000, "pre 100k");
    scan_i2c_all(BSP_I2C_FREQ, "pre 400k");
    i2c_bus_unwedge();
    print_i2c_line_state("post_unwedge");
    scan_i2c_all(100000, "post 100k");
    scan_i2c_all(BSP_I2C_FREQ, "post 400k");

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
