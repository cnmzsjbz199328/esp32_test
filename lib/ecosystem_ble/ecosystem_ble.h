#pragma once

/// Starts the optional common BLE GATT server for a BSP node.
/// @return true if BLE started successfully, false on failure.
bool ecp_ble_begin(void);

/// Publishes periodic state notifications while the common BLE server is active.
void ecp_ble_loop(void);
