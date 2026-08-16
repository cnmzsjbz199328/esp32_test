# BLE Protocol v0.4 Regression - geek - 2026-08-16

Host: Windows / Python bleak runner
Runner: `tools/ble_protocol_regression.py`

Context: re-run after adding the Settings-launcher / BLE-remote-control
pattern (`boards/geek/interactive_test.cpp`, generic-parts-only subset
ported from `epaper_154`). Supersedes
`BLE_PROTOCOL_V0_4_GEEK_REGRESSION_20260815.md`.

## Port and BLE identity

| Board | USB port | BLE address | Advertised name | Firmware |
|---|---:|---|---|---|
| `geek` | COM11 | `8C:FD:49:93:77:F1` | `ECO-geek-49FD8C` | `v0.7.0 (draft) / api 1.0 / built Aug 16 2026` |

Negotiated MTU: 259.

## Advertised capabilities (`sys.info` / `device_info`)

`display, wifi, input.remote.key, input.remote.text, config.wifi, ui.nav, app.demo` (7 — shortest in the fleet) — matches `bsp_caps.h` exactly, unchanged from the 08-15 run.

## Commands covered

- `sys.ping`, `sys.info`, `state.get` (now reports `app.page`/`app.settings_focus` from the new launcher instead of nothing)
- `ui.message`, `display.clear`
- `led.set` valid -> `UNSUPPORTED` (no `led.rgb` capability, expected); out-of-range -> `BAD_REQUEST`
- unknown command -> `UNKNOWN_COMMAND`
- unsupported version / zero rid / missing op / invalid JSON / oversized write -> `BAD_REQUEST`
- `device.reboot` / `device.poweroff` missing confirm -> `BAD_REQUEST`
- `input.key` invalid key -> `BAD_REQUEST`; deprecated `action` key -> `BAD_REQUEST`; valid `up`/`down`/`backspace` -> `OK`, now actually driving `interactive_test.cpp`'s state machine (confirmed separately, see below)
- `input.text` missing session -> `BAD_REQUEST`; valid session step -> `OK` (routed to the weak no-op -- this board's WiFi flow is built on `input.key` char/backspace instead, same rationale as the other boards)
- `input.imu` missing payload -> `BAD_REQUEST`; valid payload -> `UNSUPPORTED` (no `input.remote.imu` capability, expected)
- `config.wifi.set` missing ssid -> `BAD_REQUEST`
- `config.volume.set` / `config.brightness.set` out-of-range -> `BAD_REQUEST`; valid -> `UNSUPPORTED` (no `config.volume`/`config.brightness` capability, expected)
- every stored response stayed within the negotiated MTU

## Result

**PASS** — `PASS: BLE protocol v0.4 regression`. Same 7-capability list and UNSUPPORTED set as the 08-15 pre-launcher baseline; nothing regressed.

## Follow-up: launcher navigation exercised directly (not part of the scripted suite)

A short standalone script sent `input.key` `enter`/`down`/`back` sequences and
read `state.get` between each to confirm the state machine actually moves:
`Home(0) -> enter -> Settings(1) -> enter -> WifiModal(2, scan started) ->
back -> Settings(1) -> down -> enter -> AboutModal(3)`. Concurrent serial
capture showed the corresponding `Settings` / `WiFi Setup` / `About & HW
Diag` text renders (Serial-only on this board, see `interactive_test.cpp`'s
file header), with About reporting `9 PASS / 3 WARN / 0 FAIL` matching the
boot selftest line exactly.

## Follow-up: probe subsystem not starved by the launcher

Sent `p` over serial (not BLE) with the launcher active; observed
`[probe] 四边(A) 套开始：共 12 个试次…`, confirming `geek_probe_poll()` (this
board's primary hardware-verification tool, driven from
`bsp_button_monitor()`) is still reached every tick via
`bsp_interactive_test_step()`'s explicit call -- see `CHANGELOG.md` for why
this was a near-miss of the same bug class as the PWR-power-off regression.

## Notes

- `state.get` reported `wifi.configured: false` before the test -- no real stored WiFi credentials were at risk from the `input.text` `wifi.ssid` regression case on this board.
- Not exercised: a full WiFi scan-to-connect cycle against a real AP, and local BOOT-button navigation (there is none on this board by design -- see `interactive_test.cpp`'s file header for why Settings/WiFi navigation is BLE-only here).
