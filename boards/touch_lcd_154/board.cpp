#include <Arduino.h>
#include "bsp.h"
#include "bsp_pins.h"

void bsp_board_init(void) {}
void bsp_power_off(void) {}
bool bsp_button_pressed(bsp_btn_t b) { return false; }
const char* bsp_button_name(bsp_btn_t b) { return NULL; }

void bsp_ui_init(void) {}
void bsp_ui_clear(void) {}
void bsp_ui_printf(const char* fmt, ...) {}
void bsp_ui_status(int line, const char* fmt, ...) {}
void bsp_ui_bar(int slot, uint16_t value, uint16_t max) {}
void bsp_ui_flush(void) {}
uint16_t bsp_ui_cols(void) { return 40; }
uint16_t bsp_ui_rows(void) { return 30; }

void bsp_selftest_board_specific(void) {}
void bsp_display_calibration_pattern(void) {}
bool bsp_audio_ready(void) { return false; }
void bsp_audio_beep_startup(void) {}
void bsp_audio_tone(uint32_t freq, uint32_t ms) {}
void bsp_led_selftest_sweep(void) {}
void bsp_led_rainbow_step(void) {}
void bsp_led_clear(void) {}
void bsp_button_monitor(void) {}
void bsp_mic_meter(void) {}
uint32_t bsp_battery_mv(void) { return 0; }
int bsp_battery_level(void) { return 0; }
bool bsp_charge_raw(void) { return false; }

const char* bsp_version_string(void)
{
    return BSP_BOARD_ID " v0.1.0 (draft)";
}
