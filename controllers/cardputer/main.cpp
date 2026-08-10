#include <Arduino.h>
#include <ArduinoJson.h>
#include <M5Cardputer.h>
#include <NimBLEDevice.h>

#include "ecosystem_protocol.h"

namespace {
String s_peer_address;
String s_peer_name;
uint8_t s_peer_address_type = 0;
bool s_peer_found = false;
bool s_waiting_for_response = false;
uint32_t s_pending_rid = 0;
uint32_t s_request_sent_at = 0;
NimBLEClient* s_client = nullptr;

void screen(const String& line1, const String& line2 = "")
{
    M5Cardputer.Display.clear();
    M5Cardputer.Display.setCursor(0, 0);
    M5Cardputer.Display.println(line1);
    if (!line2.isEmpty()) M5Cardputer.Display.println(line2);
}

class ScanCallbacks final : public NimBLEScanCallbacks {
    void onResult(const NimBLEAdvertisedDevice* advertised) override
    {
        if (!advertised->isAdvertisingService(NimBLEUUID(ecp::SERVICE_UUID))) return;
        s_peer_address = advertised->getAddress().toString().c_str();
        s_peer_address_type = advertised->getAddressType();
        s_peer_name = advertised->haveName() ? advertised->getName().c_str() : "ECO node";
        s_peer_found = true;
        Serial.printf("[ecp] found %s at %s\n", s_peer_name.c_str(), s_peer_address.c_str());
        screen("Found: " + s_peer_name, "G0: connect + ping");
        NimBLEDevice::getScan()->stop();
    }
};

void start_scan(const String& line1 = "Scanning for nodes...", const String& line2 = "")
{
    s_peer_found = false;
    NimBLEScan* scan = NimBLEDevice::getScan();
    if (!scan->isScanning()) scan->start(0, false, true);
    screen(line1, line2);
}

class ClientCallbacks final : public NimBLEClientCallbacks {
    void onDisconnect(NimBLEClient*, int reason) override
    {
        s_waiting_for_response = false;
        Serial.printf("[ecp] disconnected reason=%d\n", reason);
        start_scan("Disconnected", "Scanning again...");
    }
};

ClientCallbacks s_client_callbacks;

void response_notify(NimBLERemoteCharacteristic*, uint8_t* data, size_t length, bool)
{
    String response;
    response.reserve(length);
    for (size_t i = 0; i < length; ++i) response += static_cast<char>(data[i]);
    Serial.printf("[ecp] notify %s\n", response.c_str());

    JsonDocument envelope;
    if (deserializeJson(envelope, response)) {
        screen("Invalid response", "Waiting for timeout");
        return;
    }
    const uint32_t rid = envelope["rid"] | 0;
    if (!s_waiting_for_response || rid != s_pending_rid) {
        Serial.printf("[ecp] ignoring unexpected rid=%lu\n", (unsigned long)rid);
        return;
    }
    s_waiting_for_response = false;
    screen("Response:", response);
}

void state_notify(NimBLERemoteCharacteristic*, uint8_t* data, size_t length, bool)
{
    String state;
    state.reserve(length);
    for (size_t i = 0; i < length; ++i) state += static_cast<char>(data[i]);
    Serial.printf("[ecp] state %s\n", state.c_str());
    JsonDocument document;
    if (deserializeJson(document, state)) return;
    const JsonObject body = document["body"].as<JsonObject>();
    if (body.isNull()) return;
    const uint32_t uptime = body["uptime_ms"] | 0;
    screen("State notify", String("up ") + uptime / 1000 + "s");
}

void connect_and_ping()
{
    if (!s_peer_found) { screen("No ECO node", "Scanning..."); return; }
    screen("Connecting...", s_peer_name);
    if (!s_client) {
        s_client = NimBLEDevice::createClient();
        s_client->setClientCallbacks(&s_client_callbacks, false);
    }
    if (!s_client->connect(NimBLEAddress(std::string(s_peer_address.c_str()), s_peer_address_type))) {
        screen("Connect failed", "G0: scan again");
        start_scan();
        return;
    }
    NimBLERemoteService* service = s_client->getService(ecp::SERVICE_UUID);
    NimBLERemoteCharacteristic* info = service ? service->getCharacteristic(ecp::INFO_UUID) : nullptr;
    NimBLERemoteCharacteristic* command = service ? service->getCharacteristic(ecp::COMMAND_UUID) : nullptr;
    NimBLERemoteCharacteristic* response = service ? service->getCharacteristic(ecp::RESPONSE_UUID) : nullptr;
    NimBLERemoteCharacteristic* state = service ? service->getCharacteristic(ecp::STATE_UUID) : nullptr;
    if (!info || !command || !response || !state) { screen("Protocol incomplete", "Disconnecting"); s_client->disconnect(); return; }
    const std::string device_info = info->readValue();
    Serial.printf("[ecp] info %s\n", device_info.c_str());
    response->subscribe(true, response_notify);
    state->subscribe(true, state_notify);
    s_pending_rid++;
    if (s_pending_rid == 0) s_pending_rid++;
    const String ping = String("{\"v\":1,\"rid\":") + s_pending_rid + ",\"op\":\"" + ecp::OP_PING + "\"}";
    // NimBLE's C-string overload needs an explicit length; use std::string to
    // preserve the JSON payload instead of writing an empty characteristic.
    command->writeValue(std::string(ping.c_str()), true);
    s_waiting_for_response = true;
    s_request_sent_at = millis();
    screen("Ping sent", "Waiting for notify");
}

ScanCallbacks s_scan_callbacks;
}  // namespace

void setup()
{
    auto config = M5.config();
    M5Cardputer.begin(config);
    Serial.begin(115200);
    M5Cardputer.Display.setTextSize(1);
    screen("Ecosystem BLE v0.2", "Scanning for nodes...");
    NimBLEDevice::init("ECO-Cardputer");
    NimBLEDevice::setMTU(ecp::MAX_MESSAGE_BYTES + 3);
    NimBLEScan* scan = NimBLEDevice::getScan();
    scan->setScanCallbacks(&s_scan_callbacks, false);
    scan->setActiveScan(true);
    start_scan();
}

void loop()
{
    M5Cardputer.update();
    if (M5Cardputer.BtnA.wasPressed()) connect_and_ping();
    if (s_waiting_for_response && millis() - s_request_sent_at >= 3000) {
        s_waiting_for_response = false;
        Serial.printf("[ecp] timeout rid=%lu\n", (unsigned long)s_pending_rid);
        screen("Response timeout", "G0: send again");
    }
    delay(10);
}
