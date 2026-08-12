# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Comments

Write code comments in English by default, to avoid mojibake (garbled characters) in editors/terminals that don't handle non-ASCII encodings reliably.

## What this repo is

A single PlatformIO repository hosting **five independent Waveshare ESP32-S3 board support packages (BSPs)** plus one BLE controller firmware (M5Stack Cardputer), all sharing a common hardware-abstraction contract. Boards do not share application code — they share the `bsp_*` C API contract in `lib/bsp_api/` and its default implementation in `lib/bsp_core/`.

## Build / lint commands

```bash
# Build a single board (env names match boards/<id>/)
pio run -e lcd_085
pio run -e touch_lcd_154
pio run -e epaper_154
pio run -e amoled_206
pio run -e geek
pio run -e cardputer          # BLE controller, not a board BSP

# Flash + serial monitor (115200 baud)
pio run -e <env> --target upload --target monitor

# Static gates (must pass before any commit that touches boards/, lib/bsp_*, or platformio.ini)
python tools/check_layering.py      # layering violations (see below)
python tools/check_status_sync.py   # [OK]/[REF]/[DOC] and capability-macro drift (see below)

# Full local CI equivalent: layering + status-sync + build all 5 board envs
powershell tools/verify.ps1

# BLE protocol regression (controllers/cardputer <-> lib/ecosystem_ble)
python tools/ble_protocol_regression.py
```

There is no unit-test framework in `test/` — that directory currently holds design notes, not PlatformIO Unity tests. Verification of board behavior is done via on-device selftest logs (`bsp_selftest_*`), not host-side tests.

## Architecture

### Layering (enforced by `tools/check_layering.py`)

```
controllers/cardputer/, lib/ecosystem_ble/, lib/ecosystem_protocol/   BLE-only, board-agnostic
                              │  calls bsp_* only
lib/bsp_api/                  the abstract C contract (bsp.h, bsp_types.h, bsp_version.h)
                              │  implemented by
lib/bsp_core/                 shared implementation (selftest counters, ui_widgets, defaults)
                              │  board-specific overrides in
boards/<id>/                  board.cpp implements bsp_*; owns BSP_PIN_* and driver symbols
                              │  low-level codec/peripheral drivers
lib/es8311/, lib/es7210/      driver libraries, must not know about BSP_PIN_* or bsp_pins.h
```

Rules the gate enforces: `src/` and `lib/bsp_core/` must never reference `BSP_PIN_*` or display-driver symbols (LovyanGFX/GxEPD/etc.) directly; `lib/es8311/` and `lib/es7210/` must never include `bsp_pins.h`. This keeps board-specific pin/driver knowledge confined to `boards/<id>/`.

### The `bsp_*` contract

Every board implements the same C API declared in `lib/bsp_api/bsp.h` (board init/power, buttons, selftest reporting, UI abstraction, optional peripherals gated by capability macros). Ecosystem/controller code calls only this API and never touches board internals — that's what lets one Cardputer BLE firmware drive any of the five boards identically.

### Per-board directory contract (see `docs/PORTING_GUIDE.md`)

Each `boards/<id>/` must contain:
- `bsp_caps.h` — board identity, semver (`BSP_BOARD_VER_*`), maturity (`draft`/`verified`/`stable`), and `BSP_HAS_*` capability macros
- `bsp_pins.h` — every `#define` tagged `[OK]` (bench-verified), `[REF]` (cross-referenced from schematic/vendor code), or `[DOC]` (vendor doc only, unverified)
- `board.cpp` (+ peripheral `.cpp`/`.h` files implementing the `bsp_*` symbols for that board)
- `docs/SOURCES.md` and `docs/hardware_config.md`
- `CHANGELOG.md` with a "verification snapshot" and a non-empty "unverified / outstanding" section for any release-tagged version

A capability macro `BSP_HAS_X = 1` is a promise to upstream callers that `bsp_x_*` is both wired **and** implemented — not just that the chip exists on the schematic. `check_status_sync.py` rule R6 enforces "macro implies symbol family exists" (via the `CAP_IMPL` table in that script — adding a new `BSP_HAS_*` macro requires adding a row there or the gate silently stops checking it); it does not detect stub (`{}`) implementations.

### Versioning (full spec: `docs/VERSIONING.md`)

Seven independently-versioned units: `lib/bsp_api/` (contract) and each of the 5 boards each carry their own semver + CHANGELOG + git tag prefix (`bsp-api/`, `lcd_085/`, etc.). `lib/bsp_core/` is not separately versioned — it follows the contract version.

Hardware-BSP semver deviates from normal semver in one critical way: **any correction to an already-published pin number, geometry parameter, or register sequence is MAJOR**, because downstream code compiles and runs unchanged but behaves wrong. While a board's maturity is `draft` (version pinned to `v0.x`), such corrections are recorded as MINOR instead (no MAJOR available under 1.0), but the CHANGELOG entry must carry an explicit `### 撤回` (retraction) section with old→new values — this is a hard requirement, not stylistic.

Maturity gate: a board can only claim `verified` (`v1.0.0`+) when every `BSP_HAS_*` capability has a real on-device verification record, every pin `bsp_pins.h` macro touching those capabilities is `[OK]`, and `check_status_sync.py` passes. See `docs/BOARD_MATRIX.md` for current per-board status — it is a transcription of each `bsp_caps.h`/`docs/hardware_config.md`, not an independent source of truth.

### Commit convention (see `docs/VERSIONING.md` §6.2)

Conventional Commits with scope = the versioned unit (`lcd_085`, `touch_lcd_154`, `epaper_154`, `amoled_206`, `geek`, `api`, `core`, `drivers`, `repo`). Any commit claiming on-device verification must include a `Verified-On:` trailer (hardware, date, PASS/WARN/FAIL counts).

### Controller firmware (`controllers/cardputer/`)

M5Stack Cardputer-Adv acts as a BLE central / input transmitter, talking to any board over the shared protocol in `lib/ecosystem_protocol/` and `lib/ecosystem_ble/`. It is architecturally a "pass-through" input device (keyboard + IMU), not a board BSP, and is not subject to the `boards/` layering rules.

### Remote Controller Boundary Constitution

The Cardputer/controller is a remote peripheral, not a remote application UI. After connecting to a board, the controller may discover devices, connect, disconnect, show minimal link status, and forward user input events. Except for the reserved local escape gesture `FN+\`` (the Cardputer has no physical ESC key, so the top-left backtick key doubles as one), all keys belong to the connected board.

The controller must not own, mirror, edit, or infer board-owned business state such as WiFi SSID/password fields, text buffers, menu focus semantics, or submit behavior. The board owns UI state, input interpretation, business logic, persistence, and display output.

For natural remote operation, `input.key` is the primary path. Higher-level operations such as `input.text`, `config.wifi.set`, and `state.get` are management or automation APIs (phone app paste, test scripts), not the default Cardputer keyboard path. Full rationale and migration notes: `AGENTS.md` and `docs/BLE_PROTOCOL_V0_3_DRAFT.md`.

## Key docs to check before non-trivial changes

- `docs/BOARD_MATRIX.md` — current capability/verification status per board (derived, not authoritative — `bsp_caps.h` is)
- `docs/VERSIONING.md` — full semver/maturity/changelog rules summarized above
- `docs/PORTING_GUIDE.md` — steps for adding a new board
- `docs/EVALUATION.md` — acceptance criteria referenced by the selftest counters and status-sync gate
- `docs/SOURCE_HARVESTING.md` — how `[OK]`/`[REF]`/`[DOC]` pin evidence is gathered and why it matters
- `docs/BLE_PROTOCOL_V0_3*.md` — current BLE wire protocol between Cardputer and boards
