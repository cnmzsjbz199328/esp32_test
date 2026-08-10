# BLE protocol v0.2 regression — 2026-08-10

## Firmware deployment

| Device | Port | Result |
|---|---|---|
| Waveshare ESP32-S3-ePaper-1.54 | COM9 | v0.2 firmware uploaded; flash hash verified |
| M5Stack Cardputer-Adv | COM8 | v0.2 firmware uploaded; flash hash verified |

## Host regression

Command:

```powershell
py -3 tools/ble_protocol_regression.py --name ECO-epaper_154
```

Passed:

- Service discovery and connection at MTU 387
- `device_info` identity and capabilities
- `sys.ping`
- `sys.info`
- `state.get`
- `STATE` notification with `rid=0`
- Unknown command, unsupported version, zero request ID, missing operation
- Invalid JSON and oversized message handling

Observed state snapshot included `uptime_ms` and battery `mv`, `level`, and
`charging` fields.

## Cardputer visual check

Operator confirmation:

- Cardputer displayed `State notify up 427s`.

This confirms the v0.2 state notification path on the Cardputer UI. Disconnect
recovery remains covered by the v0.1 acceptance procedure.
