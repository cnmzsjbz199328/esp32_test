#include "ui_pages.h"

#include <string.h>

#include "ui_draw_utils.h"
#include "ui_fonts.h"
#include "ui_icons.h"
#include "ui_layout.h"

namespace amoled_ui {
namespace pages {

static void render_wifi_list(Arduino_GFX& gfx, const WifiSetupState& state)
{
    const uint16_t panel_bg = c565(gfx, 17, 24, 39);
    const uint16_t border = c565(gfx, 56, 189, 248);
    const uint16_t muted = c565(gfx, 148, 163, 184);
    const uint16_t row_selected = c565(gfx, 30, 58, 84);
    const uint16_t good = c565(gfx, 52, 211, 153);
    const uint16_t warn = c565(gfx, 245, 158, 11);

    gfx.fillRoundRect(10, 64, gfx.width() - 20, 180, 10, panel_bg);
    gfx.drawRoundRect(10, 64, gfx.width() - 20, 180, 10, border);

    if (state.scanning) {
        ui_pixel_text(gfx, 20, 140, "Scanning for networks...", muted, panel_bg, 1);
        return;
    }
    if (state.scan_count == 0) {
        ui_pixel_text(gfx, 20, 130, "No networks found.", muted, panel_bg, 1);
        ui_pixel_text(gfx, 20, 146, "Back then re-enter to rescan.", muted, panel_bg, 1);
        return;
    }

    const int row_h = 26;
    const int list_top = 74;
    for (int i = 0; i < state.scan_count; i++) {
        const WifiScanEntry& e = state.scan_results[i];
        const int y = list_top + i * row_h;
        if (i == state.scan_selected) {
            gfx.fillRoundRect(16, y - 3, gfx.width() - 32, row_h - 4, 4, row_selected);
        }
        ui_pixel_text(gfx, 22, y, e.ssid, WHITE, i == state.scan_selected ? row_selected : panel_bg, 1);

        char rssi_label[8];
        snprintf(rssi_label, sizeof(rssi_label), "%d", (int)e.rssi);
        const uint16_t rssi_color = e.rssi >= -67 ? good : (e.rssi >= -80 ? warn : muted);
        const int label_x = gfx.width() - 46 - (e.secure ? 16 : 0);
        ui_pixel_text(gfx, label_x, y, rssi_label, rssi_color,
                      i == state.scan_selected ? row_selected : panel_bg, 1);
        if (e.secure) {
            ui_pixel_text(gfx, gfx.width() - 28, y, "*", warn,
                          i == state.scan_selected ? row_selected : panel_bg, 1);
        }
    }
}

void render_wifi_modal(Arduino_GFX& gfx, Palette& palette, AmoledButton& password_field,
                       const WifiSetupState& state, bool& widgets_ready)
{
    ui_text(gfx, 12, 48, "WiFi Setup", YELLOW, FONT_TITLE);

    if (state.phase == WifiUiPhase::List) {
        widgets_ready = false;
        render_wifi_list(gfx, state);
        ui_pixel_text(gfx, 12, 276, "Up/Down Select  Enter Connect  Esc Back",
                      c565(gfx, 148, 163, 184));
        return;
    }

    // Password phase: the network was already picked from the scan list
    // (open networks skip straight to connecting, see
    // wifi_setup_select_network), so only the password needs typing.
    gfx.fillRoundRect(10, 64, gfx.width() - 20, 180, 10, c565(gfx, 17, 24, 39));
    gfx.drawRoundRect(10, 64, gfx.width() - 20, 180, 10, c565(gfx, 56, 189, 248));
    ui_pixel_text(gfx, 20, 76, state.ssid, c565(gfx, 148, 163, 184), c565(gfx, 17, 24, 39), 1);

    char masked_pass[48];
    const size_t pass_len = strlen(state.pass);
    const size_t mask_len = pass_len < sizeof(masked_pass) - 1 ? pass_len : sizeof(masked_pass) - 1;
    for (size_t i = 0; i < mask_len; i++) masked_pass[i] = '*';
    masked_pass[mask_len] = '\0';

    password_field.configure(20, 90, gfx.width() - 40, 48, "Password Field",
                             mask_len > 0 ? masked_pass : "(empty)", &ICON_GEAR, &palette);
    widgets_ready = true;
    password_field.set_focused(true, true);
    password_field.draw(gfx, millis(), true);

    const char* status = state.text_event_seen ? "Status: input.text receiving" :
                         (state.direct_key_seen ? "Status: input.key fallback" :
                                                   "Status: waiting for text session");
    const uint16_t status_color = state.text_event_seen ? c565(gfx, 52, 211, 153) :
                                  (state.direct_key_seen ? c565(gfx, 245, 158, 11) :
                                                            c565(gfx, 148, 163, 184));
    ui_pixel_text(gfx, 20, 202, status, status_color, c565(gfx, 17, 24, 39));

    const char* connect_text;
    uint16_t connect_color;
    switch (state.connect_status) {
        case WifiConnectStatus::Connecting:
            connect_text = "Connect: connecting...";
            connect_color = c565(gfx, 245, 158, 11);
            break;
        case WifiConnectStatus::Connected:
            connect_text = "Connect: connected";
            connect_color = c565(gfx, 52, 211, 153);
            break;
        case WifiConnectStatus::Failed:
            connect_text = "Connect: failed, Enter to retry";
            connect_color = c565(gfx, 248, 113, 113);
            break;
        default:
            connect_text = "Connect: idle (Enter to submit)";
            connect_color = c565(gfx, 148, 163, 184);
            break;
    }
    ui_pixel_text(gfx, 20, 220, connect_text, connect_color, c565(gfx, 17, 24, 39));
    ui_pixel_text(gfx, 12, 276, "Enter Connect   Esc Back to list", c565(gfx, 148, 163, 184));
}

void render_sysinfo_modal(Arduino_GFX& gfx, bool scanning_hw)
{
    ui_text(gfx, 12, 46, "About Device", CYAN, FONT_TITLE);
    gfx.fillRoundRect(10, 52, gfx.width() - 20, 215, 8, c565(gfx, 17, 24, 39));
    gfx.drawRoundRect(10, 52, gfx.width() - 20, 215, 8, c565(gfx, 56, 189, 248));
    gfx.drawBitmap(194, 60, ICON_INFO.bits, ICON_INFO.width, ICON_INFO.height,
                   c565(gfx, 56, 189, 248));

    text(gfx, 18, 62, "Device", c565(gfx, 56, 189, 248));
    text(gfx, 18, 76, "AMOLED 2.06  ESP32-S3", WHITE);
    text(gfx, 18, 90, "PSRAM 8MB  Display 240x296", c565(gfx, 52, 211, 153));

    text(gfx, 18, 110, "Power", c565(gfx, 56, 189, 248));
    text(gfx, 18, 124, "PMIC AXP2101  USB/Batt ADC OK", c565(gfx, 52, 211, 153));
    text(gfx, 18, 138, "RTC PCF85063 data path WARN", c565(gfx, 245, 158, 11));

    text(gfx, 18, 158, "Input", c565(gfx, 56, 189, 248));
    text(gfx, 18, 172, "Touch FT3168  IMU QMI8658", c565(gfx, 52, 211, 153));
    text(gfx, 18, 186, "BLE remote key/text active", c565(gfx, 52, 211, 153));

    text(gfx, 18, 206, "Storage / Audio", c565(gfx, 56, 189, 248));
    text(gfx, 18, 220, "SD 1-bit SDMMC  Audio I/O OK", c565(gfx, 52, 211, 153));
    text(gfx, 18, 238, scanning_hw ? "... SCANNING HARDWARE..." :
                                      "[Enter] Re-Test HW  [Esc] Back",
         YELLOW);
    text(gfx, 12, 276, "[Esc] Return to Settings", c565(gfx, 148, 163, 184));
}

void render_touch_test(Arduino_GFX& gfx)
{
    ui_text(gfx, 12, 46, "Touch Click Test", GREEN, FONT_TITLE);

    gfx.fillRoundRect(10, 52, gfx.width() - 20, 210, 8, c565(gfx, 15, 23, 42));
    gfx.drawRoundRect(10, 52, gfx.width() - 20, 210, 8, c565(gfx, 56, 189, 248));
    gfx.drawBitmap(196, 62, ICON_TOUCH.bits, ICON_TOUCH.width, ICON_TOUCH.height,
                   c565(gfx, 56, 189, 248));

    gfx.drawFastHLine(20, 157, gfx.width() - 40, c565(gfx, 30, 41, 59));
    gfx.drawFastVLine(120, 62, 190, c565(gfx, 30, 41, 59));

    gfx.drawCircle(50, 90, 15, c565(gfx, 56, 189, 248));
    gfx.drawCircle(190, 90, 15, c565(gfx, 56, 189, 248));
    gfx.drawCircle(120, 157, 20, c565(gfx, 245, 158, 11));
    gfx.drawCircle(50, 220, 15, c565(gfx, 56, 189, 248));
    gfx.drawCircle(190, 220, 15, c565(gfx, 56, 189, 248));

    text(gfx, 25, 240, "Tap anywhere to test click!", WHITE);
    text(gfx, 12, 276, "[Esc / Tap Top Bar] Exit Test", c565(gfx, 148, 163, 184));
}

}  // namespace pages
}  // namespace amoled_ui
