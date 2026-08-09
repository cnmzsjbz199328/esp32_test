# geek BLE protocol v0.1 regression

| Item | Result |
|---|---|
| Date | 2026-08-09 |
| Node | Waveshare ESP32-S3-GEEK, `COM11` during flashing |
| Chip MAC | `8C:FD:49:93:77:F0` |
| BLE address | `8C:FD:49:93:77:F1` |
| Firmware identity | `geek v0.6.3 (draft) / api 1.0` |
| Negotiated ATT MTU | 387 |
| Runs | 2 consecutive runs after a client disconnect |

## Result

The unchanged v0.1 shared BLE contract passed: discovery, GATT connection, `device_info`, `sys.ping`, `sys.info`, all malformed/unsupported command cases, and advertising recovery after disconnect.

The device-specific identity was `type=geek`; its minimal capability set was `display`, `wifi`. This provides a third independent board implementation of the common BLE layer, alongside `lcd_085` and `epaper_154`.

## Regression command

```powershell
py -3 tools/ble_protocol_regression.py --address 8C:FD:49:93:77:F1 --scan-seconds 12
```
