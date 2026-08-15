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

// Local Cardputer flow: scan -> pick a network from the list -> type a
// password only if it's secured -> connect. BLE automation (input.text /
// config.wifi.set) bypasses this entirely by writing ssid/pass directly
// (see wifi_setup_set_ssid_text/_pass_text) and is not gated by phase.
enum class WifiUiPhase { List, Password };

constexpr int kWifiScanMax = 8;

struct WifiScanEntry {
    char ssid[33];  // 802.11 SSID max is 32 bytes + NUL
    int8_t rssi;
    bool secure;
};

struct WifiSetupState {
    char ssid[97];
    char pass[97];
    int field_focus;          // 0 = SSID, 1 = Password
    bool text_event_seen;     // a BLE input.text session has delivered text
    bool direct_key_seen;     // a local input.key char/backspace has landed
    WifiConnectStatus connect_status;
    uint32_t connect_started_ms;

    WifiUiPhase phase;
    bool scanning;             // caller-owned WiFi.scanNetworks() is in flight
    WifiScanEntry scan_results[kWifiScanMax];
    int scan_count;
    int scan_selected;         // cursor into scan_results while phase == List
};

void wifi_setup_reset(WifiSetupState& s, uint32_t now_ms);

// Marks a scan as in flight; caller (interactive_test.cpp) owns the actual
// WiFi.scanNetworks() call and polls WiFi.scanComplete() itself.
void wifi_setup_scan_started(WifiSetupState& s);

// Caller-collected scan results (entries may be nullptr if count is 0, e.g.
// scan failed or found nothing). Clears `scanning`, resets the cursor to 0,
// stays in/returns to phase == List.
void wifi_setup_set_scan_results(WifiSetupState& s, const WifiScanEntry* entries, int count);

// Moves the list cursor by delta, clamped to [0, scan_count-1]. No-op if
// scan_count is 0.
void wifi_setup_move_selection(WifiSetupState& s, int delta);

// Copies the selected scan entry's SSID into s.ssid and clears s.pass.
// Returns true if the network is open (caller should call
// wifi_setup_begin_connect immediately); false if it's secured (state moves
// to phase == Password so the caller can collect a password first). No-op
// (returns false) if the cursor is out of range, e.g. an empty list.
bool wifi_setup_select_network(WifiSetupState& s);

// Esc from phase == Password: clears the typed password and returns to the
// list without re-scanning.
void wifi_setup_back_to_list(WifiSetupState& s);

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
