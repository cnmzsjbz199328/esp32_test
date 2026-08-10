# Cardputer-Adv BLE protocol v0.1 disconnect regression

| Item | Result |
|---|---|
| Date | 2026-08-10 |
| Controller | M5Stack Cardputer-Adv, `COM8`, MAC `28:84:85:76:97:F0` |
| Node | Waveshare ESP32-S3-ePaper-1.54, `COM9` |
| Node BLE address | `AC:27:6E:D1:E8:BD` |

## Passed sequence

1. Cardputer discovered the ECO service, connected to the ePaper node and displayed `ok=true / pong`.
2. While connected, the node was flashed with the diagnostic `epaper_154_ble_off` build. This deliberately omits the GATT service without claiming to cut physical power.
3. Cardputer displayed `Disconnected / Scanning again...`.
4. The ePaper was restored to the standard `epaper_154` build. Host BLE scanning confirmed advertising resumed at the recorded address.

This verifies the Cardputer client matches response IDs, returns to scanning after an unexpected connection loss, and does not require a controller reboot to recover from a node disappearance.
