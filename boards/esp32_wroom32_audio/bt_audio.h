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
void bt_audio_clear_buffer(void);
