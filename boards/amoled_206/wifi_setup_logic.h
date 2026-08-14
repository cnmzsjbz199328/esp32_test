#pragma once
#include <stdint.h>
#include <stddef.h>

// WiFi-setup-modal state machine, split out of interactive_test.cpp so it
// has no Arduino/BSP dependency (plain char[] buffers instead of Arduino
// String) and can be linked into both the real board build and the
// boards/amoled_206/sim host simulator, mirroring the runner_logic.h/.cpp
// and racing_logic.h/.cpp splits. The caller (interactive_test.cpp on real
// hardware, sim/wifi_sim_main.cpp on host) owns the actual WiFi.begin()/
// WiFi.status() calls -- this struct only tracks field text, focus, and the
// connect-result state machine so it's testable without a real radio.

enum class WifiConnectStatus { Idle, Connecting, Connected, Failed };

struct WifiSetupState {
    char ssid[97];
    char pass[97];
    int field_focus;          // 0 = SSID, 1 = Password
    bool text_event_seen;     // a BLE input.text session has delivered text
    bool direct_key_seen;     // a local input.key char/backspace has landed
    WifiConnectStatus connect_status;
    uint32_t connect_started_ms;
};

void wifi_setup_reset(WifiSetupState& s, uint32_t now_ms);

// Local Cardputer keyboard path (input.key char/backspace), mirrors the
// pre-existing append_wifi_char/remove_wifi_char behavior.
void wifi_setup_append_char(WifiSetupState& s, const char* char_val);
void wifi_setup_backspace(WifiSetupState& s);
void wifi_setup_set_focus(WifiSetupState& s, int focus);

// BLE input.text session path: replaces the whole field, mirrors how a
// remote text-entry UI sends its current buffer on every edit.
void wifi_setup_set_ssid_text(WifiSetupState& s, const char* text);
void wifi_setup_set_pass_text(WifiSetupState& s, const char* text);

// -> Connecting (no-op if ssid is empty; returns false in that case so the
// caller knows not to actually call WiFi.begin()).
bool wifi_setup_begin_connect(WifiSetupState& s, uint32_t now_ms);

// -> Connected / Failed. Caller polls the real WiFi.status() (or, on the
// sim, a keyboard-simulated result) and reports the outcome here.
void wifi_setup_on_connect_result(WifiSetupState& s, bool success);
