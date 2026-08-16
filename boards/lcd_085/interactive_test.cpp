// lcd_085 background-selftest + Settings-screen + BLE-remote-control app.
//
// Ports the amoled_206 pattern (boards/amoled_206/interactive_test.cpp) to
// this board's very different constraints:
//   - 128x128 screen: no big-icon carousel, compact text-list pages instead
//     (docs/BLE_INPUT_AND_UI_ROADMAP.md Phase 3 calls this out explicitly).
//   - No touch. Local input is exactly 2 free buttons (BOOT, KEY) -- PWR is
//     reserved repo-wide for long-press-to-power-off (see src/main.cpp
//     loop()) and must not be touched here.
//   - Real selftest counts (bsp_selftest_count) drive the About/HW-Diag
//     page instead of amoled_206's hardcoded strings -- see bsp.h:64.
//
// Standard Input Equivalence Principle (docs/BLE_INPUT_AND_UI_ROADMAP.md
// §0.2): both the local 2-button fallback and the BLE remote path funnel
// through the same dispatch_key() transition function, so a Cardputer and a
// bare board behave identically from the state machine's point of view.
#include <Arduino.h>
#include <math.h>
#include <string.h>
#include <WiFi.h>
#include <ArduinoJson.h>

#include "bsp.h"
#include "bsp_pins.h"
#include "display.h"
#include "audio.h"
#include "ecosystem_ble.h"
#include "nvs_settings.h"

namespace {

enum class Page {
    Home,
    Settings,
    WifiModal,
    AboutModal,
    MotionLights,
};

// Home carousel entries, in on-screen order.
enum HomeItem {
    HOME_SETTINGS = 0,
    HOME_MOTION_LIGHTS,
    HOME_ITEM_COUNT,
};

// Settings list items, in on-screen order.
enum SettingsItem {
    SET_WIFI = 0,
    SET_BRIGHTNESS,
    SET_VOLUME,
    SET_ABOUT,
    SET_ITEM_COUNT,
};

Page s_page = Page::Home;
int s_home_focus = 0;
int s_settings_focus = 0;
uint8_t s_brightness = 100;  // matches board.cpp's s_bl_level default (255/100%)
uint8_t s_volume = 75;       // matches audio.h's bsp_audio_init default volume
bool s_need_redraw = true;

// WiFi modal: scan -> pick a network from the list -> type a password only
// if it's secured -> connect, mirroring amoled_206's local flow
// (boards/amoled_206/wifi_setup_logic.h) but reimplemented here rather than
// shared, per CLAUDE.md's "boards do not share application code" rule.
// This board has no local keyboard, so password entry is BLE-only (an
// input.text session with session="wifi.password"); the SSID never needs to
// be typed because it comes from the scan list, unlike a pure BLE-typed flow.
enum class WifiPhase { List, Password, Connecting };

constexpr int kWifiScanMax = 6;  // 128x128 @ 12px rows: ~6 fit with header/footer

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

// User-requested: show the password in plaintext on this board's own screen
// once received, rather than masking it -- this is the board's local
// diagnostic display, not the remote controller's UI (which may mask it on
// its own end; out of this board's control per the Remote Controller
// Boundary Constitution, docs/BLE_INPUT_AND_UI_ROADMAP.md §0.1).
char     s_wifi_password_plain[97] = "";
uint32_t s_wifi_connect_last_poll = 0;
constexpr uint32_t WIFI_CONNECT_POLL_MS = 400;

// WL_CONNECT_FAILED/WL_NO_SSID_AVAIL cover the fast-fail cases, but a wrong
// password on many APs just leaves the radio silently retrying forever with
// WiFi.status() stuck at WL_IDLE_STATUS/WL_DISCONNECTED -- with no timeout,
// that read as "always Connecting", never Failed. This bounds it.
uint32_t s_wifi_connect_started_ms = 0;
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

// Called from bsp_interactive_test_step() while a scan is in flight; caller
// owns the polling cadence, this just drains the result once ready.
void wifi_poll_scan() {
    if (!s_wifi_scanning) return;
    const int n = WiFi.scanComplete();
    if (n == WIFI_SCAN_RUNNING || n == WIFI_SCAN_FAILED) {
        if (n == WIFI_SCAN_FAILED) { s_wifi_scanning = false; s_need_redraw = true; }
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

// ---- rendering helpers -------------------------------------------------

void draw_header(const char* title) {
    lcd.fillRect(0, 0, lcd.width(), 10, TFT_NAVY);
    lcd.setTextColor(TFT_WHITE, TFT_NAVY);
    lcd.setCursor(2, 1);
    lcd.setTextSize(1);
    lcd.print(title);
    lcd.drawFastHLine(0, 10, lcd.width(), TFT_DARKGREY);
}

void draw_footer(const char* hint) {
    const int y = lcd.height() - 9;
    lcd.fillRect(0, y, lcd.width(), 9, TFT_BLACK);
    lcd.drawFastHLine(0, y, lcd.width(), TFT_DARKGREY);
    lcd.setTextColor(TFT_DARKGREY, TFT_BLACK);
    lcd.setCursor(2, y + 1);
    lcd.print(hint);
}

// A single selectable row, "> " prefix + highlight bar when focused.
void draw_list_row(int row_index, int y, const char* label, bool focused) {
    (void)row_index;
    const int h = 12;
    lcd.fillRect(0, y, lcd.width(), h, focused ? TFT_DARKGREEN : TFT_BLACK);
    lcd.setTextColor(focused ? TFT_WHITE : TFT_LIGHTGREY, focused ? TFT_DARKGREEN : TFT_BLACK);
    lcd.setCursor(2, y + 2);
    lcd.print(focused ? "> " : "  ");
    lcd.print(label);
}

void render_home() {
    lcd.fillScreen(TFT_BLACK);
    draw_header("lcd_085");
    draw_list_row(0, 14, "Settings", s_home_focus == HOME_SETTINGS);
    draw_list_row(1, 27, "Motion Lights", s_home_focus == HOME_MOTION_LIGHTS);
    draw_footer("KEY:open BOOT:move");
}

void render_settings() {
    lcd.fillScreen(TFT_BLACK);
    draw_header("Settings");

    char line[24];
    snprintf(line, sizeof(line), "WiFi: %s",
             WiFi.status() == WL_CONNECTED ? "connected" : "not set");
    draw_list_row(0, 12, line, s_settings_focus == SET_WIFI);

    snprintf(line, sizeof(line), "Brightness: %u%%", s_brightness);
    draw_list_row(1, 25, line, s_settings_focus == SET_BRIGHTNESS);

    snprintf(line, sizeof(line), "Volume: %u%%", s_volume);
    draw_list_row(2, 38, line, s_settings_focus == SET_VOLUME);

    draw_list_row(3, 51, "About & HW Diag", s_settings_focus == SET_ABOUT);

    draw_footer("KEY:sel hold:back");
}

// Partial redraw: clears and repaints only the one status line, not the
// whole WiFi screen. Safe to call on its own (outside render()/s_need_redraw)
// from a fast poll loop without causing a full-screen black flash.
void draw_wifi_connect_status() {
    const int y = s_wifi_password_plain[0] ? 62 : 44;
    lcd.fillRect(0, y, lcd.width(), 10, TFT_BLACK);
    lcd.setCursor(2, y);

    switch (wifi_connect_result()) {
        case WifiConnectResult::Connected:
            lcd.setTextColor(TFT_GREEN, TFT_BLACK);
            lcd.print("Connected! ");
            lcd.print(WiFi.localIP().toString());
            break;
        case WifiConnectResult::Failed:
            lcd.setTextColor(TFT_RED, TFT_BLACK);
            lcd.print("Failed: ");
            lcd.print(s_wifi_fail_reason);
            break;
        case WifiConnectResult::Connecting:
            lcd.setTextColor(TFT_YELLOW, TFT_BLACK);
            lcd.printf("Connecting... %us",
                       (unsigned)((millis() - s_wifi_connect_started_ms) / 1000));
            break;
    }
}

void render_wifi_modal() {
    lcd.fillScreen(TFT_BLACK);
    draw_header("WiFi Setup");

    if (s_wifi_phase == WifiPhase::List) {
        if (s_wifi_scanning) {
            lcd.setTextColor(TFT_YELLOW, TFT_BLACK);
            lcd.setCursor(2, 30);
            lcd.print("Scanning...");
        } else if (s_wifi_scan_count == 0) {
            lcd.setTextColor(TFT_DARKGREY, TFT_BLACK);
            lcd.setCursor(2, 30);
            lcd.print("No networks found");
            lcd.setCursor(2, 42);
            lcd.print("KEY: rescan");
        } else {
            for (int i = 0; i < s_wifi_scan_count; i++) {
                char line[24];
                snprintf(line, sizeof(line), "%s%s", s_wifi_scan[i].ssid,
                         s_wifi_scan[i].secure ? " *" : "");
                draw_list_row(i, 12 + i * 12, line, i == s_wifi_scan_selected);
            }
        }
        draw_footer(s_wifi_scan_count > 0 ? "KEY:sel hold:back" : "KEY:scan hold:back");
        return;
    }

    if (s_wifi_phase == WifiPhase::Password) {
        lcd.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
        lcd.setCursor(2, 14);
        lcd.print("SSID:");
        lcd.setCursor(2, 24);
        lcd.setTextColor(TFT_WHITE, TFT_BLACK);
        lcd.print(s_wifi_selected_ssid);

        lcd.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
        lcd.setCursor(2, 44);
        lcd.print("Password:");

        // A visible, live-typed text box (not a static label) -- draws a
        // bordered field with a blinking-style cursor after the last
        // character received so far, updated on every keystroke.
        lcd.drawRect(1, 53, lcd.width() - 2, 14, TFT_DARKGREY);
        lcd.setTextColor(TFT_WHITE, TFT_BLACK);
        lcd.setCursor(4, 57);
        lcd.print(s_wifi_password_plain);
        lcd.print("_");  // caret marking the current typing position

        draw_footer("Enter:connect hold:back");
        return;
    }

    // Connecting / result. The static parts (SSID/Pass) are drawn once here;
    // the status line is refreshed on its own via draw_wifi_connect_status()
    // (fillRect on just that line, not a full-screen clear+redraw) so the
    // ~2.5Hz status poll in bsp_interactive_test_step() doesn't flash the
    // whole screen to black every tick.
    lcd.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
    lcd.setCursor(2, 14);
    lcd.print("SSID:");
    lcd.setCursor(2, 24);
    lcd.setTextColor(TFT_WHITE, TFT_BLACK);
    lcd.print(s_wifi_selected_ssid);

    if (s_wifi_password_plain[0]) {
        lcd.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
        lcd.setCursor(2, 36);
        lcd.print("Pass:");
        lcd.setCursor(2, 46);
        lcd.setTextColor(TFT_WHITE, TFT_BLACK);
        lcd.print(s_wifi_password_plain);  // plaintext by request, not masked
    }

    draw_wifi_connect_status();
    draw_footer("KEY hold: back");
}

void render_about_modal() {
    lcd.fillScreen(TFT_BLACK);
    draw_header("About & HW Diag");

    lcd.setTextColor(TFT_WHITE, TFT_BLACK);
    lcd.setCursor(2, 14);
    lcd.print(bsp_version_string());

    lcd.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
    lcd.setCursor(2, 30);
    lcd.print("Selftest:");

    char line[24];
    const int pass = bsp_selftest_count(BSP_SELFTEST_PASS);
    const int warn = bsp_selftest_count(BSP_SELFTEST_WARN);
    const int fail = bsp_selftest_count(BSP_SELFTEST_FAIL);
    snprintf(line, sizeof(line), "%d PASS", pass);
    lcd.setTextColor(TFT_GREEN, TFT_BLACK);
    lcd.setCursor(2, 42);
    lcd.print(line);
    snprintf(line, sizeof(line), "%d WARN", warn);
    lcd.setTextColor(warn > 0 ? TFT_YELLOW : TFT_DARKGREY, TFT_BLACK);
    lcd.setCursor(2, 54);
    lcd.print(line);
    snprintf(line, sizeof(line), "%d FAIL", fail);
    lcd.setTextColor(fail > 0 ? TFT_RED : TFT_DARKGREY, TFT_BLACK);
    lcd.setCursor(2, 66);
    lcd.print(line);

    draw_footer("KEY hold: back");
}

// ---- Motion Lights app (peer to Settings on Home) ----------------------
// Drives the 8 onboard WS2812B LEDs (BSP_RGB_LED_COUNT) from the paired
// controller's 6-axis IMU/gyro over BLE input.imu -- this board has no
// physical IMU of its own (BSP_HAS_IMU is not declared), it is purely
// consuming samples forwarded from whichever peer is connected (Cardputer
// or any other input.imu source), the same way amoled_206's Racing app
// consumes bsp_remote_imu_event for steering
// (boards/amoled_206/interactive_test.cpp:196).
//
// Mapping: ax (accelerometer X, lateral tilt) picks a position along the
// 8-LED bar -- tilt left moves the lit position toward LED 0, tilt right
// toward LED 7 -- and total acceleration magnitude |a| = sqrt(ax^2+ay^2+az^2)
// scales brightness, so a sharp/fast motion lights up brighter than a slow
// gentle tilt. Color marks direction: blue = left, red = right, green =
// near-level.
uint32_t s_imu_last_ms = 0;
int16_t  s_imu_ax = 0, s_imu_ay = 0, s_imu_az = 0;
constexpr uint32_t IMU_STALE_MS = 1500;  // no fresh sample -> idle glow, not a stuck last value

// Raw accel units from the peer's IMU driver aren't calibrated against real
// hardware in this session -- these are starting guesses. If the bar
// saturates (pins to LED 0/7) at a gentle tilt, raise IMU_TILT_RANGE; if it
// barely moves on a hard tilt, lower it. Same idea for IMU_ACCEL_MAX and
// brightness.
constexpr float IMU_TILT_RANGE = 4000.0f;
constexpr float IMU_ACCEL_MAX  = 6000.0f;
constexpr int16_t IMU_LEVEL_DEADZONE = 200;  // |ax| below this reads as "level" (green)

void motion_lights_enter() {
    bsp_led_init(24);  // bsp_led_init is idempotent (led.cpp guards on s_ready)
    s_imu_last_ms = 0;  // force the idle glow until a real sample arrives
}

void motion_lights_leave() {
    bsp_led_clear();
}

// Called every loop() tick while this page is active, independent of
// s_need_redraw -- the LED animation must keep running even though nothing
// on the LCD itself needs to redraw.
void motion_lights_step() {
    const bool fresh = s_imu_last_ms != 0 && millis() - s_imu_last_ms < IMU_STALE_MS;

    float pos = (BSP_RGB_LED_COUNT - 1) / 2.0f;  // center = neutral/no data
    float mag = 0.0f;
    if (fresh) {
        float tilt = (float)s_imu_ax / IMU_TILT_RANGE;
        if (tilt < -1.0f) tilt = -1.0f;
        if (tilt >  1.0f) tilt =  1.0f;
        pos += tilt * (BSP_RGB_LED_COUNT - 1) / 2.0f;

        mag = sqrtf((float)s_imu_ax * s_imu_ax + (float)s_imu_ay * s_imu_ay + (float)s_imu_az * s_imu_az);
        if (mag > IMU_ACCEL_MAX) mag = IMU_ACCEL_MAX;
    }

    const uint8_t base = fresh ? (uint8_t)(40.0f + mag / IMU_ACCEL_MAX * 215.0f) : 12;

    for (int i = 0; i < BSP_RGB_LED_COUNT; i++) {
        const float d = fabsf((float)i - pos);
        const float falloff = d <= 1.0f ? (1.0f - d * 0.6f) : (d <= 2.0f ? 0.15f : 0.0f);
        const uint8_t b = (uint8_t)(base * falloff);

        if (!fresh) {
            bsp_led_set(i, b, b, b);  // dim white idle glow, no peer data yet
        } else if (s_imu_ax < -IMU_LEVEL_DEADZONE) {
            bsp_led_set(i, 0, (uint8_t)(b * 0.3f), b);              // left tilt: blue
        } else if (s_imu_ax > IMU_LEVEL_DEADZONE) {
            bsp_led_set(i, b, (uint8_t)(b * 0.2f), 0);              // right tilt: red
        } else {
            bsp_led_set(i, (uint8_t)(b * 0.2f), b, (uint8_t)(b * 0.2f));  // level: green
        }
    }
}

void render_motion_lights() {
    lcd.fillScreen(TFT_BLACK);
    draw_header("Motion Lights");

    lcd.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
    lcd.setCursor(2, 20);
    lcd.print("Tilt a paired BLE");
    lcd.setCursor(2, 30);
    lcd.print("controller left/right.");
    lcd.setCursor(2, 40);
    lcd.print("Faster motion = brighter.");

    lcd.setTextColor(TFT_DARKGREY, TFT_BLACK);
    lcd.setCursor(2, 60);
    lcd.print(s_imu_last_ms == 0 ? "No IMU data yet" : "Blue<-  Green  ->Red");

    draw_footer("KEY hold: back");
}

void render(void) {
    switch (s_page) {
        case Page::Home:         render_home(); break;
        case Page::Settings:     render_settings(); break;
        case Page::WifiModal:    render_wifi_modal(); break;
        case Page::AboutModal:   render_about_modal(); break;
        case Page::MotionLights: render_motion_lights(); break;
    }
    s_need_redraw = false;
}

// ---- state machine -------------------------------------------------
// Single transition function shared by the local 2-button fallback and the
// BLE remote path (bsp_remote_key_event) -- Standard Input Equivalence
// Principle, docs/BLE_INPUT_AND_UI_ROADMAP.md §0.2.
void dispatch_key(const char* key, const char* char_val = "") {
    const Page old_page = s_page;
    const int old_focus = s_settings_focus;
    const int old_home_focus = s_home_focus;
    const uint8_t old_brightness = s_brightness;
    const uint8_t old_volume = s_volume;

    switch (s_page) {
        case Page::Home:
            if (strcmp(key, "down") == 0) {
                s_home_focus = (s_home_focus + 1) % HOME_ITEM_COUNT;
            } else if (strcmp(key, "up") == 0) {
                s_home_focus = (s_home_focus + HOME_ITEM_COUNT - 1) % HOME_ITEM_COUNT;
            } else if (strcmp(key, "enter") == 0) {
                if (s_home_focus == HOME_SETTINGS) {
                    s_page = Page::Settings;
                } else if (s_home_focus == HOME_MOTION_LIGHTS) {
                    s_page = Page::MotionLights;
                    motion_lights_enter();
                }
            }
            break;

        case Page::Settings:
            if (strcmp(key, "down") == 0) {
                s_settings_focus = (s_settings_focus + 1) % SET_ITEM_COUNT;
            } else if (strcmp(key, "up") == 0) {
                s_settings_focus = (s_settings_focus + SET_ITEM_COUNT - 1) % SET_ITEM_COUNT;
            } else if (strcmp(key, "left") == 0) {
                if (s_settings_focus == SET_BRIGHTNESS && s_brightness >= 10) {
                    s_brightness -= 10;
                    bsp_display_set_brightness(s_brightness);
                } else if (s_settings_focus == SET_VOLUME && s_volume >= 10) {
                    s_volume -= 10;
                    bsp_audio_set_volume(s_volume);
                }
            } else if (strcmp(key, "right") == 0) {
                if (s_settings_focus == SET_BRIGHTNESS && s_brightness <= 90) {
                    s_brightness += 10;
                    bsp_display_set_brightness(s_brightness);
                } else if (s_settings_focus == SET_VOLUME && s_volume <= 90) {
                    s_volume += 10;
                    bsp_audio_set_volume(s_volume);
                }
            } else if (strcmp(key, "enter") == 0) {
                if (s_settings_focus == SET_WIFI) {
                    s_page = Page::WifiModal;
                    wifi_start_scan();
                } else if (s_settings_focus == SET_BRIGHTNESS) {
                    // No Left/Right on the 2-button local path -- Enter
                    // cycles by 10 so brightness is still adjustable
                    // without a paired BLE controller.
                    s_brightness = (uint8_t)((s_brightness + 10) % 110);
                    bsp_display_set_brightness(s_brightness);
                } else if (s_settings_focus == SET_VOLUME) {
                    s_volume = (uint8_t)((s_volume + 10) % 110);
                    bsp_audio_set_volume(s_volume);
                } else if (s_settings_focus == SET_ABOUT) {
                    s_page = Page::AboutModal;
                }
            } else if (strcmp(key, "back") == 0) {
                s_page = Page::Home;
            }
            break;

        case Page::WifiModal:
            // WiFi sub-state (phase/scan results/selection) isn't covered by
            // the page/focus/brightness/volume diff below, so mark dirty
            // unconditionally here rather than tracking every field.
            s_need_redraw = true;
            if (strcmp(key, "back") == 0) {
                if (s_wifi_phase == WifiPhase::List) {
                    s_page = Page::Settings;
                } else {
                    // Password/Connecting -> back to the scan list, keep results.
                    s_wifi_phase = WifiPhase::List;
                    ecp_ble_notify_state_now();  // text_prompt disappeared, tell the peer immediately
                }
            } else if (s_wifi_phase == WifiPhase::List) {
                if (strcmp(key, "down") == 0) {
                    if (s_wifi_scan_count > 0) {
                        s_wifi_scan_selected = (s_wifi_scan_selected + 1) % s_wifi_scan_count;
                    }
                } else if (strcmp(key, "up") == 0) {
                    if (s_wifi_scan_count > 0) {
                        s_wifi_scan_selected = (s_wifi_scan_selected + s_wifi_scan_count - 1) % s_wifi_scan_count;
                    }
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
                            ecp_ble_notify_state_now();  // let peer see text_prompt without waiting for the periodic tick
                        } else {
                            s_wifi_password_plain[0] = '\0';
                            WiFi.begin(s_wifi_selected_ssid);
                            ecp::settings::set_wifi_credentials(s_wifi_selected_ssid, "");
                            s_wifi_phase = WifiPhase::Connecting;
                            s_wifi_connect_started_ms = millis();
                        }
                    }
                }
            } else if (s_wifi_phase == WifiPhase::Password) {
                // Live, on-screen text box -- every keystroke from a real
                // keyboard (Cardputer or otherwise) arrives as its own
                // input.key event (key="char"/char_val, or "backspace"),
                // the same channel as up/down/enter. This is deliberately
                // NOT built on input.text: that op is the automation/paste
                // path (phone app, test scripts), not the default keyboard
                // path -- see CLAUDE.md's Remote Controller Boundary
                // Constitution. Building the field on input.key means the
                // password appears character-by-character as typed, instead
                // of only showing up once the peer decides to send it.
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
                }
            }
            break;

        case Page::AboutModal:
            if (strcmp(key, "back") == 0) {
                s_page = Page::Settings;
            }
            break;

        case Page::MotionLights:
            if (strcmp(key, "back") == 0) {
                motion_lights_leave();
                s_page = Page::Home;
            }
            break;
    }

    if (s_page != old_page || s_settings_focus != old_focus ||
        s_home_focus != old_home_focus ||
        s_brightness != old_brightness || s_volume != old_volume) {
        s_need_redraw = true;
    }
}

// ---- local 2-button fallback -------------------------------------------
// PWR (BSP_BTN_PWR) is reserved repo-wide for long-press power-off (see
// src/main.cpp loop()) and must not be read here.
//   BOOT tap   -> "down"   (cycle focus: Home entries, Settings rows, or the
//                           WiFi scan list, depending on the current page)
//   KEY tap    -> "enter"  (select / open -- the only way off Home)
//   KEY hold   -> "back"   (escape one level), fixed threshold below,
//                           same debounce idea as src/main.cpp's PWR
//                           long-press handling.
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

    static bool key_prev = false;
    static uint32_t key_down_at = 0;
    static bool key_back_fired = false;
    const bool key_now = bsp_button_pressed(BSP_BTN_A);
    if (key_now && !key_prev) {
        key_down_at = millis();
        key_back_fired = false;
    }
    if (key_now && !key_back_fired && millis() - key_down_at > KEY_HOLD_MS) {
        dispatch_key("back");
        key_back_fired = true;
    }
    if (!key_now && key_prev && !key_back_fired) {
        dispatch_key("enter");  // released before the hold threshold: a tap
    }
    key_prev = key_now;
}

}  // namespace

// ---- BLE remote hooks (extern "C", weak-symbol overrides) --------------
// See lib/ecosystem_ble/ecosystem_ble.cpp:23-28 for the no-op weak defaults
// this shadows. Only the hooks matching this board's declared BSP_CAP_*
// (bsp_caps.h) are implemented. bsp_remote_imu_event IS implemented despite
// this board having no physical IMU of its own (BSP_HAS_IMU not declared) --
// BSP_CAP_INPUT_REMOTE_IMU only promises this board can *consume* IMU
// samples forwarded from whatever peer is connected, not that it has a
// sensor; see the Motion Lights app above.

extern "C" void bsp_remote_key_event(const char* key, const char* event, const char* char_val) {
    if (strcmp(event, "press") != 0 && strcmp(event, "down") != 0) return;
    dispatch_key(key, char_val);
}

// input.text is deliberately NOT implemented here. Per CLAUDE.md's Remote
// Controller Boundary Constitution, input.key (char/backspace, handled in
// dispatch_key above) is the default keyboard path -- input.text is an
// automation/paste API (phone app, test scripts). This board's only text
// field (WiFi password) is built entirely on input.key so it renders live
// on-screen as each character arrives, instead of only appearing once a
// peer decides to send a whole string. Falls back to the weak no-op in
// lib/ecosystem_ble/ecosystem_ble.cpp:24.

extern "C" void bsp_remote_volume_event(uint8_t volume) {
    s_volume = volume;
    bsp_audio_set_volume(s_volume);
    s_need_redraw = true;
}

extern "C" void bsp_remote_imu_event(int16_t ax, int16_t ay, int16_t az) {
    s_imu_ax = ax;
    s_imu_ay = ay;
    s_imu_az = az;
    s_imu_last_ms = millis();
}

extern "C" void bsp_app_state_json(JsonObject& app) {
    app["page"] = (int)s_page;
    app["settings_focus"] = s_settings_focus;
}

extern "C" void bsp_text_prompt_state(JsonObject& state) {
    // Only the password ever needs a remote text session -- SSID comes from
    // the scan list, so there's nothing to prompt for while phase == List.
    if (s_page != Page::WifiModal || s_wifi_phase != WifiPhase::Password) return;
    JsonObject prompt = state["text_prompt"].to<JsonObject>();
    prompt["session"] = "wifi.password";
    prompt["label"] = s_wifi_selected_ssid;
    prompt["password"] = true;
}

// ---- launcher entry points, called generically from src/main.cpp -------
// (gated there on BSP_INTERACTIVE_LAUNCHER, defined for this board in
// bsp_caps.h).

bool bsp_interactive_test_active(void) {
    return true;  // this app owns the loop for the whole session, like amoled_206's
}

void bsp_interactive_test_step(void) {
    poll_local_buttons();
    if (s_page == Page::WifiModal && s_wifi_scanning) wifi_poll_scan();

    // Live-poll WiFi.status() while connecting so the screen advances from
    // "Connecting..." to a Connected/Failed result on its own -- the state
    // change happens off-screen (radio/DHCP), nothing else would redraw it.
    // Deliberately calls the partial status-line redraw directly instead of
    // going through s_need_redraw/render(): render() fillScreen()s the
    // whole page, which at this poll rate was a visible full-screen black
    // flash every tick.
    if (s_page == Page::WifiModal && s_wifi_phase == WifiPhase::Connecting &&
        millis() - s_wifi_connect_last_poll > WIFI_CONNECT_POLL_MS) {
        s_wifi_connect_last_poll = millis();
        draw_wifi_connect_status();
    }

    if (s_page == Page::MotionLights) motion_lights_step();

    if (s_need_redraw) render();
}

void bsp_interactive_test_show_launcher(void) {
    s_page = Page::Home;
    s_need_redraw = true;
    render();
}
