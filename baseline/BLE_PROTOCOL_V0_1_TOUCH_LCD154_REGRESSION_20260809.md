# touch_lcd_154 BLE protocol v0.1 regression

| Item | Result |
|---|---|
| Date | 2026-08-09 |
| Node | Waveshare ESP32-S3-Touch-LCD-1.54, `COM10` |
| Chip MAC | `28:84:85:56:EC:38` |
| BLE address | `28:84:85:56:EC:39` |
| Firmware identity | `touch_lcd_154 v0.22.0 (draft) / api 1.0` |
| Negotiated ATT MTU | 387 |
| Runs | 2 consecutive runs after a client disconnect |

## Result

The common v0.1 BLE contract passed unchanged: discovery, connection, `device_info`, `sys.ping`, `sys.info`, malformed/unsupported command responses and advertising recovery after disconnect.

The device-specific identity was `type=touch_lcd_154`; its capabilities were `display`, `touch`, `audio.out`, `audio.in`, `storage.sd`, `battery`, `imu`, `wifi`.

## Regression command

```powershell
py -3 tools/ble_protocol_regression.py --address 28:84:85:56:EC:39 --scan-seconds 12
```
