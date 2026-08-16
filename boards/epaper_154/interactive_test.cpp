// epaper_154 Settings screen + BLE remote control app.
//
// Ports the "generic parts" of amoled_206/lcd_085's pattern: silent
// background selftest, a Settings screen (WiFi + About/HW Diag with real
// bsp_selftest_count() numbers), and Cardputer BLE remote control. No
// standalone demo app (e.g. lcd_085's Motion Lights) -- this board has no
// LEDs/IMU capability and the user explicitly asked for the generic parts
// only this round.
//
// The one thing that does NOT port over unchanged is the render model. This
// board's UI is fundamentally different from the LCD boards':
//   - bsp_ui_printf()/bsp_ui_status() (boards/epaper_154/ui.cpp) only buffer
//     text into an in-memory grid. bsp_ui_flush() is the ONLY thing that
//     triggers a real panel refresh, and it's expensive: ~1.7-3.5s blocking,
//     plus every call counts against the panel's rated refresh lifespan
//     (see board.cpp's track_refresh()/MAX_REFRESH_TOTAL warning). So unlike
//     the LCD boards, "redraw on state change" isn't enough by itself --
//     every render() call here must be deliberate, and anything that would
//     otherwise want a periodic UI-refresh timer (like lcd_085's WiFi
//     connect-status poll) must NOT flush on a timer. See render_wifi_modal
//     below for how the WiFi connect flow collapses to exactly one flush
//     for "Connecting..." and one more when it resolves, no polling redraws
//     in between.
//   - src/main.cpp's BSP_UI_REALTIME==0 for this board (no ambient/ continuous
//     behavior), so BSP_INTERACTIVE_LAUNCHER had to be moved out from inside
//     that guard in src/main.cpp -- see the comment there. This app's own
//     bsp_interactive_test_step() must stay a cheap no-op on ordinary idle
//     ticks and only ever call bsp_ui_flush() in direct response to a state
//     transition, never continuously -- that discipline is what keeps BLE
//     responsive (see the watchdog-starvation history documented in
//     bsp_caps.h and docs/BLE_INPUT_AND_UI_ROADMAP.md Phase 4).
//   - Only 2 local buttons exist (BOOT, PWR/BAT_KEY) and neither is reserved
//     elsewhere in this board's loop() (BSP_UI_REALTIME==0 means the shared
//     PWR-long-press-power-off block in src/main.cpp's loop() never runs for
//     this board), so both are free to use here -- mirrors lcd_085's
//     BOOT=down/PWR=enter(tap)/PWR=back(hold) 2-button scheme exactly, just
//     with PWR standing in for lcd_085's KEY.
#include <Arduino.h>
#include <string.h>
#include <WiFi.h>
#include <ArduinoJson.h>

#include "bsp.h"
#include "ecosystem_ble.h"
#include "nvs_settings.h"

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
bool s_need_redraw = true;  // consumed by render(), one bsp_ui_flush() per true->false transition

enum class WifiPhase { List, Password, Connecting };

constexpr int kWifiScanMax = 8;  // 30 cols x 16 rows of text budget, plenty of room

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
char          s_wifi_password_plain[64] = "";  // plaintext by design, same as lcd_085 -- board's own screen, not a remote UI

uint32_t s_wifi_connect_started_ms = 0;
bool     s_wifi_connect_result_drawn = false;  // exactly one extra flush when Connecting resolves, never more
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

// Polled cheaply every tick from bsp_interactive_test_step(); only flips
// s_need_redraw (which triggers exactly one flush) once the scan actually
// completes, never while it's running.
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

// ---- rendering ----------------------------------------------------------
// Every render_*() below ends with exactly one bsp_ui_flush() (via render()),
// never more. bsp_ui_clear()/bsp_ui_printf() are cheap (memory only).

void render_home() {
    bsp_ui_clear();
    bsp_ui_printf("%s\n", bsp_version_string());
    bsp_ui_printf("epaper_154\n");
    bsp_ui_printf("\n");
    bsp_ui_printf("> Settings\n");
    bsp_ui_printf("\n");
    bsp_ui_printf("PWR:open BOOT:move\n");
}

void render_settings() {
    bsp_ui_clear();
    bsp_ui_printf("%s\n", bsp_version_string());
    bsp_ui_printf("Settings\n\n");
    bsp_ui_printf("%s WiFi: %s\n", s_settings_focus == SET_WIFI ? ">" : " ",
                  WiFi.status() == WL_CONNECTED ? "connected" : "not set");
    bsp_ui_printf("%s About & HW Diag\n", s_settings_focus == SET_ABOUT ? ">" : " ");
    bsp_ui_printf("\n");
    bsp_ui_printf("PWR:sel BOOT:move\n");
    bsp_ui_printf("hold PWR:back\n");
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
            bsp_ui_printf("PWR: rescan\n");
        } else {
            for (int i = 0; i < s_wifi_scan_count; i++) {
                bsp_ui_printf("%s%s%s\n", i == s_wifi_scan_selected ? "> " : "  ",
                              s_wifi_scan[i].ssid, s_wifi_scan[i].secure ? " *" : "");
            }
        }
        bsp_ui_printf("\nhold PWR:back\n");
        return;
    }

    if (s_wifi_phase == WifiPhase::Password) {
        bsp_ui_printf("SSID: %s\n\n", s_wifi_selected_ssid);
        bsp_ui_printf("Password (type via\n");
        bsp_ui_printf("paired BLE keyboard):\n");
        bsp_ui_printf("[%s_]\n", s_wifi_password_plain);  // live plaintext box, same as lcd_085
        bsp_ui_printf("\nEnter:connect\nhold PWR:back\n");
        return;
    }

    // Connecting / result -- drawn exactly twice total (see wifi_connect_result()
    // callers): once when the attempt starts, once when it resolves.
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
    bsp_ui_printf("\nhold PWR:back\n");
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
    bsp_ui_printf("\nhold PWR:back\n");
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
// Single transition function shared by the local 2-button fallback and the
// BLE remote path (bsp_remote_key_event) -- Standard Input Equivalence
// Principle, docs/BLE_INPUT_AND_UI_ROADMAP.md §0.2.
void dispatch_key(const char* key, const char* char_val = "") {
    const Page old_page = s_page;
    const int old_focus = s_settings_focus;

    switch (s_page) {
        case Page::Home:
            // Single entry ("Settings") -- nothing to cycle, only Enter acts.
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
            s_need_redraw = true;  // WiFi sub-state isn't covered by the page/focus diff below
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
                // Live text box built on input.key (char/backspace), not
                // input.text -- see file header and lcd_085's identical
                // rationale (CLAUDE.md Remote Controller Boundary
                // Constitution: input.key is the default keyboard path).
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

// ---- local 2-button fallback -------------------------------------------
// Neither BOOT nor PWR/BAT_KEY is reserved elsewhere for this board (see
// file header) -- BOOT=down/cycle, PWR tap=enter, PWR hold=back. Chars
// (password entry) are BLE-only; there is no local text input hardware.
constexpr uint32_t KEY_HOLD_MS = 600;
constexpr uint32_t DEBOUNCE_MS = 30;

void poll_local_buttons(void) {
    static bool boot_prev = false;
    static uint32_t boot_edge_at = 0;
    const bool boot_now = bsp_button_pressed(BSP_BTN_BOOT);
    if (boot_now != boot_prev && millis() - boot_edge_at > DEBOUNCE_MS) {
        boot_edge_at = millis();
        boot_prev = boot_now;
        if (boot_now) dispatch_key("down");
    }

    static bool pwr_prev = false;
    static uint32_t pwr_down_at = 0;
    static bool pwr_back_fired = false;
    const bool pwr_now = bsp_button_pressed(BSP_BTN_PWR);
    if (pwr_now && !pwr_prev) {
        pwr_down_at = millis();
        pwr_back_fired = false;
    }
    if (pwr_now && !pwr_back_fired && millis() - pwr_down_at > KEY_HOLD_MS) {
        dispatch_key("back");
        pwr_back_fired = true;
    }
    if (!pwr_now && pwr_prev && !pwr_back_fired) {
        dispatch_key("enter");
    }
    pwr_prev = pwr_now;
}

}  // namespace

// ---- BLE remote hooks (extern "C", weak-symbol overrides) --------------
// Only bsp_remote_key_event, bsp_app_state_json and bsp_text_prompt_state --
// this board declares no CONFIG_VOLUME/BRIGHTNESS or INPUT_REMOTE_IMU
// capability (bsp_caps.h), so those hooks are intentionally not implemented
// (fall back to the weak no-ops in lib/ecosystem_ble/ecosystem_ble.cpp).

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
    poll_local_buttons();
    if (s_page == Page::WifiModal && s_wifi_scanning) wifi_poll_scan();

    // Cheap check every tick; only redraws (one flush) the moment the
    // connect attempt actually resolves -- never on a timer, never twice.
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
