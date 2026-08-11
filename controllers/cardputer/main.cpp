#include <Arduino.h>
#include <ArduinoJson.h>
#include <M5Cardputer.h>
#include <NimBLEDevice.h>

#include "ecosystem_protocol.h"
#include "keyboard_publisher.h"
#include "imu_publisher.h"
#include "text_entry.h"

// Cardputer Console v0.17.0 (Capability-Driven Multi-Tab Cyber HUD)
namespace {

constexpr size_t MAX_NODES = 8;
constexpr uint32_t RESPONSE_TIMEOUT_MS = 3000;

// RGB565 Colors tailored for Cardputer 2.0" TFT (240x135)
constexpr uint16_t COLOR_BG = 0x0000;           // Black
constexpr uint16_t COLOR_PANEL_BG = 0x0842;     // Dark Navy
constexpr uint16_t COLOR_BORDER_DASH = 0x31a6;  // Dashed divider
constexpr uint16_t COLOR_TEXT_WHITE = 0xffff;   // White
constexpr uint16_t COLOR_TEXT_SUB = 0x9513;     // Subtext
constexpr uint16_t COLOR_TEXT_MUTED = 0x634f;   // Muted
constexpr uint16_t COLOR_CYAN = 0x3dfd;         // Cyan
constexpr uint16_t COLOR_BLUE = 0x2417;         // Blue
constexpr uint16_t COLOR_GREEN = 0x368e;        // Emerald Green
constexpr uint16_t COLOR_AMBER = 0xfde0;        // Amber
constexpr uint16_t COLOR_RED = 0xfbb0;          // Rose Red

M5Canvas s_canvas(&M5Cardputer.Display);
bool s_canvas_ready = false;

// ------------------------------------------------------------------- Data Models

struct Node {
    char address[18];
    char label[24];
    uint8_t address_type;
    int rssi;
};

portMUX_TYPE s_nodes_mux = portMUX_INITIALIZER_UNLOCKED;
Node s_nodes[MAX_NODES];
size_t s_node_count = 0;
volatile bool s_nodes_changed = false;

size_t s_cursor = 0;

enum class Page { Scan, Device };
enum class DeviceTab { Actions, Settings, Diagnostics };

Page s_page = Page::Scan;
DeviceTab s_device_tab = DeviceTab::Actions;

NimBLEClient* s_client = nullptr;
NimBLERemoteCharacteristic* s_command = nullptr;
NimBLERemoteCharacteristic* s_response_char = nullptr;
volatile bool s_reread_response = false;

String s_status = "scanning";
String s_dev_label;
String s_dev_id;
String s_dev_caps;
String s_state_line = "waiting state";
String s_last_response;
uint16_t s_last_response_color = COLOR_TEXT_WHITE;
uint16_t s_link_mtu = 0;

String s_pending_op;
uint32_t s_pending_rid = 0;
bool s_waiting_for_response = false;
uint32_t s_request_sent_at = 0;
volatile bool s_disconnected = false;

// Modules
ecp::cardputer::ImuPublisher s_imu_pub;
ecp::cardputer::TextEntrySession s_text_session;
bool s_imu_active = false;
bool s_remote_mode = false;
uint32_t s_imu_sent_count = 0;
uint32_t s_imu_drop_count = 0;
uint8_t s_current_volume = 80;

uint8_t s_current_brightness = 100;
String s_wifi_ssid_input = "";
String s_wifi_pass_input = "";

struct ActionItem {
    const char* key_label;
    const char* name;
    const char* op;
};

const ActionItem s_actions[] = {
    {"1", "PING", ecp::OP_PING},
    {"2", "INFO", ecp::OP_INFO},
    {"3", "STATE", ecp::OP_STATE_GET},
    {"4", "MSG", ecp::OP_UI_MESSAGE},
    {"5", "CLEAR", ecp::OP_DISPLAY_CLEAR},
    {"6", "RGB", ecp::OP_LED_SET},
    {"7", "KEY", ecp::OP_INPUT_KEY},
    {"8", "IMU", ecp::OP_INPUT_IMU},
    {"9", "RESET", ecp::OP_DEVICE_REBOOT},
    {"0", "OFF", ecp::OP_DEVICE_POWEROFF}
};
constexpr size_t NUM_ACTIONS = sizeof(s_actions) / sizeof(s_actions[0]);
size_t s_action_cursor = 0;
size_t s_settings_cursor = 0;

bool has_capability(const char* capability)
{
    int start = 0;
    while (start < static_cast<int>(s_dev_caps.length())) {
        int end = s_dev_caps.indexOf(',', start);
        if (end < 0) end = s_dev_caps.length();
        if (s_dev_caps.substring(start, end) == capability) return true;
        start = end + 1;
    }
    return false;
}

bool action_supported(const ActionItem& act)
{
    if (strcmp(act.op, ecp::OP_UI_MESSAGE) == 0 || strcmp(act.op, ecp::OP_DISPLAY_CLEAR) == 0) {
        return has_capability(ecp::CAP_DISPLAY);
    }
    if (strcmp(act.op, ecp::OP_LED_SET) == 0) {
        return has_capability(ecp::CAP_RGB_LED);
    }
    if (strcmp(act.op, ecp::OP_INPUT_KEY) == 0) {
        return has_capability(ecp::CAP_INPUT_REMOTE_KEY);
    }
    if (strcmp(act.op, ecp::OP_INPUT_IMU) == 0) {
        return has_capability(ecp::CAP_INPUT_REMOTE_IMU) || has_capability(ecp::CAP_IMU);
    }
    return true;
}

String short_label(const String& name)
{
    if (!name.startsWith("ECO-")) return name;
    const int tail = name.lastIndexOf('-');
    if (tail <= 3) return name.substring(4);
    return name.substring(4, tail);
}

// ------------------------------------------------------------------ Drawing Helpers

void draw_dashed_hline(int x, int y, int w, uint16_t color)
{
    if (!s_canvas_ready) return;
    for (int i = x; i < x + w; i += 4) {
        int len = (i + 2 <= x + w) ? 2 : (x + w - i);
        s_canvas.drawFastHLine(i, y, len, color);
    }
}

void draw_dashed_vline(int x, int y, int h, uint16_t color)
{
    if (!s_canvas_ready) return;
    for (int i = y; i < y + h; i += 4) {
        int len = (i + 2 <= y + h) ? 2 : (y + h - i);
        s_canvas.drawFastVLine(x, i, len, color);
    }
}

void draw_device_icon(int cx, int cy, const String& label, uint16_t color, bool active)
{
    if (!s_canvas_ready) return;
    String l = label;
    l.toLowerCase();

    if (active) {
        s_canvas.fillRect(cx - 15, cy - 13, 30, 26, 0x09ad);
        s_canvas.drawRect(cx - 15, cy - 13, 30, 26, COLOR_CYAN);
    }

    if (l.indexOf("lcd") >= 0 || l.indexOf("screen") >= 0) {
        s_canvas.drawRect(cx - 8, cy - 6, 16, 11, color);
        s_canvas.drawFastHLine(cx - 5, cy + 7, 10, color);
        s_canvas.drawFastVLine(cx, cy + 5, 2, color);
    } else if (l.indexOf("epaper") >= 0 || l.indexOf("ink") >= 0) {
        s_canvas.drawRect(cx - 6, cy - 7, 12, 14, color);
        s_canvas.drawFastHLine(cx - 3, cy - 2, 6, color);
        s_canvas.drawFastHLine(cx - 3, cy + 1, 6, color);
    } else if (l.indexOf("amoled") >= 0 || l.indexOf("led") >= 0 || l.indexOf("light") >= 0) {
        s_canvas.drawCircle(cx, cy - 1, 5, color);
        s_canvas.drawFastVLine(cx, cy - 8, 3, color);
        s_canvas.drawFastVLine(cx, cy + 5, 3, color);
        s_canvas.drawFastHLine(cx - 8, cy - 1, 3, color);
        s_canvas.drawFastHLine(cx + 5, cy - 1, 3, color);
    } else {
        s_canvas.drawRect(cx - 6, cy - 6, 12, 12, color);
        s_canvas.drawRect(cx - 2, cy - 2, 4, 4, color);
        s_canvas.drawFastHLine(cx - 8, cy - 3, 2, color);
        s_canvas.drawFastHLine(cx - 8, cy + 3, 2, color);
        s_canvas.drawFastHLine(cx + 6, cy - 3, 2, color);
        s_canvas.drawFastHLine(cx + 6, cy + 3, 2, color);
    }
}

void draw_rssi_meter(int x, int y, int rssi)
{
    if (!s_canvas_ready) return;
    int bars = 1;
    if (rssi > -60) bars = 4;
    else if (rssi > -70) bars = 3;
    else if (rssi > -80) bars = 2;

    for (int i = 0; i < 4; ++i) {
        int h = 3 + i * 2;
        uint16_t c = (i < bars) ? COLOR_GREEN : COLOR_BORDER_DASH;
        s_canvas.fillRect(x + i * 3, y + (9 - h), 2, h, c);
    }
}

// ------------------------------------------------------------------ Ble Scanner & Client

class ScanCallbacks final : public NimBLEScanCallbacks {
    void onResult(const NimBLEAdvertisedDevice* advertised) override
    {
        if (!advertised->isAdvertisingService(NimBLEUUID(ecp::SERVICE_UUID))) return;
        const std::string address = advertised->getAddress().toString();
        const String name = advertised->haveName() ? String(advertised->getName().c_str()) : String();
        const String label = name.isEmpty() ? String(address.c_str()) : short_label(name);

        portENTER_CRITICAL(&s_nodes_mux);
        size_t slot = MAX_NODES;
        for (size_t i = 0; i < s_node_count; ++i) {
            if (strcmp(s_nodes[i].address, address.c_str()) == 0) { slot = i; break; }
        }
        bool is_new = false;
        if (slot == MAX_NODES && s_node_count < MAX_NODES) {
            slot = s_node_count++;
            is_new = true;
        }
        if (slot != MAX_NODES) {
            snprintf(s_nodes[slot].address, sizeof(s_nodes[slot].address), "%s", address.c_str());
            snprintf(s_nodes[slot].label, sizeof(s_nodes[slot].label), "%s", label.c_str());
            s_nodes[slot].address_type = advertised->getAddressType();
            s_nodes[slot].rssi = advertised->getRSSI();
            s_nodes_changed = true;
        }
        portEXIT_CRITICAL(&s_nodes_mux);
    }
};

ScanCallbacks s_scan_callbacks;

void start_scan(bool clear_list)
{
    if (clear_list) {
        portENTER_CRITICAL(&s_nodes_mux);
        s_node_count = 0;
        portEXIT_CRITICAL(&s_nodes_mux);
        s_cursor = 0;
    }
    NimBLEScan* scan = NimBLEDevice::getScan();
    if (!scan->isScanning()) scan->start(0, false, false);
}

class ClientCallbacks final : public NimBLEClientCallbacks {
    void onDisconnect(NimBLEClient*, int reason) override
    {
        Serial.printf("[ecp] disconnected reason=%d\n", reason);
        s_disconnected = true;
    }
};

ClientCallbacks s_client_callbacks;

void set_capabilities(const JsonArrayConst& capabilities)
{
    s_dev_caps = "";
    for (JsonVariantConst capability : capabilities) {
        if (!s_dev_caps.isEmpty()) s_dev_caps += ",";
        s_dev_caps += capability.as<const char*>();
    }
}

bool apply_response(const String& response, const char* source)
{
    JsonDocument envelope;
    if (deserializeJson(envelope, response)) return false;
    
    const uint32_t rid = envelope["rid"] | 0;
    if (!s_waiting_for_response || rid != s_pending_rid) {
        return true;
    }
    s_waiting_for_response = false;

    const bool ok = envelope["ok"] | false;
    const char* code = envelope["code"] | "?";
    JsonObjectConst body = envelope["body"].as<JsonObjectConst>();
    if (!body.isNull() && body["capabilities"].is<JsonArrayConst>()) {
        s_dev_id = String(body["id"] | "");
        s_dev_label = String(body["type"] | "");
        set_capabilities(body["capabilities"].as<JsonArrayConst>());
    }
    s_last_response = String(ok ? "ok " : "ERR ") + code;
    if (!body.isNull() && body["message"].is<const char*>()) {
        s_last_response += " ";
        s_last_response += body["message"].as<const char*>();
    }
    s_last_response_color = ok ? COLOR_GREEN : COLOR_RED;
    s_status = String("done ") + s_pending_op;
    return true;
}

void response_notify(NimBLERemoteCharacteristic*, uint8_t* data, size_t length, bool)
{
    String response;
    response.reserve(length);
    for (size_t i = 0; i < length; ++i) response += static_cast<char>(data[i]);
    if (apply_response(response, "notification")) return;
    s_reread_response = true;
}

void state_notify(NimBLERemoteCharacteristic*, uint8_t* data, size_t length, bool)
{
    String state;
    state.reserve(length);
    for (size_t i = 0; i < length; ++i) state += static_cast<char>(data[i]);
    JsonDocument document;
    if (deserializeJson(document, state)) return;
    JsonObjectConst body = document["body"].as<JsonObjectConst>();
    if (body.isNull()) return;
    
    s_state_line = String("up ") + (body["uptime_ms"] | 0UL) / 1000 + "s";
    if (body["battery"].is<JsonObjectConst>()) {
        JsonObjectConst bat = body["battery"];
        s_state_line += String(" bat ") + (bat["level"] | 0) + "% " + (bat["mv"] | 0) + "mV";
    }
}

// ------------------------------------------------------------------ Commands & Dispatch

void render();

void send_command_obj(const char* op, JsonObjectConst extra_params = JsonObjectConst())
{
    if (!s_command || s_waiting_for_response) return;
    s_pending_rid++;
    if (s_pending_rid == 0) s_pending_rid++;
    s_pending_op = op;
    s_waiting_for_response = true;
    s_request_sent_at = millis();
    s_last_response = "";
    s_status = String("sending ") + op;
    render();

    JsonDocument doc;
    doc["v"] = ecp::PROTOCOL_VERSION;
    doc["rid"] = s_pending_rid;
    doc["op"] = op;

    if (!extra_params.isNull()) {
        for (JsonPairConst kv : extra_params) {
            doc[kv.key()] = kv.value();
        }
    }

    String request;
    serializeJson(doc, request);
    s_command->writeValue(std::string(request.c_str()), true);
}

void send_command(const char* op, const char* json_params_str = nullptr)
{
    if (!json_params_str || json_params_str[0] == '\0') {
        send_command_obj(op);
        return;
    }
    JsonDocument param_doc;
    String full_json = String("{") + json_params_str + "}";
    if (!deserializeJson(param_doc, full_json)) {
        send_command_obj(op, param_doc.as<JsonObjectConst>());
    } else {
        send_command_obj(op);
    }
}

void send_key_event(const ecp::cardputer::KeyEvent& ev)
{
    JsonDocument doc;
    doc["key"] = ev.key;
    doc["event"] = ev.event;
    if (strcmp(ev.key, "char") == 0 && ev.char_val != '\0') {
        char ch_buf[2] = {ev.char_val, '\0'};
        doc["char"] = ch_buf;
    }
    send_command_obj(ecp::OP_INPUT_KEY, doc.as<JsonObjectConst>());
}

void send_imu_sample(const ecp::cardputer::ImuSample& sample)
{
    if (s_waiting_for_response) return; // Non-blocking skip for 10Hz stream
    JsonDocument doc;
    doc["seq"] = sample.seq;
    doc["ax"] = sample.ax;
    doc["ay"] = sample.ay;
    doc["az"] = sample.az;
    doc["gx"] = sample.gx;
    doc["gy"] = sample.gy;
    doc["gz"] = sample.gz;

    send_command_obj(ecp::OP_INPUT_IMU, doc.as<JsonObjectConst>());
}


void disconnect_peer()
{
    if (s_client && s_client->isConnected()) s_client->disconnect();
    s_command = nullptr;
    s_response_char = nullptr;
    s_link_mtu = 0;
    s_page = Page::Scan;
    s_status = "scanning";
    s_imu_active = false;
    start_scan(true);
}

void connect_selected()
{
    Node target;
    portENTER_CRITICAL(&s_nodes_mux);
    const bool have = s_cursor < s_node_count;
    if (have) target = s_nodes[s_cursor];
    portEXIT_CRITICAL(&s_nodes_mux);
    if (!have) return;

    NimBLEDevice::getScan()->stop();

    s_page = Page::Device;
    s_device_tab = DeviceTab::Actions;
    s_action_cursor = 0;
    s_settings_cursor = 0;
    s_dev_label = target.label;
    s_dev_id = target.address;
    s_dev_caps = "";
    s_state_line = "waiting state";
    s_last_response = "";
    s_link_mtu = 0;
    s_waiting_for_response = false;
    s_status = "connecting";
    render();

    if (!s_client) {
        s_client = NimBLEDevice::createClient();
        s_client->setClientCallbacks(&s_client_callbacks, false);
    }
    if (!s_client->connect(NimBLEAddress(std::string(target.address), target.address_type))) {
        s_page = Page::Scan;
        s_status = "connect failed";
        start_scan(false);
        return;
    }
    NimBLERemoteService* service = s_client->getService(ecp::SERVICE_UUID);
    NimBLERemoteCharacteristic* info = service ? service->getCharacteristic(ecp::INFO_UUID) : nullptr;
    NimBLERemoteCharacteristic* command = service ? service->getCharacteristic(ecp::COMMAND_UUID) : nullptr;
    NimBLERemoteCharacteristic* response = service ? service->getCharacteristic(ecp::RESPONSE_UUID) : nullptr;
    NimBLERemoteCharacteristic* state = service ? service->getCharacteristic(ecp::STATE_UUID) : nullptr;
    if (!info || !command || !response || !state) {
        s_client->disconnect();
        s_page = Page::Scan;
        s_status = "protocol incomplete";
        start_scan(false);
        return;
    }

    s_link_mtu = s_client->getMTU();
    const std::string device_info = info->readValue();
    JsonDocument document;
    if (!deserializeJson(document, device_info)) {
        s_dev_label = String(document["type"] | target.label);
        s_dev_id = String(document["id"] | "");
        set_capabilities(document["capabilities"].as<JsonArrayConst>());
    }

    response->subscribe(true, response_notify);
    state->subscribe(true, state_notify);
    s_command = command;
    s_response_char = response;
    s_status = "connected";
    s_imu_pub.begin();
}

// ------------------------------------------------------------------ UI Rendering

void render_scan()
{
    size_t count;
    Node snapshot[MAX_NODES];
    portENTER_CRITICAL(&s_nodes_mux);
    count = s_node_count;
    for (size_t i = 0; i < count; ++i) snapshot[i] = s_nodes[i];
    portEXIT_CRITICAL(&s_nodes_mux);

    s_canvas.fillScreen(COLOR_BG);

    if (count == 0) {
        s_canvas.setTextSize(1);
        s_canvas.setTextColor(COLOR_TEXT_SUB, COLOR_BG);
        s_canvas.setCursor(10, 60);
        s_canvas.print("Scanning BLE ECO Nodes...");
        return;
    }

    if (s_cursor >= count) s_cursor = 0;

    constexpr int CAROUSEL_CY = 17;
    int centers[3] = {40, 120, 200};

    for (int offset = -1; offset <= 1; ++offset) {
        int idx = (static_cast<int>(s_cursor) + offset + static_cast<int>(count)) % static_cast<int>(count);
        bool is_active = (offset == 0);
        uint16_t icon_color = is_active ? COLOR_CYAN : COLOR_TEXT_MUTED;
        draw_device_icon(centers[offset + 1], CAROUSEL_CY, snapshot[idx].label, icon_color, is_active);
    }

    draw_dashed_hline(0, 35, 240, COLOR_BORDER_DASH);

    const Node& sel = snapshot[s_cursor];
    s_canvas.setTextSize(1);
    s_canvas.setTextColor(COLOR_TEXT_WHITE, COLOR_BG);
    s_canvas.setCursor(4, 40);
    s_canvas.printf("%s", sel.label);

    draw_rssi_meter(190, 40, sel.rssi);
    s_canvas.setTextColor(COLOR_GREEN, COLOR_BG);
    s_canvas.setCursor(205, 40);
    s_canvas.printf("%d", sel.rssi);

    s_canvas.setTextColor(COLOR_TEXT_SUB, COLOR_BG);
    s_canvas.setCursor(4, 55);
    s_canvas.printf("MAC: %s", sel.address);

    s_canvas.setCursor(4, 70);
    s_canvas.printf("Status: %s", s_status.c_str());

    draw_dashed_hline(0, 118, 240, COLOR_BORDER_DASH);
    s_canvas.setTextColor(COLOR_CYAN, COLOR_BG);
    s_canvas.setCursor(4, 122);
    s_canvas.print("ENTER ");
    s_canvas.setTextColor(COLOR_TEXT_SUB, COLOR_BG);
    s_canvas.print("CONNECT | ");
    s_canvas.setTextColor(COLOR_TEXT_WHITE, COLOR_BG);
    s_canvas.print("A/D ROTATE");
}

void render_device_actions()
{
    constexpr int ITEM_H = 12;
    constexpr int START_Y = 2;

    for (size_t i = 0; i < NUM_ACTIONS; ++i) {
        int y = START_Y + i * ITEM_H;
        bool is_active = (i == s_action_cursor);
        bool is_supported = action_supported(s_actions[i]);

        if (is_active) {
            s_canvas.fillRect(2, y, 62, ITEM_H - 1, is_supported ? 0x1275 : 0x1800);
            s_canvas.setTextColor(is_supported ? COLOR_TEXT_WHITE : COLOR_TEXT_SUB, is_supported ? 0x1275 : 0x1800);
        } else {
            s_canvas.setTextColor(is_supported ? COLOR_TEXT_MUTED : COLOR_BORDER_DASH, COLOR_BG);
        }

        s_canvas.setTextSize(1);
        s_canvas.setCursor(4, y + 2);
        s_canvas.printf("%s %s", s_actions[i].key_label, s_actions[i].name);
    }
}

void render_device_settings()
{
    s_canvas.setTextSize(1);
    int y = 4;

    bool has_wifi = has_capability(ecp::CAP_CONFIG_WIFI);
    bool has_vol = has_capability(ecp::CAP_CONFIG_VOLUME);
    bool has_bright = has_capability(ecp::CAP_CONFIG_BRIGHTNESS);

    if (!has_wifi && !has_vol && !has_bright) {
        s_canvas.setTextColor(COLOR_TEXT_MUTED, COLOR_BG);
        s_canvas.setCursor(6, 30);
        s_canvas.print("No settings caps");
        return;
    }

    int item_idx = 0;
    if (has_wifi) {
        bool active_ssid = (s_settings_cursor == item_idx);
        s_canvas.setTextColor(active_ssid ? COLOR_CYAN : COLOR_TEXT_WHITE, COLOR_BG);
        s_canvas.setCursor(4, y);
        s_canvas.printf("%cWiFi SSID: %s", active_ssid ? '>' : ' ', s_wifi_ssid_input.isEmpty() ? "(empty)" : s_wifi_ssid_input.c_str());
        y += 14; item_idx++;

        bool active_pass = (s_settings_cursor == item_idx);
        s_canvas.setTextColor(active_pass ? COLOR_CYAN : COLOR_TEXT_WHITE, COLOR_BG);
        s_canvas.setCursor(4, y);
        String pass_mask = "";
        for (size_t i = 0; i < s_wifi_pass_input.length(); ++i) pass_mask += '*';
        s_canvas.printf("%cWiFi Pass: %s", active_pass ? '>' : ' ', pass_mask.isEmpty() ? "(empty)" : pass_mask.c_str());
        y += 14; item_idx++;

        bool active_send = (s_settings_cursor == item_idx);
        s_canvas.setTextColor(active_send ? COLOR_GREEN : COLOR_TEXT_SUB, COLOR_BG);
        s_canvas.setCursor(4, y);
        s_canvas.printf("%c[Apply WiFi]", active_send ? '>' : ' ');
        y += 14; item_idx++;
    }

    if (has_vol) {
        bool active_vol = (s_settings_cursor == item_idx);
        s_canvas.setTextColor(active_vol ? COLOR_CYAN : COLOR_TEXT_WHITE, COLOR_BG);
        s_canvas.setCursor(4, y);
        s_canvas.printf("%cVolume: %u%%", active_vol ? '>' : ' ', s_current_volume);
        y += 14; item_idx++;
    }

    if (has_bright) {
        bool active_bright = (s_settings_cursor == item_idx);
        s_canvas.setTextColor(active_bright ? COLOR_CYAN : COLOR_TEXT_WHITE, COLOR_BG);
        s_canvas.setCursor(4, y);
        s_canvas.printf("%cBrightness: %u%%", active_bright ? '>' : ' ', s_current_brightness);
        y += 14; item_idx++;
    }
}

void render_device_diagnostics()
{
    s_canvas.setTextSize(1);
    s_canvas.setTextColor(COLOR_TEXT_SUB, COLOR_BG);
    s_canvas.setCursor(4, 4);
    s_canvas.printf("ID: %s", s_dev_id.c_str());
    s_canvas.setCursor(4, 18);
    s_canvas.printf("Caps: %s", s_dev_caps.c_str());
    s_canvas.setCursor(4, 32);
    s_canvas.printf("Link MTU: %uB", (unsigned)s_link_mtu);
    s_canvas.setCursor(4, 46);
    s_canvas.printf("IMU Publisher: %s", s_imu_active ? "10Hz" : "OFF");
    s_canvas.setCursor(4, 60);
    s_canvas.printf("IMU Sent/Drop: %u/%u", (unsigned)s_imu_sent_count, (unsigned)s_imu_drop_count);
}

void render_device()
{
    s_canvas.fillScreen(COLOR_BG);

    // --- Top Tab Bar (Y=0 to Y=16) ---
    s_canvas.setTextSize(1);
    s_canvas.setTextColor(s_device_tab == DeviceTab::Actions ? COLOR_CYAN : COLOR_TEXT_MUTED, COLOR_BG);
    s_canvas.setCursor(4, 3);
    s_canvas.print("1:Act");

    s_canvas.setTextColor(s_device_tab == DeviceTab::Settings ? COLOR_CYAN : COLOR_TEXT_MUTED, COLOR_BG);
    s_canvas.setCursor(50, 3);
    s_canvas.print("2:Set");

    s_canvas.setTextColor(s_device_tab == DeviceTab::Diagnostics ? COLOR_CYAN : COLOR_TEXT_MUTED, COLOR_BG);
    s_canvas.setCursor(96, 3);
    s_canvas.print("3:Diag");

    s_canvas.setTextColor(COLOR_TEXT_SUB, COLOR_BG);
    s_canvas.setCursor(150, 3);
    s_canvas.printf("[%s]", s_dev_label.c_str());

    draw_dashed_hline(0, 15, 240, COLOR_BORDER_DASH);

    // Tab Body Workspace (Y=18 to Y=112)
    if (s_device_tab == DeviceTab::Actions) {
        render_device_actions();
    } else if (s_device_tab == DeviceTab::Settings) {
        render_device_settings();
    } else {
        render_device_diagnostics();
    }

    // --- Bottom Response Banner (Y=114 to Y=135) ---
    draw_dashed_hline(0, 114, 240, COLOR_BORDER_DASH);

    if (s_remote_mode) {
        s_canvas.setTextColor(COLOR_GREEN, COLOR_BG);
        s_canvas.setCursor(4, 120);
        s_canvas.print("[REMOTE KEY] Active! Press ` Exit");
    } else if (s_text_session.active()) {

        s_canvas.setTextColor(COLOR_AMBER, COLOR_BG);
        s_canvas.setCursor(4, 120);
        s_canvas.printf("%s: %s_", s_text_session.label(), s_text_session.masked_text().c_str());
    } else if (s_waiting_for_response) {
        s_canvas.setTextColor(COLOR_AMBER, COLOR_BG);
        s_canvas.setCursor(4, 120);
        s_canvas.printf("> %s ... %lums", s_pending_op.c_str(),
                         (unsigned long)(millis() - s_request_sent_at));
    } else if (!s_last_response.isEmpty()) {
        s_canvas.setTextColor(s_last_response_color, COLOR_BG);
        s_canvas.setCursor(4, 120);
        s_canvas.printf("%s", s_last_response.c_str());
    } else {
        s_canvas.setTextColor(COLOR_TEXT_MUTED, COLOR_BG);
        s_canvas.setCursor(4, 120);
        s_canvas.print("Ready | Tab:1/2/3  Back:`");
    }
}

void render()
{
    if (!s_canvas_ready) return;
    if (s_page == Page::Scan) {
        render_scan();
    } else {
        render_device();
    }
    s_canvas.pushSprite(0, 0);
}

// ------------------------------------------------------------------ Input Handling

void send_imu_sample(const ecp::cardputer::ImuSample& sample)
{
    if (s_waiting_for_response) {
        s_imu_drop_count++;
        return;
    }
    s_imu_sent_count++;
    JsonDocument doc;
    doc["seq"] = sample.seq;
    doc["ax"] = sample.ax;
    doc["ay"] = sample.ay;
    doc["az"] = sample.az;
    doc["gx"] = sample.gx;
    doc["gy"] = sample.gy;
    doc["gz"] = sample.gz;

    send_command_obj(ecp::OP_INPUT_IMU, doc.as<JsonObjectConst>());
}

void disconnect_peer()
{
    if (s_client && s_client->isConnected()) s_client->disconnect();
    s_command = nullptr;
    s_response_char = nullptr;
    s_link_mtu = 0;
    s_page = Page::Scan;
    s_status = "scanning";
    s_imu_active = false;
    s_remote_mode = false;
    start_scan(true);
}

void trigger_selected_action()
{
    if (s_action_cursor >= NUM_ACTIONS) return;
    const ActionItem& act = s_actions[s_action_cursor];
    if (!action_supported(act)) {
        s_last_response = String("unsupported ") + act.name;
        s_last_response_color = COLOR_RED;
        s_status = "unsupported";
        return;
    }
    if (strcmp(act.op, ecp::OP_UI_MESSAGE) == 0) {
        send_command(ecp::OP_UI_MESSAGE, "\"message\":\"hello from Cardputer\"");
    } else if (strcmp(act.op, ecp::OP_DISPLAY_CLEAR) == 0) {
        send_command(ecp::OP_DISPLAY_CLEAR);
    } else if (strcmp(act.op, ecp::OP_LED_SET) == 0) {
        send_command(ecp::OP_LED_SET, "\"r\":0,\"g\":48,\"b\":16");
    } else if (strcmp(act.op, ecp::OP_INPUT_KEY) == 0) {
        s_remote_mode = !s_remote_mode;
        s_last_response = String("Remote Key Mode: ") + (s_remote_mode ? "ON" : "OFF");
        s_last_response_color = COLOR_CYAN;
    } else if (strcmp(act.op, ecp::OP_INPUT_IMU) == 0) {
        s_imu_active = !s_imu_active;
        s_last_response = String("IMU stream: ") + (s_imu_active ? "ON" : "OFF");
        s_last_response_color = COLOR_CYAN;
    } else if (strcmp(act.op, ecp::OP_DEVICE_REBOOT) == 0) {
        send_command(ecp::OP_DEVICE_REBOOT, "\"confirm\":true");
    } else if (strcmp(act.op, ecp::OP_DEVICE_POWEROFF) == 0) {
        send_command(ecp::OP_DEVICE_POWEROFF, "\"confirm\":true");
    } else {
        send_command(act.op);
    }
}

void trigger_settings_action(char c, bool is_enter)
{
    bool has_wifi = has_capability(ecp::CAP_CONFIG_WIFI);
    bool has_vol = has_capability(ecp::CAP_CONFIG_VOLUME);
    bool has_bright = has_capability(ecp::CAP_CONFIG_BRIGHTNESS);

    int idx = 0;
    if (has_wifi) {
        if (s_settings_cursor == idx) { // SSID
            if (is_enter) s_text_session.start("wifi.ssid", "SSID");
            return;
        }
        idx++;
        if (s_settings_cursor == idx) { // PASS
            if (is_enter) s_text_session.start("wifi.password", "Pass", true);
            return;
        }
        idx++;
        if (s_settings_cursor == idx) { // Apply
            if (is_enter && !s_wifi_ssid_input.isEmpty()) {
                JsonDocument doc;
                doc["ssid"] = s_wifi_ssid_input;
                doc["password"] = s_wifi_pass_input;
                send_command_obj(ecp::OP_CONFIG_WIFI_SET, doc.as<JsonObjectConst>());
            }
            return;
        }
        idx++;
    }

    if (has_vol) {
        if (s_settings_cursor == idx) {
            if (c == 'a' || c == ',') {
                s_current_volume = (s_current_volume >= 10) ? s_current_volume - 10 : 0;
            } else if (c == 'd' || c == '/') {
                s_current_volume = (s_current_volume <= 90) ? s_current_volume + 10 : 100;
            }
            if (is_enter || c == 'a' || c == 'd' || c == ',' || c == '/') {
                JsonDocument doc;
                doc["volume"] = s_current_volume;
                send_command_obj(ecp::OP_CONFIG_VOLUME_SET, doc.as<JsonObjectConst>());
            }
            return;
        }
        idx++;
    }

    if (has_bright) {
        if (s_settings_cursor == idx) {
            if (c == 'a' || c == ',') {
                s_current_brightness = (s_current_brightness >= 10) ? s_current_brightness - 10 : 0;
            } else if (c == 'd' || c == '/') {
                s_current_brightness = (s_current_brightness <= 90) ? s_current_brightness + 10 : 100;
            }
            if (is_enter || c == 'a' || c == 'd' || c == ',' || c == '/') {
                JsonDocument doc;
                doc["brightness"] = s_current_brightness;
                send_command_obj(ecp::OP_CONFIG_BRIGHTNESS_SET, doc.as<JsonObjectConst>());
            }
            return;
        }
        idx++;
    }
}

void handle_device_key(char c, bool is_enter, bool is_backspace)
{
    if (s_text_session.active()) {
        if (s_text_session.handle_key(c, is_enter, is_backspace)) {
            if (s_text_session.session_name() == "wifi.ssid") {
                s_wifi_ssid_input = s_text_session.text();
            } else if (s_text_session.session_name() == "wifi.password") {
                s_wifi_pass_input = s_text_session.text();
            }
            s_text_session.reset();
        }
        return;
    }

    if (c == '`') {
        disconnect_peer();
        return;
    }
    if (c == '1') { s_device_tab = DeviceTab::Actions; return; }
    if (c == '2') { s_device_tab = DeviceTab::Settings; return; }
    if (c == '3') { s_device_tab = DeviceTab::Diagnostics; return; }

    if (s_device_tab == DeviceTab::Actions) {
        if (c == ';' || c == 'w') {
            s_action_cursor = (s_action_cursor == 0) ? NUM_ACTIONS - 1 : s_action_cursor - 1;
        } else if (c == '.' || c == 's') {
            s_action_cursor = (s_action_cursor + 1) % NUM_ACTIONS;
        } else if (is_enter) {
            trigger_selected_action();
        } else {
            // Map physical key to semantic event and publish to node
            ecp::cardputer::KeyEvent ev;
            if (ecp::cardputer::map_cardputer_key(c, is_enter, ev)) {
                send_key_event(ev);
            }
        }
    } else if (s_device_tab == DeviceTab::Settings) {
        if (c == ';' || c == 'w') {
            s_settings_cursor = (s_settings_cursor == 0) ? 4 : s_settings_cursor - 1;
        } else if (c == '.' || c == 's') {
            s_settings_cursor = (s_settings_cursor + 1) % 5;
        } else {
            trigger_settings_action(c, is_enter);
        }
    }
}

void handle_keys()
{
    if (!M5Cardputer.Keyboard.isChange() || !M5Cardputer.Keyboard.isPressed()) return;
    const Keyboard_Class::KeysState& keys = M5Cardputer.Keyboard.keysState();
    
    bool is_enter = keys.enter;
    bool is_backspace = keys.del;

    for (char key : keys.word) {
        if (s_page == Page::Scan) {
            if (key == ';' || key == 'w' || key == 'a') s_cursor = (s_cursor == 0) ? s_node_count - 1 : s_cursor - 1;
            if (key == '.' || key == 's' || key == 'd') s_cursor = (s_cursor + 1) % s_node_count;
            if (key == 'r') start_scan(true);
        } else {
            handle_device_key(key, is_enter, is_backspace);
        }
    }
    if (is_enter && s_page == Page::Scan) {
        connect_selected();
    }
}

}  // namespace

void setup()
{
    auto config = M5.config();
    M5Cardputer.begin(config);
    Serial.begin(115200);

    s_canvas.setColorDepth(16);
    s_canvas_ready = s_canvas.createSprite(240, 135) != nullptr;

    NimBLEDevice::init("ECO-Cardputer");
    NimBLEDevice::setMTU(ecp::MAX_MESSAGE_BYTES + 3);
    NimBLEScan* scan = NimBLEDevice::getScan();
    scan->setScanCallbacks(&s_scan_callbacks, false);
    scan->setActiveScan(true);
    scan->setDuplicateFilter(false);

    start_scan(true);
}

void loop()
{
    M5Cardputer.update();
    handle_keys();

    // Response timeout check to prevent permanent lockup
    if (s_waiting_for_response && (millis() - s_request_sent_at > RESPONSE_TIMEOUT_MS)) {
        s_waiting_for_response = false;
        s_last_response = "ERR TIMEOUT";
        s_last_response_color = COLOR_RED;
        s_status = "timeout";
    }

    if (s_disconnected) {
        s_disconnected = false;
        disconnect_peer();
    }

    // Stream 10 Hz IMU samples if remote node supports it and enabled
    if (s_page == Page::Device && s_imu_active && s_command != nullptr) {
        ecp::cardputer::ImuSample sample;
        if (s_imu_pub.poll(millis(), sample)) {
            send_imu_sample(sample);
        }
    }

    render();
    delay(20);
}
