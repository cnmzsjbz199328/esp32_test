#include <Arduino.h>
#include <WiFi.h>
#include "bsp.h"

void test_psram_shared(void)
{
    size_t sz = ESP.getPsramSize();
    if (sz >= 7u * 1024 * 1024) {
        bsp_ui_printf("[PASS] PSRAM %u B (%.1fMB)\n", (unsigned)sz, sz / 1048576.0);
    } else if (sz > 0) {
        bsp_ui_printf("[WARN] PSRAM %u B\n", (unsigned)sz);
    } else {
        bsp_ui_printf("[FAIL] PSRAM 0 B\n");
    }
}

void test_flash_shared(void)
{
    uint32_t sz = ESP.getFlashChipSize();
    bsp_ui_printf("[%s] Flash %.1fMB\n", sz >= 8u * 1024 * 1024 ? "PASS" : "WARN", sz / 1048576.0);
}

void test_wifi_shared(void)
{
    WiFi.mode(WIFI_STA);
    WiFi.disconnect();
    int n = WiFi.scanNetworks();
    if (n > 0) {
        bsp_ui_printf("[PASS] WiFi %d APs, RSSI %d\n", n, WiFi.RSSI(0));
    } else {
        bsp_ui_printf("[WARN] WiFi scan empty\n");
    }
    WiFi.scanDelete();
    WiFi.mode(WIFI_OFF);
}
