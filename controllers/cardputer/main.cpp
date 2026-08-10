#include <Arduino.h>
#include <ArduinoJson.h>
#include <M5Cardputer.h>
#include <NimBLEDevice.h>

#include "ecosystem_protocol.h"

// Cardputer console for the Ecosystem BLE protocol.
//
// Two pages.  The scan page lists every ECO node on air and lets the operator
// pick one; the device page shows that node's identity, capabilities and live
// state, and sends the v0.2 commands.  Picking a target matters as soon as
// more than one node is powered: connecting to "whatever the scan saw first"
// makes per-board verification a coin toss.

namespace {

constexpr size_t MAX_NODES = 8;
constexpr uint32_t RESPONSE_TIMEOUT_MS = 3000;

// ---------------------------------------------------------------- rendering
//
// The screen is a fixed grid of text rows.  Each frame declares what every row
// should say; only rows whose text or colour actually changed are pushed to
// the panel.  A state notification every five seconds therefore repaints one
// 8-pixel band instead of the whole display, which is the difference between
// an invisible update and a visible blink.

constexpr int ROW_HEIGHT = 8;
constexpr int COL_WIDTH = 6;
constexpr int MAX_ROWS = 17;
constexpr int MAX_COLS = 48;

struct Line {
    char text[MAX_COLS];
    uint16_t fg;
    uint16_t bg;
};

Line s_want[MAX_ROWS];
Line s_shown[MAX_ROWS];
bool s_shown_valid = false;
int s_rows = 16;
int s_columns = 40;

// One row tall: pushing a band is cheap and never disturbs the rest of the
// screen.  A full-screen canvas would work too but repaints everything.
M5Canvas s_row_canvas(&M5Cardputer.Display);
bool s_canvas_ready = false;

const uint16_t COLOR_TEXT = TFT_WHITE;
const uint16_t COLOR_BG = TFT_BLACK;
const uint16_t COLOR_BAR_FG = TFT_WHITE;
const uint16_t COLOR_BAR_BG = TFT_NAVY;
const uint16_t COLOR_SEL_FG = TFT_BLACK;
const uint16_t COLOR_SEL_BG = TFT_WHITE;
const uint16_t COLOR_DIM = TFT_LIGHTGREY;
const uint16_t COLOR_OK = TFT_GREEN;
const uint16_t COLOR_ERR = TFT_RED;
const uint16_t COLOR_PEND = TFT_YELLOW;

void clear_frame()
{
    for (int row = 0; row < MAX_ROWS; ++row) {
        s_want[row].text[0] = '\0';
        s_want[row].fg = COLOR_TEXT;
        s_want[row].bg = COLOR_BG;
    }
}

void set_line(int row, uint16_t fg, uint16_t bg, const char* format, ...)
{
    if (row < 0 || row >= s_rows) return;
    va_list args;
    va_start(args, format);
    vsnprintf(s_want[row].text, MAX_COLS, format, args);
    va_end(args);
    s_want[row].fg = fg;
    s_want[row].bg = bg;
}

void flush_frame()
{
    for (int row = 0; row < s_rows; ++row) {
        const Line& want = s_want[row];
        if (s_shown_valid) {
            const Line& shown = s_shown[row];
            if (want.fg == shown.fg && want.bg == shown.bg && strcmp(want.text, shown.text) == 0) continue;
        }
        const int y = row * ROW_HEIGHT;
        if (s_canvas_ready) {
            s_row_canvas.fillScreen(want.bg);
            s_row_canvas.setTextColor(want.fg, want.bg);
            s_row_canvas.setCursor(0, 0);
            s_row_canvas.print(want.text);
            s_row_canvas.pushSprite(0, y);
        } else {
            M5Cardputer.Display.fillRect(0, y, M5Cardputer.Display.width(), ROW_HEIGHT, want.bg);
            M5Cardputer.Display.setTextColor(want.fg, want.bg);
            M5Cardputer.Display.setCursor(0, y);
            M5Cardputer.Display.print(want.text);
        }
        s_shown[row] = want;
    }
    s_shown_valid = true;
}

// ------------------------------------------------------------------- state

struct Node {
    char address[18];
    char label[24];
    uint8_t address_type;
    int rssi;
};

// Written by the NimBLE scan task, read by loop().  The critical section is
// short enough to stay off the radio's back.
portMUX_TYPE s_nodes_mux = portMUX_INITIALIZER_UNLOCKED;
Node s_nodes[MAX_NODES];
size_t s_node_count = 0;
volatile bool s_nodes_changed = false;

size_t s_cursor = 0;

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
String s_state_line = "waiting for state";
String s_last_response;
uint16_t s_last_response_color = COLOR_TEXT;
uint16_t s_link_mtu = 0;

String s_pending_op;
uint32_t s_pending_rid = 0;
bool s_waiting_for_response = false;
uint32_t s_request_sent_at = 0;
volatile bool s_disconnected = false;

// "ECO-lcd_085-DB5110" carries the board type between the first and last dash.
// Anything that does not follow the scheme falls back to the raw name.
String short_label(const String& name)
{
    if (!name.startsWith("ECO-")) return name;
    const int tail = name.lastIndexOf('-');
    if (tail <= 3) return name.substring(4);
    return name.substring(4, tail);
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

        // Every advertisement lands here now that duplicate filtering is off,
        // so log discoveries only.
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
    // start(duration, isContinue, restart): duration 0 scans until stopped.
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

// Returns false when the payload could not be parsed at all.  The reason is
// kept: "the JSON stopped early" and "the parser ran out of heap" look
// identical on screen but have nothing to do with each other.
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
        // Print the tail as hex.  Interleaved log output from the NimBLE task
        // makes a raw %s dump look corrupted even when the bytes are fine, and
        // a stray NUL is invisible either way.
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
        // sys.info refreshes what the device page shows about the peer.
        s_dev_id = String(body["id"] | "");
        s_dev_label = String(body["type"] | "");
        set_capabilities(body["capabilities"].as<JsonArrayConst>());
    }
    s_last_response = String(ok ? "ok " : "ERR ") + code;
    if (!body.isNull() && body["message"].is<const char*>()) {
        s_last_response += " ";
        s_last_response += body["message"].as<const char*>();
    }
    s_last_response_color = ok ? COLOR_OK : COLOR_ERR;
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

    // A notification is capped at the link's ATT MTU and cannot be continued,
    // so a long response arrives cut off with no error reported anywhere. The
    // node sets the characteristic value before notifying, though, and a GATT
    // read *can* continue across MTU boundaries, so the whole payload is still
    // retrievable. Reading blocks, so hand the work to loop() rather than
    // doing it inside this callback.
    s_reread_response = true;
}

String format_state(JsonObjectConst body)
{
    if (body.isNull()) return "(empty)";
    String line = String("up ") + (body["uptime_ms"] | 0UL) / 1000 + "s";
    if (body["battery"].is<JsonObjectConst>()) {
        JsonObjectConst battery = body["battery"];
        line += String("  bat ") + (battery["level"] | 0) + "%";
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
    Serial.printf("[ecp] state %s\n", state.c_str());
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
    // Paint the pending state before the blocking write, so the console
    // acknowledges the keypress instead of appearing to ignore it.
    render();

    String request = String("{\"v\":1,\"rid\":") + s_pending_rid + ",\"op\":\"" + op + "\"";
    if (params && params[0] != '\0') {
        request += ",";
        request += params;
    }
    request += "}";
    // NimBLE's C-string overload needs an explicit length; use std::string to
    // preserve the JSON payload instead of writing an empty characteristic.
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

    // Optimistic switch: show the device page for the node we are opening
    // before the connect blocks for a second or two.  The fields fill in as
    // they arrive rather than the whole console freezing on the scan page.
    s_page = Page::Device;
    s_dev_label = target.label;
    s_dev_id = target.address;
    s_dev_caps = "";
    s_state_line = "waiting for state";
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
    Serial.printf("[ecp] mtu=%u info len=%u %s\n", (unsigned)s_link_mtu, (unsigned)device_info.size(),
                  device_info.c_str());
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

    set_line(0, COLOR_BAR_FG, COLOR_BAR_BG, " ECO CONSOLE%*s%u node%s ", s_columns - 20, "", (unsigned)count,
             count == 1 ? "" : "s");
    if (count == 0) {
        set_line(2, COLOR_DIM, COLOR_BG, "  no ECO nodes on air yet");
    }
    for (size_t i = 0; i < count && static_cast<int>(i) < s_rows - 4; ++i) {
        const bool selected = (i == s_cursor);
        set_line(2 + static_cast<int>(i), selected ? COLOR_SEL_FG : COLOR_TEXT,
                 selected ? COLOR_SEL_BG : COLOR_BG, "%c %u %-16s %4d dBm ", selected ? '>' : ' ',
                 (unsigned)(i + 1), snapshot[i].label, snapshot[i].rssi);
    }
    set_line(s_rows - 2, COLOR_DIM, COLOR_BG, " %s", s_status.c_str());
    set_line(s_rows - 1, COLOR_BAR_FG, COLOR_BAR_BG, " ;/. move   ENT open   r rescan ");
}

void render_device()
{
    set_line(0, COLOR_BAR_FG, COLOR_BAR_BG, " %-*s%s ", s_columns - 12, s_dev_label.c_str(), s_dev_id.c_str());

    int row = 2;
    if (s_dev_caps.isEmpty()) {
        set_line(row++, COLOR_DIM, COLOR_BG, " reading capabilities...");
    } else {
        const int width = s_columns - 1;
        for (int start = 0; start < static_cast<int>(s_dev_caps.length()) && row < s_rows - 5; start += width) {
            set_line(row++, COLOR_DIM, COLOR_BG, " %s", s_dev_caps.substring(start, start + width).c_str());
        }
    }

    set_line(s_rows - 6, COLOR_OK, COLOR_BG, " %s", s_state_line.c_str());

    if (s_waiting_for_response) {
        set_line(s_rows - 4, COLOR_PEND, COLOR_BG, " > %s ... %lums", s_pending_op.c_str(),
                 (unsigned long)(millis() - s_request_sent_at));
    } else if (!s_last_response.isEmpty()) {
        set_line(s_rows - 4, s_last_response_color, COLOR_BG, " %s", s_last_response.c_str());
    }

    String footer = s_status;
    if (s_link_mtu) footer += String("   mtu ") + s_link_mtu;
    set_line(s_rows - 2, COLOR_DIM, COLOR_BG, " %s", footer.c_str());
    // Abbreviated labels that always fit within the 40-column Cardputer display.
    // Worst case (display + led): " 1 png 2 inf 3 st 4 msg 5 clr 6 led `bk" = 39 chars.
    // Verified target: lcd_085 (has led.rgb, longest bar). No substring truncation needed.
    String actions = " 1 png 2 inf 3 st";
    if (has_capability(ecp::CAP_DISPLAY)) actions += " 4 msg 5 clr";
    if (has_capability(ecp::CAP_RGB_LED)) actions += " 6 led";
    actions += " `bk";
    set_line(s_rows - 1, COLOR_BAR_FG, COLOR_BAR_BG, "%s", actions.c_str());
}

void render()
{
    clear_frame();
    if (s_page == Page::Scan) {
        render_scan();
    } else {
        render_device();
    }
    flush_frame();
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

void handle_scan_key(char key)
{
    switch (key) {
        case ';': case 'w': move_cursor(-1); break;
        case '.': case 's': move_cursor(1); break;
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
        case '1': send_command(ecp::OP_PING); break;
        case '2': send_command(ecp::OP_INFO); break;
        case '3': send_command(ecp::OP_STATE_GET); break;
        case '4':
            if (has_capability(ecp::CAP_DISPLAY)) {
                send_command(ecp::OP_UI_MESSAGE, "\"message\":\"hello from Cardputer\"");
            }
            break;
        case '5':
            if (has_capability(ecp::CAP_DISPLAY)) send_command(ecp::OP_DISPLAY_CLEAR);
            break;
        case '6':
            if (has_capability(ecp::CAP_RGB_LED)) send_command(ecp::OP_LED_SET, nullptr, "\"r\":0,\"g\":48,\"b\":16");
            break;
        case '`': disconnect_peer(); break;
        default: break;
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
    if (keys.enter && s_page == Page::Scan) connect_selected();
}

}  // namespace

void setup()
{
    auto config = M5.config();
    M5Cardputer.begin(config);
    Serial.begin(115200);
    M5Cardputer.Display.setTextSize(1);
    M5Cardputer.Display.fillScreen(COLOR_BG);
    s_columns = M5Cardputer.Display.width() / COL_WIDTH;
    if (s_columns > MAX_COLS - 1) s_columns = MAX_COLS - 1;
    s_rows = M5Cardputer.Display.height() / ROW_HEIGHT;
    if (s_rows > MAX_ROWS) s_rows = MAX_ROWS;

    s_row_canvas.setColorDepth(8);
    s_canvas_ready = s_row_canvas.createSprite(M5Cardputer.Display.width(), ROW_HEIGHT) != nullptr;
    if (s_canvas_ready) {
        s_row_canvas.setTextSize(1);
    } else {
        Serial.println("[ecp] row canvas alloc failed; drawing direct");
    }

    NimBLEDevice::init("ECO-Cardputer");
    NimBLEDevice::setMTU(ecp::MAX_MESSAGE_BYTES + 3);
    NimBLEScan* scan = NimBLEDevice::getScan();
    scan->setScanCallbacks(&s_scan_callbacks, false);
    scan->setActiveScan(true);
    // With the default duplicate filter a node is reported once and never
    // again, so RSSI freezes at the first sighting and a node that reboots
    // mid-session never re-announces itself.
    scan->setDuplicateFilter(false);
    start_scan(true);
    render();
}

void loop()
{
    M5Cardputer.update();
    handle_keys();

    // G0 keeps working as "open the highlighted node" so the console is usable
    // without the keyboard.
    if (M5Cardputer.BtnA.wasPressed() && s_page == Page::Scan) connect_selected();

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
            // strlen() and size() disagreeing means the payload carries an
            // embedded NUL, which is what turns a complete document into
            // "IncompleteInput" once it goes through a C string.
            Serial.printf("[ecp] reread size=%u strlen=%u\n", (unsigned)full.size(),
                          (unsigned)strlen(full.c_str()));
            if (!apply_response(String(full.data(), full.size()), "reread")) {
                s_waiting_for_response = false;
                s_last_response = String("read ") + (unsigned)full.size() + "B: " + s_parse_error;
                s_last_response_color = COLOR_ERR;
                s_status = String("heap ") + ESP.getFreeHeap();
            }
        }
    }

    if (s_waiting_for_response && millis() - s_request_sent_at >= RESPONSE_TIMEOUT_MS) {
        s_waiting_for_response = false;
        Serial.printf("[ecp] timeout rid=%lu\n", (unsigned long)s_pending_rid);
        s_last_response = String("timeout waiting for ") + s_pending_op;
        s_last_response_color = COLOR_ERR;
        s_status = "timeout";
    }

    s_nodes_changed = false;

    // Rendering is diffed per row, so calling it often costs nothing when
    // nothing changed and keeps the pending-request timer ticking.
    static uint32_t s_last_render = 0;
    if (millis() - s_last_render >= 100) {
        s_last_render = millis();
        render();
    }
    delay(10);
}
