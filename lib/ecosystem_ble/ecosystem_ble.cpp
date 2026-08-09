#include "ecosystem_ble.h"

#include <Arduino.h>
#include <ArduinoJson.h>
#include <NimBLEDevice.h>

#include "bsp.h"
#include "ecosystem_protocol.h"

namespace {
NimBLECharacteristic* s_response = nullptr;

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
    caps.add("display");
#endif
#if BSP_HAS_TOUCH
    caps.add("touch");
#endif
#if BSP_HAS_AUDIO_OUT
    caps.add("audio.out");
#endif
#if BSP_HAS_AUDIO_IN
    caps.add("audio.in");
#endif
#if BSP_HAS_RGB_LED
    caps.add("led.rgb");
#endif
#if BSP_HAS_SDCARD
    caps.add("storage.sd");
#endif
#if BSP_HAS_BATTERY
    caps.add("battery");
#endif
#if BSP_HAS_IMU
    caps.add("imu");
#endif
#if BSP_HAS_WIFI
    caps.add("wifi");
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
        } else if (strcmp(op, ecp::OP_PING) == 0) {
            notify_response(rid, true, ecp::CODE_OK, "pong");
        } else if (strcmp(op, ecp::OP_INFO) == 0) {
            notify_info(rid);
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
    const String payload = info_payload();
    info->setValue(payload.c_str());
    s_response->setValue("{\"v\":1,\"rid\":0,\"ok\":true,\"code\":\"READY\"}");
    command->setCallbacks(&s_command_callbacks);
    service->start();
    NimBLEAdvertising* advertising = NimBLEDevice::getAdvertising();
    advertising->addServiceUUID(ecp::SERVICE_UUID);
    advertising->enableScanResponse(true);
    advertising->start();
    Serial.printf("[ecp] advertising name=%s service=%s\n", name.c_str(), ecp::SERVICE_UUID);
#endif
}
