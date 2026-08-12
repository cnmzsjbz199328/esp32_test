# Repository Guidelines

## Project Structure & Module Organization

This is a PlatformIO monorepo for five Waveshare ESP32-S3 board support packages plus one M5Stack Cardputer BLE controller. Board-specific firmware lives in `boards/<id>/`; each board owns its `board.cpp`, `bsp_caps.h`, `bsp_pins.h`, `CHANGELOG.md`, and `docs/` notes. Shared BSP contracts are in `lib/bsp_api/`, common implementations in `lib/bsp_core/`, and low-level drivers in `lib/es8311/` and `lib/es7210/`. Controller firmware is in `controllers/cardputer/`. `docs/` holds architecture, versioning, protocol, and porting references. `test/` currently contains design notes, not PlatformIO Unity tests.

## Build, Test, and Development Commands

Build one target with:

```bash
pio run -e lcd_085
pio run -e touch_lcd_154
pio run -e epaper_154
pio run -e amoled_206
pio run -e geek
pio run -e cardputer
```

Flash and monitor with `pio run -e <env> --target upload --target monitor`. Run static repository gates before committing changes to `boards/`, `lib/bsp_*`, or `platformio.ini`:

```bash
python tools/check_layering.py
python tools/check_status_sync.py
powershell tools/verify.ps1
python tools/ble_protocol_regression.py
```

## Coding Style & Naming Conventions

Keep comments in English to avoid encoding issues in terminals and editors. Maintain the existing C/C++ style: short functions, explicit capability checks, and board-specific knowledge confined to `boards/<id>/`. Public BSP APIs use the `bsp_*` prefix and are declared under `lib/bsp_api/`. Capability macros use `BSP_HAS_*`; board pins use `BSP_PIN_*` and must remain inside board-owned layers.

## Testing Guidelines

There is no host unit-test framework today. Verification relies on static gates, PlatformIO builds, BLE protocol regression scripts, and on-device self-test logs. When adding or changing a `BSP_HAS_*` macro, update the implementation and the `CAP_IMPL` table in `tools/check_status_sync.py` so capability drift remains detectable.

## Commit & Pull Request Guidelines

Follow the existing Conventional Commit pattern, for example `fix(api,core): ...` or `feat(ble,cardputer): ...`. Keep scopes specific to touched modules. PRs should summarize behavior changes, list boards/environments tested, mention hardware verification status, and link relevant docs or issue notes. For board releases, update the matching `CHANGELOG.md` and version metadata.

## Architecture Notes

Preserve layering: shared code calls only the `bsp_*` contract; board pin maps, display drivers, and peripheral details stay in `boards/<id>/`. Driver libraries must not include `bsp_pins.h`.
