---
name: epaper-154-app
description: Build or modify applications for the Waveshare ESP32-S3-Touch-ePaper-1.54 board in this repo. Use when the task targets epaper_154 apps such as temperature/humidity displays, RTC clocks, touch-paged dashboards, SD logging, WiFi status panels, audio prompts, battery/status screens, or when Codex must compile, upload, and inspect serial logs for this board.
---

# ePaper 1.54 App

## Overview

Use this skill for application work on `epaper_154`. The board bring-up is complete enough for app development: latest interactive evidence is `baseline/epaper_154_v0.7.10_final.log` with `TOTAL 16/16 P16 W1 F0`.

Treat board facts as living in `boards/epaper_154/`, not in app code copied from memory.

## First Reads

Read these before editing:

1. `boards/epaper_154/bsp_caps.h` for version and enabled capabilities.
2. `boards/epaper_154/bsp_pins.h` only when pin-level work is needed.
3. `boards/epaper_154/selftest.cpp`, `ui.cpp`, `touch.cpp`, `audio.cpp`, `sdcard.cpp` for reusable board APIs and tested patterns.
4. `baseline/epaper_154_v0.7.10_final.log` for the latest hardware evidence.
5. `boards/epaper_154/CHANGELOG.md` before changing version or validation claims.

## Known Good Hardware Surface

The v0.7.10 all-test app covered:

- EPD visible refresh via factory-style path, including touch-triggered `digit1` to `digit2` refresh.
- FT6336 touch register read, press detection, and four-corner coordinate path.
- I2C devices: `0x18`, `0x38`, `0x51`, `0x70`; expected selftest set `38 51 70`.
- SHTC3 temperature/humidity sensor.
- PCF85063 RTC.
- ES8311 audio output and mic input/record/replay path.
- SD_MMC 1-bit card mount and read/write/delete check.
- Battery ADC, BOOT/PWR buttons, PSRAM, Flash, WiFi scan.

`TOTAL 16/16 P16 W1 F0` means all pages ran with no fails. The one WARN is the conservative EPD `vis?` human-visible-refresh marker; the log still confirms successful EPD command chain and visible digit advance.

## App Workflow

1. Decide whether the request should replace the current test app or add a selectable app mode. For user-facing apps, prefer replacing the ePaper interactive test entry in `setup()` with a named app entry guarded by a board-specific macro.
2. Keep `bsp_board_init()` first in `setup()`, then `bsp_ui_init()`, `Serial.begin()`, and peripheral initialization as needed.
3. Use `bsp_ui_clear()`, `bsp_ui_printf()`, and `bsp_ui_flush()` for EPD screens. Do not assume realtime drawing; each screen needs an explicit flush.
4. Use `bsp_touch_init()` and `bsp_touch_read()` for touch navigation. The established convention is left half = previous/back, right half = next/advance.
5. For temperature/humidity apps, read from the existing SHTC3 command pattern in `test_shtc3_sensor()` unless a public `bsp_shtc3_*` API has been added.
6. For RTC apps, reuse the PCF85063 read pattern in `test_rtc_registers()` unless a public RTC API has been added.
7. For SD logging, use `bsp_sd_init()`, `bsp_sd_rw_check()` only for selftest, and add narrowly scoped file APIs if the app needs durable logging.
8. For audio or mic features, initialize audio before mic, following `test_audio_record_playback()`.

## Validation

Run these before handoff:

```powershell
pio run -e epaper_154
python tools\check_layering.py
python tools\check_status_sync.py
```

If hardware behavior matters, also upload and capture serial:

```powershell
pio run -e epaper_154 -t upload --upload-port COM9
```

Use `pio device list` to confirm the port. The known board MAC in current logs is `ac:27:6e:d1:e8:bc`.

When checking logs, look for the firmware version, app banner, page/result lines, `FAIL`, `WARN`, `panic`, `abort`, and `error`. Save meaningful captures under `baseline/` with the board and version in the filename.

## Versioning

For board app or validation changes:

- Bump `BSP_BOARD_VER_PATCH` in `boards/epaper_154/bsp_caps.h`.
- Add a top entry to `boards/epaper_154/CHANGELOG.md`.
- Include build commands and hardware-log evidence when the change was flashed or tested.
