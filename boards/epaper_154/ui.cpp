#include <Arduino.h>
#include <driver/spi_master.h>
#include <esp_attr.h>
#include <esp_system.h>
#include <stdarg.h>
#include <string.h>
#include "bsp.h"
#include "bsp_pins.h"

/* 
 * 墨水屏 (ePaper) UI 抽象层实现
 * 墨水屏刷新以秒计，且带有严重闪烁与残影问题。
 * 因此在 UI 抽象层中：
 * 1. 所有 printf / status / bar 操作仅在内存/缓冲区累积。
 * 2. bsp_ui_flush() 是唯一触发真正物理刷屏 (Full/Partial Refresh) 的出口。
 * 3. 针对 BSP_UI_REALTIME=0，跳过任何高频实时绘制逻辑。
 */

static char s_frame_buf[16][32];
static int  s_row_count = 0;

static spi_device_handle_t s_epd_spi = nullptr;
static bool s_epd_spi_ready = false;
static bool s_epd_last_refresh_attempted = false;
static bool s_epd_last_refresh_ok = false;
static uint32_t s_epd_last_busy_ms = 0;
static char s_epd_last_detail[48] = "not-run";
/* 掉电判据 —— RTC 慢速内存里的魔数。
 * RTC_NOINIT_ATTR 的变量跨软复位/深睡保留，只有真正断电才会丢失。因此它能回答
 * 「刚才那次到底断没断电」，而复位原因寄存器会被主机打开串口的动作顶掉，不可靠。
 * 用途：判定 v0.6.1 的 I2C bus-low → v0.6.2 四器件应答，是不是原厂固件的残留状态。 */
#define BOOT_MAGIC 0xC01DB007u
RTC_NOINIT_ATTR static uint32_t s_boot_magic;
RTC_NOINIT_ATTR static uint32_t s_boot_count;

static void report_boot_power_state(void)
{
    const bool cold = (s_boot_magic != BOOT_MAGIC);
    if (cold) {
        s_boot_magic = BOOT_MAGIC;
        s_boot_count = 0;
    }
    s_boot_count++;
    Serial.printf("[probe] BOOT %s count=%lu rst=%d\n",
                  cold ? "COLD-power-was-lost" : "WARM-power-never-lost",
                  (unsigned long)s_boot_count, (int)esp_reset_reason());
}

/* 探针用降频值：官方 BSP_EPD_SPI_FREQ 是 40MHz（bsp_pins.h [REF]），v0.6.1 起降到 4MHz
 * 以排除高速 SPI 边沿余量。这是固件调参不是硬件事实，故不进 bsp_pins.h 真值表。 */
#define EPD_SPI_FREQ_PROBE 4000000

static uint32_t s_epd_spi_freq = EPD_SPI_FREQ_PROBE;

static const uint8_t WF_Full_1IN54[159] = {
    0x80, 0x48, 0x40, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x40, 0x48, 0x80, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x80, 0x48, 0x40, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x40, 0x48, 0x80, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x0A, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x08, 0x01, 0x00, 0x08, 0x01, 0x00, 0x02,
    0x0A, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x22, 0x22, 0x22, 0x22, 0x22, 0x22, 0x00, 0x00, 0x00,
    0x22, 0x17, 0x41, 0x00, 0x32, 0x20
};

static void epd_set_last(bool ok, const char* detail, uint32_t busy_ms)
{
    s_epd_last_refresh_attempted = true;
    s_epd_last_refresh_ok = ok;
    s_epd_last_busy_ms = busy_ms;
    /* detail 可能就指向 s_epd_last_detail 自身（init 失败时沿用 epd_spi_init 写入的原因），
     * snprintf 源目标重叠是 UB，故先判同一缓冲区再决定是否拷贝。 */
    if (detail != s_epd_last_detail) {
        snprintf(s_epd_last_detail, sizeof(s_epd_last_detail), "%s", detail);
    }
}

static bool epd_wait_idle(uint32_t timeout_ms, uint32_t* waited_ms)
{
    const uint32_t start = millis();
    while (digitalRead(BSP_PIN_EPD_BUSY) == HIGH) {
        if (millis() - start >= timeout_ms) {
            if (waited_ms) *waited_ms = millis() - start;
            return false;
        }
        delay(5);
    }
    if (waited_ms) *waited_ms = millis() - start;
    return true;
}

static bool epd_spi_init(void)
{
    if (s_epd_spi_ready) return true;

    spi_bus_config_t buscfg = {};
    buscfg.miso_io_num = -1;
    buscfg.mosi_io_num = BSP_PIN_EPD_DIN;
    buscfg.sclk_io_num = BSP_PIN_EPD_CLK;
    buscfg.quadwp_io_num = -1;
    buscfg.quadhd_io_num = -1;
    buscfg.max_transfer_sz = (BSP_EPD_W * BSP_EPD_H) / 8;

    spi_device_interface_config_t devcfg = {};
    devcfg.spics_io_num = -1;
    devcfg.clock_speed_hz = s_epd_spi_freq;
    devcfg.mode = 0;
    devcfg.queue_size = 1;

    esp_err_t err = spi_bus_initialize(SPI2_HOST, &buscfg, SPI_DMA_CH_AUTO);
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) {
        snprintf(s_epd_last_detail, sizeof(s_epd_last_detail), "spi_bus:%s", esp_err_to_name(err));
        return false;
    }
    err = spi_bus_add_device(SPI2_HOST, &devcfg, &s_epd_spi);
    if (err != ESP_OK) {
        snprintf(s_epd_last_detail, sizeof(s_epd_last_detail), "spi_dev:%s", esp_err_to_name(err));
        return false;
    }

    s_epd_spi_ready = true;
    return true;
}

static bool epd_write_byte(uint8_t value)
{
    spi_transaction_t t = {};
    t.length = 8;
    t.tx_buffer = &value;
    return spi_device_polling_transmit(s_epd_spi, &t) == ESP_OK;
}

static bool epd_write_bytes(const uint8_t* data, size_t len)
{
    spi_transaction_t t = {};
    t.length = len * 8;
    t.tx_buffer = data;
    return spi_device_polling_transmit(s_epd_spi, &t) == ESP_OK;
}

static bool epd_command(uint8_t cmd)
{
    digitalWrite(BSP_PIN_EPD_DC, LOW);
    digitalWrite(BSP_PIN_EPD_CS, LOW);
    const bool ok = epd_write_byte(cmd);
    digitalWrite(BSP_PIN_EPD_CS, HIGH);
    return ok;
}

static bool epd_data(uint8_t data)
{
    digitalWrite(BSP_PIN_EPD_DC, HIGH);
    digitalWrite(BSP_PIN_EPD_CS, LOW);
    const bool ok = epd_write_byte(data);
    digitalWrite(BSP_PIN_EPD_CS, HIGH);
    return ok;
}

static bool epd_data_bulk(const uint8_t* data, size_t len)
{
    digitalWrite(BSP_PIN_EPD_DC, HIGH);
    digitalWrite(BSP_PIN_EPD_CS, LOW);
    const bool ok = epd_write_bytes(data, len);
    digitalWrite(BSP_PIN_EPD_CS, HIGH);
    return ok;
}

static bool epd_set_lut(void)
{
    return epd_command(0x32) && epd_data_bulk(WF_Full_1IN54, 153) &&
           epd_command(0x3F) && epd_data(WF_Full_1IN54[153]) &&
           epd_command(0x03) && epd_data(WF_Full_1IN54[154]) &&
           epd_command(0x04) && epd_data(WF_Full_1IN54[155]) &&
           epd_data(WF_Full_1IN54[156]) && epd_data(WF_Full_1IN54[157]) &&
           epd_command(0x2C) && epd_data(WF_Full_1IN54[158]);
}

static bool epd_set_window_and_cursor(void)
{
    return epd_command(0x44) && epd_data(0x00) && epd_data((BSP_EPD_W - 1) >> 3) &&
           epd_command(0x45) && epd_data((BSP_EPD_H - 1) & 0xFF) &&
           epd_data(((BSP_EPD_H - 1) >> 8) & 0xFF) && epd_data(0x00) && epd_data(0x00) &&
           epd_command(0x4E) && epd_data(0x00) &&
           epd_command(0x4F) && epd_data((BSP_EPD_H - 1) & 0xFF) &&
           epd_data(((BSP_EPD_H - 1) >> 8) & 0xFF);
}

/* 电源域探针 —— 用 I2C 双线做仪表。
 * 板上 SDA/SCL 有外部上拉；外设域通电时内部上拉读回为高，断电时器件 ESD 钳位把线拽低。
 * 因此不装 I2C driver 也能判断「这一组电源电平有没有把外设域点起来」。
 * 参照：baseline/factory_epaper_154_boot.log 中 shtc3 ID:0887 证明总线本身完好。 */
static int s_pwr_combo = -1;

static bool epd_rail_is_up(void)
{
    pinMode(BSP_PIN_I2C_SDA, INPUT_PULLUP);
    pinMode(BSP_PIN_I2C_SCL, INPUT_PULLUP);
    delay(5);
    return digitalRead(BSP_PIN_I2C_SDA) == HIGH && digitalRead(BSP_PIN_I2C_SCL) == HIGH;
}

static void epd_apply_power(int combo)
{
    pinMode(BSP_PIN_EPD_PWR_EN, OUTPUT);
    pinMode(BSP_PIN_BAT_CTRL, OUTPUT);
    pinMode(BSP_PIN_PA_EN, OUTPUT);
    digitalWrite(BSP_PIN_EPD_PWR_EN, ((combo >> 2) & 1) ? HIGH : LOW);
    digitalWrite(BSP_PIN_BAT_CTRL,   ((combo >> 1) & 1) ? HIGH : LOW);
    digitalWrite(BSP_PIN_PA_EN,      ( combo       & 1) ? HIGH : LOW);
}

static int epd_probe_power_domain(void)
{
    int winner = -1;

    /* 从 7 (三根全高) 往下扫，全高与原厂 GPIO 配置最接近，命中即优先采用。
     * 停留 1500ms：v0.6.2 首测用 200ms 时 8 组全部 UP，无法归因 —— 负载开关后的储能
     * 电容放不完，读到的是残余电荷而不是「这一组电平真的把域点起来了」。 */
    for (int combo = 7; combo >= 0; combo--) {
        epd_apply_power(combo);
        delay(1500);
        const bool up = epd_rail_is_up();
        Serial.printf("[probe] PWR EPD%d VBAT%d AUD%d -> i2c-rail %s\n",
                      (combo >> 2) & 1, (combo >> 1) & 1, combo & 1, up ? "UP" : "low");
        if (up && winner < 0) winner = combo;
    }

    /* 单变量复核：固定 EPD/VBAT 为高，只翻 AUD(IO42)，连翻两轮看线状态跟不跟随 */
    for (int rep = 0; rep < 2; rep++) {
        for (int aud = 1; aud >= 0; aud--) {
            epd_apply_power(0x6 | aud);
            delay(1500);
            Serial.printf("[probe] PWR isolate AUD%d (EPD1 VBAT1) -> i2c-rail %s\n",
                          aud, epd_rail_is_up() ? "UP" : "low");
        }
    }

    if (winner < 0) {
        Serial.println("[probe] PWR no combo brings i2c rail up, fallback 111");
        winner = 7;
    } else {
        Serial.printf("[probe] PWR winner EPD%d VBAT%d AUD%d\n",
                      (winner >> 2) & 1, (winner >> 1) & 1, winner & 1);
    }

    epd_apply_power(winner);
    delay(200);
    return winner;
}

static bool epd_init_panel(uint32_t* busy_ms)
{
    /* 电源电平由 epd_probe_power_domain() 选定后保持，此处不得再无条件拉高 IO6 */
    delay(20);

    if (!epd_spi_init()) return false;

    digitalWrite(BSP_PIN_EPD_RST, HIGH);
    delay(50);
    digitalWrite(BSP_PIN_EPD_RST, LOW);
    delay(20);
    digitalWrite(BSP_PIN_EPD_RST, HIGH);
    delay(50);

    uint32_t waited = 0;
    if (!epd_wait_idle(2000, &waited)) {
        if (busy_ms) *busy_ms = waited;
        return false;
    }
    if (!epd_command(0x12)) return false;
    if (!epd_wait_idle(3000, &waited)) {
        if (busy_ms) *busy_ms = waited;
        return false;
    }
    if (busy_ms) *busy_ms = waited;

    if (!epd_command(0x01) || !epd_data(0xC7) || !epd_data(0x00) || !epd_data(0x01)) return false;
    if (!epd_command(0x11) || !epd_data(0x01)) return false;
    if (!epd_set_window_and_cursor()) return false;
    if (!epd_command(0x3C) || !epd_data(0x01)) return false;
    if (!epd_command(0x18) || !epd_data(0x80)) return false;
    if (!epd_command(0x22) || !epd_data(0xB1) || !epd_command(0x20)) return false;
    if (!epd_wait_idle(3000, &waited)) {
        if (busy_ms) *busy_ms = waited;
        return false;
    }
    if (!epd_set_window_and_cursor()) return false;
    if (!epd_set_lut()) return false;
    return true;
}

static void epd_make_checker(uint8_t* buf, size_t len)
{
    memset(buf, 0xFF, len);
    for (uint16_t y = 0; y < BSP_EPD_H; y++) {
        for (uint16_t x = 0; x < BSP_EPD_W; x++) {
            const bool border = x < 4 || y < 4 || x >= BSP_EPD_W - 4 || y >= BSP_EPD_H - 4;
            const bool cross = (x >= 96 && x < 104) || (y >= 96 && y < 104);
            const bool checker = ((x / 25) + (y / 25)) & 1;
            if (!border && !cross && !checker) continue;
            const size_t idx = y * (BSP_EPD_W / 8) + (x >> 3);
            buf[idx] &= ~(uint8_t)(0x80 >> (x & 7));
        }
    }
}

static void epd_make_solid(uint8_t* buf, size_t len, bool black)
{
    memset(buf, black ? 0x00 : 0xFF, len);
}

static bool epd_display_buffer(const uint8_t* buf, size_t len, uint32_t* busy_ms)
{
    if (!epd_set_window_and_cursor()) return false;
    if (!epd_command(0x24) || !epd_data_bulk(buf, len)) return false;
    if (!epd_command(0x22) || !epd_data(0xC7) || !epd_command(0x20)) return false;
    return epd_wait_idle(15000, busy_ms);
}

void bsp_ui_init(void)
{
    bsp_ui_clear();
}

void bsp_ui_clear(void)
{
    memset(s_frame_buf, 0, sizeof(s_frame_buf));
    s_row_count = 0;
}

void bsp_ui_printf(const char* fmt, ...)
{
    char buf[128];
    if (s_row_count >= 16) return;

    va_list args;
    va_start(args, fmt);
    vsnprintf(buf, sizeof(buf), fmt, args);
    va_end(args);

    Serial.print(buf);
    snprintf(s_frame_buf[s_row_count], sizeof(s_frame_buf[0]), "%s", buf);
    s_row_count++;
}

void bsp_ui_status(int line, const char* fmt, ...)
{
    if (line < 0 || line >= 16) return;
    va_list args;
    va_start(args, fmt);
    vsnprintf(s_frame_buf[line], sizeof(s_frame_buf[0]), fmt, args);
    va_end(args);
}

void bsp_ui_bar(int slot, uint16_t value, uint16_t max)
{
    // 墨水屏实时 ProgressBar 无效，仅打印数字比例
    bsp_ui_status(10 + slot, "Bar %d: %u/%u", slot, value, max);
}

void bsp_ui_flush(void)
{
    // 在此处调用真实 GxEPD2 / 墨水屏驱动的 display.display(true) 刷屏
    // 实现在刷新完成后再统一输出
}

uint16_t bsp_ui_cols(void) { return 30; }
uint16_t bsp_ui_rows(void) { return 16; }

void bsp_display_calibration_pattern(void)
{
    static uint8_t frame[(BSP_EPD_W * BSP_EPD_H) / 8];
    uint32_t busy_ms = 0;
    uint32_t total_busy_ms = 0;

    report_boot_power_state();

    s_epd_spi_freq = EPD_SPI_FREQ_PROBE;
    s_pwr_combo = epd_probe_power_domain();

    /* 清空 detail：初值 "not-run" 会让下面的 ?: 恒真，把「没跑过」误报成失败原因。
     * 置空后只有 epd_spi_init() 真正写入过原因时才沿用它。 */
    s_epd_last_detail[0] = '\0';
    Serial.printf("[probe] EPD refresh begin black-white-checker spi%lu pwr%d%d%d\n",
                  (unsigned long)s_epd_spi_freq,
                  (s_pwr_combo >> 2) & 1, (s_pwr_combo >> 1) & 1, s_pwr_combo & 1);

    if (!epd_init_panel(&busy_ms)) {
        epd_set_last(false, s_epd_last_detail[0] ? s_epd_last_detail : "initfail", busy_ms);
        Serial.printf("[probe] EPD refresh fail %s busy%lums\n", s_epd_last_detail, (unsigned long)busy_ms);
        return;
    }

    epd_make_solid(frame, sizeof(frame), true);
    bool ok = epd_display_buffer(frame, sizeof(frame), &busy_ms);
    total_busy_ms += busy_ms;
    Serial.printf("[probe] EPD stage black %s busy%lums\n", ok ? "done" : "fail", (unsigned long)busy_ms);
    if (!ok) {
        epd_set_last(false, "black-timeout", total_busy_ms);
        Serial.printf("[probe] EPD refresh fail %s busy%lums\n", s_epd_last_detail, (unsigned long)total_busy_ms);
        return;
    }
    delay(1200);

    epd_make_solid(frame, sizeof(frame), false);
    ok = epd_display_buffer(frame, sizeof(frame), &busy_ms);
    total_busy_ms += busy_ms;
    Serial.printf("[probe] EPD stage white %s busy%lums\n", ok ? "done" : "fail", (unsigned long)busy_ms);
    if (!ok) {
        epd_set_last(false, "white-timeout", total_busy_ms);
        Serial.printf("[probe] EPD refresh fail %s busy%lums\n", s_epd_last_detail, (unsigned long)total_busy_ms);
        return;
    }
    delay(1200);

    epd_make_checker(frame, sizeof(frame));
    ok = epd_display_buffer(frame, sizeof(frame), &busy_ms);
    total_busy_ms += busy_ms;
    Serial.printf("[probe] EPD stage checker %s busy%lums\n", ok ? "done" : "fail", (unsigned long)busy_ms);
    epd_set_last(ok, ok ? "bw-checker-sent" : "checker-timeout", total_busy_ms);
    Serial.printf("[probe] EPD refresh %s %s busy%lums\n",
                  ok ? "done" : "fail", s_epd_last_detail, (unsigned long)total_busy_ms);
}

bool bsp_epd_last_refresh_attempted(void) { return s_epd_last_refresh_attempted; }
bool bsp_epd_last_refresh_ok(void) { return s_epd_last_refresh_ok; }
uint32_t bsp_epd_last_busy_ms(void) { return s_epd_last_busy_ms; }
const char* bsp_epd_last_detail(void) { return s_epd_last_detail; }
