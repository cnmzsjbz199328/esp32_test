#include "bsp_mic.h"
#include "bsp_audio.h"

#include <Wire.h>
#include "driver/i2s.h"

// ---- ES7210 寄存器（取自 esp_codec_dev/device/es7210/es7210_reg.h）----
#define ES7210_RESET_REG00        0x00
#define ES7210_CLOCK_OFF_REG01    0x01
#define ES7210_MAINCLK_REG02      0x02
#define ES7210_POWER_DOWN_REG06   0x06
#define ES7210_OSR_REG07          0x07
#define ES7210_MODE_CONFIG_REG08  0x08
#define ES7210_TIME_CONTROL0_REG09 0x09
#define ES7210_TIME_CONTROL1_REG0A 0x0A
#define ES7210_SDP_INTERFACE1_REG11 0x11
#define ES7210_SDP_INTERFACE2_REG12 0x12
#define ES7210_ADC34_HPF2_REG20   0x20
#define ES7210_ADC34_HPF1_REG21   0x21
#define ES7210_ADC12_HPF1_REG22   0x22
#define ES7210_ADC12_HPF2_REG23   0x23
#define ES7210_ANALOG_REG40       0x40
#define ES7210_MIC12_BIAS_REG41   0x41
#define ES7210_MIC34_BIAS_REG42   0x42
#define ES7210_MIC1_GAIN_REG43    0x43
#define ES7210_MIC2_GAIN_REG44    0x44
#define ES7210_MIC1_POWER_REG47   0x47
#define ES7210_MIC2_POWER_REG48   0x48
#define ES7210_MIC3_POWER_REG49   0x49
#define ES7210_MIC4_POWER_REG4A   0x4A
#define ES7210_MIC12_POWER_REG4B  0x4B
#define ES7210_MIC34_POWER_REG4C  0x4C

static const i2s_port_t I2S_PORT = I2S_NUM_0;   // 与 bsp_audio 同一端口（全双工）
static bool s_ready = false;

// ---------------------------------------------------------------------------
static bool w(uint8_t reg, uint8_t val)
{
    Wire.beginTransmission(BSP_ES7210_ADDR);
    Wire.write(reg);
    Wire.write(val);
    return Wire.endTransmission() == 0;
}

static bool r(uint8_t reg, uint8_t* val)
{
    Wire.beginTransmission(BSP_ES7210_ADDR);
    Wire.write(reg);
    if (Wire.endTransmission(false) != 0) return false;
    if (Wire.requestFrom((int)BSP_ES7210_ADDR, 1) != 1) return false;
    *val = Wire.read();
    return true;
}

// 只改 mask 覆盖的位
static bool upd(uint8_t reg, uint8_t mask, uint8_t val)
{
    uint8_t v;
    if (!r(reg, &v)) return false;
    v = (v & ~mask) | (val & mask);
    return w(reg, v);
}

// ---------------------------------------------------------------------------
bool bsp_mic_init(uint8_t gain_db)
{
    if (s_ready) return true;

    // I2S 由 bsp_audio 统一安装（全双工），这里不重复安装
    if (!bsp_audio_ready()) {
        Serial.println("[mic] 必须先调用 bsp_audio_init()（I2S 全双工由它安装）");
        return false;
    }

    Wire.begin(BSP_I2C_SDA, BSP_I2C_SCL, BSP_I2C_FREQ);
    Wire.beginTransmission(BSP_ES7210_ADDR);
    if (Wire.endTransmission() != 0) {
        Serial.printf("[mic] ES7210 @0x%02X 无应答\n", BSP_ES7210_ADDR);
        return false;
    }

    // 增益寄存器取值：0~14 对应 0~42dB，步进 3dB
    uint8_t gain = gain_db / 3;
    if (gain > 14) gain = 14;

    // ---- 复位与基础配置（对应官方 es7210_open）----
    w(ES7210_RESET_REG00, 0xFF);
    w(ES7210_RESET_REG00, 0x41);
    w(ES7210_CLOCK_OFF_REG01, 0x3F);
    w(ES7210_TIME_CONTROL0_REG09, 0x30);   // 芯片初始化状态周期
    w(ES7210_TIME_CONTROL1_REG0A, 0x30);   // 上电状态周期
    w(ES7210_ADC12_HPF2_REG23, 0x2A);      // 高通滤波器，去直流
    w(ES7210_ADC12_HPF1_REG22, 0x0A);
    w(ES7210_ADC34_HPF2_REG20, 0x0A);
    w(ES7210_ADC34_HPF1_REG21, 0x2A);

    // 从机模式：时钟由 ESP32 提供（reg08 bit0 = 0）
    upd(ES7210_MODE_CONFIG_REG08, 0x01, 0x00);

    w(ES7210_ANALOG_REG40, 0x43);          // 模拟电源，VDDA=3.3V
    w(ES7210_MIC12_BIAS_REG41, 0x70);      // 麦克风偏置 2.87V
    w(ES7210_MIC34_BIAS_REG42, 0x70);
    w(ES7210_OSR_REG07, 0x20);
    w(ES7210_MAINCLK_REG02, 0xC1);

    // ---- 选择 MIC1 + MIC2（两路 = 标准 I2S，不进 TDM）----
    for (int i = 0; i < 4; i++) upd(ES7210_MIC1_GAIN_REG43 + i, 0x10, 0x00);
    w(ES7210_MIC12_POWER_REG4B, 0xFF);
    w(ES7210_MIC34_POWER_REG4C, 0xFF);

    upd(ES7210_CLOCK_OFF_REG01, 0x0B, 0x00);
    w(ES7210_MIC12_POWER_REG4B, 0x00);
    upd(ES7210_MIC1_GAIN_REG43, 0x10, 0x10);
    upd(ES7210_MIC1_GAIN_REG43, 0x0F, gain);
    upd(ES7210_MIC2_GAIN_REG44, 0x10, 0x10);
    upd(ES7210_MIC2_GAIN_REG44, 0x0F, gain);

    w(ES7210_SDP_INTERFACE2_REG12, 0x00);  // 非 TDM

    // ---- 格式：16bit + 标准 I2S ----
    uint8_t iface = 0;
    r(ES7210_SDP_INTERFACE1_REG11, &iface);
    iface = (iface & 0x1F) | 0x60;         // 16 bit
    iface = (iface & 0xFC) | 0x00;         // I2S normal
    w(ES7210_SDP_INTERFACE1_REG11, iface);

    // ---- 启动（对应官方 es7210_start）----
    uint8_t off_reg = 0;
    r(ES7210_CLOCK_OFF_REG01, &off_reg);
    w(ES7210_CLOCK_OFF_REG01, off_reg);
    w(ES7210_POWER_DOWN_REG06, 0x00);
    w(ES7210_ANALOG_REG40, 0x43);
    w(ES7210_MIC1_POWER_REG47, 0x08);
    w(ES7210_MIC2_POWER_REG48, 0x08);
    w(ES7210_MIC3_POWER_REG49, 0x08);
    w(ES7210_MIC4_POWER_REG4A, 0x08);
    w(ES7210_ANALOG_REG40, 0x43);
    w(ES7210_RESET_REG00, 0x71);
    w(ES7210_RESET_REG00, 0x41);

    s_ready = true;
    Serial.printf("[mic] ES7210 ready: MIC1+MIC2, gain=%ddB\n", gain * 3);
    return true;
}

bool bsp_mic_ready(void)
{
    return s_ready;
}

size_t bsp_mic_read(int16_t* out, size_t max_samples, uint32_t timeout_ms)
{
    if (!s_ready) return 0;

    static int16_t stereo[256 * 2];
    size_t got = 0;

    while (got < max_samples) {
        size_t want = max_samples - got;
        if (want > 256) want = 256;

        size_t bytes_read = 0;
        if (i2s_read(I2S_PORT, stereo, want * 2 * sizeof(int16_t),
                     &bytes_read, pdMS_TO_TICKS(timeout_ms)) != ESP_OK) break;
        if (bytes_read == 0) break;

        const size_t frames = bytes_read / (2 * sizeof(int16_t));
        for (size_t i = 0; i < frames; i++) {
            out[got + i] = stereo[i * 2];      // 取左声道（MIC1）
        }
        got += frames;
        if (frames < want) break;
    }
    return got;
}

uint16_t bsp_mic_peak_level(void)
{
    if (!s_ready) return 0;

    static int16_t buf[256];
    const size_t n = bsp_mic_read(buf, 256);

    int32_t peak = 0;
    for (size_t i = 0; i < n; i++) {
        int32_t v = buf[i] < 0 ? -(int32_t)buf[i] : buf[i];
        if (v > peak) peak = v;
    }
    return (uint16_t)(peak > 32767 ? 32767 : peak);
}
