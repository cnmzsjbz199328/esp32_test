# BLE Protocol v0.4 Regression - epaper_154 - 2026-08-15

Host: Windows / Python bleak runner
Runner: `tools/ble_protocol_regression.py`

## Port and BLE identity

| Board | USB port | BLE address | Advertised name | Firmware |
|---|---:|---|---|---|
| `epaper_154` | COM9 | `AC:27:6E:D1:E8:BD` | `ECO-epaper_154-6E27AC` | `v0.8.0 (draft) / api 1.0 / built Aug 15 2026` |

Negotiated MTU: 259.

## Advertised capabilities (`sys.info` / `device_info`)

`display, touch, audio.out, audio.in, storage.sd, battery, wifi, input.remote.key, input.remote.text, config.wifi, ui.nav, app.demo` (12) — matches `bsp_caps.h`.

## Commands covered

Full v0.4 command set (`sys.*`, `state.get`, `ui.message`, `display.clear`, `led.set` (UNSUPPORTED, expected — no `led.rgb`), malformed-input cases, `device.reboot`/`device.poweroff` confirm gate, `input.key`/`input.text`/`input.imu` (UNSUPPORTED, expected — no `input.remote.imu`), `config.wifi.set`, `config.volume.set`/`config.brightness.set` (UNSUPPORTED, expected — neither capability declared)). Every stored response stayed within the negotiated MTU. Result ends with `PASS: BLE protocol v0.4 regression` at the script's **default** 3.0s response timeout — no widening needed after the fixes below.

## Result

**PASS.** This board previously could not complete the regression at all (see prior revision of this file / git history). Root-caused and fixed on real hardware this session — three separate, real bugs, not one:

1. **Boot never reached the normal `loop()`.** `setup()` unconditionally handed off to `bsp_epaper_154_interactive_test_app()`, a `while(true)` 16-page selftest that only services `ecp_ble_loop()` between pages, not during each page's ~1.755s EPD refresh. Fixed by setting `BSP_EPAPER_INTERACTIVE_TEST_APP` to `0` in `bsp_caps.h` (v0.8.0).
2. **A leftover default then took over.** With the interactive app off, `src/main.cpp`'s `BSP_DISPLAY_BOOT_CALIBRATION` default (`1` when unset) kicked in, running a 15s touch-wait + `delay(3000)` on every boot before BLE even started. Fixed by explicitly setting `BSP_DISPLAY_BOOT_CALIBRATION 0` in `bsp_caps.h`, matching `amoled_206`'s existing convention.
3. **The one-time selftest could crash-loop.** `test_touch_press_window()` (8s wait), `test_touch_quadrants()` (20s wait), and `test_buttons_dynamic()` (12s wait) in `boards/epaper_154/selftest.cpp` never fed the task watchdog (`esp_task_wdt_init(30s, panic=true)` in `src/main.cpp`) during their blocking wait loops. Unattended, cumulative selftest time exceeded 30s and the board hard-aborted and rebooted — repeatedly, forever. Fixed by adding `esp_task_wdt_reset()` inside each wait loop, plus between every test call in `bsp_selftest_board_specific()` as a second line of defense.
4. **A real protocol-layer race, shared by all boards.** `lib/ecosystem_ble/ecosystem_ble.cpp`'s command handoff used a single-slot pending buffer (`s_cmd_pending`). Several handlers (`handle_ui_message`, `handle_display_clear`) ack the command with `notify_empty_ok()` *before* doing their own slow follow-up work (a physical display flush), but `process_pending_command()` only cleared the pending flag after the handler fully returned. A client that immediately sends its next command after receiving the ack would have that write land while the slot was still "occupied" by the still-flushing previous command, and it was silently dropped (`[ecp] cmd dropped (queue full)`) with no response ever sent. Every board has this code path; only `epaper_154`'s ~1.755s EPD refresh made the window wide enough to reliably lose the very next command. Fixed by converting the single-slot buffer into a 3-slot lock-free SPSC ring queue in `ecosystem_ble.cpp` (`CMD_QUEUE_SLOTS = 3`) — no board-specific or handler-level changes needed.

## Verification of the shared fix (item 4) across the fleet

`lcd_085`, `touch_lcd_154`, and `geek` were rebuilt, reflashed, and re-run through the full regression after the `ecosystem_ble.cpp` change; all three still end in `PASS: BLE protocol v0.4 regression` with no behavior change (their refreshes are fast enough that the original bug never manifested for them). `amoled_206` and `cardputer` were confirmed to still build cleanly (`cardputer` does not link `ecosystem_ble` at all, since it's a BLE central, not a peripheral).

## Notes

- `state.get` reported `wifi.configured: false` throughout — no real stored WiFi credentials were at risk from the `input.text` `wifi.ssid` regression case on this board.
- The now-unused `bsp_epaper_154_interactive_test_app()` code path (16-page manual on-device selftest with touch nav) is still present and can be re-enabled by flipping `BSP_EPAPER_INTERACTIVE_TEST_APP` back to `1` for manual visual bring-up/diagnosis.
