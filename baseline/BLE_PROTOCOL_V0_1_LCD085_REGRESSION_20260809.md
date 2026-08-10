# lcd_085 BLE protocol v0.1 regression

| Item | Result |
|---|---|
| Date | 2026-08-09 |
| Node | Waveshare ESP32-S3-LCD-0.85, `COM7` |
| Chip MAC | `10:51:DB:39:7F:60` |
| BLE address | `10:51:DB:39:7F:61` |
| Firmware identity | `lcd_085 v0.11.0 (draft) / api 1.0` |
| Negotiated ATT MTU | 387 |
| Runs | 2 consecutive runs after a client disconnect |

## Passed cases

- Service UUID discovery, GATT connection and `device_info` read.
- `sys.ping` and `sys.info` response Notify.
- Unknown command, unsupported version, zero `rid`, missing `op`, malformed JSON and a 385 B command all return the expected error response.
- After the first test client disconnected, advertising restarted and the second complete test run passed without rebooting the node.

## Regression command

```powershell
py -3 tools/ble_protocol_regression.py --address 10:51:DB:39:7F:61 --scan-seconds 12
```
