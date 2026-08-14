# amoled_206 desktop simulators (env:amoled_206_sim*)

Four separate SDL-window sims, one per feature, each running the real
logic and drawing code the hardware build uses instead of the CO5300
AMOLED panel:

- **`amoled_206_sim`** — dino-jump Runner
  (`boards/amoled_206/runner_logic.cpp` +
  `boards/amoled_206/ui_pages/runner_page.cpp`). Use this to iterate on
  jump/collision tuning without flashing hardware.
- **`amoled_206_sim_racing`** — tilt-steered Racing
  (`boards/amoled_206/racing_logic.cpp` +
  `boards/amoled_206/ui_pages/racing_page.cpp`). Left/Right arrow keys
  substitute for the Cardputer's BLE tilt input (held = fixed tilt
  magnitude, released = neutral). Use this to iterate on steering/spawn
  tuning without a real Cardputer connected over BLE.
- **`amoled_206_sim_wifi`** — WiFi-setup state machine
  (`boards/amoled_206/wifi_setup_logic.cpp`, rendered by a sim-only
  simplified panel in `sim/wifi_sim_main.cpp` — real hardware keeps its
  own `AmoledButton`-based `render_wifi_modal` in `ui_pages.cpp`, not
  reused here, since that render function is still `AmoledButton`/
  `Palette`-dependent and not host-portable; only the *state machine* is
  shared). Type to enter SSID/password, Tab to switch fields, Enter to
  submit. Since a PC can't do a real WiFi association, while the state is
  `Connecting` press **C**/**F** to simulate a connect success/failure —
  everything else (field text, focus, the Idle/Connecting/Connected/Failed
  states themselves) is the real logic, not a mock.
- **`amoled_206_sim_note`** — Notepad buffer
  (`boards/amoled_206/note_logic.cpp` +
  `boards/amoled_206/ui_pages/note_page.cpp`, wrap included). Type to enter
  text (SDL text input substitutes for the Cardputer's local
  `input.key` char events), Backspace to delete.

**Scope: one feature each.** None of these are a full-app simulator — the
home menu, settings shell, audio, IMU, touch, and BLE parts of
`interactive_test.cpp` are not built or runnable here. See
`docs/PC_SIMULATION.md` for why (that file's global-state UI machine is not
practically portable to host; each feature was split out specifically
because its logic and rendering were self-contained enough to extract).

## One-time setup (Windows / MSYS2)

Same SDL2 requirement as the `lcd_085` sim — see
[boards/lcd_085/sim/README.md](../../lcd_085/sim/README.md) for the
`pacman -S mingw-w64-x86_64-SDL2` step. All four `[env:amoled_206_sim*]`
entries in `platformio.ini` point at `C:/msys64/mingw64/include/SDL2` and
`C:/msys64/mingw64/lib`; edit those paths if your MSYS2 install lives
elsewhere.

Building via PlatformIO from a plain `bash`/git-bash shell has been seen to
fail `cc1plus`/the assembler silently (exit 1, zero stderr) even though
`g++ --version` works fine there — PATH resolves to the same
`mingw64/bin/g++.exe` either way, but subprocess spawning behaves
differently. Building from PowerShell works. If a sim build here fails with
no error text at all, retry from PowerShell before assuming the code is
broken.

## Build and run

Runner:

```powershell
pio run -e amoled_206_sim -j 1
.\.pio\build\amoled_206_sim\program.exe
```

Racing:

```powershell
pio run -e amoled_206_sim_racing -j 1
.\.pio\build\amoled_206_sim_racing\program.exe
```

WiFi setup:

```powershell
pio run -e amoled_206_sim_wifi -j 1
.\.pio\build\amoled_206_sim_wifi\program.exe
```

Notepad:

```powershell
pio run -e amoled_206_sim_note -j 1
.\.pio\build\amoled_206_sim_note\program.exe
```

`-j 1` for the same reason as `lcd_085_sim`: parallel MinGW/SCons builds
are flaky on this toolchain, not a code issue.

Runner controls: **Space / Enter / Up** = jump (or restart after a crash),
**Esc** or closing the window = exit.

Racing controls: **Left / Right** (held) = steer, **Space / Enter** =
start/retry, **Esc** or closing the window = exit.

WiFi setup controls: type to enter text, **Tab** = switch SSID/Password
field, **Enter** = submit (begin connect), **C** / **F** while Connecting =
simulate connect success/failure, **Esc** or closing the window = exit.

Notepad controls: type to enter text, **Backspace** = delete, **Esc** or
closing the window = exit.

## Known limitation: no on-screen text

`boards/amoled_206/sim/host_gfx.h` is a minimal stand-in for
`Arduino_GFX` — it implements the drawing primitives the Runner page
actually calls (fillRect, fillRoundRect as a plain rect, drawFastHLine/
VLine, fillCircle) but does **not** rasterize font glyphs. `print()` logs
the string to the terminal (with cursor position) instead, and draws a
translucent placeholder bar so you can still see where text would sit.
Score/best/labels are readable in the terminal next to the window, not on
screen. This was a deliberate scope cut: the tool exists to debug jump/
collision geometry, which doesn't need readable on-screen text.

Corners are also drawn square, not rounded (`fillRoundRect`/`drawRoundRect`
ignore the radius argument) — cosmetic only, doesn't affect hitboxes.

## How it works

- `boards/amoled_206/runner_logic.h`/`.cpp` — the game state and physics
  (`runner_reset`, `runner_jump`, `runner_step`), extracted verbatim out of
  `interactive_test.cpp` so it has zero Arduino/BSP dependency (just
  `<stdint.h>` and a caller-supplied `now_ms` instead of calling `millis()`
  internally). `interactive_test.cpp` now calls these same functions,
  passing `millis()` — real-board behavior is unchanged.
- `boards/amoled_206/ui_pages/runner_page.cpp` — `render_runner_app()`,
  extracted out of `ui_pages.cpp` (which still hosts the other pages) so it
  can be compiled alone without pulling in `AmoledButton`/icons/fonts.
- `boards/amoled_206/ui_pages/ui_pages.h` and `boards/amoled_206/ui_draw_utils.h`
  each gained a `#if defined(BSP_HOST_SIM)` branch that swaps
  `Arduino_GFX_Library.h`/`ui_widget.h` for `sim/host_gfx.h` — same pattern
  as `boards/lcd_085/display.h`.
- `sim/sim_main.cpp` is the host `main()`: SDL event loop, keyboard →
  `runner_jump()`, `runner_step()` each tick, `render_runner_app()` when a
  redraw is needed.
- `boards/amoled_206/racing_logic.h`/`.cpp` and
  `boards/amoled_206/ui_pages/racing_page.cpp` mirror the Runner split
  exactly (`racing_reset`, `racing_set_tilt`, `racing_step`), except the
  steering axis is a caller-fed `tilt_ax` instead of an internal jump
  physics state.
- `sim/racing_sim_main.cpp` is the Racing sim's host `main()`: SDL event
  loop, Left/Right key down/up → a held `tilt_ax` value fed to
  `racing_set_tilt()`, `racing_step()` each tick,
  `render_racing_app()` when a redraw is needed.
- `boards/amoled_206/wifi_setup_logic.h`/`.cpp` — the WiFi-setup state
  machine (`wifi_setup_reset`, `wifi_setup_append_char`/`_backspace`,
  `wifi_setup_set_focus`, `wifi_setup_set_ssid_text`/`_pass_text`,
  `wifi_setup_begin_connect`, `wifi_setup_on_connect_result`), plain
  `char[]` fields instead of Arduino `String` so it has zero Arduino/BSP
  dependency. Unlike Runner/Racing, the real board's `render_wifi_modal`
  (in `ui_pages.cpp`) was **not** made host-portable — it's still
  `AmoledButton`/`Palette`-based and unchanged in shape, just now reads
  from `WifiSetupState`'s `char*` fields instead of `String&`. The sim
  gets its own simplified renderer (`render_wifi_sim` inside
  `sim/wifi_sim_main.cpp`) built from `ui_draw_utils.h` primitives
  directly. Only the state machine is shared between hardware and sim,
  not the on-screen look.
- `boards/amoled_206/note_logic.h`/`.cpp` — the Notepad buffer
  (`note_reset`, `note_append_char`, `note_backspace`, `note_set_text`),
  same `char[]`-based shape. `boards/amoled_206/ui_pages/note_page.cpp` —
  `render_note_app()`, extracted out of `ui_pages.cpp` the same way as
  Runner/Racing, now taking `const char*` instead of `const String&` so it
  compiles for both targets unchanged, plus fixed-width line wrapping
  (previously a single fixed-position line with no wrap).
- `[env:amoled_206]` (real hardware) excludes `boards/amoled_206/sim/` from
  its `build_src_filter` — don't remove that exclusion, or any of the four
  sim `main()` functions collides with Arduino's.

## Jump/collision bug: found and fixed via user playtesting on the sim

Three real bugs, found by building this sim and having the user play-test
it (not by guessing from the source):

1. **Hitbox wider than the sprite.** The visual dino sprite in
   `runner_page.cpp` is drawn at `dino_w = 24`, but the collision box in
   `runner_logic.cpp` used `dino_w = 28` with a 4px inset on each side. The
   inset canceled out on the left edge but not the right, so the hitbox's
   right edge sat 4px past the visible sprite — "collided when it visually
   wasn't touching yet." Fixed: `dino_w` now matches the sprite (24).
2. **Jump too short for the tallest obstacle.** `dino_vy = -235` only
   cleared ~38px of rise, but `obstacle_h` could roll up to 41px — an
   unclearable obstacle even with perfect timing. Fixed: `dino_vy = -270`
   (~51px rise).
3. **Obstacle height was randomized, which isn't how this genre works.**
   `runner_spawn_obstacle` picked `obstacle_h` from a continuous 24-41
   range. Classic runners (Chrome dino included) keep obstacle height
   fixed — only width/spacing varies for visual interest — and use speed
   as the sole difficulty ramp, so one tuned jump clears every obstacle
   forever. A random height meant taller-than-average rolls needed a
   bigger jump than any fixed `dino_vy` could give, so difficulty spiked
   randomly instead of ramping predictably. Fixed: `obstacle_h` is now a
   fixed `28`.
