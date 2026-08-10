#include "ecosystem_ble.h"

#include <Arduino.h>
#include <ArduinoJson.h>
#include <NimBLEDevice.h>

#include "bsp.h"
#include "ecosystem_protocol.h"

#if BSP_HAS_BATTERY
uint32_t bsp_battery_mv(void);
int bsp_battery_level(void);
bool bsp_charge_raw(void);
#endif

namespace {
NimBLECharacteristic* s_response = nullptr;
NimBLECharacteristic* s_state = nullptr;
uint32_t s_last_state_notify = 0;

String device_id()
{
    const uint64_t mac = ESP.getEfuseMac();
    char id[20];
    snprintf(id, sizeof(id), "s3-%06llX", (unsigned long long)(mac & 0xFFFFFFULL));
    return String(id);
}

String device_name() { return String("ECO-") + BSP_BOARD_ID + "-" + device_id().substring(3); }

void add_capabilities(JsonArray caps)
{
#if BSP_HAS_DISPLAY
    caps.add(ecp::CAP_DISPLAY);
#endif
#if BSP_HAS_TOUCH
    caps.add(ecp::CAP_TOUCH);
#endif
#if BSP_HAS_AUDIO_OUT
    caps.add(ecp::CAP_AUDIO_OUT);
#endif
#if BSP_HAS_AUDIO_IN
    caps.add(ecp::CAP_AUDIO_IN);
#endif
#if BSP_HAS_RGB_LED
    caps.add(ecp::CAP_RGB_LED);
#endif
#if BSP_HAS_SDCARD
    caps.add(ecp::CAP_SDCARD);
#endif
#if BSP_HAS_BATTERY
    caps.add(ecp::CAP_BATTERY);
#endif
#if BSP_HAS_IMU
    caps.add(ecp::CAP_IMU);
#endif
#if BSP_HAS_WIFI
    caps.add(ecp::CAP_WIFI);
#endif
}

void fill_device_info(JsonObject info)
{
    info["v"] = ecp::PROTOCOL_VERSION;
    info["id"] = device_id();
    info["type"] = BSP_BOARD_ID;
    info["name"] = device_name();
    info["firmware"] = bsp_version_string();
    add_capabilities(info["capabilities"].to<JsonArray>());
}

String info_payload()
{
    JsonDocument doc;
    fill_device_info(doc.to<JsonObject>());
    String payload;
    serializeJson(doc, payload);
    return payload;
}

void fill_state(JsonObject state)
{
    state["uptime_ms"] = millis();
#if BSP_HAS_BATTERY
    JsonObject battery = state["battery"].to<JsonObject>();
    battery["mv"] = bsp_battery_mv();
    battery["level"] = bsp_battery_level();
    battery["charging"] = bsp_charge_raw();
#endif
}

String state_payload()
{
    JsonDocument doc;
    fill_state(doc.to<JsonObject>());
    String payload;
    serializeJson(doc, payload);
    return payload;
}

String state_notify_payload()
{
    JsonDocument doc;
    doc["v"] = ecp::PROTOCOL_VERSION;
    doc["rid"] = 0;
    doc["ok"] = true;
    doc["code"] = "STATE";
    fill_state(doc["body"].to<JsonObject>());
    String payload;
    serializeJson(doc, payload);
    return payload;
}

bool publish_state()
{
    if (!s_state) return false;
    const String payload = state_notify_payload();
    s_state->setValue(payload.c_str());
    const bool sent = s_state->notify();
    Serial.printf("[ecp] state notify sent=%d %s\n", sent ? 1 : 0, payload.c_str());
    return sent;
}

void notify_response(uint32_t rid, bool ok, const char* code, const char* message)
{
    JsonDocument doc;
    doc["v"] = ecp::PROTOCOL_VERSION;
    doc["rid"] = rid;
    doc["ok"] = ok;
    doc["code"] = code;
    doc["body"]["message"] = message;
    String payload;
    serializeJson(doc, payload);
    s_response->setValue(payload.c_str());
    s_response->notify();
    Serial.printf("[ecp] response rid=%lu code=%s\n", (unsigned long)rid, code);
}

void notify_info(uint32_t rid)
{
    JsonDocument doc;
    doc["v"] = ecp::PROTOCOL_VERSION;
    doc["rid"] = rid;
    doc["ok"] = true;
    doc["code"] = ecp::CODE_OK;
    fill_device_info(doc["body"].to<JsonObject>());
    String payload;
    serializeJson(doc, payload);
    s_response->setValue(payload.c_str());
    s_response->notify();
    Serial.printf("[ecp] response rid=%lu code=%s\n", (unsigned long)rid, ecp::CODE_OK);
}

void notify_state_response(uint32_t rid)
{
    // A state request also emits the snapshot on the state channel. This
    // makes the read/notify contract deterministic even while a board app is
    // busy in a long-running hardware test page.
    publish_state();
    JsonDocument doc;
    doc["v"] = ecp::PROTOCOL_VERSION;
    doc["rid"] = rid;
    doc["ok"] = true;
    doc["code"] = ecp::CODE_OK;
    fill_state(doc["body"].to<JsonObject>());
    String payload;
    serializeJson(doc, payload);
    s_response->setValue(payload.c_str());
    s_response->notify();
    Serial.printf("[ecp] response rid=%lu code=%s\n", (unsigned long)rid, ecp::CODE_OK);
}

using CommandHandler = void (*)(uint32_t);
void handle_ping(uint32_t rid) { notify_response(rid, true, ecp::CODE_OK, "pong"); }
void handle_info(uint32_t rid) { notify_info(rid); }
void handle_state_get(uint32_t rid) { notify_state_response(rid); }

struct CommandEntry { const char* op; CommandHandler handler; };
const CommandEntry COMMANDS[] = {
    {ecp::OP_PING, handle_ping},
    {ecp::OP_INFO, handle_info},
    {ecp::OP_STATE_GET, handle_state_get},
};

CommandHandler find_command(const char* op)
{
    for (const CommandEntry& command : COMMANDS) {
        if (strcmp(op, command.op) == 0) return command.handler;
    }
    return nullptr;
}

class CommandCallbacks final : public NimBLECharacteristicCallbacks {
    void onWrite(NimBLECharacteristic* characteristic, NimBLEConnInfo&) override
    {
        const std::string raw = characteristic->getValue();
        if (raw.empty() || raw.size() > ecp::MAX_MESSAGE_BYTES) {
            notify_response(0, false, ecp::CODE_BAD_REQUEST, "message size");
            return;
        }
        JsonDocument request;
        if (deserializeJson(request, raw)) {
            notify_response(0, false, ecp::CODE_BAD_REQUEST, "invalid json");
            return;
        }
        const uint32_t rid = request["rid"] | 0;
        const uint8_t version = request["v"] | 0;
        const char* op = request["op"] | "";
        if (version != ecp::PROTOCOL_VERSION || rid == 0 || op[0] == '\0') {
            notify_response(rid, false, ecp::CODE_BAD_REQUEST, "v, rid and op required");
        } else if (CommandHandler handler = find_command(op)) {
            handler(rid);
        } else {
            notify_response(rid, false, ecp::CODE_UNKNOWN_COMMAND, op);
        }
    }
};

CommandCallbacks s_command_callbacks;

class ServerCallbacks final : public NimBLEServerCallbacks {
    void onDisconnect(NimBLEServer*, NimBLEConnInfo&, int reason) override
    {
        // A central may leave at any time (including after a timeout).  NimBLE
        // does not resume advertising for us, so without this the node becomes
        // undiscoverable until the next reboot.
        NimBLEDevice::getAdvertising()->start();
        Serial.printf("[ecp] disconnected reason=%d; advertising restarted\n", reason);
    }
};

ServerCallbacks s_server_callbacks;
}  // namespace

void ecp_ble_begin(void)
{
#if defined(ECP_BLE_DISABLED) && ECP_BLE_DISABLED
    Serial.println("[ecp] BLE disabled by build flag");
    return;
#else
    const String name = device_name();
    NimBLEDevice::init(name.c_str());
    NimBLEDevice::setMTU(ecp::MAX_MESSAGE_BYTES + 3);
    NimBLEServer* server = NimBLEDevice::createServer();
    server->setCallbacks(&s_server_callbacks);
    NimBLEService* service = server->createService(ecp::SERVICE_UUID);
    NimBLECharacteristic* info = service->createCharacteristic(ecp::INFO_UUID, NIMBLE_PROPERTY::READ);
    NimBLECharacteristic* command = service->createCharacteristic(ecp::COMMAND_UUID, NIMBLE_PROPERTY::WRITE);
    s_response = service->createCharacteristic(ecp::RESPONSE_UUID, NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::NOTIFY);
    s_state = service->createCharacteristic(ecp::STATE_UUID, NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::NOTIFY);
    const String payload = info_payload();
    info->setValue(payload.c_str());
    s_response->setValue("{\"v\":1,\"rid\":0,\"ok\":true,\"code\":\"READY\"}");
    s_state->setValue(state_notify_payload().c_str());
    command->setCallbacks(&s_command_callbacks);
    service->start();
    NimBLEAdvertising* advertising = NimBLEDevice::getAdvertising();
    advertising->addServiceUUID(ecp::SERVICE_UUID);
    advertising->enableScanResponse(true);
    advertising->start();
    Serial.printf("[ecp] advertising name=%s service=%s\n", name.c_str(), ecp::SERVICE_UUID);
#endif
}

void ecp_ble_loop(void)
{
#if defined(ECP_BLE_DISABLED) && ECP_BLE_DISABLED
    return;
#else
    if (!s_state || !NimBLEDevice::getServer() || NimBLEDevice::getServer()->getConnectedCount() == 0) return;
    if (millis() - s_last_state_notify < 5000) return;
    s_last_state_notify = millis();
    publish_state();
#endif
}
