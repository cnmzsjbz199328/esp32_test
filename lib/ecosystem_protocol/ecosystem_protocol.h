#pragma once

#include <stddef.h>
#include <stdint.h>

// BLE ecosystem protocol v0.1: shared, board-independent public contract.
namespace ecp {
constexpr uint8_t PROTOCOL_VERSION = 1;
constexpr const char* SERVICE_UUID  = "7e0d0001-7b83-4b74-9d5c-6b5851120001";
constexpr const char* INFO_UUID     = "7e0d0002-7b83-4b74-9d5c-6b5851120001";
constexpr const char* COMMAND_UUID  = "7e0d0003-7b83-4b74-9d5c-6b5851120001";
constexpr const char* RESPONSE_UUID = "7e0d0004-7b83-4b74-9d5c-6b5851120001";
// GATT may fragment a value below the negotiated MTU; this is an
// application-message limit, not a single radio-packet limit.
constexpr size_t MAX_MESSAGE_BYTES = 384;
constexpr const char* OP_PING = "sys.ping";
constexpr const char* OP_INFO = "sys.info";
constexpr const char* CODE_OK = "OK";
constexpr const char* CODE_BAD_REQUEST = "BAD_REQUEST";
constexpr const char* CODE_UNKNOWN_COMMAND = "UNKNOWN_COMMAND";
}  // namespace ecp
