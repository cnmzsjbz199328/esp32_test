# BLE Protocol v0.4 Regression - geek - 2026-08-15

Host: Windows / Python bleak runner
Runner: `tools/ble_protocol_regression.py`

## Port and BLE identity

| Board | USB port | BLE address | Advertised name | Firmware |
|---|---:|---|---|---|
| `geek` | COM11 | `8C:FD:49:93:77:F1` | `ECO-geek-49FD8C` | `v0.6.3 (draft) / api 1.0 / built Aug 15 2026` |

Negotiated MTU: 259.

## Advertised capabilities (`sys.info` / `device_info`)

`display, wifi, input.remote.key, input.remote.text, config.wifi, ui.nav, app.demo` (7 — shortest in the fleet) — matches `bsp_caps.h` exactly.

## Commands covered

- `sys.ping`, `sys.info`, `state.get`
- `ui.message`, `display.clear`
- `led.set` valid -> `UNSUPPORTED` (no `led.rgb` capability, expected); out-of-range -> `BAD_REQUEST`
- unknown command -> `UNKNOWN_COMMAND`
- unsupported version / zero rid / missing op / invalid JSON / oversized write -> `BAD_REQUEST`
- `device.reboot` / `device.poweroff` missing confirm -> `BAD_REQUEST`
- `input.key` invalid key -> `BAD_REQUEST`; deprecated `action` key -> `BAD_REQUEST`; valid `up`/`down`/`backspace` -> `OK`
- `input.text` missing session -> `BAD_REQUEST`; valid session step -> `OK`
- `input.imu` missing payload -> `BAD_REQUEST`; valid payload -> `UNSUPPORTED` (no `input.remote.imu` capability, expected)
- `config.wifi.set` missing ssid -> `BAD_REQUEST`
- `config.volume.set` / `config.brightness.set` out-of-range -> `BAD_REQUEST`; valid -> `UNSUPPORTED` (no `config.volume`/`config.brightness` capability, expected — the board-specific watch item for this run)
- every stored response stayed within the negotiated MTU

## Result

**PASS** — `PASS: BLE protocol v0.4 regression`. All observed behavior matches this board's acceptance criteria (type, firmware prefix, exact 7-capability list and order, `led.set`/`config.volume.set`/`config.brightness.set` all UNSUPPORTED).

## Notes

- `state.get` reported `wifi.configured: false` before the test — no real stored WiFi credentials were at risk from the `input.text` `wifi.ssid` regression case on this board.
