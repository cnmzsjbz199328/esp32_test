#include "bsp.h"
#include "bsp_pins.h"
#include "display.h"
#include "audio.h"
#include "led.h"
#include "mic.h"

uint32_t bsp_battery_mv(void);
int bsp_battery_level(void);

#include <Wire.h>
#include <SD_MMC.h>
#include <WiFi.h>

void bsp_selftest_board_specific(void)
{
    // SD_MMC 4-bit test
    if (!SD_MMC.setPins(BSP_PIN_SD_CLK, BSP_PIN_SD_CMD, BSP_PIN_SD_D0, BSP_PIN_SD_D1, BSP_PIN_SD_D2, BSP_PIN_SD_D3)) {
        bsp_ui_printf("[FAIL] SD setPins failed\n");
    } else if (!SD_MMC.begin()) {
        bsp_ui_printf("[WARN] SD mount failed\n");
    } else {
        bsp_ui_printf("[PASS] SD %llu MB\n", SD_MMC.cardSize() / 1048576ULL);
        SD_MMC.end();
    }

    // Battery ADC test
    uint32_t mv = bsp_battery_mv();
    int lvl = bsp_battery_level();
    bsp_ui_printf("[%s] Bat %umV %d%%\n", (mv >= 3000 && mv <= 4400) ? "PASS" : "WARN", (unsigned)mv, lvl);

    // RGB LED sweep
    bsp_led_init();
    bsp_led_selftest_sweep();
}

void bsp_button_monitor(void) {}
void bsp_mic_meter(void) {}
