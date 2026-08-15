#include "wifi_setup_logic.h"
#include <string.h>

static void append_capped(char* field, const char* text)
{
    if (!text || text[0] == '\0') return;
    const size_t cap = 96;  // leaves room for the trailing '\0' in char[97]
    size_t len = strlen(field);
    for (size_t i = 0; text[i] != '\0' && len < cap; i++) {
        field[len++] = text[i];
    }
    field[len] = '\0';
}

static void backspace_field(char* field)
{
    size_t len = strlen(field);
    if (len > 0) field[len - 1] = '\0';
}

void wifi_setup_reset(WifiSetupState& s, uint32_t now_ms)
{
    (void)now_ms;
    s.ssid[0] = '\0';
    s.pass[0] = '\0';
    s.field_focus = 0;
    s.text_event_seen = false;
    s.direct_key_seen = false;
    s.connect_status = WifiConnectStatus::Idle;
    s.connect_started_ms = 0;

    s.phase = WifiUiPhase::List;
    s.scanning = false;
    s.scan_count = 0;
    s.scan_selected = 0;
}

void wifi_setup_scan_started(WifiSetupState& s)
{
    s.scanning = true;
    s.phase = WifiUiPhase::List;
    s.scan_count = 0;
    s.scan_selected = 0;
}

void wifi_setup_set_scan_results(WifiSetupState& s, const WifiScanEntry* entries, int count)
{
    s.scanning = false;
    s.phase = WifiUiPhase::List;
    if (count < 0) count = 0;
    if (count > kWifiScanMax) count = kWifiScanMax;
    for (int i = 0; i < count; i++) s.scan_results[i] = entries[i];
    s.scan_count = count;
    s.scan_selected = 0;
}

void wifi_setup_move_selection(WifiSetupState& s, int delta)
{
    if (s.scan_count <= 0) return;
    s.scan_selected += delta;
    if (s.scan_selected < 0) s.scan_selected = 0;
    if (s.scan_selected >= s.scan_count) s.scan_selected = s.scan_count - 1;
}

bool wifi_setup_select_network(WifiSetupState& s)
{
    if (s.scan_selected < 0 || s.scan_selected >= s.scan_count) return false;
    const WifiScanEntry& entry = s.scan_results[s.scan_selected];
    s.ssid[0] = '\0';
    append_capped(s.ssid, entry.ssid);
    s.pass[0] = '\0';
    if (entry.secure) {
        s.phase = WifiUiPhase::Password;
        s.field_focus = 1;
        return false;
    }
    return true;
}

void wifi_setup_back_to_list(WifiSetupState& s)
{
    s.pass[0] = '\0';
    s.phase = WifiUiPhase::List;
    s.field_focus = 0;
}

void wifi_setup_append_char(WifiSetupState& s, const char* char_val)
{
    append_capped(s.field_focus == 0 ? s.ssid : s.pass, char_val);
    s.direct_key_seen = true;
}

void wifi_setup_backspace(WifiSetupState& s)
{
    backspace_field(s.field_focus == 0 ? s.ssid : s.pass);
    s.direct_key_seen = true;
}

void wifi_setup_set_focus(WifiSetupState& s, int focus)
{
    s.field_focus = focus;
}

void wifi_setup_set_ssid_text(WifiSetupState& s, const char* text)
{
    s.ssid[0] = '\0';
    append_capped(s.ssid, text);
    s.text_event_seen = true;
}

void wifi_setup_set_pass_text(WifiSetupState& s, const char* text)
{
    s.pass[0] = '\0';
    append_capped(s.pass, text);
    s.text_event_seen = true;
}

bool wifi_setup_begin_connect(WifiSetupState& s, uint32_t now_ms)
{
    if (s.ssid[0] == '\0') return false;
    s.connect_status = WifiConnectStatus::Connecting;
    s.connect_started_ms = now_ms;
    return true;
}

void wifi_setup_on_connect_result(WifiSetupState& s, bool success)
{
    s.connect_status = success ? WifiConnectStatus::Connected : WifiConnectStatus::Failed;
}
