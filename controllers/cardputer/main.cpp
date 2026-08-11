#include <Arduino.h>
#include <ArduinoJson.h>
#include <M5Cardputer.h>
#include <NimBLEDevice.h>

#include "ecosystem_protocol.h"

// Cardputer console for the Ecosystem BLE protocol (Dual-Axis Cyber HUD UI).
//
// Modern, zero-radius, max-pixel efficiency control interface:
// - Scan Page: Top horizontal SVG-style Icon Carousel (X-axis loop) + Below Detail Card with 1px dashed divider.
// - Device Page: Left vertical action sidebar (Y-axis scroll) + Right telemetry workspace with 1px dashed divider.

namespace {

constexpr size_t MAX_NODES = 8;
constexpr uint32_t RESPONSE_TIMEOUT_MS = 3000;

// RGB565 Colors tailored for Cardputer 2.0" TFT
constexpr uint16_t COLOR_BG = 0x0000;           // Black #000000
constexpr uint16_t COLOR_PANEL_BG = 0x0842;     // Dark Navy #050810
constexpr uint16_t COLOR_BORDER_DASH = 0x31a6;  // Dashed divider #334155
constexpr uint16_t COLOR_TEXT_WHITE = 0xffff;   // White #ffffff
constexpr uint16_t COLOR_TEXT_SUB = 0x9513;     // Subtext #94a3b8
constexpr uint16_t COLOR_TEXT_MUTED = 0x634f;   // Muted #64748b
constexpr uint16_t COLOR_CYAN = 0x3dfd;         // Cyan #38bdf8
constexpr uint16_t COLOR_BLUE = 0x2417;         // Blue #2563eb
constexpr uint16_t COLOR_GREEN = 0x368e;        // Emerald Green #34d399
constexpr uint16_t COLOR_AMBER = 0xfde0;        // Amber #fbbf24
constexpr uint16_t COLOR_RED = 0xfbb0;          // Rose Red #f87171

// Full screen sprite canvas (240x135) for 100% flicker-free rendering
M5Canvas s_canvas(&M5Cardputer.Display);
bool s_canvas_ready = false;

// ------------------------------------------------------------------- state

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

size_t s_cursor = 0;          // Scan page node selection cursor
size_t s_action_cursor = 0;   // Device page vertical sidebar action cursor

enum class Page { Scan, Device };
Page s_page = Page::Scan;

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
    {"6", "RGB", ecp::OP_LED_SET}
};
constexpr size_t NUM_ACTIONS = sizeof(s_actions) / sizeof(s_actions[0]);

bool has_capability(const char* capability);

bool action_supported(const ActionItem& act)
{
    if (strcmp(act.op, ecp::OP_UI_MESSAGE) == 0 || strcmp(act.op, ecp::OP_DISPLAY_CLEAR) == 0) {
        return has_capability(ecp::CAP_DISPLAY);
    }
    if (strcmp(act.op, ecp::OP_LED_SET) == 0) {
        return has_capability(ecp::CAP_RGB_LED);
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

// ------------------------------------------------------------------ drawing helpers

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
        s_canvas.fillRect(cx - 15, cy - 13, 30, 26, 0x09ad); // Subtle blue fill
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
        // Chip / Sensor / Generic Node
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

// ------------------------------------------------------------------ scanning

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

        if (is_new) {
            Serial.printf("[ecp] adv %s %s rssi=%d\n", label.c_str(), address.c_str(), advertised->getRSSI());
        }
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

// ------------------------------------------------------------------- client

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

String s_parse_error;

bool apply_response(const String& response, const char* source)
{
    JsonDocument envelope;
    const DeserializationError error = deserializeJson(envelope, response);
    if (error) {
        s_parse_error = error.c_str();
        Serial.printf("[ecp] undecodable %s len=%u mtu=%u err=%s heap=%u\n", source,
                      (unsigned)response.length(), (unsigned)s_link_mtu, error.c_str(),
                      (unsigned)ESP.getFreeHeap());
        const int length = response.length();
        Serial.print("[ecp] tail:");
        for (int i = (length > 24 ? length - 24 : 0); i < length; ++i) {
            Serial.printf(" %02X", (uint8_t)response[i]);
        }
        Serial.println();
        return false;
    }
    s_parse_error = "";
    const uint32_t rid = envelope["rid"] | 0;
    if (!s_waiting_for_response || rid != s_pending_rid) {
        Serial.printf("[ecp] ignoring unexpected rid=%lu\n", (unsigned long)rid);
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
    Serial.printf("[ecp] notify len=%u %s\n", (unsigned)length, response.c_str());

    if (apply_response(response, "notification")) return;
    s_reread_response = true;
}

String format_state(JsonObjectConst body)
{
    if (body.isNull()) return "(empty)";
    String line = String("up ") + (body["uptime_ms"] | 0UL) / 1000 + "s";
    if (body["battery"].is<JsonObjectConst>()) {
        JsonObjectConst battery = body["battery"];
        line += String(" bat ") + (battery["level"] | 0) + "%";
        line += String(" ") + (battery["mv"] | 0) + "mV";
        if (battery["charging"] | false) line += " chg";
    }
    return line;
}

void state_notify(NimBLERemoteCharacteristic*, uint8_t* data, size_t length, bool)
{
    String state;
    state.reserve(length);
    for (size_t i = 0; i < length; ++i) state += static_cast<char>(data[i]);
    JsonDocument document;
    if (deserializeJson(document, state)) return;
    s_state_line = format_state(document["body"].as<JsonObjectConst>());
}

// ------------------------------------------------------------------ commands

void render();

void send_command(const char* op, const char* params = nullptr)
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

    String request = String("{\"v\":1,\"rid\":") + s_pending_rid + ",\"op\":\"" + op + "\"";
    if (params && params[0] != '\0') {
        request += ",";
        request += params;
    }
    request += "}";
    s_command->writeValue(std::string(request.c_str()), true);
}

void disconnect_peer()
{
    if (s_client && s_client->isConnected()) s_client->disconnect();
    s_command = nullptr;
    s_response_char = nullptr;
    s_link_mtu = 0;
    s_page = Page::Scan;
    s_status = "scanning";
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
    s_action_cursor = 0;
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
}

// ------------------------------------------------------------------- pages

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

    // --- Top Horizontal Icon Carousel (Y=0 to Y=34) ---
    constexpr int CAROUSEL_CY = 17;
    int centers[3] = {40, 120, 200};

    for (int offset = -1; offset <= 1; ++offset) {
        int idx = (static_cast<int>(s_cursor) + offset + static_cast<int>(count)) % static_cast<int>(count);
        bool is_active = (offset == 0);
        uint16_t icon_color = is_active ? COLOR_CYAN : COLOR_TEXT_MUTED;
        draw_device_icon(centers[offset + 1], CAROUSEL_CY, snapshot[idx].label, icon_color, is_active);
    }

    // 1px Dashed Horizontal Line Divider at Y=35
    draw_dashed_hline(0, 35, 240, COLOR_BORDER_DASH);

    // --- Detail Card Below (Y=38 to Y=134) ---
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
    s_canvas.print("PRESS ENTER ");
    s_canvas.setTextColor(COLOR_TEXT_SUB, COLOR_BG);
    s_canvas.print("CONNECT | ");
    s_canvas.setTextColor(COLOR_TEXT_WHITE, COLOR_BG);
    s_canvas.print("A/D ROTATE");
}

void render_fallback_scan()
{
    size_t count;
    Node snapshot[MAX_NODES];
    portENTER_CRITICAL(&s_nodes_mux);
    count = s_node_count;
    for (size_t i = 0; i < count; ++i) snapshot[i] = s_nodes[i];
    portEXIT_CRITICAL(&s_nodes_mux);

    M5Cardputer.Display.fillScreen(COLOR_BG);
    M5Cardputer.Display.setTextSize(1);
    M5Cardputer.Display.setTextColor(COLOR_TEXT_WHITE, COLOR_BG);
    M5Cardputer.Display.setCursor(0, 0);
    M5Cardputer.Display.printf("ECO CONSOLE %u node%s\n", (unsigned)count, count == 1 ? "" : "s");

    if (count == 0) {
        M5Cardputer.Display.setTextColor(COLOR_TEXT_SUB, COLOR_BG);
        M5Cardputer.Display.setCursor(0, 24);
        M5Cardputer.Display.print("Scanning BLE ECO Nodes...");
        return;
    }

    if (s_cursor >= count) s_cursor = 0;
    const size_t rows = count < MAX_NODES ? count : MAX_NODES;
    for (size_t i = 0; i < rows; ++i) {
        const bool selected = (i == s_cursor);
        M5Cardputer.Display.setTextColor(selected ? COLOR_BG : COLOR_TEXT_SUB,
                                         selected ? COLOR_TEXT_WHITE : COLOR_BG);
        M5Cardputer.Display.setCursor(0, 16 + static_cast<int>(i) * 10);
        M5Cardputer.Display.printf("%c %u %-16s %4d", selected ? '>' : ' ', (unsigned)(i + 1),
                                   snapshot[i].label, snapshot[i].rssi);
    }

    M5Cardputer.Display.setTextColor(COLOR_CYAN, COLOR_BG);
    M5Cardputer.Display.setCursor(0, 124);
    M5Cardputer.Display.print("ENT open  A/D move  r rescan");
}

void render_fallback_device()
{
    M5Cardputer.Display.fillScreen(COLOR_BG);
    M5Cardputer.Display.setTextSize(1);
    M5Cardputer.Display.setTextColor(COLOR_TEXT_WHITE, COLOR_BG);
    M5Cardputer.Display.setCursor(0, 0);
    M5Cardputer.Display.printf("%s\n", s_dev_label.c_str());

    M5Cardputer.Display.setTextColor(COLOR_TEXT_SUB, COLOR_BG);
    M5Cardputer.Display.setCursor(0, 12);
    M5Cardputer.Display.printf("%s\n", s_state_line.c_str());
    M5Cardputer.Display.setCursor(0, 24);
    M5Cardputer.Display.printf("Caps: %s\n", s_dev_caps.isEmpty() ? "reading..." : s_dev_caps.c_str());

    for (size_t i = 0; i < NUM_ACTIONS; ++i) {
        const ActionItem& act = s_actions[i];
        const bool selected = (i == s_action_cursor);
        const bool supported = action_supported(act);
        M5Cardputer.Display.setTextColor(selected ? COLOR_BG : (supported ? COLOR_TEXT_SUB : COLOR_BORDER_DASH),
                                         selected ? (supported ? COLOR_CYAN : COLOR_RED) : COLOR_BG);
        M5Cardputer.Display.setCursor(0, 42 + static_cast<int>(i) * 10);
        M5Cardputer.Display.printf("%c%s %s", selected ? '>' : ' ', act.key_label, act.name);
    }

    M5Cardputer.Display.setTextColor(s_waiting_for_response ? COLOR_AMBER : s_last_response_color, COLOR_BG);
    M5Cardputer.Display.setCursor(0, 124);
    if (s_waiting_for_response) {
        M5Cardputer.Display.printf("> %s ... %lums", s_pending_op.c_str(),
                                   (unsigned long)(millis() - s_request_sent_at));
    } else if (!s_last_response.isEmpty()) {
        M5Cardputer.Display.print(s_last_response);
    } else {
        M5Cardputer.Display.print("Ready  ` back");
    }
}

void render_device()
{
    s_canvas.fillScreen(COLOR_BG);

    // --- Left Vertical Action Sidebar (X=0 to X=58) ---
    constexpr int ITEM_H = 19;
    constexpr int START_Y = 6;

    for (size_t i = 0; i < NUM_ACTIONS; ++i) {
        int y = START_Y + i * ITEM_H;
        bool is_active = (i == s_action_cursor);
        bool is_supported = action_supported(s_actions[i]);

        if (is_active) {
            s_canvas.drawRect(2, y, 54, ITEM_H - 2, is_supported ? COLOR_BLUE : COLOR_RED);
            s_canvas.fillRect(3, y + 1, 52, ITEM_H - 4, is_supported ? 0x1275 : 0x1800);
            s_canvas.setTextColor(is_supported ? COLOR_TEXT_WHITE : COLOR_TEXT_SUB, is_supported ? 0x1275 : 0x1800);
        } else {
            s_canvas.setTextColor(is_supported ? COLOR_TEXT_MUTED : COLOR_BORDER_DASH, COLOR_BG);
        }

        s_canvas.setTextSize(1);
        s_canvas.setCursor(6, y + 4);
        s_canvas.printf("%s", s_actions[i].name);

        s_canvas.setTextColor(is_active && is_supported ? COLOR_CYAN : COLOR_BORDER_DASH,
                              is_active ? (is_supported ? 0x1275 : 0x1800) : COLOR_BG);
        s_canvas.setCursor(44, y + 4);
        s_canvas.printf("%s", s_actions[i].key_label);
    }

    // 1px Dashed Vertical Line Divider at X=59
    draw_dashed_vline(59, 0, 135, COLOR_BORDER_DASH);

    // --- Right Workspace Panel (X=62 to X=239) ---
    s_canvas.setTextSize(1);
    s_canvas.setTextColor(COLOR_TEXT_WHITE, COLOR_BG);
    s_canvas.setCursor(64, 4);
    s_canvas.printf("%s", s_dev_label.c_str());

    draw_dashed_hline(60, 16, 180, COLOR_BORDER_DASH);

    s_canvas.setTextColor(COLOR_TEXT_SUB, COLOR_BG);
    s_canvas.setCursor(64, 22);
    s_canvas.printf("%s", s_state_line.c_str());

    s_canvas.setCursor(64, 38);
    s_canvas.printf("Caps: %s", s_dev_caps.isEmpty() ? "reading..." : s_dev_caps.c_str());

    if (s_link_mtu > 0) {
        s_canvas.setCursor(64, 54);
        s_canvas.printf("Link MTU: %uB", (unsigned)s_link_mtu);
    }

    // --- Bottom Response Toast Banner (Y=116 to Y=134) ---
    draw_dashed_hline(60, 114, 180, COLOR_BORDER_DASH);

    if (s_waiting_for_response) {
        s_canvas.setTextColor(COLOR_AMBER, COLOR_BG);
        s_canvas.setCursor(64, 120);
        s_canvas.printf("> %s ... %lums", s_pending_op.c_str(),
                         (unsigned long)(millis() - s_request_sent_at));
    } else if (!s_last_response.isEmpty()) {
        s_canvas.setTextColor(s_last_response_color, COLOR_BG);
        s_canvas.setCursor(64, 120);
        s_canvas.printf("%s", s_last_response.c_str());
    } else {
        s_canvas.setTextColor(COLOR_TEXT_MUTED, COLOR_BG);
        s_canvas.setCursor(64, 120);
        s_canvas.print("Ready | PRESS ` ESC");
    }
}

void render()
{
    if (!s_canvas_ready) {
        if (s_page == Page::Scan) {
            render_fallback_scan();
        } else {
            render_fallback_device();
        }
        return;
    }

    if (s_page == Page::Scan) {
        render_scan();
    } else {
        render_device();
    }
    s_canvas.pushSprite(0, 0);
}

// -------------------------------------------------------------------- input

void move_cursor(int delta)
{
    portENTER_CRITICAL(&s_nodes_mux);
    const size_t count = s_node_count;
    portEXIT_CRITICAL(&s_nodes_mux);
    if (count == 0) return;
    if (delta < 0) {
        s_cursor = (s_cursor == 0) ? count - 1 : s_cursor - 1;
    } else {
        s_cursor = (s_cursor + 1) % count;
    }
}

void move_action_cursor(int delta)
{
    if (delta < 0) {
        s_action_cursor = (s_action_cursor == 0) ? NUM_ACTIONS - 1 : s_action_cursor - 1;
    } else {
        s_action_cursor = (s_action_cursor + 1) % NUM_ACTIONS;
    }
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
    } else {
        send_command(act.op);
    }
}

void handle_scan_key(char key)
{
    switch (key) {
        case ';': case 'w': case 'a': move_cursor(-1); break;
        case '.': case 's': case 'd': move_cursor(1); break;
        case 'r': s_status = "rescanning"; start_scan(true); break;
        default:
            if (key >= '1' && key <= '8') {
                const size_t index = static_cast<size_t>(key - '1');
                portENTER_CRITICAL(&s_nodes_mux);
                const bool valid = index < s_node_count;
                portEXIT_CRITICAL(&s_nodes_mux);
                if (valid) { s_cursor = index; connect_selected(); }
            }
            break;
    }
}

void handle_device_key(char key)
{
    switch (key) {
        case ';': case 'w': move_action_cursor(-1); break;
        case '.': case 's': move_action_cursor(1); break;
        case '`': disconnect_peer(); break;
        default:
            if (key >= '1' && key <= '6') {
                const size_t index = static_cast<size_t>(key - '1');
                if (index < NUM_ACTIONS) {
                    s_action_cursor = index;
                    trigger_selected_action();
                }
            }
            break;
    }
}

void handle_keys()
{
    if (!M5Cardputer.Keyboard.isChange() || !M5Cardputer.Keyboard.isPressed()) return;
    const Keyboard_Class::KeysState& keys = M5Cardputer.Keyboard.keysState();
    for (char key : keys.word) {
        if (s_page == Page::Scan) {
            handle_scan_key(key);
        } else {
            handle_device_key(key);
        }
    }
    if (keys.enter) {
        if (s_page == Page::Scan) {
            connect_selected();
        } else {
            trigger_selected_action();
        }
    }
}

}  // namespace

void setup()
{
    auto config = M5.config();
    M5Cardputer.begin(config);
    Serial.begin(115200);

    // Initialize 240x135 full screen canvas sprite with 16-bit RGB565 depth
    s_canvas.setColorDepth(16);
    s_canvas_ready = s_canvas.createSprite(240, 135) != nullptr;
    if (s_canvas_ready) {
        s_canvas.setTextSize(1);
    } else {
        Serial.println("[ecp] full canvas alloc failed!");
    }

    NimBLEDevice::init("ECO-Cardputer");
    NimBLEDevice::setMTU(ecp::MAX_MESSAGE_BYTES + 3);
    NimBLEScan* scan = NimBLEDevice::getScan();
    scan->setScanCallbacks(&s_scan_callbacks, false);
    scan->setActiveScan(true);
    scan->setDuplicateFilter(false);
    start_scan(true);
    render();
}

void loop()
{
    M5Cardputer.update();
    handle_keys();

    if (M5Cardputer.BtnA.wasPressed()) {
        if (s_page == Page::Scan) {
            connect_selected();
        } else {
            trigger_selected_action();
        }
    }

    if (s_disconnected) {
        s_disconnected = false;
        s_waiting_for_response = false;
        s_reread_response = false;
        s_command = nullptr;
        s_response_char = nullptr;
        s_link_mtu = 0;
        s_page = Page::Scan;
        s_status = "peer disconnected";
        start_scan(true);
    }

    if (s_reread_response) {
        s_reread_response = false;
        if (s_response_char) {
            const std::string full = s_response_char->readValue();
            if (!apply_response(String(full.data(), full.size()), "reread")) {
                s_waiting_for_response = false;
                s_last_response = String("read ") + (unsigned)full.size() + "B: " + s_parse_error;
                s_last_response_color = COLOR_RED;
                s_status = String("heap ") + ESP.getFreeHeap();
            }
        }
    }

    if (s_waiting_for_response && millis() - s_request_sent_at >= RESPONSE_TIMEOUT_MS) {
        s_waiting_for_response = false;
        s_last_response = String("timeout ") + s_pending_op;
        s_last_response_color = COLOR_RED;
        s_status = "timeout";
    }

    s_nodes_changed = false;

    static uint32_t s_last_render = 0;
    if (millis() - s_last_render >= 50) {
        s_last_render = millis();
        render();
    }
    delay(10);
}
