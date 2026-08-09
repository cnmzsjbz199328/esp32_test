# epaper_154 BLE protocol v0.1 regression

| Item | Result |
|---|---|
| Date | 2026-08-09 |
| Node | Waveshare ESP32-S3-ePaper-1.54, `COM9` |
| Chip MAC | `AC:27:6E:D1:E8:BC` |
| BLE address | `AC:27:6E:D1:E8:BD` |
| Firmware identity | `epaper_154 v0.7.10 (draft) / api 1.0` |
| Negotiated ATT MTU | 387 |
| Runs | 2 consecutive runs after a client disconnect |

## Result

The shared v0.1 BLE contract passed unchanged: discovery by the common Service UUID, GATT connection, `device_info`, `sys.ping`, `sys.info`, all malformed/unsupported command cases, and disconnect advertising recovery.

The only device-specific fields were `type=epaper_154` and capabilities: `display`, `touch`, `audio.out`, `audio.in`, `storage.sd`, `battery`, `wifi`.

## Regression command

```powershell
py -3 tools/ble_protocol_regression.py --address AC:27:6E:D1:E8:BD --scan-seconds 12
```
