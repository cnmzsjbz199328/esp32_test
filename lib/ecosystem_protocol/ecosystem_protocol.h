#pragma once

#include <stddef.h>
#include <stdint.h>

// BLE ecosystem protocol v0.3: shared, board-independent public contract.
namespace ecp {
constexpr uint8_t PROTOCOL_VERSION = 1;
constexpr const char* SERVICE_UUID  = "7e0d0001-7b83-4b74-9d5c-6b5851120001";
constexpr const char* INFO_UUID     = "7e0d0002-7b83-4b74-9d5c-6b5851120001";
constexpr const char* COMMAND_UUID  = "7e0d0003-7b83-4b74-9d5c-6b5851120001";
constexpr const char* RESPONSE_UUID = "7e0d0004-7b83-4b74-9d5c-6b5851120001";
constexpr const char* STATE_UUID    = "7e0d0005-7b83-4b74-9d5c-6b5851120001";
// Keep application messages below the conservative central receive budget.
// This remains in force after the NimBLE mbuf copy fix because notifications
// still have an MTU-dependent ceiling.
constexpr size_t MAX_MESSAGE_BYTES = 256;
constexpr const char* OP_PING = "sys.ping";
constexpr const char* OP_INFO = "sys.info";
constexpr const char* OP_STATE_GET = "state.get";
constexpr const char* OP_UI_MESSAGE = "ui.message";
constexpr const char* OP_DISPLAY_CLEAR = "display.clear";
constexpr const char* OP_LED_SET = "led.set";
constexpr const char* OP_DEVICE_REBOOT = "device.reboot";
constexpr const char* CODE_OK = "OK";
constexpr const char* CODE_BAD_REQUEST = "BAD_REQUEST";
constexpr const char* CODE_UNKNOWN_COMMAND = "UNKNOWN_COMMAND";
constexpr const char* CODE_UNSUPPORTED = "UNSUPPORTED";

// Canonical capability names. Board profiles expose these names; clients
// should treat unknown names as forward-compatible extensions.
constexpr const char* CAP_DISPLAY   = "display";
constexpr const char* CAP_TOUCH     = "touch";
constexpr const char* CAP_AUDIO_OUT = "audio.out";
constexpr const char* CAP_AUDIO_IN  = "audio.in";
constexpr const char* CAP_RGB_LED   = "led.rgb";
constexpr const char* CAP_SDCARD    = "storage.sd";
constexpr const char* CAP_BATTERY   = "battery";
constexpr const char* CAP_IMU       = "imu";
constexpr const char* CAP_WIFI      = "wifi";
}  // namespace ecp
