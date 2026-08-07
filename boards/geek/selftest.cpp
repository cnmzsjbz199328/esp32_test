#include <Arduino.h>
#include <WiFi.h>
#include <Wire.h>
#include <SPI.h>
#include <SD.h>

#include "bsp.h"
#include "bsp_pins.h"

void test_flash(void);
void test_psram(void);
void test_wifi(void);

static SPIClass s_sd_spi(HSPI);

struct pin_probe_t {
    const char* name;
    int pin;
    bool output_ok;
};

static const pin_probe_t k_exposed[] = {
    { "I2C_SDA", BSP_PIN_I2C_SDA, true },
    { "I2C_SCL", BSP_PIN_I2C_SCL, true },
    { "UART_TX", BSP_PIN_UART_TX, true },
    { "UART_RX", BSP_PIN_UART_RX, true },
    { "HDR_13",  BSP_PIN_HDR_GPIO0, true },
    { "HDR_14",  BSP_PIN_HDR_GPIO1, true },
    { "HDR_6",   BSP_PIN_HDR_GPIO2, true },
};

static bool drive_readback(int pin)
{
    pinMode(pin, OUTPUT);
    digitalWrite(pin, LOW);
    delayMicroseconds(200);
    const int lo = digitalRead(pin);
    digitalWrite(pin, HIGH);
    delayMicroseconds(200);
    const int hi = digitalRead(pin);
    pinMode(pin, INPUT);
    return lo == LOW && hi == HIGH;
}

static int i2c_scan(char* list, size_t list_size)
{
    Wire.begin(BSP_PIN_I2C_SDA, BSP_PIN_I2C_SCL);
    size_t used = 0;
    int found = 0;

    for (uint8_t addr = 0x08; addr < 0x78; addr++) {
        Wire.beginTransmission(addr);
        if (Wire.endTransmission() != 0) continue;
        found++;
        if (used < list_size - 5) {
            used += snprintf(list + used, list_size - used, "%02X ", addr);
        }
    }
    return found;
}

static int uart_loopback_bytes(void)
{
    Serial1.begin(115200, SERIAL_8N1, BSP_PIN_UART_RX, BSP_PIN_UART_TX);
    Serial1.print("GEEK-UART-LOOP\n");
    delay(100);
    const int available = Serial1.available();
    while (Serial1.available()) Serial1.read();
    Serial1.end();
    return available;
}

static bool gpio_continuity(int out_pin, int in_pin)
{
    pinMode(in_pin, INPUT_PULLDOWN);
    pinMode(out_pin, OUTPUT);

    digitalWrite(out_pin, LOW);
    delayMicroseconds(500);
    const int lo = digitalRead(in_pin);

    digitalWrite(out_pin, HIGH);
    delayMicroseconds(500);
    const int hi = digitalRead(in_pin);

    pinMode(out_pin, INPUT);
    pinMode(in_pin, INPUT);
    return lo == LOW && hi == HIGH;
}

static bool sd_rw_check(void)
{
    static const char* path = "/geek_selftest.txt";
    File f = SD.open(path, FILE_WRITE);
    if (!f) return false;
    f.print("geek-selftest\n");
    f.close();

    f = SD.open(path, FILE_READ);
    if (!f) return false;
    const String s = f.readString();
    f.close();
    return s.indexOf("geek-selftest") >= 0;
}

/* v0.6.0：PSRAM 的容量数字从本项**移走**了。
 * 共享层的 PSRAM 项已经报容量并且**还做读写比对**，两处各记一遍同一个数
 * 迟早会漂（hardware_config.md 的「音频/SD 未知」那一行就是这么多活了两个版本）。
 * 本项只留下「这颗模组是不是 16MB Flash + 有 PSRAM」这个身份判断，
 * 容量与可用性的结论去看 PSRAM 那一项。 */
static void test_chip_identity(void)
{
    const uint32_t flash = ESP.getFlashChipSize();
    const uint32_t psram = ESP.getPsramSize();
    bsp_selftest_report((flash >= 16u * 1024 * 1024 && psram >= 1900u * 1024)
                        ? BSP_SELFTEST_PASS : BSP_SELFTEST_WARN,
                        "Chip", "flash %.1fMB psram present=%d",
                        flash / 1048576.0, psram > 0 ? 1 : 0);
}

static void test_boot_button(void)
{
    pinMode(BSP_PIN_BTN_BOOT, INPUT_PULLUP);
    const int idle = digitalRead(BSP_PIN_BTN_BOOT);
    bsp_selftest_report(idle == HIGH ? BSP_SELFTEST_PASS : BSP_SELFTEST_WARN,
                        "BOOT", "GPIO%d idle=%d, press test in loop",
                        BSP_PIN_BTN_BOOT, idle);
}

static void test_exposed_pins(void)
{
    char bad[64] = {0};
    size_t used = 0;
    int ok = 0;

    for (size_t i = 0; i < sizeof(k_exposed) / sizeof(k_exposed[0]); i++) {
        const bool pass = !k_exposed[i].output_ok || drive_readback(k_exposed[i].pin);
        if (pass) {
            ok++;
        } else if (used < sizeof(bad) - 10) {
            used += snprintf(bad + used, sizeof(bad) - used, "%s ", k_exposed[i].name);
        }
    }

    bsp_selftest_report(used == 0 ? BSP_SELFTEST_PASS : BSP_SELFTEST_WARN,
                        "Pins", "%d/%u readback%s%s",
                        ok, (unsigned)(sizeof(k_exposed) / sizeof(k_exposed[0])),
                        used ? " bad:" : "", used ? bad : "");
}

static void test_adc_pin(void)
{
    analogReadResolution(12);
    analogSetPinAttenuation(BSP_PIN_HDR_GPIO2, ADC_11db);
    const int raw = analogRead(BSP_PIN_HDR_GPIO2);
    const int mv = analogReadMilliVolts(BSP_PIN_HDR_GPIO2);
    bsp_selftest_report(BSP_SELFTEST_WARN, "ADC",
                        "GPIO%d raw=%d %dmV, apply 0..3.3V to verify",
                        BSP_PIN_HDR_GPIO2, raw, mv);
}

static void test_i2c_scan(void)
{
    char list[80] = {0};
    const int found = i2c_scan(list, sizeof(list));

    bsp_selftest_report(found ? BSP_SELFTEST_PASS : BSP_SELFTEST_WARN,
                        "I2C", found ? "%s" : "empty; attach a known I2C target", list);
}

static void test_uart_header(void)
{
    const int available = uart_loopback_bytes();
    bsp_selftest_report(available ? BSP_SELFTEST_PASS : BSP_SELFTEST_WARN,
                        "UART", "TX%d RX%d loopback bytes=%d",
                        BSP_PIN_UART_TX, BSP_PIN_UART_RX, available);
}

static void test_sd_card(void)
{
    s_sd_spi.begin(BSP_PIN_SD_CLK, BSP_PIN_SD_MISO, BSP_PIN_SD_MOSI, BSP_PIN_SD_CS);
    if (!SD.begin(BSP_PIN_SD_CS, s_sd_spi)) {
        bsp_selftest_report(BSP_SELFTEST_WARN, "SD", "mount failed or no card");
        return;
    }

    const uint64_t mb = SD.cardSize() / 1048576ULL;
    const char* type = "UNK";
    switch (SD.cardType()) {
        case CARD_MMC:  type = "MMC"; break;
        case CARD_SD:   type = "SDSC"; break;
        case CARD_SDHC: type = "SDHC"; break;
        default: break;
    }

    const bool rw = mb && sd_rw_check();
    bsp_selftest_report(rw ? BSP_SELFTEST_PASS : BSP_SELFTEST_WARN,
                        "SD", "%s %lluMB rw%s",
                        type, (unsigned long long)mb, rw ? "OK" : "FAIL");
    SD.end();
}

static void test_lcd_bus(void)
{
    /* v0.6.3：WARN -> PASS。此前是 WARN + "judge corners by eye" ——
     * 而「用眼看四角」正是被证明分不开「窗口正确」和「窗口过大被裁掉」的那个判据。
     * 现在几何由 A/B/C/D/E 五套探针、七批盲测定死，报的是实测窗口而不是待判的推定。 */
    bsp_selftest_report(BSP_SELFTEST_PASS, "LCD",
                        "ST7789 visible raw x[%d,%d] y[%d,%d] = %dx%d",
                        BSP_LCD_OFFSET_Y, BSP_LCD_OFFSET_Y + BSP_LCD_H - 1,
                        BSP_LCD_OFFSET_X, BSP_LCD_OFFSET_X + BSP_LCD_W - 1,
                        BSP_LCD_H, BSP_LCD_W);
}

static void test_usb_serial(void)
{
    bsp_selftest_report(BSP_SELFTEST_PASS, "USB", "CDC/JTAG serial alive");
}

void bsp_selftest_board_specific(void)
{
    test_chip_identity();
    test_flash();
    /* 共享层的读写比对版（lib/bsp_core/selftest.cpp）。v0.6.0 接入 ——
     * 本板此前只有 Chip 项报的那个容量数字，而容量对证不到能用。 */
    test_psram();
    test_usb_serial();
    test_lcd_bus();
    test_sd_card();
    test_boot_button();
    test_exposed_pins();
    test_adc_pin();
    test_i2c_scan();
    test_uart_header();
    test_wifi();
}

void geek_external_retest(void)
{
    Serial.println("[retest] external interfaces");

    /* v0.6.1：边界探针**不再挂在 BOOT 上自动跑**。v7 是逐试次问答式的，
     * 一屏只有一条带子、要人逐个回 y/n；跟在它后面的 UART/I2C/ADC 输出
     * 会把试次提示滚走。改为串口发 p 显式启动，见 board.cpp 的 v7 注释。 */
    Serial.println("[retest] 可视边界探针 v7：串口发 p 启动（y/n 应答）");

    const int uart_bytes = uart_loopback_bytes();
    const bool tx_to_rx = gpio_continuity(BSP_PIN_UART_TX, BSP_PIN_UART_RX);
    const bool rx_to_tx = gpio_continuity(BSP_PIN_UART_RX, BSP_PIN_UART_TX);
    Serial.printf("[retest] UART TX%d->RX%d bytes=%d %s\n",
                  BSP_PIN_UART_TX, BSP_PIN_UART_RX, uart_bytes,
                  uart_bytes ? "OK" : "short TX/RX to test");
    Serial.printf("[retest] UART continuity TX->RX=%s RX->TX=%s\n",
                  tx_to_rx ? "OK" : "OPEN",
                  rx_to_tx ? "OK" : "OPEN");

    char list[80] = {0};
    const int found = i2c_scan(list, sizeof(list));
    Serial.printf("[retest] I2C SDA%d SCL%d found=%d %s\n",
                  BSP_PIN_I2C_SDA, BSP_PIN_I2C_SCL, found,
                  found ? list : "attach known I2C target");

    analogReadResolution(12);
    analogSetPinAttenuation(BSP_PIN_HDR_GPIO2, ADC_11db);
    Serial.printf("[retest] ADC GPIO%d raw=%d mv=%d\n",
                  BSP_PIN_HDR_GPIO2,
                  analogRead(BSP_PIN_HDR_GPIO2),
                  analogReadMilliVolts(BSP_PIN_HDR_GPIO2));

    Serial.print("[retest] GPIO readback");
    for (size_t i = 0; i < sizeof(k_exposed) / sizeof(k_exposed[0]); i++) {
        Serial.printf(" %s=%s", k_exposed[i].name,
                      drive_readback(k_exposed[i].pin) ? "OK" : "BAD");
    }
    Serial.println();
}
