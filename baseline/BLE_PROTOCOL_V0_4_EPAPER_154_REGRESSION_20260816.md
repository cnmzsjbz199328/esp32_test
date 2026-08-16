# BLE Protocol v0.4 Regression - epaper_154 - 2026-08-16

Host: Windows / Python bleak runner
Runner: `tools/ble_protocol_regression.py`

Context: re-run after adding the Settings-launcher / BLE-remote-control
pattern (`boards/epaper_154/interactive_test.cpp`, ported from
amoled_206/lcd_085, adapted for this board's buffer+flush display model and
`BSP_UI_REALTIME=0`). Supersedes
`BLE_PROTOCOL_V0_4_EPAPER_154_REGRESSION_20260815.md`, which predates this
feature and was recorded to confirm the watchdog-starvation fix
(`bae60bd`) alone.

## Port and BLE identity

| Board | USB port | BLE address | Advertised name | Firmware |
|---|---:|---|---|---|
| `epaper_154` | COM9 | `AC:27:6E:D1:E8:BD` | `ECO-epaper_154-6E27AC` | `v0.8.0 (draft) / api 1.0 / built Aug 16 2026` (regression run before the final v0.9.0 version-bump rebuild; no protocol-relevant code changed between the two builds) |

Negotiated MTU: 259.

## Advertised capabilities (`sys.info` / `device_info`)

`display, touch, audio.out, audio.in, storage.sd, battery, wifi, input.remote.key, input.remote.text, config.wifi, ui.nav, app.demo` (12) — unchanged from the 2026-08-15 run; this board declares no `input.remote.imu`/`config.volume`/`config.brightness` capability, matches `bsp_caps.h` exactly.

## Commands covered

- `sys.ping`, `sys.info`, `state.get` (now also reports `app.page`/`app.settings_focus` from the new `bsp_app_state_json`)
- `ui.message`, `display.clear`
- `led.set` -> `UNSUPPORTED` (no LEDs on this board, expected); out-of-range -> `BAD_REQUEST`
- unknown command -> `UNKNOWN_COMMAND`
- unsupported version / zero rid / missing op / invalid JSON / oversized write -> `BAD_REQUEST`
- `device.reboot` / `device.poweroff` missing confirm -> `BAD_REQUEST`
- `input.key` invalid key -> `BAD_REQUEST`; deprecated `action` key -> `BAD_REQUEST`; valid `up`/`down`/`backspace` -> `OK` (exercises the new Home/Settings-list and WiFi-password char/backspace paths)
- `input.text` missing session -> `BAD_REQUEST`; valid session step (`wifi.ssid`) -> `OK` (routed to the weak no-op -- this board's WiFi flow doesn't consume `input.text`, same rationale as lcd_085: password entry is built on `input.key` char/backspace instead)
- `input.imu` -> `UNSUPPORTED` (no `input.remote.imu` capability, expected -- this board has no IMU-driven app)
- `config.wifi.set` missing ssid -> `BAD_REQUEST`
- `config.volume.set` / `config.brightness.set` -> `UNSUPPORTED` (no audio-volume/brightness capability declared, expected)
- every stored response stayed within the negotiated MTU

## Result

**PASS** — `PASS: BLE protocol v0.4 regression`. Confirms `ecp_ble_loop()` stays responsive to protocol commands with the launcher active -- the exact failure mode (`BLE_PROTOCOL_V0_4_EPAPER_154_REGRESSION_20260815.md`'s predecessor, and the intermittent timeouts from the old 16-page `while(true)` interactive test app) this design was built to avoid.

## Notes

- Not exercised by this script: the on-screen WiFi scan/list/password-box UX and the Settings screen navigation via a real BLE keyboard -- both need a live human-operated controller (Cardputer), not available in this session.
- `boards/epaper_154/interactive_test.cpp` is deliberately frugal with `bsp_ui_flush()` calls (each one is a ~1.7-3.5s blocking full-panel refresh that also counts against the panel's rated refresh lifespan, per `board.cpp`'s `track_refresh()`): the WiFi connect flow draws exactly once when the attempt starts and once when it resolves, never on a poll timer. Confirmed by the boot log (`baseline/selftest_epaper_154_v0.9.0_launcher.log`): exactly one additional `[probe] UI flush` line appears after `[interactive] launcher active`, for the Home page.
- Full cold boot to BLE-advertising takes ~65-70s on this board -- pre-existing, unrelated to this change: `bsp_selftest_board_specific()` (`boards/epaper_154/selftest.cpp`) runs 16 sub-tests including several multi-second human-interaction wait windows (8s touch-press, 20s touch-quadrants, 12s button-press, ~7s audio record/playback), all of which run before BLE ever initializes, on every boot, silent or not. Not addressed here -- shortening/restructuring that selftest is a separate, unrelated task.
