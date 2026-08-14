# PC-side simulation (no hardware required)

Two independent tools let you debug logic and UI on this machine instead of
flashing real boards and relaying results verbally. They cover different
things and don't overlap:

| | covers | boards |
|---|---|---|
| **Wokwi** | boot, `bsp_selftest_*`, serial logs, BLE advertising, button/input logic | all 5 |
| **Native SDL sim** | pixel-accurate UI rendering | `lcd_085` only (pilot); `touch_lcd_154` is a straightforward repeat, others need refactors first — see [Roadmap](#roadmap--whats-not-done) |

Neither requires touching a real board. Both produce output as plain files
(serial logs, screenshots) that an agent can `Read` directly — that's the
point, not just something the user watches on their own screen.

## Wokwi (all 5 boards)

Each `boards/<id>/wokwi/diagram.json` wires an ESP32-S3 devkit part with
`"serialInterface": "USB_SERIAL_JTAG"` — required because this repo builds
with `ARDUINO_USB_MODE=1`/`ARDUINO_USB_CDC_ON_BOOT=1`, so `Serial` goes over
native USB-CDC/JTAG, not the UART pins Wokwi's default serial monitor
listens on. Without that attr you get a silent, empty serial log (exit code
42 at timeout, no error) — this bit us once, don't remove it.

No display part is wired for any board yet. Wokwi has no matching part for
GC9107 (`lcd_085`), CO5300 (`amoled_206`), or SSD1681 (`epaper_154`); a
generic `wokwi-ili9341` could stand in for the ST7789-class panels
(`touch_lcd_154`, `geek`) but hasn't been tried. Boards still run full
logic/serial without one.

### Setup (one-time)

`wokwi-cli` is installed at `~/.wokwi/bin` (via `iwr
https://wokwi.com/ci/install.ps1 -useb | iex`). Your token lives in
`~/.wokwi/token.env` (outside the repo, plaintext) — never commit it.

### Running headless

```powershell
$env:WOKWI_CLI_TOKEN = Get-Content "$env:USERPROFILE\.wokwi\token.env" -Raw
wokwi-cli `
  --elf .pio\build\<env>\firmware.elf `
  --diagram-file boards\<board>\wokwi\diagram.json `
  --timeout 15000 `
  --serial-log-file <path-to-log>
```

Build the firmware first (`pio run -e <env>`) — Wokwi runs the compiled
`.elf`, it doesn't build for you. `<env>`/`<board>` pairs: `lcd_085`,
`touch_lcd_154`, `epaper_154`, `amoled_206`, `geek` (env and board dir names
match).

Exit code 42 at timeout is normal (the process ran to the timeout, not a
crash). Read the serial log file afterward for boot/selftest/BLE output.

Add `--screenshot-file <path>` / `--screenshot-time <ms>` if a display part
is ever wired for a board.

### A safety check will correctly fire here

`epaper_154`'s board-fingerprint guard refuses to drive EPD pins when it
sees Wokwi's simulated flash/PSRAM (4MB/none) instead of the real
board's (8MB/8MB). That's the same guard that protects real hardware from
wrong-board flashes — expected, not a bug.

### Interactive use

The same `diagram.json` files work with the Wokwi VS Code extension or
wokwi.com if you (the user) want to watch live and click virtual buttons —
no separate config needed.

## Native SDL simulator (`lcd_085`)

See [boards/lcd_085/sim/README.md](../boards/lcd_085/sim/README.md) for
setup and usage. Short version: `pio run -e lcd_085_sim -j 1` then run
`.pio\build\lcd_085_sim\program.exe` — opens a real window rendering the
exact same `bsp_ui_*`/`bsp_display_*` code the hardware build uses.

## Roadmap / what's not done

- **`touch_lcd_154` native sim** — same LovyanGFX/`Panel_sdl` pattern as
  `lcd_085`; repeat the steps in `boards/lcd_085/sim/README.md` against
  `boards/touch_lcd_154/`.
- **`amoled_206` native sim** — this board uses Arduino_GFX, not
  LovyanGFX, and has no bundled SDL backend. Needs a custom host canvas
  shim so `ui_pages.cpp`'s `render_*(Arduino_GFX&, ...)` functions can draw
  somewhere on the desktop, plus stubs for Arduino `String`/`millis()` used
  in `ui_widget.cpp`'s button-animation code. This is the board the
  dino-jump runner game lives on — it's the one that would benefit most,
  and is the natural next step if UI iteration on that game is the goal.
- **`epaper_154` / `geek` native sim** — blocked on a real refactor first:
  both currently interleave raw ESP-IDF/bit-banged SPI calls directly with
  the framebuffer drawing math in the same files, with no "compute buffer"
  vs. "push to hardware" separation to hook a host backend into.
- **Wokwi display parts** — no board has one wired yet; worth trying
  `wokwi-ili9341` as a stand-in for the two ST7789-class boards
  (`touch_lcd_154`, `geek`) if visual (not just logic/serial) debugging via
  Wokwi becomes worthwhile.

## Incidental fix that made this possible

`src/main.cpp` used to `#include` `ecosystem_ble.h` indirectly through a
macro (`#include ECOSYSTEM_BLE_HEADER`). PlatformIO's Library Dependency
Finder can't see through macro-indirected includes via its static regex
scan, so on a clean `.pio/build` cache this silently broke `lcd_085`,
`geek`, and `touch_lcd_154` (it happened to work for `amoled_206`/
`epaper_154` only because each has an unrelated literal
`#include "ecosystem_ble.h"` elsewhere in its own board directory, masking
the bug). Fixed by using a literal `#include` guarded by
`#if !(defined(BSP_AUDIO_PIPELINE_APP) && BSP_AUDIO_PIPELINE_APP)` instead.
This was necessary for `lcd_085_sim` to build at all, and is a general
build-reliability fix independent of simulation work.
