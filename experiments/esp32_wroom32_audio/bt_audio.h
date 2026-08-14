#pragma once

#include <Arduino.h>

enum class BtAudioState {
    Stopped,
    Starting,
    Connecting,
    Connected,
    Error,
};

bool bt_audio_begin(void);
void bt_audio_loop(void);
void bt_audio_stop(void);
void bt_audio_restart(void);
BtAudioState bt_audio_state(void);
const char* bt_audio_state_name(BtAudioState state);
size_t bt_audio_write_pcm(const uint8_t* data, size_t len);
size_t bt_audio_buffered_bytes(void);
size_t bt_audio_buffer_capacity_bytes(void);
uint32_t bt_audio_dropped_bytes_total(void);
int bt_audio_mp3_sample_rate(void);
void bt_audio_clear_buffer(void);

// Allocates the MP3 decoder's fixed-size buffers (frame + PCM + internal
// decoder state). Call this once, after bt_audio_begin() has started the
// A2DP/BT controller but before heavy WiFi/HTTP activity resumes -- see
// bt_audio.cpp for why both later (during streaming) and earlier (before BT
// controller init) placements crashed the board.
void bt_audio_init_decoder(void);

// Feeds compressed MP3 bytes through an on-device decoder; decoded PCM is
// pushed into the same ring buffer as bt_audio_write_pcm(). Call
// bt_audio_reset_mp3() whenever a new stream is opened (clears bookkeeping
// for the previous stream; does not free/reallocate the decoder).
bool bt_audio_feed_mp3(const uint8_t* data, size_t len);
void bt_audio_reset_mp3(void);
