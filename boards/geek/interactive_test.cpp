// geek Settings screen + BLE remote control app.
//
// Ports the "generic parts" of amoled_206/lcd_085/epaper_154's pattern:
// silent background selftest, a Settings screen (WiFi + About/HW Diag with
// real bsp_selftest_count() numbers), and Cardputer BLE remote control. No
// standalone demo app -- most of this board's peripherals are still stub
// (bsp_caps.h: BSP_HAS_BACKLIGHT/AUDIO_OUT/AUDIO_IN/SDCARD/BATTERY... wait,
// SDCARD is real here, see bsp_caps.h) and this round is deliberately scoped
// to what BSP_CAP_CONFIG_WIFI/BSP_CAP_UI_NAV actually back: WiFi + About.
//
// Two things do NOT port over unchanged from epaper_154/lcd_085:
//
//   - No on-screen text. This board's bsp_ui_printf()/bsp_ui_clear()
//     (board.cpp) predate this feature and only ever wrote to Serial --
//     there is no font renderer on top of the raw ST7789 SPI driver, only
//     the hand-built 3x5 digit glyph used by the visible-boundary probe
//     suite's index overlay. Adding a general text font here would touch
//     the same board.cpp that carries this board's hard-won, blind-probe-
//     verified LCD geometry (bsp_pins.h's OFFSET_X/Y, MADCTL, the whole A-E
//     probe history) -- not worth the re-verification risk for a Settings
//     menu. So: Settings/About/WiFi content is legible over Serial (this
//     board's established interaction channel, see hardware_config.md) and
//     over BLE (a paired Cardputer renders app_state_json/text_prompt as
//     text on ITS OWN screen -- the primary interaction path this whole
//     feature exists for). The local LCD still responds to bsp_ui_clear()
//     (goes to black) but shows no menu text; this is a known, accepted gap,
//     not an oversight.
//
//   - Local BOOT button is NOT repurposed for launcher navigation. This
//     board has exactly one button, and it is already committed to the
//     existing calibration-pattern-redraw + external-interface-retest
//     trigger (board.cpp's bsp_button_monitor()), which in turn also hosts
//     geek_probe_poll() -- the serial y/n/batch state machine driving the
//     A/B/C/D/E visible-boundary probes documented in
//     boards/geek/docs/hardware_config.md. That tool is this board's primary
//     verification instrument; repurposing BOOT for Settings "down" the way
//     lcd_085/touch_lcd_154 do would either break it or force an awkward
//     single-button 3-action scheme. So Settings/WiFi navigation on this
//     board is BLE-only; BOOT keeps its exact pre-existing meaning. See
//     bsp_caps.h's BSP_INTERACTIVE_LAUNCHER comment for why
//     bsp_interactive_test_step() must therefore keep calling
//     bsp_button_monitor() itself every tick.
#include <Arduino.h>
#include <string.h>
#include <WiFi.h>
#include <ArduinoJson.h>

#include "bsp.h"
#include "ecosystem_ble.h"
#include "nvs_settings.h"

// Implemented in board.cpp; not declared in lib/bsp_api/bsp.h because it's
// a per-board loop() helper, not part of the cross-board contract (every
// board.cpp defines its own, src/main.cpp forward-declares it the same way).
void bsp_button_monitor(void);

namespace {

enum class Page {
    Home,
    Settings,
    WifiModal,
    AboutModal,
};

enum SettingsItem {
    SET_WIFI = 0,
    SET_ABOUT,
    SET_ITEM_COUNT,
};

Page s_page = Page::Home;
int  s_settings_focus = 0;
bool s_need_redraw = true;

enum class WifiPhase { List, Password, Connecting };

constexpr int kWifiScanMax = 8;

struct WifiScanEntry {
    char ssid[33];
    bool secure;
};

WifiPhase     s_wifi_phase = WifiPhase::List;
bool          s_wifi_scanning = false;
WifiScanEntry s_wifi_scan[kWifiScanMax];
int           s_wifi_scan_count = 0;
int           s_wifi_scan_selected = 0;
char          s_wifi_selected_ssid[33] = "";
char          s_wifi_password_plain[64] = "";  // plaintext by design, same as the other boards -- board's own log, not a remote UI

uint32_t s_wifi_connect_started_ms = 0;
bool     s_wifi_connect_result_drawn = false;
constexpr uint32_t WIFI_CONNECT_TIMEOUT_MS = 15000;

enum class WifiConnectResult { Connecting, Connected, Failed };
char s_wifi_fail_reason[24] = "";

WifiConnectResult wifi_connect_result() {
    const wl_status_t st = WiFi.status();
    if (st == WL_CONNECTED) return WifiConnectResult::Connected;
    if (st == WL_NO_SSID_AVAIL) {
        strncpy(s_wifi_fail_reason, "network not found", sizeof(s_wifi_fail_reason) - 1);
        return WifiConnectResult::Failed;
    }
    if (st == WL_CONNECT_FAILED) {
        strncpy(s_wifi_fail_reason, "rejected (bad pass?)", sizeof(s_wifi_fail_reason) - 1);
        return WifiConnectResult::Failed;
    }
    if (millis() - s_wifi_connect_started_ms > WIFI_CONNECT_TIMEOUT_MS) {
        strncpy(s_wifi_fail_reason, "timeout", sizeof(s_wifi_fail_reason) - 1);
        return WifiConnectResult::Failed;
    }
    return WifiConnectResult::Connecting;
}

void wifi_start_scan() {
    WiFi.mode(WIFI_STA);
    WiFi.scanNetworks(/*async=*/true);
    s_wifi_scanning = true;
    s_wifi_phase = WifiPhase::List;
    s_wifi_scan_count = 0;
    s_wifi_scan_selected = 0;
}

void wifi_poll_scan() {
    if (!s_wifi_scanning) return;
    const int n = WiFi.scanComplete();
    if (n == WIFI_SCAN_RUNNING) return;
    if (n == WIFI_SCAN_FAILED) {
        s_wifi_scanning = false;
        s_need_redraw = true;
        return;
    }
    s_wifi_scan_count = n < kWifiScanMax ? n : kWifiScanMax;
    for (int i = 0; i < s_wifi_scan_count; i++) {
        strncpy(s_wifi_scan[i].ssid, WiFi.SSID(i).c_str(), sizeof(s_wifi_scan[i].ssid) - 1);
        s_wifi_scan[i].ssid[sizeof(s_wifi_scan[i].ssid) - 1] = '\0';
        s_wifi_scan[i].secure = WiFi.encryptionType(i) != WIFI_AUTH_OPEN;
    }
    WiFi.scanDelete();
    s_wifi_scanning = false;
    s_wifi_scan_selected = 0;
    s_need_redraw = true;
}

// ---- rendering ------------------------------------------------------------
// bsp_ui_printf()/bsp_ui_clear() (board.cpp) are Serial-only on this board --
// see file header. bsp_ui_flush() is a no-op (matches every LCD board's
// contract, bsp.h:75).

void render_home() {
    bsp_ui_clear();
    bsp_ui_printf("%s\n", bsp_version_string());
    bsp_ui_printf("geek\n\n");
    bsp_ui_printf("> Settings\n\n");
    bsp_ui_printf("(BLE remote only; local BOOT keeps its calibration/probe role)\n");
}

void render_settings() {
    bsp_ui_clear();
    bsp_ui_printf("%s\n", bsp_version_string());
    bsp_ui_printf("Settings\n\n");
    bsp_ui_printf("%s WiFi: %s\n", s_settings_focus == SET_WIFI ? ">" : " ",
                  WiFi.status() == WL_CONNECTED ? "connected" : "not set");
    bsp_ui_printf("%s About & HW Diag\n", s_settings_focus == SET_ABOUT ? ">" : " ");
}

void render_wifi_modal() {
    bsp_ui_clear();
    bsp_ui_printf("%s\n", bsp_version_string());
    bsp_ui_printf("WiFi Setup\n\n");

    if (s_wifi_phase == WifiPhase::List) {
        if (s_wifi_scanning) {
            bsp_ui_printf("Scanning...\n");
        } else if (s_wifi_scan_count == 0) {
            bsp_ui_printf("No networks found\n");
        } else {
            for (int i = 0; i < s_wifi_scan_count; i++) {
                bsp_ui_printf("%s%s%s\n", i == s_wifi_scan_selected ? "> " : "  ",
                              s_wifi_scan[i].ssid, s_wifi_scan[i].secure ? " *" : "");
            }
        }
        return;
    }

    if (s_wifi_phase == WifiPhase::Password) {
        bsp_ui_printf("SSID: %s\n\n", s_wifi_selected_ssid);
        bsp_ui_printf("Password (type via paired BLE keyboard):\n");
        bsp_ui_printf("[%s_]\n", s_wifi_password_plain);  // live plaintext box, same as the other boards
        return;
    }

    // Connecting / result -- drawn exactly twice total, once on entry, once
    // when it resolves (see wifi_connect_result() callers below).
    bsp_ui_printf("SSID: %s\n", s_wifi_selected_ssid);
    if (s_wifi_password_plain[0]) bsp_ui_printf("Pass: %s\n", s_wifi_password_plain);
    bsp_ui_printf("\n");

    switch (wifi_connect_result()) {
        case WifiConnectResult::Connected:
            bsp_ui_printf("Connected!\n%s\n", WiFi.localIP().toString().c_str());
            break;
        case WifiConnectResult::Failed:
            bsp_ui_printf("Failed: %s\n", s_wifi_fail_reason);
            break;
        case WifiConnectResult::Connecting:
            bsp_ui_printf("Connecting...\n");
            break;
    }
}

void render_about_modal() {
    bsp_ui_clear();
    bsp_ui_printf("%s\n", bsp_version_string());
    bsp_ui_printf("About & HW Diag\n\n");

    const int pass = bsp_selftest_count(BSP_SELFTEST_PASS);
    const int warn = bsp_selftest_count(BSP_SELFTEST_WARN);
    const int fail = bsp_selftest_count(BSP_SELFTEST_FAIL);
    bsp_ui_printf("%d PASS\n", pass);
    bsp_ui_printf("%d WARN\n", warn);
    bsp_ui_printf("%d FAIL\n", fail);
}

void render(void) {
    switch (s_page) {
        case Page::Home:       render_home(); break;
        case Page::Settings:   render_settings(); break;
        case Page::WifiModal:  render_wifi_modal(); break;
        case Page::AboutModal: render_about_modal(); break;
    }
    bsp_ui_flush();
    s_need_redraw = false;
}

// ---- state machine -------------------------------------------------
// BLE-only on this board -- see file header. Same transition function shape
// as the other boards' dispatch_key() for consistency, just with no local
// caller.
void dispatch_key(const char* key, const char* char_val = "") {
    const Page old_page = s_page;
    const int old_focus = s_settings_focus;

    switch (s_page) {
        case Page::Home:
            if (strcmp(key, "enter") == 0) s_page = Page::Settings;
            break;

        case Page::Settings:
            if (strcmp(key, "down") == 0 || strcmp(key, "up") == 0) {
                s_settings_focus = (s_settings_focus + 1) % SET_ITEM_COUNT;
            } else if (strcmp(key, "enter") == 0) {
                if (s_settings_focus == SET_WIFI) {
                    s_page = Page::WifiModal;
                    wifi_start_scan();
                } else if (s_settings_focus == SET_ABOUT) {
                    s_page = Page::AboutModal;
                }
            } else if (strcmp(key, "back") == 0) {
                s_page = Page::Home;
            }
            break;

        case Page::WifiModal:
            s_need_redraw = true;
            if (strcmp(key, "back") == 0) {
                if (s_wifi_phase == WifiPhase::List) {
                    s_page = Page::Settings;
                } else {
                    s_wifi_phase = WifiPhase::List;
                    ecp_ble_notify_state_now();
                }
            } else if (s_wifi_phase == WifiPhase::List) {
                if (strcmp(key, "down") == 0) {
                    if (s_wifi_scan_count > 0) s_wifi_scan_selected = (s_wifi_scan_selected + 1) % s_wifi_scan_count;
                } else if (strcmp(key, "up") == 0) {
                    if (s_wifi_scan_count > 0) s_wifi_scan_selected = (s_wifi_scan_selected + s_wifi_scan_count - 1) % s_wifi_scan_count;
                } else if (strcmp(key, "enter") == 0) {
                    if (s_wifi_scan_count == 0 && !s_wifi_scanning) {
                        wifi_start_scan();
                    } else if (s_wifi_scan_count > 0) {
                        const WifiScanEntry& entry = s_wifi_scan[s_wifi_scan_selected];
                        strncpy(s_wifi_selected_ssid, entry.ssid, sizeof(s_wifi_selected_ssid) - 1);
                        s_wifi_selected_ssid[sizeof(s_wifi_selected_ssid) - 1] = '\0';
                        if (entry.secure) {
                            s_wifi_phase = WifiPhase::Password;
                            s_wifi_password_plain[0] = '\0';
                            ecp_ble_notify_state_now();
                        } else {
                            s_wifi_password_plain[0] = '\0';
                            WiFi.begin(s_wifi_selected_ssid);
                            ecp::settings::set_wifi_credentials(s_wifi_selected_ssid, "");
                            s_wifi_phase = WifiPhase::Connecting;
                            s_wifi_connect_started_ms = millis();
                            s_wifi_connect_result_drawn = false;
                        }
                    }
                }
            } else if (s_wifi_phase == WifiPhase::Password) {
                const size_t len = strlen(s_wifi_password_plain);
                if (strcmp(key, "char") == 0 && char_val[0] != '\0' && len < sizeof(s_wifi_password_plain) - 1) {
                    strncat(s_wifi_password_plain, char_val, 1);
                } else if (strcmp(key, "backspace") == 0 && len > 0) {
                    s_wifi_password_plain[len - 1] = '\0';
                } else if (strcmp(key, "enter") == 0) {
                    WiFi.begin(s_wifi_selected_ssid, s_wifi_password_plain);
                    ecp::settings::set_wifi_credentials(s_wifi_selected_ssid, s_wifi_password_plain);
                    s_wifi_phase = WifiPhase::Connecting;
                    s_wifi_connect_started_ms = millis();
                    s_wifi_connect_result_drawn = false;
                }
            }
            break;

        case Page::AboutModal:
            if (strcmp(key, "back") == 0) s_page = Page::Settings;
            break;
    }

    if (s_page != old_page || s_settings_focus != old_focus) {
        s_need_redraw = true;
    }
}

}  // namespace

// ---- BLE remote hooks (extern "C", weak-symbol overrides) --------------
// Only bsp_remote_key_event, bsp_app_state_json and bsp_text_prompt_state --
// this board declares no CONFIG_VOLUME/BRIGHTNESS or INPUT_REMOTE_IMU
// capability (bsp_caps.h), so those hooks fall back to the weak no-ops in
// lib/ecosystem_ble/ecosystem_ble.cpp.

extern "C" void bsp_remote_key_event(const char* key, const char* event, const char* char_val) {
    if (strcmp(event, "press") != 0 && strcmp(event, "down") != 0) return;
    dispatch_key(key, char_val);
}

extern "C" void bsp_app_state_json(JsonObject& app) {
    app["page"] = (int)s_page;
    app["settings_focus"] = s_settings_focus;
}

extern "C" void bsp_text_prompt_state(JsonObject& state) {
    if (s_page != Page::WifiModal || s_wifi_phase != WifiPhase::Password) return;
    JsonObject prompt = state["text_prompt"].to<JsonObject>();
    prompt["session"] = "wifi.password";
    prompt["label"] = s_wifi_selected_ssid;
    prompt["password"] = true;
}

// ---- launcher entry points, called generically from src/main.cpp -------
// (gated there on BSP_INTERACTIVE_LAUNCHER, defined for this board in
// bsp_caps.h, and deliberately outside the BSP_UI_REALTIME guard -- see
// src/main.cpp's loop() comment).

bool bsp_interactive_test_active(void) {
    return true;
}

void bsp_interactive_test_step(void) {
    // Must run every tick, unconditionally -- this is the ONLY place
    // bsp_button_monitor() gets called once the launcher owns loop() (see
    // bsp_caps.h's BSP_INTERACTIVE_LAUNCHER comment). It hosts both the
    // existing BOOT->calibration-pattern trigger and geek_probe_poll(), the
    // serial-driven visible-boundary probe suite this board's verification
    // work depends on. Losing it silently would be a much worse regression
    // than the PWR-power-off bug it mirrors.
    bsp_button_monitor();

    if (s_page == Page::WifiModal && s_wifi_scanning) wifi_poll_scan();

    if (s_page == Page::WifiModal && s_wifi_phase == WifiPhase::Connecting && !s_wifi_connect_result_drawn) {
        if (wifi_connect_result() != WifiConnectResult::Connecting) {
            s_wifi_connect_result_drawn = true;
            s_need_redraw = true;
        }
    }

    if (s_need_redraw) render();
}

void bsp_interactive_test_show_launcher(void) {
    s_page = Page::Home;
    s_need_redraw = true;
    render();
}
