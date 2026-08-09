#include <Arduino.h>
#include <M5Cardputer.h>
#include <NimBLEDevice.h>

#include "ecosystem_protocol.h"

namespace {
String s_peer_address;
String s_peer_name;
uint8_t s_peer_address_type = 0;
bool s_peer_found = false;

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

void response_notify(NimBLERemoteCharacteristic*, uint8_t* data, size_t length, bool)
{
    String response;
    response.reserve(length);
    for (size_t i = 0; i < length; ++i) response += static_cast<char>(data[i]);
    Serial.printf("[ecp] notify %s\n", response.c_str());
    screen("Response:", response);
}

void connect_and_ping()
{
    if (!s_peer_found) { screen("No ECO node", "Scanning..."); return; }
    screen("Connecting...", s_peer_name);
    NimBLEClient* client = NimBLEDevice::createClient();
    if (!client->connect(NimBLEAddress(std::string(s_peer_address.c_str()), s_peer_address_type))) {
        screen("Connect failed", "G0: scan again");
        NimBLEDevice::deleteClient(client);
        return;
    }
    NimBLERemoteService* service = client->getService(ecp::SERVICE_UUID);
    NimBLERemoteCharacteristic* info = service ? service->getCharacteristic(ecp::INFO_UUID) : nullptr;
    NimBLERemoteCharacteristic* command = service ? service->getCharacteristic(ecp::COMMAND_UUID) : nullptr;
    NimBLERemoteCharacteristic* response = service ? service->getCharacteristic(ecp::RESPONSE_UUID) : nullptr;
    if (!info || !command || !response) { screen("Protocol incomplete", "Disconnecting"); client->disconnect(); return; }
    const std::string device_info = info->readValue();
    Serial.printf("[ecp] info %s\n", device_info.c_str());
    response->subscribe(true, response_notify);
    const String ping = String("{\"v\":1,\"rid\":1,\"op\":\"") + ecp::OP_PING + "\"}";
    // NimBLE's C-string overload needs an explicit length; use std::string to
    // preserve the JSON payload instead of writing an empty characteristic.
    command->writeValue(std::string(ping.c_str()), true);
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
    screen("Ecosystem BLE v0.1", "Scanning for nodes...");
    NimBLEDevice::init("ECO-Cardputer");
    NimBLEDevice::setMTU(ecp::MAX_MESSAGE_BYTES + 3);
    NimBLEScan* scan = NimBLEDevice::getScan();
    scan->setScanCallbacks(&s_scan_callbacks, false);
    scan->setActiveScan(true);
    scan->start(0, false, true);
}

void loop()
{
    M5Cardputer.update();
    if (M5Cardputer.BtnA.wasPressed()) connect_and_ping();
    delay(10);
}
