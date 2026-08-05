#pragma once
#include <Arduino.h>
#include "bsp_pins.h"

bool bsp_audio_init(uint32_t sample_rate = 16000, int volume = 75);
void bsp_audio_deinit(void);
void bsp_audio_set_volume(int volume);
void bsp_audio_amp(bool on);
size_t bsp_audio_write_mono(const int16_t* samples, size_t count);
void bsp_audio_tone(uint32_t freq_hz, uint32_t duration_ms, uint8_t amplitude_pct = 40);
void bsp_audio_beep_startup(void);
bool bsp_audio_ready(void);
