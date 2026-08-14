# lcd_085 desktop simulator (env:lcd_085_sim)

Runs `boards/lcd_085/display.cpp` unmodified against an SDL window instead of
the real GC9107 panel over SPI. Use this to iterate on `bsp_ui_*` /
`bsp_display_*` drawing code without flashing hardware.

## One-time setup (Windows / MSYS2)

Needs SDL2 dev headers/libs on disk (not on PATH — the env's `build_flags`
point straight at the MSYS2 install path):

```powershell
pacman -S mingw-w64-x86_64-SDL2
```

`platformio.ini`'s `[env:lcd_085_sim]` expects them at
`C:/msys64/mingw64/include/SDL2` and `C:/msys64/mingw64/lib`. If your MSYS2
lives elsewhere, edit those two `-I`/`-L` paths.

## Build and run

```powershell
pio run -e lcd_085_sim -j 1
.\.pio\build\lcd_085_sim\program.exe
```

`-j 1` (serial build) is required — parallel builds of this env are flaky on
Windows/MinGW/SCons (objects fail with a bare `Error 1`, no diagnostic text).
This is a toolchain quirk, not a code defect; re-running serial always
succeeds.

A window titled "LGFX Simulator" opens and renders whatever
`boards/lcd_085/sim/sim_main.cpp`'s `setup()` calls — currently the
calibration ruler pattern, two status lines, a printf line, and a progress
bar. Close the window to exit.

## How it works

- `boards/lcd_085/display.h` / `display.cpp` each carry a `#if defined(BSP_HOST_SIM)`
  branch: `BspLGFX` wraps `lgfx::Panel_sdl` instead of `Panel_GC9107` +
  `Bus_SPI`. Everything downstream (`lcd.fillRect(...)`, `bsp_ui_printf`,
  etc.) is the same code path as the real board.
- `display.cpp` does **not** `#include "display.h"` — it independently
  redefines its own local copy of `BspLGFX`. If you change one, change the
  other by hand (pre-existing repo pattern, not introduced by the sim).
- `sim_main.cpp` is the host `main()` — LovyanGFX's `Panel_sdl::main()` owns
  the event loop; your `setup()`/`loop()` run inside it.
- `[env:lcd_085]` (the real hardware env) explicitly excludes
  `boards/lcd_085/sim/` from its `build_src_filter` — don't remove that
  exclusion, or `sim_main.cpp`'s `main()`/`loop()` collide with Arduino's.

## Extending / repeating for another board

`touch_lcd_154` uses the same LovyanGFX stack and is the natural next board
to repeat this pattern for (add a `BSP_HOST_SIM` branch to its `display.h`/
`display.cpp`, a `sim/sim_main.cpp`, and a `[env:touch_lcd_154_sim]` block
mirroring this one).

`amoled_206` (Arduino_GFX) and `epaper_154`/`geek` (no graphics library,
hardware pushes inlined into the same files as the drawing math) cannot use
this pattern as-is — see `docs/PC_SIMULATION.md` for what each needs first.
