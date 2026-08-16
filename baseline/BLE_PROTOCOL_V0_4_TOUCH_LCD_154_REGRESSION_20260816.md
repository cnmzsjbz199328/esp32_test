# BLE Protocol v0.4 Regression - touch_lcd_154 - 2026-08-16

Host: Windows / Python bleak runner
Runner: `tools/ble_protocol_regression.py`

Context: re-run after adding the Settings-launcher / BLE-remote-control
pattern (`boards/touch_lcd_154/interactive_test.cpp`, ported from
amoled_206/lcd_085/epaper_154). Supersedes
`BLE_PROTOCOL_V0_4_TOUCH_LCD_154_REGRESSION_20260815.md`.

## Port and BLE identity

| Board | USB port | BLE address | Advertised name | Firmware |
|---|---:|---|---|---|
| `touch_lcd_154` | COM10 | `28:84:85:56:EC:39` | `ECO-touch_lcd_154-858428` | `v0.23.0 (draft) / api 1.0 / built Aug 16 2026` |

Negotiated MTU: 259.

## A real bug caught by this run (first attempt)

The first regression attempt against this board hung indefinitely on
`state.get`. Serial log showed why:

```
[W][ECP] notify payload 268 B over limit 256 (mtu 259); listeners see truncated
```

`bsp_app_state_json()` initially reported 3 fields (`page`, `settings_focus`,
`home_focus`); this board's combined `state.get` body (wifi ssid + battery +
settings + app) pushed past `lib/ecosystem_ble`'s 256-byte notify limit with
a real (non-empty) stored WiFi SSID, silently truncating the notify into
unparseable JSON and hanging any client waiting on a well-formed response.
Fixed by dropping `home_focus` (`app_state_json` now reports 2 fields,
matching amoled_206/lcd_085/epaper_154) -- final payload measured at 252 B.
Re-run after the fix passed cleanly, see below.

## Advertised capabilities (`sys.info` / `device_info`)

`display, touch, audio.out, audio.in, storage.sd, battery, imu, wifi, input.remote.key, input.remote.text, input.remote.imu, config.wifi, config.volume, config.brightness, ui.nav, app.demo` (15) — matches `bsp_caps.h`. Note `input.remote.imu` is declared but not consumed by `interactive_test.cpp` this round -- see that file's comment: the board's own gravity-ball demo already reads the physical IMU directly, and blending in BLE-forwarded tilt would muddy what that demo exists to verify.

## Commands covered

- `sys.ping`, `sys.info`, `state.get` (252 B, within MTU; reports `app.page`/`app.settings_focus`)
- `ui.message`, `display.clear`
- `led.set` -> `UNSUPPORTED` (no LEDs on this board); out-of-range -> `BAD_REQUEST`
- unknown command -> `UNKNOWN_COMMAND`
- unsupported version / zero rid / missing op / invalid JSON / oversized write -> `BAD_REQUEST`
- `device.reboot` / `device.poweroff` missing confirm -> `BAD_REQUEST`
- `input.key` invalid key -> `BAD_REQUEST`; deprecated `action` key -> `BAD_REQUEST`; valid `up`/`down`/`backspace` -> `OK`
- `input.text` missing session -> `BAD_REQUEST`; valid session step (`wifi.ssid`) -> `OK` (routed to the weak no-op -- this board's WiFi flow is built on `input.key` char/backspace instead, same rationale as lcd_085/epaper_154)
- `input.imu` missing payload -> `BAD_REQUEST`; valid payload -> `OK` (capability declared, accepted by the shared dispatcher; falls to the weak no-op since this file doesn't implement `bsp_remote_imu_event`)
- `config.wifi.set` missing ssid -> `BAD_REQUEST`
- `config.volume.set` / `config.brightness.set` out-of-range -> `BAD_REQUEST`; valid -> `OK`
- every stored response stayed within the negotiated MTU (after the payload-size fix above)

## Result

**PASS** — `PASS: BLE protocol v0.4 regression` (after the `home_focus` fix).

## Notes

- Not exercised by this script: the on-screen WiFi scan/list/password-box UX, Settings navigation, and the Gravity Ball Demo Home entry via a real BLE keyboard -- needs a live human-operated controller (Cardputer), not available in this session.
- The `input.text` `wifi.ssid` regression case still writes a test SSID (`WNRTest`) via the generic `handle_input_text()` path in `lib/ecosystem_ble/ecosystem_ble.cpp` even though this board's own UI doesn't listen for it -- overwrites this board's stored WiFi credentials (was `Laban`), same accepted-tradeoff noted on the other boards' regression docs.
