# BLE Protocol v0.4 Regression - lcd_085 - 2026-08-15

Host: Windows / Python bleak runner
Runner: `tools/ble_protocol_regression.py`

## Port and BLE identity

| Board | USB port | BLE address | Advertised name | Firmware |
|---|---:|---|---|---|
| `lcd_085` | COM7 | `10:51:DB:39:7F:61` | `ECO-lcd_085-DB5110` | `v0.11.1 (draft) / api 1.0 / built Aug 15 2026` |

Negotiated MTU: 259.

## Advertised capabilities (`sys.info` / `device_info`)

`display, audio.out, audio.in, led.rgb, storage.sd, battery, wifi, input.remote.key, input.remote.text, config.wifi, config.volume, config.brightness, ui.nav, app.demo` (14) — matches `bsp_caps.h` exactly.

## Commands covered

- `sys.ping`, `sys.info`, `state.get`
- `ui.message`, `display.clear`
- `led.set` valid -> `OK` (this is the only board in the fleet with `led.rgb`); `led.set` out-of-range -> `BAD_REQUEST`
- unknown command -> `UNKNOWN_COMMAND`
- unsupported version / zero rid / missing op / invalid JSON / oversized write -> `BAD_REQUEST`
- `device.reboot` / `device.poweroff` missing confirm -> `BAD_REQUEST`
- `input.key` invalid key -> `BAD_REQUEST`; deprecated `action` key -> `BAD_REQUEST`; valid `up`/`down`/`backspace` -> `OK`
- `input.text` missing session -> `BAD_REQUEST`; valid session step (`wifi.ssid`) -> `OK`
- `input.imu` missing payload -> `BAD_REQUEST`; valid payload -> `UNSUPPORTED` (no `input.remote.imu` capability, expected)
- `config.wifi.set` missing ssid -> `BAD_REQUEST`
- `config.volume.set` / `config.brightness.set` out-of-range -> `BAD_REQUEST`; valid -> `OK`
- every stored response stayed within the negotiated MTU

## Result

**PASS** — `PASS: BLE protocol v0.4 regression`. All observed behavior matches the expected acceptance criteria for this board (type, firmware prefix, exact capability list and order, `led.set` OK).

## Notes

- The `input.text` `wifi.ssid` / `final:true` regression case writes a test SSID (`WNRTest`) to the board's stored WiFi credentials via `ecp::settings::set_wifi_credentials()` — this overwrites any real WiFi credentials previously stored on this board. Known, accepted behavior for this dev-board rollout (same effect seen on `amoled_206` earlier in this session).
