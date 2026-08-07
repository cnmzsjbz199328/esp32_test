---
name: waveshare-esp32-bsp-consumer
description: Use this when starting or modifying a concrete ESP32 project from this multi-board Waveshare BSP repo, especially when the task asks whether a board can support a feature such as WiFi download, SD/TF storage, USB disk/MSC, display UI, touch, audio, IMU, battery, or pin/header I/O. It guides Codex to consume board capabilities, physical-test evidence, and deferred-test gaps without copying stale pin facts or treating selftest logs as app APIs.
---

# Waveshare ESP32 BSP Consumer

## Overview

This is a thin consumer workflow. The truth stays in `boards/<id>/`, `docs/`, `baseline/`, and `lib/bsp_api/`; this skill tells Codex how to read those sources before building an application repo.

Use it to turn "I want this board to do X" into one of three outcomes: consume an existing `BSP_HAS_*`/`bsp_*` contract, implement the missing BSP interface first, or mark the feature as requiring new hardware validation.

## First Reads

For any app project, read in this order:

1. `boards/<id>/board_profile.json`, when present. Treat it as a machine-readable summary, not as the source of truth.
2. `boards/<id>/bsp_caps.h`. `BSP_HAS_X=1` means the external feature exists and the `bsp_*` interface is implemented.
3. `lib/bsp_api/bsp.h` and the board implementation files for the callable API.
4. `boards/<id>/docs/hardware_config.md`, `boards/<id>/docs/SOURCES.md`, and `baseline/selftest_<id>.log` for evidence and deferred tests.
5. `docs/BOARD_MATRIX.md` only for a cross-board overview.

Do not parse `baseline/*.log` from application code. Logs are evidence for humans and agents; apps consume `BSP_HAS_*` macros and `bsp_*` functions.

## Workflow

1. Identify the target board ID and app repo. If the app repo is separate, keep the BSP repo as the foundation and avoid copying board facts by hand.
2. Map the requested feature to a capability:
   - Display UI: `BSP_HAS_DISPLAY` plus display/UI functions.
   - Backlight control: `BSP_HAS_BACKLIGHT` plus `bsp_backlight*`.
   - SD/TF storage: `BSP_HAS_SDCARD` plus `bsp_sd_*`.
   - WiFi networking: `BSP_HAS_WIFI`; still validate credentials, TLS/time, and storage separately.
   - USB flash drive/U disk: require an explicit USB Host/MSC capability and hardware validation. USB CDC/JTAG success is not evidence for MSC Host.
   - Header UART/I2C/ADC/GPIO: require both pin evidence and the external test state.
3. If the capability is `1`, use the BSP API and still check evidence for hardware caveats.
4. If the hardware is verified but the capability is `0`, implement the BSP interface first, update `bsp_caps.h`, update matrix/profile/changelog, then build the app.
5. If the evidence is `[REF]`, `[DOC]`, `warn`, or `deferred`, add a small validation step before relying on it in the app.
6. Run the repo gates before handing off changes:

```bash
python tools/check_status_sync.py
python tools/check_layering.py
pio run -e <board-id>
```

## Hard Rules

- Keep board facts in the BSP repo. Prefer include paths, submodules, packages, or a documented copy step over retyping pins in app code.
- Do not set a capability macro to `1` because a chip, socket, or pin exists. Set it only after the matching board API exists.
- Do not generalize one board's empirical result to another board. GEEK LCD geometry, 0.85 LCD offsets, and 1.54 touch/IMU findings are board-specific.
- Treat `[OK]`, `[REF]`, and `[DOC]` as evidence strength for values. Treat `BSP_HAS_*` as app interface availability. They are separate axes.
- When adding a new capability macro, also update `tools/check_status_sync.py` R6 so the gate can see it.
- Do not touch shared `lib/bsp_core/selftest.cpp` for app work unless the capability must be shared across boards and the board owners are synchronized.

## Feature Examples

For "download a cloud file over WiFi and save it on GEEK": WiFi scan is physically validated, but GEEK `BSP_HAS_SDCARD` remains `0` until `bsp_sd_*` exists. Implement or expose SD through the BSP before writing the app storage path.

For "read a U disk on GEEK": do not infer support from USB CDC/JTAG. Add and validate USB Host/MSC as a new capability line, including VBUS/OTG wiring and a real flash-drive test.

For "use header UART/I2C/ADC": read the profile and hardware config. GEEK GPIO readback and ADC responsiveness have evidence, but UART loopback, known-target I2C, and calibrated ADC voltage tests are deferred.
