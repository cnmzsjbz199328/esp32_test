# BLE Protocol v0.4 Regression - lcd_085 - 2026-08-16

Host: Windows / Python bleak runner
Runner: `tools/ble_protocol_regression.py`

Context: re-run after adding the Settings-launcher / background-selftest /
BLE-remote-control pattern (ported from `amoled_206`) plus the new Motion
Lights app driven by `input.imu`. Supersedes
`BLE_PROTOCOL_V0_4_LCD_085_REGRESSION_20260815.md`.

## Port and BLE identity

| Board | USB port | BLE address | Advertised name | Firmware |
|---|---:|---|---|---|
| `lcd_085` | COM7 | `10:51:DB:39:7F:61` | `ECO-lcd_085-DB5110` | `v0.11.1 (draft) / api 1.0 / built Aug 16 2026` (regression run before the final v0.12.0 version-bump rebuild; no protocol-relevant code changed between the two builds) |

Negotiated MTU: 259.

**Gotcha hit this run**: `--name ECO-lcd_085` matched a *different*, unrelated
board (`ECO-touch_lcd_154-858428`) that happened to be advertising nearby --
matches the tool's own documented Windows caveat (GAP local name often
omitted from scan results, so `--name` can't reliably discriminate between
multiple nodes on air). Had to `BleakScanner.discover()` separately, find
`lcd_085`'s actual address, and re-run with `--address ... --expect-type
lcd_085`. Anyone re-running this on a bench with more than one ECO node
powered on needs to do the same -- don't trust `--name` alone.

## Advertised capabilities (`sys.info` / `device_info`)

`display, audio.out, audio.in, led.rgb, storage.sd, battery, wifi, input.remote.key, input.remote.text, input.remote.imu, config.wifi, config.volume, config.brightness, ui.nav, app.demo` (15) — one more than the 2026-08-15 run: `input.remote.imu` is new (Motion Lights app), matches `bsp_caps.h` exactly.

## Commands covered

- `sys.ping`, `sys.info`, `state.get` (now also reports `app.page`/`app.settings_focus` from `bsp_app_state_json`)
- `ui.message`, `display.clear`
- `led.set` valid -> `OK`; out-of-range -> `BAD_REQUEST`
- unknown command -> `UNKNOWN_COMMAND`
- unsupported version / zero rid / missing op / invalid JSON / oversized write -> `BAD_REQUEST`
- `device.reboot` / `device.poweroff` missing confirm -> `BAD_REQUEST`
- `input.key` invalid key -> `BAD_REQUEST`; deprecated `action` key -> `BAD_REQUEST`; valid `up`/`down`/`backspace` -> `OK` (exercises the new Home-carousel and WiFi-password-field char/backspace paths)
- `input.text` missing session -> `BAD_REQUEST`; valid session step (`wifi.ssid`) -> `OK` (routed to the weak no-op now -- this board's WiFi flow no longer consumes `input.text`, see CHANGELOG [0.12.0]; harmless, still protocol-valid)
- `input.imu` missing payload -> `BAD_REQUEST`; valid payload -> **`OK`** (was `UNSUPPORTED` on 2026-08-15 before `BSP_CAP_INPUT_REMOTE_IMU` was declared -- this is the expected/intended change)
- `config.wifi.set` missing ssid -> `BAD_REQUEST`
- `config.volume.set` / `config.brightness.set` out-of-range -> `BAD_REQUEST`; valid -> `OK`
- every stored response stayed within the negotiated MTU

## Result

**PASS** — `PASS: BLE protocol v0.4 regression`.

## Notes

- Not exercised by this script: the live on-screen WiFi scan/list/password-box UX and the Motion Lights LED response to real accelerometer motion -- both need a live human-operated BLE keyboard/IMU source (Cardputer), which wasn't available in this session. Visual behavior was reviewed by the user on real hardware separately (screen flicker fix, connect-timeout fix, password text box); the LED brightness/tilt-range constants (`IMU_TILT_RANGE`/`IMU_ACCEL_MAX` in `interactive_test.cpp`) are unverified guesses pending a real Cardputer tilt test.
- The `input.text` `wifi.ssid` regression case still writes a test SSID (`TestAP`) via the generic `handle_input_text()` path in `lib/ecosystem_ble/ecosystem_ble.cpp`, even though this board's own UI no longer listens for it -- expected, that handler is shared/board-agnostic and not gated per-board.
