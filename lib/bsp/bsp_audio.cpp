#include "bsp_audio.h"

#include <Wire.h>
#include <math.h>
#include "driver/i2s.h"        // Arduino core 2.x = IDF 4.4，用 legacy I2S API
#include "es8311.h"

static const i2s_port_t I2S_PORT = I2S_NUM_0;
static const int MCLK_MULTIPLE   = 256;   // 官方示例值：MCLK = 256 × fs

static es8311_handle_t s_es      = nullptr;
static uint32_t        s_rate    = 0;
static bool            s_ready   = false;

// ---------------------------------------------------------------------------
static bool codec_init(uint32_t sample_rate, int volume)
{
    // Waveshare 改版的 es8311 走 Arduino Wire，必须先 begin
    Wire.begin(BSP_I2C_SDA, BSP_I2C_SCL, BSP_I2C_FREQ);

    // 先探一下在不在，省得后面一串 I2C 超时
    Wire.beginTransmission(BSP_ES8311_ADDR);
    if (Wire.endTransmission() != 0) {
        Serial.printf("[audio] ES8311 @0x%02X 无应答\n", BSP_ES8311_ADDR);
        return false;
    }

    s_es = es8311_create(I2C_NUM_0, BSP_ES8311_ADDR);
    if (!s_es) {
        Serial.println("[audio] es8311_create 失败");
        return false;
    }

    es8311_clock_config_t clk = {};
    clk.mclk_inverted      = false;
    clk.sclk_inverted      = false;
    clk.mclk_from_mclk_pin = true;                        // MCLK 走独立引脚 GPIO8
    clk.mclk_frequency     = sample_rate * MCLK_MULTIPLE;
    clk.sample_frequency   = sample_rate;

    if (es8311_init(s_es, &clk, ES8311_RESOLUTION_16, ES8311_RESOLUTION_16) != ESP_OK) {
        Serial.println("[audio] es8311_init 失败");
        return false;
    }
    es8311_sample_frequency_config(s_es, sample_rate * MCLK_MULTIPLE, sample_rate);
    es8311_voice_volume_set(s_es, volume, nullptr);
    es8311_microphone_config(s_es, false);   // 模拟麦，暂不使用
    return true;
}

static bool i2s_init(uint32_t sample_rate)
{
    i2s_config_t cfg = {};
    // 全双工：ES8311(放音) 与 ES7210(录音) 共用 MCLK/BCLK/LRCK，
    // 必须在同一个 I2S 端口上同时开 TX 和 RX，不能各占一个端口（时钟脚会打架）
    cfg.mode                 = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_TX | I2S_MODE_RX);
    cfg.sample_rate          = sample_rate;
    cfg.bits_per_sample      = I2S_BITS_PER_SAMPLE_16BIT;
    cfg.channel_format       = I2S_CHANNEL_FMT_RIGHT_LEFT;   // 双声道，单声道数据复制两份
    cfg.communication_format = I2S_COMM_FORMAT_STAND_I2S;
    cfg.intr_alloc_flags     = ESP_INTR_FLAG_LEVEL1;
    cfg.dma_buf_count        = 8;
    cfg.dma_buf_len          = 256;
    cfg.use_apll             = false;
    cfg.tx_desc_auto_clear   = true;
    cfg.fixed_mclk           = sample_rate * MCLK_MULTIPLE;  // ES8311 需要 MCLK
    cfg.mclk_multiple        = I2S_MCLK_MULTIPLE_256;

    if (i2s_driver_install(I2S_PORT, &cfg, 0, nullptr) != ESP_OK) {
        Serial.println("[audio] i2s_driver_install 失败");
        return false;
    }

    i2s_pin_config_t pins = {};
    pins.mck_io_num   = BSP_I2S_MCLK;
    pins.bck_io_num   = BSP_I2S_BCLK;
    pins.ws_io_num    = BSP_I2S_LRCK;
    pins.data_out_num = BSP_I2S_DOUT;
    pins.data_in_num  = BSP_I2S_DIN;         // ES7210 录音数据线

    if (i2s_set_pin(I2S_PORT, &pins) != ESP_OK) {
        Serial.println("[audio] i2s_set_pin 失败");
        i2s_driver_uninstall(I2S_PORT);
        return false;
    }
    i2s_zero_dma_buffer(I2S_PORT);
    return true;
}

// ---------------------------------------------------------------------------
bool bsp_audio_init(uint32_t sample_rate, int volume)
{
    if (s_ready) return true;

    pinMode(BSP_PA_CTRL, OUTPUT);
    digitalWrite(BSP_PA_CTRL, LOW);      // 先关功放，等 I2S 稳定再开，避免上电爆音

    if (!codec_init(sample_rate, volume)) return false;
    if (!i2s_init(sample_rate))           return false;

    s_rate  = sample_rate;
    s_ready = true;
    Serial.printf("[audio] ready: %lu Hz, vol=%d\n", (unsigned long)sample_rate, volume);
    return true;
}

void bsp_audio_deinit(void)
{
    if (!s_ready) return;
    bsp_audio_amp(false);
    i2s_driver_uninstall(I2S_PORT);
    if (s_es) { es8311_delete(s_es); s_es = nullptr; }
    s_ready = false;
}

void bsp_audio_set_volume(int volume)
{
    if (s_es) es8311_voice_volume_set(s_es, volume, nullptr);
}

void bsp_audio_amp(bool on)
{
    digitalWrite(BSP_PA_CTRL, on ? HIGH : LOW);
}

bool bsp_audio_ready(void)
{
    return s_ready;
}

size_t bsp_audio_write_mono(const int16_t* samples, size_t count)
{
    if (!s_ready) return 0;

    static int16_t stereo[256 * 2];
    size_t done = 0;

    while (done < count) {
        size_t n = count - done;
        if (n > 256) n = 256;

        for (size_t i = 0; i < n; i++) {
            stereo[i * 2]     = samples[done + i];
            stereo[i * 2 + 1] = samples[done + i];
        }

        size_t written = 0;
        i2s_write(I2S_PORT, stereo, n * 2 * sizeof(int16_t), &written, portMAX_DELAY);
        done += n;
    }
    return done;
}

void bsp_audio_tone(uint32_t freq_hz, uint32_t duration_ms, uint8_t amplitude_pct)
{
    if (!s_ready) return;

    if (amplitude_pct > 100) amplitude_pct = 100;
    const int16_t amp = (int16_t)(32767.0f * amplitude_pct / 100.0f);
    const size_t  total = (size_t)((uint64_t)s_rate * duration_ms / 1000);

    bsp_audio_amp(true);

    static int16_t buf[256];
    float phase = 0.0f;
    const float step = 2.0f * PI * freq_hz / s_rate;

    for (size_t done = 0; done < total; ) {
        size_t n = total - done;
        if (n > 256) n = 256;

        for (size_t i = 0; i < n; i++) {
            buf[i] = (int16_t)(amp * sinf(phase));
            phase += step;
            if (phase > 2.0f * PI) phase -= 2.0f * PI;   // 防止长时间累积误差
        }
        bsp_audio_write_mono(buf, n);
        done += n;
    }

    // 收尾静音，避免 DMA 里残留的最后一段反复播放产生咔哒声
    memset(buf, 0, sizeof(buf));
    bsp_audio_write_mono(buf, 256);
    bsp_audio_amp(false);
}

void bsp_audio_beep_startup(void)
{
    bsp_audio_tone(523, 120);   // C5
    bsp_audio_tone(659, 120);   // E5
    bsp_audio_tone(784, 200);   // G5
}
