# BLE Protocol v0.4 Regression - epaper_154 - 2026-08-15

Host: Windows / Python bleak runner
Runner: `tools/ble_protocol_regression.py`

## Port and BLE identity

| Board | USB port | BLE address | Advertised name | Firmware |
|---|---:|---|---|---|
| `epaper_154` | COM9 | `AC:27:6E:D1:E8:BD` | `ECO-epaper_154-6E27AC` | `v0.7.10 (draft) / api 1.0 / built Aug 15 2026` |

Build/flash: **OK**. `check_layering.py` / `check_status_sync.py`: **PASS**.

## Advertised capabilities (`sys.info` / `device_info`)

`display, touch, audio.out, audio.in, storage.sd, battery, wifi, input.remote.key, input.remote.text, config.wifi, ui.nav, app.demo` (12) — matches `bsp_caps.h`. Confirmed correct in the one run that got far enough to receive it.

## Result

**NOT PASSED — known, board-specific blocker, not a flashing/connectivity problem.**

Three attempts (default 3.0s response timeout, then a widened 6.0s timeout) all failed with a client-side response timeout, dying either right after connecting or partway through the fixed command sequence (consistently around/at `display.clear`).

## Root cause

`epaper_154`'s `setup()` (`src/main.cpp:173`) hands off unconditionally to `bsp_epaper_154_interactive_test_app()` (`boards/epaper_154/selftest.cpp:945`), a `while(true)` app that reruns its full 16-page selftest on every entry and never returns to the normal `loop()`. Within `run_test_page()`, a single page entry does **two** sequential full-panel EPD refreshes (~1.755s busy-wait each, confirmed via serial capture using `tools/capture_round.py`) — one for the page header, one for the page's own test — before control reaches `wait_nav_touch()`, the only point in this app that services `ecp_ble_loop()` (every ~40ms). Raising the regression script's per-command timeout to 6s (see `--response-timeout`, added to `tools/ble_protocol_regression.py` this session) did not resolve it, so the failure is not fully explained by simple queueing latency across a single refresh window — something more specific is stalling delivery, most likely BLE notification service being starved during the SPI-bus-heavy portions of the refresh rather than during the yielding busy-wait itself.

The actual physical EPD write path (`boards/epaper_154/epd_factory.cpp`) is explicitly documented in its own header comment as a byte-for-byte vendor reference kept deliberately unmodified beyond a listed set of exceptions, for diagnostic integrity — it was intentionally **not** patched to poll BLE mid-refresh as part of this pass.

## Recommendation

Treat as a known gap requiring a dedicated follow-up, not something to fix inside a verification-only pass:
- Decide whether `epd_factory.cpp`'s "don't touch" constraint can be relaxed for a BLE-service hook, or
- Restructure `bsp_epaper_154_interactive_test_app()` to service BLE between the header-draw and test-run refreshes (a smaller, non-`epd_factory.cpp` change), or
- Accept that this board's BLE protocol conformance can only be verified while it's *not* running the interactive selftest app (e.g., a future `epaper_154_ble_test`-style build variant that skips straight to the normal `loop()`).

## Tooling change made this session

`tools/ble_protocol_regression.py` gained a `--response-timeout` flag (default unchanged at 3.0s) to support boards with slower blocking operations. Used here at `6.0`; did not resolve the failure, but is retained as a generically useful option for future runs.
