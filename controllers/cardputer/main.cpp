#include <Arduino.h>
#include <ArduinoJson.h>
#include <M5Cardputer.h>
#include <NimBLEDevice.h>

#include "ecosystem_protocol.h"
#include "keyboard_publisher.h"
#include "imu_publisher.h"
#include "text_entry.h"

// Cardputer Pure Input Controller v0.20.0 (2-Layer Cyber HUD)
namespace {

constexpr size_t MAX_NODES = 8;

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

// Data Models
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

enum class Page { Scan, ConnectedPassThrough };
Page s_page = Page::Scan;

NimBLEClient* s_client = nullptr;
NimBLERemoteCharacteristic* s_command = nullptr;
NimBLERemoteCharacteristic* s_state = nullptr;

// Text session: opened when the connected peer's STATE notify carries a
// text_prompt (e.g. WiFi SSID/password field focused); see text_entry.h.
ecp::cardputer::TextEntrySession s_text_session;

String s_status = "scanning";
String s_dev_label;
String s_dev_id;
String s_dev_caps;
uint16_t s_link_mtu = 0;

uint32_t s_pending_rid = 0;
volatile bool s_disconnected = false;

// Input Modules
ecp::cardputer::ImuPublisher s_imu_pub;
bool s_imu_active = false;
uint32_t s_imu_sent_count = 0;
uint32_t s_imu_drop_count = 0;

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

String short_label(const String& name)
{
    if (!name.startsWith("ECO-")) return name;
    const int tail = name.lastIndexOf('-');
    if (tail <= 3) return name.substring(4);
    return name.substring(4, tail);
}

// Drawing Helpers
void draw_dashed_hline(int x, int y, int w, uint16_t color)
{
    if (!s_canvas_ready) return;
    for (int i = x; i < x + w; i += 4) {
        int len = (i + 2 <= x + w) ? 2 : (x + w - i);
        s_canvas.drawFastHLine(i, y, len, color);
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

// BLE Scanner & Callbacks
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
        if (slot == MAX_NODES && s_node_count < MAX_NODES) {
            slot = s_node_count++;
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

void render();

void send_command_obj(const char* op, JsonObjectConst extra_params = JsonObjectConst())
{
    if (!s_command) return;
    s_pending_rid++;
    if (s_pending_rid == 0) s_pending_rid++;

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
    if (!s_command->writeValue(std::string(request.c_str()), false)) {
        s_imu_drop_count++;
        Serial.println("Warning: failed to write command");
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

void send_text_event(const String& session, const String& text, bool final)
{
    Serial.printf("[cardputer] TX input.text session=%s len=%u final=%u\n",
                  session.c_str(), (unsigned)text.length(), final ? 1U : 0U);
    JsonDocument doc;
    doc["session"] = session;
    doc["text"] = text;
    doc["final"] = final;
    send_command_obj(ecp::OP_INPUT_TEXT, doc.as<JsonObjectConst>());
}

void send_imu_sample(const ecp::cardputer::ImuSample& sample)
{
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
    s_state = nullptr;
    s_text_session.reset();
    s_link_mtu = 0;
    s_page = Page::Scan;
    s_status = "scanning";
    s_imu_active = false;
    start_scan(true);
}

// STATE notify: opens/refreshes the local text session when the peer's
// body.text_prompt names a session; clears it when the prompt disappears
// (peer navigated away from the text field).
void on_state_notify(NimBLERemoteCharacteristic*, uint8_t* data, size_t length, bool)
{
    JsonDocument doc;
    DeserializationError err = deserializeJson(doc, data, length);
    if (err) {
        Serial.printf("[cardputer] STATE deserialize failed len=%u err=%s\n",
                      (unsigned)length, err.c_str());
        return;
    }

    JsonObjectConst prompt = doc["body"]["text_prompt"];
    if (prompt.isNull()) {
        Serial.printf("[cardputer] STATE text_prompt cleared len=%u\n", (unsigned)length);
        if (s_text_session.active()) s_text_session.reset();
        return;
    }

    const char* session = prompt["session"] | "";
    Serial.printf("[cardputer] STATE text_prompt session=%s label=%s password=%u len=%u\n",
                  session, prompt["label"] | "", (prompt["password"] | false) ? 1U : 0U,
                  (unsigned)length);
    if (session[0] == '\0') return;
    if (s_text_session.active() && s_text_session.session_name() == session) return;

    const char* label = prompt["label"] | session;
    const bool is_password = prompt["password"] | false;
    const bool submit_on_enter = prompt["submit_on_enter"] | true;
    s_text_session.start(session, label, is_password, submit_on_enter);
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

    s_dev_label = target.label;
    s_dev_id = target.address;
    s_dev_caps = "";
    s_link_mtu = 0;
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

    s_command = command;
    s_state = state;
    if (s_state->canNotify()) {
        const bool subscribed = s_state->subscribe(true, on_state_notify);
        Serial.printf("[cardputer] STATE subscribe %s mtu=%u\n",
                      subscribed ? "ok" : "failed", (unsigned)s_link_mtu);
    } else {
        Serial.println("[cardputer] STATE characteristic cannot notify");
    }
    s_page = Page::ConnectedPassThrough;
    s_status = "connected";
    s_imu_pub.begin();
}

// UI Rendering (Pure 2-Layer Controller Architecture)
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

void render_pass_through()
{
    s_canvas.fillScreen(COLOR_BG);

    // Top Bar (Target Label & MTU)
    s_canvas.setTextSize(1);
    s_canvas.setTextColor(COLOR_CYAN, COLOR_BG);
    s_canvas.setCursor(4, 3);
    s_canvas.printf("[%s]", s_dev_label.c_str());

    s_canvas.setTextColor(COLOR_GREEN, COLOR_BG);
    s_canvas.setCursor(140, 3);
    s_canvas.printf("MTU:%uB CONNECTED", (unsigned)s_link_mtu);

    draw_dashed_hline(0, 15, 240, COLOR_BORDER_DASH);

    if (s_text_session.active()) {
        s_canvas.setTextColor(COLOR_AMBER, COLOR_BG);
        s_canvas.setCursor(4, 24);
        s_canvas.printf("* TEXT: %s", s_text_session.label());
        s_canvas.setTextColor(COLOR_TEXT_WHITE, COLOR_BG);
        s_canvas.setCursor(4, 42);
        s_canvas.printf("> %s", s_text_session.masked_text().c_str());
        s_canvas.setTextColor(COLOR_TEXT_SUB, COLOR_BG);
        s_canvas.setCursor(4, 58);
        s_canvas.print("ENTER confirm | ESC cancel field");
        draw_dashed_hline(0, 114, 240, COLOR_BORDER_DASH);
        s_canvas.setTextColor(COLOR_RED, COLOR_BG);
        s_canvas.setCursor(4, 120);
        s_canvas.print("` DISCONNECT");
        return;
    }

    // Pass-through Status Body
    s_canvas.setTextColor(COLOR_GREEN, COLOR_BG);
    s_canvas.setCursor(4, 24);
    s_canvas.print("* INPUT PASS-THROUGH ACTIVE");

    s_canvas.setTextColor(COLOR_TEXT_WHITE, COLOR_BG);
    s_canvas.setCursor(4, 42);
    s_canvas.print("Key Forward: Forwarding all keys");

    s_canvas.setTextColor(s_imu_active ? COLOR_CYAN : COLOR_TEXT_MUTED, COLOR_BG);
    s_canvas.setCursor(4, 58);
    s_canvas.printf("IMU Stream : %s (Press TAB)", s_imu_active ? "10Hz STREAMING" : "OFF");

    s_canvas.setTextColor(COLOR_TEXT_SUB, COLOR_BG);
    s_canvas.setCursor(4, 74);
    s_canvas.printf("Caps Reported: %s", s_dev_caps.isEmpty() ? "KEY" : s_dev_caps.c_str());

    s_canvas.setTextColor(s_imu_drop_count > 0 ? COLOR_RED : COLOR_TEXT_MUTED, COLOR_BG);
    s_canvas.setCursor(4, 90);
    s_canvas.printf("TX Drops: %lu", (unsigned long)s_imu_drop_count);

    // Bottom Banner
    draw_dashed_hline(0, 114, 240, COLOR_BORDER_DASH);
    s_canvas.setTextColor(COLOR_RED, COLOR_BG);
    s_canvas.setCursor(4, 120);
    s_canvas.print("FN+` DISCONNECT");
    s_canvas.setTextColor(COLOR_TEXT_SUB, COLOR_BG);
    s_canvas.print(" | ` BACK");
}

void render()
{
    if (!s_canvas_ready) return;
    if (s_page == Page::Scan) {
        render_scan();
    } else {
        render_pass_through();
    }
    s_canvas.pushSprite(0, 0);
}

// Input Handling
void handle_device_key(char c, bool is_enter, bool is_backspace, bool is_fn)
{
    // fn+backtick is a universal, deliberate disconnect gesture: it works even
    // mid text-entry, so there is always a way off the connection.
    if (is_fn && c == '`') {
        disconnect_peer();
        return;
    }

    // While a text session is open (peer's STATE reported a text_prompt), all
    // printable keys are typed into the field instead of being forwarded as
    // navigation. Plain backtick cancels the field locally; Enter confirms
    // (unless the session disabled that) and sends the final input.text.
    // Nothing is sent on every keystroke's semantic meaning beyond the
    // running text itself.
    if (s_text_session.active()) {
        const bool confirmed = s_text_session.handle_key(c, is_enter, is_backspace);
        if (!s_text_session.active()) {
            // Cancelled via backtick inside handle_key: the local session is
            // gone, but the peer's UI is still showing the field (it only
            // learns to navigate away on its own "back" handling). Forward
            // one explicit back event so the peer actually leaves the field
            // instead of silently reopening the same session next STATE tick.
            ecp::cardputer::KeyEvent ev;
            if (ecp::cardputer::map_cardputer_key(c, is_enter, ev)) send_key_event(ev);
            return;
        }
        if (confirmed) {
            send_text_event(s_text_session.session_name(), s_text_session.text(), true);
            s_text_session.reset();
        } else {
            send_text_event(s_text_session.session_name(), s_text_session.text(), false);
        }
        return;
    }

    if (c == '\t') { // TAB key toggles IMU stream
        s_imu_active = !s_imu_active;
        return;
    }

    // Outside a text session, backspace has no directional/char mapping of
    // its own -- forward it as an explicit "backspace" key so a peer running
    // its own char-fallback text entry (no session established yet) can
    // still delete what it just received via input.key char events.
    if (is_backspace) {
        ecp::cardputer::KeyEvent ev;
        ev.key = "backspace";
        ev.event = "press";
        ev.char_val = '\0';
        send_key_event(ev);
        return;
    }

    // Forward key press directly as semantic input.key payload. Plain
    // backtick maps to "back" here.
    ecp::cardputer::KeyEvent ev;
    if (ecp::cardputer::map_cardputer_key(c, is_enter, ev)) {
        send_key_event(ev);
    }
}

void handle_keys()
{
    if (!M5Cardputer.Keyboard.isChange() || !M5Cardputer.Keyboard.isPressed()) return;
    const Keyboard_Class::KeysState& keys = M5Cardputer.Keyboard.keysState();

    bool is_enter = keys.enter;
    bool is_backspace = keys.del;
    bool is_fn = keys.fn;

    if (is_backspace && s_page != Page::Scan) {
        // DEL is a separate physical key from `word`; dispatch it on its own so
        // it is handled even when pressed alone (word would otherwise be empty).
        handle_device_key('\0', false, true, is_fn);
    }

    for (char key : keys.word) {
        if (s_page == Page::Scan) {
            if (key == ';' || key == 'w' || key == 'a') s_cursor = (s_cursor == 0) ? s_node_count - 1 : s_cursor - 1;
            if (key == '.' || key == 's' || key == 'd') s_cursor = (s_cursor + 1) % s_node_count;
            if (key == 'r') start_scan(true);
        } else {
            handle_device_key(key, false, false, is_fn);
        }
    }
    if (is_enter && s_page == Page::Scan) {
        connect_selected();
    } else if (is_enter && s_page == Page::ConnectedPassThrough) {
        handle_device_key('\0', true, false, is_fn);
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

    if (s_disconnected) {
        s_disconnected = false;
        disconnect_peer();
    }

    // Stream 10 Hz IMU samples if enabled
    if (s_page == Page::ConnectedPassThrough && s_imu_active && s_command != nullptr) {
        ecp::cardputer::ImuSample sample;
        if (s_imu_pub.poll(millis(), sample)) {
            send_imu_sample(sample);
        }
    }

    render();
    delay(20);
}
