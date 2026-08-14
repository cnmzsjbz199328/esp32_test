#include "bt_audio.h"

#include <BluetoothA2DPSource.h>
#include <MP3DecoderHelix.h>
#include <math.h>
#include "bsp.h"

using namespace libhelix;

// A2DP source output is fixed at 44.1kHz stereo 16-bit; there is no
// resampler here, so a stream encoded at any other rate will play back
// at the wrong pitch/speed. Logged once per stream via s_mp3_rate_warned.
static constexpr int kA2dpSampleRate = 44100;

#ifndef BSP_BT_SPEAKER_NAME
#define BSP_BT_SPEAKER_NAME "Your Speaker"
#endif

static BluetoothA2DPSource s_a2dp;
static BtAudioState s_state = BtAudioState::Stopped;
static bool s_started = false;
static uint32_t s_last_log_ms = 0;

static constexpr size_t kPcmBufferBytes = 12 * 1024;
static uint8_t s_pcm[kPcmBufferBytes];
static volatile size_t s_read_pos = 0;
static volatile size_t s_write_pos = 0;
static portMUX_TYPE s_pcm_mux = portMUX_INITIALIZER_UNLOCKED;
static volatile uint32_t s_dropped_bytes_total = 0;
static bool s_mp3_started = false;
static bool s_mp3_rate_warned = false;
static int s_mp3_sample_rate = 0;

static size_t ring_used_locked()
{
    if (s_write_pos >= s_read_pos) return s_write_pos - s_read_pos;
    return kPcmBufferBytes - s_read_pos + s_write_pos;
}

static size_t ring_free_locked()
{
    return kPcmBufferBytes - ring_used_locked() - 1;
}

static int32_t a2dp_data_callback(uint8_t* data, int32_t len)
{
    int32_t copied = 0;
    portENTER_CRITICAL(&s_pcm_mux);
    while (copied < len && s_read_pos != s_write_pos) {
        data[copied++] = s_pcm[s_read_pos];
        s_read_pos = (s_read_pos + 1) % kPcmBufferBytes;
    }
    portEXIT_CRITICAL(&s_pcm_mux);

    if (copied < len) {
        memset(data + copied, 0, len - copied);
    }
    return len;
}

const char* bt_audio_state_name(BtAudioState state)
{
    switch (state) {
        case BtAudioState::Stopped: return "STOPPED";
        case BtAudioState::Starting: return "STARTING";
        case BtAudioState::Connecting: return "CONNECTING";
        case BtAudioState::Connected: return "CONNECTED";
        case BtAudioState::Error: return "ERROR";
    }
    return "?";
}

bool bt_audio_begin(void)
{
    if (s_started) return true;

    Serial.printf("[bt] A2DP source start, target=\"%s\"\n", BSP_BT_SPEAKER_NAME);
    s_state = BtAudioState::Starting;
    s_a2dp.set_local_name(BSP_BOARD_ID);
    s_a2dp.set_auto_reconnect(true, 8);
    s_a2dp.set_data_callback(a2dp_data_callback);
    s_a2dp.start(BSP_BT_SPEAKER_NAME);
    s_started = true;
    s_state = BtAudioState::Connecting;
    return true;
}

void bt_audio_loop(void)
{
    if (!s_started) return;

    const bool active = s_a2dp.is_active(15000);
    const BtAudioState next = active ? BtAudioState::Connected : BtAudioState::Connecting;
    if (next != s_state || millis() - s_last_log_ms > 5000) {
        s_state = next;
        s_last_log_ms = millis();
        Serial.printf("[bt] state=%s buffered=%uB\n",
                      bt_audio_state_name(s_state), (unsigned)bt_audio_buffered_bytes());
    }
}

void bt_audio_stop(void)
{
    if (!s_started) return;
    s_a2dp.end();
    s_started = false;
    s_state = BtAudioState::Stopped;
    bt_audio_clear_buffer();
}

void bt_audio_restart(void)
{
    bt_audio_stop();
    delay(100);
    bt_audio_begin();
}

BtAudioState bt_audio_state(void)
{
    return s_state;
}

size_t bt_audio_write_pcm(const uint8_t* data, size_t len)
{
    size_t written = 0;
    portENTER_CRITICAL(&s_pcm_mux);
    while (written < len && ring_free_locked() > 0) {
        s_pcm[s_write_pos] = data[written++];
        s_write_pos = (s_write_pos + 1) % kPcmBufferBytes;
    }
    portEXIT_CRITICAL(&s_pcm_mux);
    return written;
}

size_t bt_audio_buffered_bytes(void)
{
    portENTER_CRITICAL(&s_pcm_mux);
    const size_t used = ring_used_locked();
    portEXIT_CRITICAL(&s_pcm_mux);
    return used;
}

void bt_audio_clear_buffer(void)
{
    portENTER_CRITICAL(&s_pcm_mux);
    s_read_pos = 0;
    s_write_pos = 0;
    portEXIT_CRITICAL(&s_pcm_mux);
}

size_t bt_audio_buffer_capacity_bytes(void)
{
    return kPcmBufferBytes - 1;
}

uint32_t bt_audio_dropped_bytes_total(void)
{
    portENTER_CRITICAL(&s_pcm_mux);
    const uint32_t dropped = s_dropped_bytes_total;
    portEXIT_CRITICAL(&s_pcm_mux);
    return dropped;
}

int bt_audio_mp3_sample_rate(void)
{
    return s_mp3_sample_rate;
}

static void mp3_data_callback(MP3FrameInfo& info, short* pcm_buffer, size_t len, void* /*ref*/)
{
    s_mp3_sample_rate = info.samprate;
    if (!s_mp3_rate_warned && info.samprate != kA2dpSampleRate) {
        Serial.printf("[bt] mp3 stream is %dHz, A2DP output is fixed at %dHz (no resampler): "
                      "pitch/speed will be off\n",
                      info.samprate, kA2dpSampleRate);
        s_mp3_rate_warned = true;
    }

    const size_t bytes = len * sizeof(short);
    const size_t written = bt_audio_write_pcm(reinterpret_cast<const uint8_t*>(pcm_buffer), bytes);
    if (written < bytes) {
        portENTER_CRITICAL(&s_pcm_mux);
        s_dropped_bytes_total += bytes - written;
        portEXIT_CRITICAL(&s_pcm_mux);
        Serial.printf("[bt] mp3 decode: pcm buffer full dropped=%uB\n", (unsigned)(bytes - written));
    }
}

static MP3DecoderHelix s_mp3(mp3_data_callback);

// begin() allocates a fixed set of buffers: ~2KB frame buffer, ~5KB PCM
// buffer, plus the helix decoder's internal state (MP3InitDecoder()). On
// this no-PSRAM board, doing this lazily on first MP3 byte -- i.e. after
// WiFi+TLS and Classic BT A2DP have already been running and churning the
// heap for tens of seconds -- was failing: libhelix could not find one
// contiguous ~4.6KB block even when getFreeHeap() reported ~17KB free
// (fragmentation, not exhaustion).
//
// The fix is NOT "as early as possible": calling this before bt_audio_begin()
// (i.e. before the Classic BT/A2DP controller's own init) starved that init
// of heap it needs and crashed with Guru Meditation StoreProhibited instead
// (an unchecked malloc-returned-NULL write inside the BT stack). The safe
// window is after bt_audio_begin() has started the controller but before
// StreamPlay's WiFi/HTTP/AsyncWebServer activity resumes and refragments the
// heap -- see the BtConnect case in podcast_app.cpp.
void bt_audio_init_decoder(void)
{
    if (s_mp3_started) return;
    Serial.printf("[bt] mp3 decoder init free_heap=%u\n", (unsigned)ESP.getFreeHeap());
    s_mp3_started = s_mp3.begin();
    Serial.printf("[bt] mp3 decoder init %s free_heap=%u\n",
                  s_mp3_started ? "ok" : "FAILED", (unsigned)ESP.getFreeHeap());
}

bool bt_audio_feed_mp3(const uint8_t* data, size_t len)
{
    if (!s_mp3_started) {
        bt_audio_init_decoder();
        if (!s_mp3_started) return false;
    }
    return s_mp3.write(data, len) == len;
}

void bt_audio_reset_mp3(void)
{
    // Deliberately does not call s_mp3.end()/begin(): that would free and
    // reallocate the same buffers bt_audio_init_decoder() front-loaded, right
    // back into a heap that has since been fragmented by WiFi/BT activity --
    // the exact failure this function's caller is meant to avoid. A new
    // stream only needs stale bookkeeping cleared, not a fresh allocation.
    s_mp3_rate_warned = false;
    s_mp3_sample_rate = 0;
}
