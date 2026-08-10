#pragma once

// Starts the optional common BLE GATT server for a BSP node.
void ecp_ble_begin(void);

// Publishes periodic state notifications while the common BLE server is active.
void ecp_ble_loop(void);
