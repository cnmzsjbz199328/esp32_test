# BLE Shared Foundation and Board-by-Board Delivery Plan

Date: 2026-08-11

## 1. Shared Development: BLE Protocol, Base Settings, and Test Rules

### 1.1 Baseline Decision

The BLE v0.3 foundation is achieved for discovery, connection, identity,
capability reporting, state notifications, and basic intent commands. Evidence
for `lcd_085`, `touch_lcd_154`, `epaper_154`, and `geek` is recorded in
`baseline/BLE_PROTOCOL_V0_3_REGRESSION_20260810.md`.

This is sufficient to start application experiments, but it is not yet a shared
Cardputer input API: `input.key`, text entry, and Cardputer IMU events are not
implemented. The next protocol increment is v0.4.

v0.3 is frozen except for bug fixes. Its service/characteristic UUIDs,
message envelope, 256-byte application budget, `sys.info`, `state.get`,
`ui.message`, `display.clear`, `led.set`, and `device.reboot` must stay
compatible.

### 1.2 Governing Rule: Common Contract, Optional Board Features

The protocol is common; applications and settings are capability-driven.
`sys.info.caps` is the only authority a Cardputer session may use to decide
which menu entries, controls, and tests to show. No controller UI may assume
that every board has a screen, backlight, sound, IMU, touch, or a fast-refresh
display.

| Layer | Shared across all boards | Board-specific choice |
|---|---|---|
| BLE transport | UUIDs, envelope, response codes, message budget | which optional operations are enabled |
| Identity | `sys.info`, `state.get`, state notification | reported model and capabilities |
| Settings | operation names, validation, NVS storage policy | settings shown only when supported |
| Input | semantic key/text/IMU event format | node opts into only needed event types |
| UI | status/error conventions | rendering cadence, widgets, game/test type |
| Acceptance | build, protocol error cases, no secret leakage | visible/hardware evidence suitable for that board |

Valid commands whose capability is absent must return `UNSUPPORTED`. Malformed
commands must return `BAD_REQUEST` before capability gating. This distinction is
part of the common regression suite.

### 1.3 v0.4 Optional Capability Names

Add the following canonical capability names to
`lib/ecosystem_protocol/ecosystem_protocol.h`:

| Capability | Meaning |
|---|---|
| `input.remote.key` | Node accepts semantic Cardputer key events |
| `input.remote.text` | Node accepts a short text-entry session |
| `input.remote.imu` | Node accepts Cardputer motion-control samples |
| `config.wifi` | Node supports stored WiFi provisioning |
| `config.volume` | Node has implemented audio output volume control |
| `config.brightness` | Node has implemented display/backlight brightness control |
| `ui.nav` | Node can react to remote navigation actions |
| `app.demo` | Node exposes a temporary demonstrator/test mode |

Capability names describe implemented firmware, not merely fitted hardware. In
particular, `geek` must not report `config.volume` or audio capabilities until
an audio path exists and is verified.

### 1.4 v0.4 Wire Contract

`input.key` sends semantic keys, never Cardputer scan codes:

```json
{"v":1,"rid":201,"op":"input.key","key":"action","event":"press"}
```

Allowed keys in v0.4: `up`, `down`, `left`, `right`, `enter`, `back`, `space`,
`action`, and `char`. Allowed events: `down`, `up`, `repeat`, and `press`.
`char` requires exactly one printable UTF-8 character in `char`.

`input.text` is for configuration fields such as WiFi SSID, WiFi password, and
device label. It is an explicit field session, not a raw keystroke flood:

```json
{"v":1,"rid":202,"op":"input.text","session":"wifi.ssid","text":"HomeNet","final":true}
```

`text` is limited to 96 bytes in v0.4. Password text must never appear in a
serial log, response body, state notification, or Cardputer confirmation line.

`input.imu` carries low-rate, calibrated control data. Start at 10 Hz and only
raise it after measured tests. Use integer milli-g for acceleration and integer
degrees/s for gyro; include monotonically increasing `seq`. Receivers must
tolerate lost samples and clamp unsafe values.

```json
{"v":1,"rid":203,"op":"input.imu","seq":42,"ax":12,"ay":-44,"az":1001,"gx":0,"gy":3,"gz":-1}
```

`config.wifi.set` and `config.wifi.clear` provide reusable NVS-backed network
configuration. The `OK` response means credentials were accepted, not that DHCP
has completed. Connection progress is reported through a compact optional
`wifi` state member. Passwords are never reported.

### 1.5 Base Settings Contract

Base Settings is a capability-filtered service and Cardputer view, not a fixed
list copied into each board firmware.

| Setting | BLE operation/state | Display condition | Notes |
|---|---|---|---|
| WiFi provisioning | `config.wifi.set`, `config.wifi.clear`, `wifi` state | `config.wifi` | NVS storage; Cardputer provides full keyboard text entry |
| Volume | `config.volume.set`, `settings.volume` state | `config.volume` | 0..100; do not show on `geek` |
| Brightness | `config.brightness.set`, `settings.brightness` state | `config.brightness` | only where a real brightness API exists |
| Device label | `input.text` with `device.label` | `input.remote.text` and supported label storage | optional v0.4 follow-up |

The controller must display unavailable settings as absent, not as disabled
controls. This keeps a short e-paper menu and a full AMOLED menu equally
truthful.

### 1.6 Shared Implementation Order and Global Acceptance

1. Add v0.4 operation/capability constants and parser validation skeletons.
2. Implement a reusable NVS settings service: WiFi first, then volume and
   brightness behind real BSP APIs.
3. Refactor Cardputer into reusable scan, device-detail, settings, text-entry,
   and input-publisher modules.
4. Add the board plans below one board at a time. Each board only enables
   capabilities that it implements and demonstrates.
5. Extend `tools/ble_protocol_regression.py` with v0.4 malformed and
   valid-but-unsupported command cases.

Global done conditions:

- All relevant PlatformIO environments build.
- Existing v0.3 regression remains passing.
- Every v0.4 operation has `BAD_REQUEST`, `UNSUPPORTED`, and success coverage.
- A freshly flashed supported board can be configured over Cardputer BLE with
  no hardcoded WiFi credential requirement.
- Credentials never appear in logs, state, responses, screenshots, or baseline
  evidence.

## 2. Cardputer: Controller, Keyboard, IMU, and Base Settings UI

Role: controller rather than downstream display target. It scans, connects,
reads `sys.info.caps`, and dynamically exposes only the remote functions the
selected node supports.

Development tasks:

- Split `controllers/cardputer/main.cpp` into controller UI, BLE session,
  keyboard publisher, IMU publisher, and text-entry modules.
- Add device detail pages: Actions, Base Settings, and Diagnostics.
- Map keys semantically: arrows for navigation, `enter`/`space` for action,
  `back` for cancellation, and printable keys for `input.text` only while a
  field is active.
- Add IMU neutral calibration, dead zone, event-rate indicator, and 10 Hz
  rate limiter.
- Implement WiFi SSID/password entry with password masking. The controller
  sends the actual secret but never renders it back in status text.

Acceptance:

- With a v0.3-only node, Cardputer still performs existing actions without
  showing v0.4-only controls.
- With a key-capable demo node, one press yields one semantic `input.key`
  event and key release is not duplicated.
- With an IMU-capable demo node, it transmits stable 10 Hz samples for 60 s;
  reconnecting does not require restart.
- Base Settings shows WiFi on a WiFi-configurable node, volume only on a
  volume-capable node, and brightness only where it is truly implemented.
- Text entry accepts spaces and punctuation, supports delete/cancel/confirm,
  and never exposes a password in the UI or serial log.

## 3. `touch_lcd_154`: Primary Real-Time Input Test Board

Characteristics: real-time LCD with backlight, touch, audio in/out, IMU, WiFi,
SD card, and battery support. This is the first target for continuous control
and the reference implementation for the full Base Settings flow.

Development tasks:

- Enable `input.remote.key`, `input.remote.imu`, `input.remote.text`,
  `config.wifi`, `config.volume`, `config.brightness`, `ui.nav`, and
  `app.demo` only after their handlers are present.
- Add a compact settings screen with WiFi status, volume, and backlight level.
- Implement the simple runner test: Cardputer `action`/`space` jumps; score
  and last input sequence are exported in `app`/`input` state.
- Implement the top-down racing test: Cardputer tilt steers, filtered input
  controls target speed, and the node clamps speed to a safe range.

Acceptance:

- Runner jump is visibly triggered within 150 ms perceived latency and a key
  release does not add a second jump.
- Racing accepts a 60-second 10 Hz IMU stream, stays responsive if samples are
  missing, and its steering direction matches the physical tilt after neutral
  calibration.
- WiFi provisioning works from a fresh flash; failed credentials report a
  failure state and do not leak the password.
- Volume change is audibly distinguishable at low/mid/high settings; brightness
  change is visibly distinguishable and persists after restart if storage is
  enabled.

## 4. `amoled_206`: Rich UI and Motion-Control Validation Board

Characteristics: 410x502 AMOLED, touch, IMU, audio in/out, WiFi, SD card; no
separate backlight. Its brightness setting must drive the AMOLED display
brightness API, not a backlight GPIO. Existing dynamic rendering has a known
residual/tearing issue, so this plan avoids using that effect as protocol proof.

Development tasks:

- Enable remote key/text/IMU, WiFi, volume, AMOLED brightness, navigation, and
  demo capabilities as their implementations land.
- Build a high-density Base Settings page suited to the round/portrait display.
- Reuse the racing receiver, but use discrete road/lane redraws or bounded
  dirty regions instead of the known residual-prone dynamic visual.
- Add a keypad-controlled menu test as a simpler companion to continuous IMU
  control.

Acceptance:

- Cardputer navigation, action, and back commands move through the settings
  UI with no overlapping text or stale touch-only assumption.
- Neutral calibration produces no vehicle drift; left/right tilt agrees with
  visible steering; input loss safely decays to neutral.
- Display brightness visibly changes through its AMOLED-specific API; no
  `config.brightness` claim is made until that API is wired.
- Volume change is audible; WiFi setup and password secrecy meet the global
  criteria.
- The game/test remains visually understandable despite the recorded dynamic
  rendering limitation; no acceptance depends on perfectly smooth animation.

## 5. `lcd_085`: Compact LCD, Key-Event and Settings Regression Target

Characteristics: small real-time LCD, backlight, audio in/out, RGB LED, WiFi,
SD card, and battery; no touch and no IMU capability. It is a good compact
receiver for keypad input, core settings, and LED feedback, but not for the
IMU-racing acceptance test.

Development tasks:

- Enable `input.remote.key`, `input.remote.text`, `config.wifi`,
  `config.volume`, `config.brightness`, `ui.nav`, and optionally `app.demo`.
- Provide a paged or list-based settings UI sized for the small screen.
- Make the runner a simplified score/counter or obstacle test with full-screen
  redraws appropriate to the panel.
- Use RGB LED as optional confirmation for remote action and settings save.

Acceptance:

- Cardputer key events navigate pages and trigger one action per press.
- WiFi, volume, and brightness pages only appear after their real handlers are
  enabled; values read back correctly through state after reconnect.
- Runner/action test shows score progression and clean exit on `back`.
- RGB LED feedback follows `led.set` and does not replace visual/state proof.
- No IMU remote capability or racing acceptance is advertised for this board.

## 6. `epaper_154`: Low-Refresh, Discrete Interaction Validation Board

Characteristics: e-paper display with no backlight and `BSP_UI_REALTIME=0`.
It must not be judged against a real-time LCD game. Its useful protocol test is
an explicit, low-frequency digital-page interaction; visual EPD reliability
must remain subject to the board's existing visible-smoke-test evidence.

Development tasks:

- Enable `input.remote.key`, `input.remote.text`, `config.wifi`, and `ui.nav`
  only when those flows are implemented. Do not enable `input.remote.imu` or a
  real-time demo merely to match other boards.
- Implement a digital page-flip test: Cardputer `left`/`right` changes a large
  page number; `enter` changes a selected value; `back` returns to the menu.
- Coalesce repeated keys and refresh after a deliberate quiet interval. Keep a
  monotonically increasing page/version number in state for non-visual BLE
  evidence.
- Provide a sparse Base Settings page. WiFi provisioning is a good fit; omit
  brightness entirely because the panel has no backlight.

Acceptance:

- One accepted left/right action produces exactly one logical page increment or
  decrement in `state.app.page`, even if physical refresh is deferred.
- Ten page changes at a controlled low rate complete without BLE disconnect,
  parser error, or ghosting-driven unreadability judged against the EPD smoke
  procedure.
- Repeated key bursts are coalesced to a documented maximum refresh rate rather
  than forcing one panel refresh per BLE packet.
- WiFi provisioning completes through Cardputer text entry; brightness is not
  offered. Volume is offered only if the current firmware advertises an
  implemented audio/volume capability.
- The board never advertises real-time game or IMU-stream acceptance merely
  because another board can run it.

## 7. `geek`: Display and WiFi Baseline, No Audio Assumptions

Characteristics: display and WiFi are available; current BSP declares no
touch, audio input/output, backlight API, SD API, battery, or IMU support.
Specifically, it has no implemented sound playback, so Base Settings must not
show volume and it cannot be used for audible game feedback acceptance.

Development tasks:

- First finish a stable display geometry and basic board UI path before adding
  optional remote controls.
- Enable only `input.remote.key`, `input.remote.text`, `config.wifi`, and
  `ui.nav` when their receiver paths actually exist.
- Implement a static menu/page-counter demo, not audio or IMU racing.
- Add WiFi provisioning and connection status once NVS-backed shared settings
  are available.

Acceptance:

- Cardputer key events change a visible selected item or page counter and the
  same value appears in state.
- WiFi provision/connect/clear works after a fresh flash, without source edits
  or secret leakage.
- The controller hides Volume, Brightness, IMU racing, and audio feedback for
  the advertised capabilities of this board.
- No `audio.out`, `config.volume`, `input.remote.imu`, or backlight-brightness
  capability is claimed until its BSP implementation and board-specific test
  are added.

## 8. Execution Checklist and Evidence per Board

Execute each board section independently in this order:

1. Add only that board's capability declarations after its handlers compile.
2. Run its PlatformIO build and the shared v0.3/v0.4 protocol regression.
3. Run the section's manual visible/hardware acceptance steps.
4. Save a dated baseline note naming firmware commit, board, advertised caps,
   command transcript, and observed result.
5. Only then move to the next board or promote a capability from provisional to
   normal use.

| Board | Primary proof | Do not use as proof for |
|---|---|---|
| Cardputer | keyboard/text/IMU publishing and dynamic menus | downstream rendering |
| `touch_lcd_154` | runner, racing, complete settings | e-paper refresh strategy |
| `amoled_206` | rich settings, touch/motion control | perfect high-motion animation |
| `lcd_085` | compact key/settings/LED regression | IMU control |
| `epaper_154` | discrete page flip and deferred refresh | real-time game latency |
| `geek` | static display menu and WiFi setup | sound, volume, IMU, backlight control |

Recommended commit sequence:

1. `docs: reorganize BLE plan by common contract and board acceptance`
2. `feat(ble): add v0.4 optional input and settings contract`
3. `feat(cardputer): add capability-driven settings and input publisher`
4. `feat(touch_lcd_154): add runner and IMU racing protocol tests`
5. `feat(amoled_206): add settings and bounded motion-control test`
6. `feat(lcd_085): add compact remote key/settings test`
7. `feat(epaper_154): add deferred digital page-flip test`
8. `feat(geek): add static menu and WiFi provisioning test`
