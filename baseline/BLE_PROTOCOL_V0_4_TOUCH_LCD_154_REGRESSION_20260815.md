# BLE Protocol v0.4 Regression - touch_lcd_154 - 2026-08-15

Host: Windows / Python bleak runner
Runner: `tools/ble_protocol_regression.py`

## Port and BLE identity

| Board | USB port | BLE address | Advertised name | Firmware |
|---|---:|---|---|---|
| `touch_lcd_154` | COM10 | `28:84:85:56:EC:39` | `ECO-touch_lcd_154-858428` | `v0.22.0 (draft) / api 1.0 / built Aug 15 2026` |

Negotiated MTU: 259.

## Advertised capabilities (`sys.info` / `device_info`)

`display, touch, audio.out, audio.in, storage.sd, battery, imu, wifi, input.remote.key, input.remote.text, input.remote.imu, config.wifi, config.volume, config.brightness, ui.nav, app.demo` (16 — longest capability list in the fleet, including `amoled_206`) — matches `bsp_caps.h` exactly.

## Commands covered

- `sys.ping`, `sys.info`, `state.get`
- `ui.message`, `display.clear`
- `led.set` valid -> `UNSUPPORTED` (no `led.rgb` capability, expected); out-of-range -> `BAD_REQUEST`
- unknown command -> `UNKNOWN_COMMAND`
- unsupported version / zero rid / missing op / invalid JSON / oversized write -> `BAD_REQUEST`
- `device.reboot` / `device.poweroff` missing confirm -> `BAD_REQUEST`
- `input.key` invalid key -> `BAD_REQUEST`; deprecated `action` key -> `BAD_REQUEST`; valid `up`/`down`/`backspace` -> `OK`
- `input.text` missing session -> `BAD_REQUEST`; valid session step -> `OK`
- `input.imu` missing payload -> `BAD_REQUEST`; valid payload -> `OK` (has `input.remote.imu`)
- `config.wifi.set` missing ssid -> `BAD_REQUEST`
- `config.volume.set` / `config.brightness.set` out-of-range -> `BAD_REQUEST`; valid -> `OK`
- every stored response stayed within the negotiated MTU — the previously flagged response-size risk (`ecosystem_ble.cpp:113-117` code comment) did **not** materialize this run; `INFO` parsed cleanly

## Result

**PASS** — `PASS: BLE protocol v0.4 regression`. All observed behavior matches this board's acceptance criteria (type, firmware prefix, exact 16-capability list and order, `input.imu` OK, `led.set` UNSUPPORTED).

## Notes

- Before this run, `state.get` reported `wifi.configured: true, ssid: "Laban"` — this board had real stored WiFi credentials. The `input.text` `wifi.ssid` / `final:true` regression case (writes `TestAP` then `WNRTest`) overwrote those credentials via `ecp::settings::set_wifi_credentials()`, same known side effect seen on `amoled_206` and `lcd_085` in this rollout. Flagged for the user; not treated as a failure since it's expected/accepted behavior for this pass.
