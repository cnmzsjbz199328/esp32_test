#include <Arduino.h>

bool bsp_mic_init(uint8_t gain_db = 24);
bool bsp_mic_ready(void);
size_t bsp_mic_read(int16_t* out, size_t max_samples, uint32_t timeout_ms = 100);
uint16_t bsp_mic_peak_level(void);
