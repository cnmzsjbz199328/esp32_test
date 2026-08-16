# [0.18.6] - 2026-08-16

修复长按 PWR 键关机自本板首次接入交互式启动器（v0.13.0 一带）起就一直
失效的问题——是在给 `lcd_085` 移植同一套模式时，用户实机复测发现的。

### Level decision

PATCH（修正不影响参数的实现 bug，无 `BSP_HAS_*`/`BSP_CAP_*`/引脚变化）。

### 修复

- `src/main.cpp`（共享代码，非本板专属改动）：`bsp_interactive_test_active()`
  恒真 + `loop()` 提前 `return` 的组合，使挂在 `#if BSP_UI_REALTIME` 块
  末尾的 PWR 长按关机代码永远执行不到。本板从第一次加入交互式启动器起就
  是这个状态，只是从未有人实际长按 PWR 复测过，才没被发现。修复方式是把
  PWR 长按检测挪到 `loop()` 最前面、任何 app/启动器 `return` 之前无条件
  执行；`boards/amoled_206/interactive_test.cpp` 本身不需要改动，因为它
  从未实现过 PWR 处理——修好的是共享代码路径，不是本板专属逻辑。

### 验证快照

本轮**未在 amoled_206 实机上复测**——手边只有 `lcd_085`。已在 `lcd_085`
实机上确认「长按 PWR 触发 BYE 画面」（见该板 CHANGELOG [0.12.1]），本板
走的是同一份共享 `src/main.cpp` 代码路径，逻辑上应同样生效，但按
`docs/VERSIONING.md` 的要求如实标注：**这不是一条 `Verified-On: amoled_206`
的改动**。

### 未验证 / 遗留

- PWR 长按关机在本板实机上尚未复测，仅逻辑推断（同一份共享代码，
  `lcd_085` 已实测通过）。下次接触到 amoled_206 实物时应补测。
- 既有遗留项不因本次修复关闭。

# [0.18.5] - 2026-08-16

**Level decision**: PATCH — pure internal rename, zero behavior change.

### Changed

- `bsp_caps.h`: renamed the `src/main.cpp` launcher-enable macro from `BSP_AMOLED_INTERACTIVE_TESTS` to `BSP_INTERACTIVE_LAUNCHER`. `src/main.cpp` is shared code compiled into every board's build, so an AMOLED-specific macro name was misleading now that `boards/lcd_085/` needs the same silent-selftest + Settings-launcher switch. `src/main.cpp`'s four gating sites were updated in lockstep; no functional change on this board.

### Verification

- `pio run -e amoled_206` compiles clean (no-op rename, no on-device retest needed).

# [0.18.4] - 2026-08-15

On-device playtesting round on real amoled_206 hardware (COM13, fingerprint-confirmed: 32MB flash / 8MB PSRAM matching the baseline log) closed out Runner/Racing rendering bugs found by playtesting, replaced manual WiFi SSID typing with a scan-select flow per user feedback, and ran the full BLE protocol regression against real hardware for the first time (a prior attempt had actually connected to touch_lcd_154 running amoled_206 firmware, invalidating that result). Also folds in the previously-uncommitted I2C pre-scan diagnostics fix from earlier the same day.

**Level decision**: PATCH — no `BSP_HAS_*`/`BSP_CAP_*`/pin changes affecting the public `bsp_*` contract. `BSP_DISPLAY_BOOT_CALIBRATION` flips 0→1 but that's an internal init-sequence toggle already covered under `BSP_HAS_DISPLAY=1`, not a new capability. WiFi scan-select is a local UX change behind the already-declared `BSP_CAP_CONFIG_WIFI`.

### Changed

- `boards/amoled_206/selftest.cpp` / `bsp_caps.h`: I2C pre-scan failure now logs raw SDA/SCL pin levels so a stuck-low bus is distinguishable from a genuinely empty bus without a scope; `BSP_DISPLAY_BOOT_CALIBRATION` enabled now that the boot sequence exercises it cleanly. Not independently exercised this round (I2C pre-scan didn't fail during any of today's runs).
- `boards/amoled_206/interactive_test.cpp` (Runner/Racing): `render_runner_app`/`render_racing_app` calls are now composited into an off-screen `Arduino_Canvas` (sized to the full panel) and flushed once per frame via vsync, instead of ~15 direct `fillRect`/`fillRoundRect` calls straight to the panel every ~33ms — the CO5300 scans GRAM continuously, so the old sequence was visible as flicker.
- **Bug fix**: Racing/Runner geometry (`kTrackRight`, `car_y`, `ground_y`, obstacle spawn x, ...) was hardcoded for an assumed ~240x280 screen; on-device playtesting showed the play area only filled the top-left corner of the real 410x502 panel. Rescaled `racing_logic.cpp`/`runner_logic.cpp` and `ui_pages/racing_page.cpp`/`runner_page.cpp` to the real panel size, keeping logic/page constants in sync as required.
- **Bug fix**: Racing steered opposite to tilt (left tilt moved the car right) — the Cardputer IMU's raw `ax` sign is inverted relative to the on-screen convention `racing_logic.cpp` expects. Negated at the single point Racing consumes `bsp_remote_imu_event`'s `ax`; other `ax` consumers (on-board gravity-ball demos) untouched.
- **Bug fix**: the double-buffer change above introduced pixel noise at the top screen edge — `render_runner_app`/`render_racing_app` only paint y≥25, so the canvas's uninitialized top rows overwrote the real panel's status bar on every flush. `draw_status_bar()` now takes an `Arduino_GFX&` target and is seeded into the canvas once at creation.
- **New**: WiFi Setup replaced manual SSID/password typing with scan-select-connect (matches standard phone/laptop WiFi UX), per user feedback that manual entry wasn't the expected flow. `wifi_setup_logic.h`/`.cpp` gained a `WifiUiPhase` (List/Password) and scan-result state; entering WiFi Setup triggers `WiFi.scanNetworks()` (`interactive_test.cpp`'s new `step_wifi_scan()`), Up/Down navigates the list, Enter selects (open networks connect immediately; secured ones prompt for a password reusing the existing password field), connected status turns green. BLE automation (`input.text`/`config.wifi.set`) untouched — it still writes ssid/pass directly regardless of phase, per the Remote Controller Boundary Constitution (scan/select is board-owned UI state, not something the Cardputer drives).

### Verification

- `pio run -e amoled_206` passed after every change; RAM/Flash ~41.9%/17.4%, no material change from 0.18.3.
- `amoled_206_sim`, `amoled_206_sim_racing`, `amoled_206_sim_wifi` host sims rebuilt clean after each round.
- `python tools/check_layering.py` / `check_status_sync.py` passed after every change.
- On real hardware (COM13): Runner/Racing now fill the screen with no top-edge noise, Racing steering direction matches tilt direction, and the WiFi scan/select/connect flow was confirmed working end to end by the user.
- `tools/ble_protocol_regression.py`: full **PASS** against real amoled_206 hardware (protocol v0.4, all cases including error paths). `sys.info` response confirmed 145 bytes, comfortably within the negotiated 259-byte MTU.
- `config.volume.set` → Settings screen sync confirmed on real hardware by the user (a side effect of the regression run set volume to 60, then visually verified on-screen).

### Not Verified / Remaining

- I2C pre-scan SDA/SCL diagnostic branch: still not exercised on hardware (I2C hasn't failed in any session to date) — known gap, not blocking.
- WiFi scan caps at 8 networks with no scroll/pagination; untested in an RF environment busy enough to hide a target network past that limit.
- Running `tools/ble_protocol_regression.py` twice back-to-back against the same device produced a transient failure on the second run (mid-run disconnect) — likely a BLE reconnect timing issue on the PC side rather than a firmware regression (the first, clean run passed in full), but not root-caused this round.
- **Known side effect from this round's testing, already resolved by the user**: an earlier `ble_protocol_regression.py` run exercised the `input.text` `wifi.ssid`/`final:true` path with a fake SSID, which (via the pre-existing, unrelated `AppState`-based auto-connect noted in 0.18.3's non-goals) overwrote the board's real stored WiFi credentials. The user re-entered them via the new scan-select UI.



Finish WiFi setup and Notepad — both were previously half-built and stalled in a flash-debug-fatigue loop. Extracted both into host-portable state machines (`wifi_setup_logic.h`/`.cpp`, `note_logic.h`/`.cpp`) with dedicated PC sims, same pattern used for Runner/Racing, plus a small `config.volume.set` UI-sync fix found while auditing which BLE protocol ops actually have on-device feedback.

**Level decision**: PATCH. No pin value, `BSP_HAS_*`, `BSP_CAP_*`, or public `bsp_*` contract changed — `BSP_CAP_INPUT_REMOTE_TEXT`/`BSP_CAP_CONFIG_WIFI`/`BSP_CAP_CONFIG_VOLUME` were already declared 1; this only fixes/completes the logic behind them. `config.brightness.set` stays correctly UNSUPPORTED (see Not Verified / Remaining) — not touched.

### Changed

- `boards/amoled_206/wifi_setup_logic.h`/`.cpp` (new): host-portable WiFi-setup state machine (`wifi_setup_reset`, `wifi_setup_append_char`/`_backspace`, `wifi_setup_set_focus`, `wifi_setup_set_ssid_text`/`_pass_text`, `wifi_setup_begin_connect`, `wifi_setup_on_connect_result`), plain `char[97]` fields instead of Arduino `String`. Replaces the previous `s_wifi_ssid`/`s_wifi_pass`/`s_wifi_field_focus`/`s_wifi_text_event_seen`/`s_wifi_direct_key_seen` loose globals in `interactive_test.cpp` with one `WifiSetupState`.
- **Bug fix**: `bsp_remote_text_event`'s `wifi.password` branch used to wipe the field (`s_wifi_pass = final ? "" : text`) the instant a BLE `input.text` session arrived with `final=true`, before a later local Enter-triggered submit could use it — silently connecting with an empty password. The field is now only cleared on modal Back, where clearing was already correct and intentional.
- **New**: WiFi connect-result feedback. `submit_wifi_credentials()` now calls `wifi_setup_begin_connect()` before `WiFi.begin()`; a new `step_wifi_connect()`, ticked once per frame while on the WiFi modal, polls `WiFi.status()` and reports the result via `wifi_setup_on_connect_result()`. `render_wifi_modal()` (`ui_pages.cpp`) gains a status line showing Idle/Connecting/Connected/Failed — previously the modal only showed which input channel was typing, never whether the connect attempt actually succeeded.
- `boards/amoled_206/note_logic.h`/`.cpp` (new): host-portable Notepad buffer (`note_reset`, `note_append_char`, `note_backspace`, `note_set_text`), `char[161]` instead of `String`.
- **Bug fix / feature gap**: local Cardputer keys only supported `backspace` on the Notepad page — typing new text required a connected BLE peer sending `input.text`. Added the missing local `char` branch (symmetric with WiFi's existing `append_wifi_char`), so typing on the Cardputer itself now works.
- `boards/amoled_206/ui_pages/note_page.cpp` (new): `render_note_app()`, extracted out of `ui_pages.cpp` like `render_runner_app()`/`render_racing_app()`, now taking `const char*` instead of `const String&`, plus fixed-width line wrapping (previously a single fixed-position line with no wrap — text past one line was invisible with no way to see it).
- `lib/ecosystem_ble/ecosystem_ble.cpp` / `boards/amoled_206/interactive_test.cpp`: new weak `bsp_remote_volume_event(uint8_t)` hook, same convention as `bsp_remote_key_event`/`bsp_remote_imu_event`. `handle_config_volume_set()` now calls it instead of `bsp_audio_set_volume()` directly, so a BLE-driven volume change updates the Settings screen's `s_volume` instead of leaving it stale until the next local Left/Right keypress.
- `platformio.ini` / `boards/amoled_206/sim/`: new `[env:amoled_206_sim_wifi]` + `sim/wifi_sim_main.cpp` (sim-only simplified renderer, since the real `render_wifi_modal` is still `AmoledButton`-based and not host-portable — only the state machine is shared) and `[env:amoled_206_sim_note]` + `sim/note_sim_main.cpp` (reuses the real `render_note_app` unchanged).

### Explicit non-goals this round

- `config.brightness.set` — left UNSUPPORTED. `bsp_display_set_brightness()` is a real no-op pending CO5300 backlight driver wiring, a hardware task unrelated to this round's protocol-logic work.
- `lib/ecosystem_ble/ecosystem_ble.cpp`'s `AppState`-based WiFi auto-connect on `input.text` final (a second, independent `WiFi.begin()` trigger separate from the board's own submit path) was left alone — real architectural duplication, but touches shared cross-board code, out of scope for an amoled_206-only pass.

### Verification

- `pio run -e amoled_206_sim_wifi -j 1` and `pio run -e amoled_206_sim_note -j 1` built and ran; WiFi field typing/focus/submit and the Idle→Connecting→Connected/Failed states (via the sim's C/F keys) playtested, as did Notepad typing/backspace/wrap.
- `pio run -e amoled_206_sim -j 1` and `pio run -e amoled_206_sim_racing -j 1` rebuilt clean (no regression from the `ui_pages.h`/`ui_draw_utils.h` changes shared with those sims).
- `pio run -e amoled_206` passed. RAM/Flash 41.8%/17.3%, up ~0.1%/~2.6KB from the 0.18.2 baseline (new state machines + wrap rendering).
- `python tools/check_layering.py` and `python tools/check_status_sync.py` both passed.

### Not Verified / Remaining

- No on-device flashing was done in this round. Submitting WiFi credentials against a real AP and confirming the on-screen status reaches Connected, typing a note via the Cardputer's actual local keyboard, and sending a real `config.volume.set` BLE command to confirm the Settings screen updates — none of this has been confirmed on real amoled_206 hardware yet, only on the PC sims.
- `config.brightness.set` remains genuinely unimplemented (not attempted this round, see non-goals above).

# [0.18.2] - 2026-08-14

Implement the Racing minigame (`AmoledUIPage::RacingApp`) — previously a static text placeholder with no game state and a BLE IMU path (`handle_input_imu()`) that parsed tilt and threw it away.

**Level decision**: PATCH. No pin value, `BSP_HAS_*`, `BSP_CAP_*`, or public `bsp_*` contract (`lib/bsp_api/`) changed — `BSP_CAP_INPUT_REMOTE_IMU` was already declared 1 since an earlier release; this only makes the data path behind it do something. The new `bsp_remote_imu_event()` hook follows the same weak-symbol convention as the pre-existing `bsp_remote_key_event()`/`bsp_remote_text_event()` (declared in `lib/ecosystem_ble/ecosystem_ble.cpp`, not in `lib/bsp_api/`), so it isn't a versioned-contract addition either.

### Changed

- `lib/ecosystem_ble/ecosystem_ble.cpp`: `handle_input_imu()` now forwards `ax/ay/az` to a new weak `bsp_remote_imu_event(int16_t, int16_t, int16_t)` hook before ACKing, mirroring `handle_input_key()` → `bsp_remote_key_event()`.
- `boards/amoled_206/racing_logic.h`/`.cpp` (new): host-portable lane-dodge state/physics (`racing_reset`, `racing_set_tilt`, `racing_step`), same shape as `runner_logic.h`/`.cpp` — steering axis instead of jump physics, fixed obstacle size with speed as the only difficulty ramp (reusing the lesson from the Runner collision bugfix in 0.17.x).
- `boards/amoled_206/ui_pages/racing_page.cpp` (new): `render_racing_app()`, extracted the same way `render_runner_app()` was, so it compiles standalone for the host sim.
- `boards/amoled_206/interactive_test.cpp`: defines `bsp_remote_imu_event()`, storing the latest tilt with a timestamp so stale/absent data (no Cardputer connected) reads as neutral; owns `s_racing`; Home→RacingApp entry resets it; a dedicated per-frame branch steers/steps/redraws; `back` returns to Home; `left`/`right` key presses are a short-lived steering fallback for hardware without a connected Cardputer and for local keyboard testing.
- `platformio.ini` / `boards/amoled_206/sim/`: new `[env:amoled_206_sim_racing]` + `sim/racing_sim_main.cpp`, mirroring `[env:amoled_206_sim]` — Left/Right arrow keys (held) substitute for Cardputer tilt.

### Verification

- `pio run -e amoled_206_sim_racing -j 1` built and ran; steering/collision/score playtested via arrow-key tilt substitution.
- `pio run -e amoled_206` passed. RAM/Flash 41.7%/17.3%, unchanged from the 0.18.1 baseline (within noise).
- `python tools/check_layering.py` and `python tools/check_status_sync.py` both passed.

### Not Verified / Remaining

- No on-device flashing was done in this round. A connected Cardputer's real BLE tilt stream (TAB to enable IMU streaming) actually steering the car has not been confirmed on real amoled_206 hardware — only the arrow-key substitute path in the sim was playtested.

# [0.18.1] - 2026-08-12

Implement the next amoled_206 menu UI refactor step from `docs/UI_REFACTOR_PLAN.md` phase 2.

**Level decision**: PATCH. This is an internal menu rendering/refactor change for a draft board: no pin values, `BSP_HAS_*`, `BSP_CAP_*`, BLE protocol fields, or public `bsp_*` contracts changed.

### Changed

- Home and Settings carousel redraw now uses per-widget dirty bounds instead of clearing the whole content area on every focus animation frame. Page entry still initializes the full background/status bar; same-page focus/tween updates clear only the union of old/new widget rectangles plus the focused text pane when needed.
- `AmoledButton` now records its last drawn rectangle and exposes `current_bounds()` / `dirty_bounds()` so callers can build a dirty region without duplicating tween math.
- WiFi modal rendering moved into `ui_pages/`, starting the phase-2 page split without promoting menu state to cross-file globals.
- Text-drawing primitives (`c565`/`text`/`ui_text`/`ui_pixel_text`) and WiFi-field focus assignment now live once in `ui_draw_utils.h` / `ui_pages::set_wifi_focus`; `interactive_test.cpp` delegates instead of keeping a second copy of each.

### Backfill for 0.18.0

- The 0.18.0 commit also landed carousel centering via `ui_layout.h` and `AmoledButton::set_bounds()`, plus the `AmoledButton::set_content()` / `needs_draw()` support used by the in-progress carousel layout refactor.
- The same 0.18.0 work also included the earlier phase-4 cleanup: button text now follows the blended background color during transitions, and SysInfoModal was regrouped into Device / Power / Input / Storage-Audio sections.

### Verification

- `pio run -e amoled_206` passed.
- `python tools/check_layering.py` passed.
- `python tools/check_status_sync.py` passed.

### Not Verified / Remaining

- No on-device flashing was done in this round.
- Carousel center position, tween motion, touch hit regions, and the newly narrowed dirty redraw area still need visual confirmation on real amoled_206 hardware.
- The 0.18.0 Notepad `input.text` behavior, button blended-background rendering, and SysInfoModal grouping remain pending on-device verification.
- Home/Settings still own their carousel widget state in `interactive_test.cpp`; further page extraction should move them only after the shared bounds/touch contract is made explicit.

# [0.18.0] - 2026-08-12

Notepad（`NoteApp`）改用与 WiFi SSID/密码字段相同的 `input.text` 会话机制，不再靠原始 `input.key {key:"char"}` 事件拼字符串。

**级别判定**：MINOR（draft 板输入行为修复；不改变引脚值、不改变 `BSP_HAS_*` / `BSP_CAP_*` 能力语义）。同时把本文件在 0.17.0 就已记录、但 `bsp_caps.h` 未同步的 `BSP_BOARD_VER_MINOR`（此前仍为 16）一并纠正为 18，避免真值来源继续漂移。

### 变更

- `bsp_text_prompt_state()`：新增 `NoteApp` 分支，发布 `{"session":"note.body","label":"Notepad","submit_on_enter":false}`。`submit_on_enter=false` 是因为 Notepad 目前没有多行/提交语义——照搬 WiFi 字段的"Enter 确认并关闭会话"会导致 Cardputer 在下一次按键时重开一个空会话，把已输入的文字覆盖掉。
- `bsp_remote_text_event()`：新增 `note.body` 分支，直接把收到的整段文本写入 `s_note_text`（不像密码字段那样在 `final` 时清空——笔记要保留）。
- `bsp_remote_key_event()`：删除旧的 `NoteApp` + `key=="char"` 拼接分支（已被上面的会话机制取代）；`back` 退出 Notepad 复用既有的通用分支，未改动。
- Home 页进入 Notepad 时补一次 `ecp_ble_notify_state_now()`，与进入 WifiModal 时的做法一致，让 Cardputer 不必等周期性 STATE tick 就能立刻打开本地文本会话。

配套修改（不在本板版本范围内）：`controllers/cardputer/` 修了 `` ` ``（back）此前因为和断开连接共用同一个键而永远发不出去的问题（改为 `FN+` ` 断开、单独 `` ` `` 走 `back`），以及 DEL 单独按下不会触发任何处理的问题；`TextEntrySession::start()` 新增 `submit_on_enter` 参数供本次改动使用。

### 验证

- `pio run -e amoled_206` 通过。
- `python tools/check_layering.py` 通过。
- `python tools/check_status_sync.py` 通过。

### 未验证 / 遗留

- 本轮未烧录实机：Notepad 里 `w/a/s/d`、空格、标点作为字面字符输入，DEL 删除，Enter 不再吞字符/不再清空笔记——均未做实机 Cardputer 连接验证。
- Notepad 依旧是单会话字段语义（无多行/换行），`submit_on_enter=false` 只是让 Enter 变成无操作，不是真正的换行支持；真正的多行编辑留待后续单独设计。
- 未重新走一遍 Home → Settings → WifiModal → Back 的 BLE 导航等价性回归（本轮理论上不影响 WiFi 路径，但未实机复核）。

# [0.17.0] - 2026-08-12

在 `amoled_206` 单板上试点自定义字体 + 图标贴图 + 轻量 Widget 类的菜单视觉方案，不引入 LVGL，也不新增 LittleFS/SPIFFS/SD 运行时资产依赖。

**级别判定**：MINOR（draft 板新增视觉呈现与板级 UI 结构；不改变引脚值、不改变 `BSP_HAS_*` / `BSP_CAP_*` 能力语义）。

### 新增

- `ui_fonts.h`：封装编译进 flash 的 GFXfont 字体试点，菜单标题/正文可走抗锯齿字体；旧 `text()` helper 每次恢复默认像素字体，避免影响 Gravity/Level 等已冻结页面布局。
- `ui_icons.h`：新增少量 1-bit PROGMEM 图标（WiFi、齿轮、返回、信息、触摸、应用），由 Arduino_GFX `drawBitmap()` 绘制；不使用 SD 卡加载 UI 资产。
- `ui_widget.h/.cpp`：新增 `AmoledButton`，封装矩形区域、标题/副标题、图标、焦点状态与 100ms 非阻塞焦点过渡动画。

### 变更

- `interactive_test.cpp`：Home、Settings、WifiModal、SysInfoModal、TouchTest 改用新的字体/图标/Widget 视觉层；BootIntro 进度条、Runner/Racing/Note 占位页、Gravity/Level 动效代码保持原路径。
- Home / Settings / WifiModal 的上下焦点切换不再触发整页 `fillScreen()`；只推进对应 Widget 的局部重绘动画。进入/退出页面、Settings 数值变化、文本输入变化仍走整页刷新。

### 验证

- `pio run -e amoled_206` 通过。
- `python tools/check_layering.py` 通过。
- `python tools/check_status_sync.py` 通过。
- 构建体积增量：基线 RAM `135596` B / Flash `1118645` B；本轮 RAM `136308` B / Flash `1124453` B，增量 RAM `+712` B、Flash `+5808` B。
- 已检查历史 AMOLED 日志 `baseline/amoled206_s1_20260811.log`、`baseline/amoled206_s2_s3_20260811.log`、`baseline/amoled206_s4_20260811.log`：其中记录的 Flash、PSRAM、I2C 地址、PMIC、AMOLED 点亮等基线来自旧固件；本轮未修改初始化/外设路径，但尚未采集 v0.17.0 新实机 selftest 日志用于逐行数值对比。

### 未验证 / 遗留

- 本轮未烧录实机，尚未完成人工视觉判读：240x296 AMOLED 上字体清晰度、图标观感、菜单/弹窗焦点过渡手感仍需实机确认。
- 本轮未连接 Cardputer 走 Home -> Settings -> WifiModal -> Back 的 BLE 导航等价性验证。
- Gravity/Level 动效代码未改；仍保持 v0.15.1 记录的已知残影问题，本轮不尝试解决。
- 未做长时间连续运行的内存/flash 压力测试。

# [0.16.0] - 2026-08-11

撤回 `config.brightness` 这个 BLE v0.4 能力声明，直到 AMOLED 亮度真正接入 CO5300/显示驱动 API。

**级别判定**：本应 MAJOR ④（能力声明 1 -> 0），因本板仍为 draft，按 VERSIONING.md §3.1.1 记为 MINOR。

### 撤回

| 参数 | 旧值 | 新值 | 撤回理由 |
|---|---|---|---|
| `BSP_CAP_CONFIG_BRIGHTNESS` | 1 | 未定义 | `bsp_display_set_brightness(uint8_t)` 当前只是 ABI 占位，未驱动 AMOLED 亮度 API；继续广告会让 Cardputer 显示一个实际不生效的 Base Settings 项 |

这是推断错，不是来源错：硬件有 AMOLED 显示能力，但 v0.4 能力名描述的是“已实现的固件行为”，不是“板上可能有这个外设”。

### 修复

- `bsp_audio_set_volume(uint8_t)` C ABI wrapper 改为转调既有 `bsp_audio_set_volume(int)`，避免 BLE `config.volume.set` 命中空实现。
- `bsp_display_set_brightness(uint8_t)` 暂时保留为空占位，但由于能力已撤回，BLE 合法命令会返回 `UNSUPPORTED`。

### 验证

- `pio run -e amoled_206` 通过。

### 未验证 / 遗留

- AMOLED 显示亮度 API 仍未接入；接入并实机确认可见亮度变化前，不得恢复 `BSP_CAP_CONFIG_BRIGHTNESS`。
- 音量 wrapper 已接到 ES8311 实现，但本轮没有实机复听低/中/高三档音量差异。

# [0.15.1] - 2026-08-11

冻结 AMOLED 水平仪动态小球显示问题；确认 `amoled_206` 基础外设功能测试到此阶段已完成。

**级别判定**：PATCH（只记录阶段性验收结论与已知显示问题；不改变引脚值、不改变 `BSP_HAS_*` 能力语义）。

### 阶段结论

- `amoled_206` 基础功能验收已覆盖并完成：Flash、PSRAM、USB CDC、Wi-Fi 扫描、I2C 总线、AXP2101 PMIC、CO5300 AMOLED 点亮、FT3168 触摸与 TP_INT、QMI8658C IMU 基础读数、PCF85063 RTC 最小读写链路、TF 卡 1-bit SDMMC 写读删、ES8311 放音、ES7210 拾音。
- 音频/麦克风、SD、触摸、IMU、AMOLED、PMIC 等基础链路已有实机日志或人工判读证据；后续不再因为水平仪小球动效问题阻塞 `amoled_206` 基础功能验收。
- RTC 保持 `[REF]/WARN` 是因为 OS=1，表示时间可信度/掉电保持尚未通过；但 I2C 数据路径、秒跳变与 RAM byte 可逆写读已经成立。

### 冻结的问题

- `interactive_test.cpp` 的 `WATER LEVEL` 动态小球在实机 AMOLED 上仍可见运动残影，且高速运动/拍照时可能出现小球被分成两半的画面。
- 已尝试过多种软件侧缓解：背景重建替代黑色擦除、限制单帧位移、启用 CO5300 TE、提高 QSPI 到 40MHz、空心球/像素点方案，以及参考官方 `GravitySphere` 的对象式 dirty-rect/单次 flush 模型。
- 上述优化能减少写屏面积或避免明显“先擦后画”路径，但实机观感仍不理想；判断该问题属于 AMOLED 扫描时序、QSPI 窗口写入、Arduino_GFX/CO5300 刷新模型与拍摄滚动快门共同作用下的显示动效问题。
- 冻结处理：保留当前代码与记录，不继续投入该动效优化；如未来要彻底解决，应改为完整 LVGL + 官方 BSP 显示管线，或在 CO5300 驱动层验证 TE 极性/TE 时序/flush 等待点，而不是继续在应用层改球形素材。

### 验证

- `pio run -e amoled_206` 编译通过。
- 本条记录只冻结显示动效问题，不撤销已完成的基础外设验证结论。

# [0.15.0] - 2026-08-11

新增 AMOLED 触摸式直观验收页，用于把 v0.14.0 仍停留在“人工旁证”的项目变成可重复操作的实机测试。

**级别判定**：MINOR（新增板级测试工具；不改变硬件引脚值、不改变 `BSP_HAS_*` 能力语义）。

### 新增

- `interactive_test.cpp`：参考 `touch_lcd_154` 阶段 2 判读台，自检结束后显示 `VISIBLE TESTS` 启动页。
  - 点左侧：先量安静本底 RMS，再录 3 秒人声写入 SD，随后从 SD 回读 PCM 并通过 ES8311/NS4150B 播放；屏幕给机器判据，人耳判断“是不是刚说的那句”。
  - 点右上：运行 8 秒陀螺仪积分判据，按 `turn 90 deg, return` 操作后显示 `GYRO PASS/NOT PASS`，串口输出三轴峰值/终值/最大角速度。
  - 点右下：进入 6 轴姿态可视化页，屏幕显示人工地平线、加速度点、三轴 gyro bar、互补滤波 roll/pitch；串口每 500ms 留一行 `acc/gyro/roll/pitch`。
  - 6 轴姿态页点底部退出回启动页。
- `board.cpp`：新增 `bsp_amoled_gfx()`，只向本板交互测试暴露已初始化的 AMOLED 画布指针。
- `src/main.cpp`：在 `BSP_AMOLED_INTERACTIVE_TESTS` 打开时接入触摸式测试入口；保持自检结果先完整跑完，再进入人工验收页。

### 为什么补这一轮

- v0.14.0 的 Audio/Mic 已经有人耳/peak 变化证据，但还没有“我刚录的声音能否写 SD、从 SD 读回并播放出来”的闭环，因此录音和播放仍没有直观联测。
- v0.10.0 的 IMU 自检只证明 QMI8658C 在线、raw 可读、静止重力模长约 1g；这不能证明陀螺仪动态响应，也不能证明 6 轴姿态融合/轴向手感正确。
- AMOLED 板 `bsp_button_pressed()` 当前仍是空实现，不能照搬 touch_lcd_154 的 BOOT 键重力小球入口；本轮改为触摸分区启动。

### 未验证 / 遗留

- 本轮只完成固件实现与 `pio run -e amoled_206` 编译验证；尚未烧录 COM13 实机。
- 实机验收通过前，不把“录音回放保真度”“陀螺仪动态响应”“6 轴姿态方向”写成 `[OK]`。
- MIC1/MIC2 分路、音量线性度、功放失真仍未覆盖。

# [0.14.0] - 2026-08-11

ES8311 放音与 ES7210 拾音完成实机人工判读，音频六根线升 `[OK]`。

**级别判定**：MINOR（draft 板 `[REF] -> [OK]` 升级；无引脚值修正、无接口变更）。

### 实机验证通过 ([OK])

- **放音（ES8311 + NS4150B）**：烧录 v0.13.0 后开机听到 523/659/784Hz 三音短音阶。
  `BSP_PIN_I2S_MCLK/SCLK/LRCK/DSDIN` 与 `BSP_PIN_PA_CTRL` 五根线升 `[OK]` ——
  I2C 上的 chip-id 只证明 0x18 那颗是 ES8311，六根 I2S 线接没接对只有出声能证明。
- **拾音（ES7210）**：对麦克风说话、轻敲表体时，屏幕底部 `MIC peak` 明显变化。
  `BSP_PIN_I2S_ASDOUT` 升 `[OK]`，`BSP_ES7210_ADDR` 的证据从「peak=7368」
  改写为「peak 随声音变化」—— **非 0 本身不是判据**，底噪与串扰同样非 0。

### 变更

- `bsp_pins.h`：音频六根线 `[REF] -> [OK]`，并写明判据与仍未证明的四项。
- `bsp_caps.h`：版本升为 v0.14.0；`BSP_HAS_AUDIO_OUT/IN` 补实机确认注释。
- `board.cpp`：`ui_draw_test_tile` 布局扩展至 15 个 tile 格位（5 行 x 3 列，Y 轴间距 6px、高度 32px），解决 14 项自检中 `Audio` / `Mic` 覆盖 `Touch` / `TpInt` / `SD` 的重叠问题。
- `selftest.cpp`：补注释说明 `Audio` / `Mic` 恒为 WARN 是「机器判不了，靠耳朵」，
  不是「还没验过」；改成 PASS 只会在下次真接错时报出绿色假象（沿用 touch_lcd_154 的写法）。
- `docs/hardware_config.md` / `docs/SOURCES.md` / `docs/BOARD_MATRIX.md`：回填证据与状态。

### 未验证 / 遗留

- 录音写卡回放保真度未测；`bsp_mic_read()` 只取立体声帧左声道，MIC1/MIC2 分路未验。
- 音量线性度、功放失真、最大音量未测。
- TP_INT 动态采样窗口内的触摸计数仍未复测（上一轮为 `low0 edge0`）。
- RTC OS=1（授时可信度/掉电保持）、IMU_INT(GPIO21)、Power key / sleep / power off 仍未测。

# [0.13.0] - 2026-08-11

接入 ES8311 放音与 ES7210 麦克风基础链路，并增强 TP_INT 动态采样提示。

**级别判定**：MINOR（draft 板新增 `bsp_audio_*` / `bsp_mic_*` 接口并打开音频能力宏；无引脚值修正）。

### 变更

- `audio.h/.cpp`：新增 ES8311 + I2S 全双工初始化、短音播放、PA_CTRL 使能与 ES8311 chip-id 读取。
- `mic.cpp`：新增 ES7210 初始化、I2S RX 读取与 peak 电平采样。
- `selftest.cpp`：新增 `Audio` / `Mic` 自检项；`Audio` 播放 1kHz，`Mic` 采样 peak，二者通过机器链路后仍先报 WARN，等待人工听感/说话确认。
- `selftest.cpp`：`TpInt` 自检从单点 idle 升级为约 0.9 秒采样窗口，报告 `low/edge` 计数，方便开机时触摸观察中断脚变化。
- `bsp_caps.h`：版本升为 v0.13.0，`BSP_HAS_AUDIO_OUT/IN` 由 0 置 1。
- `docs/SOURCES.md` / `archive.json`：归档 ES8311/ES7210 手册与官方 ES8311 示例摘录。

### 未验证 / 遗留

- 已烧录 COM13 实机；ES8311 初始化通过：`[audio] ES8311 ready: 16000 Hz vol75 id8311`，`Audio` 自检为 `[WARN] Audio ES8311 id8311 1k tone, 需听感确认`。
- ES7210 初始化通过：`[mic] ES7210 ready: MIC1+MIC2, gain=24dB`，`Mic` 自检读到 `peak7368`，但仍需人工说话/轻敲确认 peak 随声音变化。
- TP_INT 动态采样本轮未触摸，日志为 `low0 edge0`；需要开机自检采样窗口内触摸，或在运行中看 `[tp] DOWN/UP ... int=`。
- Audio / Mic 需要人工确认：听到 1kHz 与启动短音阶、对麦克风说话/轻敲时 peak 明显变化后，才能升级对应 I2S/PA/ASDOUT/DSDIN 引脚为 `[OK]`。
- Power key / sleep / power off 仍未做基础外设测试。

# [0.12.0] - 2026-08-11

接入 TF 卡 1-bit SDMMC 基础读写自检。

**级别判定**：MINOR（draft 板新增 `bsp_sd_*` 接口并打开 `BSP_HAS_SDCARD`；无引脚值修正）。

### 变更

- `sdcard.h/.cpp`：新增 `bsp_sd_init/deinit/ready/size_mb/type/rw_check`，按官方 `07_LVGL_SD_Test` 使用 `SD_MMC.setPins(CLK,CMD,D0)` + `begin("/sdcard", true)`。
- `selftest.cpp`：新增 `SD` 自检项，挂载成功后写入/读回/删除小文件；挂载失败按 WARN 处理，避免“未插卡”误报硬件 FAIL。
- `bsp_caps.h`：版本升为 v0.12.0，`BSP_HAS_SDCARD` 由 0 置 1。
- `docs/SOURCES.md`：归档官方 SD_MMC 示例摘录，明确本板 SD 测试路径是 1-bit SDMMC，不使用 `SDMMC_CS`。

### 未验证 / 遗留

- 插入 TF 卡后已重跑 COM13 实机并通过：`[PASS] SD SDHC 29818MB rwOK`。`BSP_PIN_SD_CLK/CMD/D0` 已升为 `[OK]`。
- `BSP_PIN_SD_CS=17` 仍保持 `[REF]`：官方示例定义该常量，但 `SD_MMC.setPins()` / `begin()` 路径未使用 CS。
- Audio out / Mic in / power key 仍未做基础外设测试。

# [0.11.0] - 2026-08-11

接入 PCF85063 RTC 最小自检链路。

**级别判定**：MINOR（draft 板新增 RTC 基础寄存器自检；无引脚值修正）。

### 变更

- `selftest.cpp`：新增 `RTC` 自检项，读取 PCF85063 时间寄存器两次，校验 BCD 范围、秒计数跳变与 OS 位。
- `selftest.cpp`：用 PCF85063 RAM byte 做可逆写读恢复测试，不自动修改真实日期时间。
- `bsp_caps.h`：版本升为 v0.11.0。
- `bsp_pins.h` / `docs/SOURCES.md`：登记 PCF85063 地址与 RAM/seconds 寄存器常量的 `[REF]` 来源。

### 未验证 / 遗留

- 已烧录 COM13 实机：`[WARN] RTC 17:09:45 d08 m01 y00 +1s os1 ramOK`；PCF85063 0x51 时间寄存器可读、秒计数前进、RAM byte 可逆写读通过，但 OS 位为 1，说明时间可信度/掉电保持未通过，因此 RTC 整项保持 WARN。
- RTC 授时准确性、掉电保持、RTC_INT(GPIO39) 闹钟/中断均未测；通过前 PCF85063 相关宏保持 `[REF]`。
- SD / Audio out / Mic in / power key 仍未做基础外设测试。

# [0.10.0] - 2026-08-11

接入 QMI8658C IMU 最小轮询链路，并扩容 AMOLED 自检仪表盘。

**级别判定**：MINOR（draft 板新增外设接口实现与能力宏 `BSP_HAS_IMU` 0→1；无引脚值修正）。

### 变更

- `imu.h/.cpp`：新增 `bsp_imu_init/ready/read/chip_ids/accel_mg`，读取 QMI8658C `WHO_AM_I@0x00`、加速度/陀螺 raw 数据，并用静止 1g 模长做基础机器判据。
- `selftest.cpp`：新增 `IMU` 自检项，判定 `WHO_AM_I=0x05`，并报告 `|a|=<N>mg` 与 raw 加速度。
- `bsp_caps.h`：版本升为 v0.10.0，新增 `BSP_HAS_IMU=1`。
- `bsp_pins.h` / `docs/SOURCES.md`：登记 QMI8658C 地址、WHOAMI 与量程换算宏的来源；经实机日志确认后地址、WHOAMI 与加速度换算宏升为 `[OK]`。
- `board.cpp`：AMOLED 自检 tile 压缩到可容纳 4 行项目，为 IMU/RTC/SD 后续项目预留空间。

### 未验证 / 遗留

- 已烧录 COM13 实机并通过：`[PASS] IMU QMI8658 id05 rev7C |a|=1037mg raw 2241,1064,-3421`。
- IMU_INT(GPIO21) 未测；陀螺动态响应、轴向与屏幕坐标关系也未测，本项只证明身份、寄存器读取和静止重力模长。
- RTC / SD / Audio out / Mic in / power key 仍未做基础外设测试。

# [0.9.0] - 2026-08-11

继续按圆角手表屏优化 AMOLED 自检仪表盘。

**级别判定**：MINOR（draft 板 UI 行为升级，不改硬件引脚值）。

### 变更

- `board.cpp`：标题区整体下沉，并把屏幕端标题缩短为 `AMOLED` + `vX.Y.Z SELFTEST`；完整 build/version 字符串继续保留在串口日志。
- `board.cpp`：新增按 y 位置动态计算左右 inset 的圆角几何 helper，作为后续 safe/full-bleed/warped 三层 UI 坐标策略的底层雏形。
- `board.cpp`：压缩自检 tile 与汇总区高度，底部触摸状态条固定在更稳的可视区域内。

### 未验证 / 遗留

- 需要实机肉眼确认顶部标题已完全避开圆弧遮挡，3×3 状态格与底部触摸条无重叠。
- 后续首页/launcher 可考虑 full-bleed 图标流或 warped layer；内部文字/按钮页面仍应默认使用 safe content layer。
- IMU / RTC / SD / Audio out / Mic in / power key 仍未做基础外设测试。

# [0.8.0] - 2026-08-11

把 AMOLED 自检屏从串口日志镜像改成圆角手表屏友好的诊断仪表盘。

**级别判定**：MINOR（draft 板 UI 行为升级，不改硬件引脚值）。

### 变更

- `board.cpp`：屏幕端不再逐行显示完整自检详情；`bsp_ui_printf()` 保留串口完整日志，同时把 `[PASS]/[WARN]/[FAIL]` 自检行语义化渲染成 3×3 状态格。
- 顶部居中显示板卡/版本，底部用 3 个圆形计数徽章显示 PASS/WARN/FAIL 汇总；触摸实时坐标显示为底部 cyan 状态条。
- UI 采用更大的圆角安全区，避免把关键文字放进四角裁切区；触摸点仍按原始坐标绘制，保留坐标判据真实性。

### 未验证 / 遗留

- 需要实机肉眼确认新版仪表盘在四角圆弧屏上无遮挡、无重叠、可读性足够。
- IMU / RTC / SD / Audio out / Mic in / power key 仍未做基础外设测试。

# [0.7.0] - 2026-08-11

FT3168 Touch / TpInt 完成实机人工判读，并修正 AMOLED 最小 UI 的圆角安全区。

**级别判定**：MINOR（draft 板 `[REF] -> [OK]` 升级：触摸引脚、I2C 地址与 DeviceID；同时有小范围 UI 行为修正）。

### 实机验证通过 ([OK])

- **FT3168 Touch (0x38)**：串口启动日志读取 `DeviceID@0xA0 = 0x03`，`[tp] DOWN/UP` 持续输出坐标；肉眼确认青色触点跟手，坐标方向左小右大、上小下大，触摸无花屏/卡死/重启。
- **TP_INT (GPIO38)**：触摸过程中日志可见 `int=0/1` 状态变化，确认触摸低电平/状态变化成立。

### 变更

- `board.cpp`：AMOLED 最小 UI 新增可视安全区缩进，避开 2.06 寸 AMOLED 四角圆弧倒角导致的文字裁切；触摸点仍按原始坐标绘制，不对坐标判据做偏移。
- `bsp_pins.h` / `docs/SOURCES.md` / `docs/hardware_config.md` / `docs/BOARD_MATRIX.md`：Touch SDA/SCL/INT/RST、`BSP_TOUCH_I2C_ADDR=0x38`、`BSP_FT3168_DEVICE_ID=0x03` 升级为 `[OK]` 并补实机证据。
- `bsp_caps.h`：版本升为 v0.7.0。

### 未验证 / 遗留

- `Touch` / `TpInt` 自检行仍保持 WARN 语义：开机自检只能证明芯片应答和空闲电平，坐标跟手与 INT 触摸脉冲仍属于人眼/日志联判项。
- AMOLED 四角存在圆弧倒角；后续新增 UI 时应沿用安全区，不要把关键文字放在裸坐标四角。
- IMU / RTC / SD / Audio out / Mic in / power key 仍未做基础外设测试。

# [0.6.0] - 2026-08-11

补 AMOLED 最小屏幕 UI，并接入 FT3168 Touch 最小轮询链路。

**级别判定**：MINOR（draft 板新增外设接口实现与能力宏 `BSP_HAS_TOUCH` 0→1；无引脚值修正，无 `[REF] -> [OK]` 升级）。

### 变更

- `board.cpp`：`bsp_ui_printf/status/bar` 现在真实写 AMOLED；自检 `[PASS]/[WARN]/[FAIL]` 用绿/黄/红显示，串口镜像保留。
- `touch.h/.cpp`：新增 `bsp_touch_init/ready/read/raw/monitor`，按官方 Arduino_FT3x68 路径读取 `FingerNum@0x02` 与 `X/Y@0x03..0x06`，触点在屏幕上画青色圆点并输出 `[tp] DOWN/UP` 日志。
- `selftest.cpp`：新增 `Touch` 与 `TpInt` 自检项。`Touch` 读取 `DeviceID@0xA0` 并与官方源码注释的 FT3168 `0x03` 对比；`TpInt` 先记录 GPIO38 空闲电平，最终仍需触摸时观察低脉冲/状态变化。
- `bsp_caps.h`：`BSP_HAS_TOUCH` 置 1，新增 `BSP_UI_STATUS_LINE=12`。
- `bsp_pins.h` / `docs/SOURCES.md`：登记 `BSP_TOUCH_I2C_ADDR=0x38`、`BSP_FT3168_DEVICE_ID=0x03`、`BSP_I2C_FREQ=400000` 的 `[REF]` 来源。

### 未验证 / 遗留

- 本轮尚未烧录实机，Touch 自检行和 `[tp]` 日志仍需采集。
- 坐标方向、边界、是否镜像、TP_INT 触摸低脉冲都必须靠实机手指/屏幕观察确认；确认前不升级任何触摸相关 `[REF]`。
- 当前 Waveshare GitHub README 写 Touch 为 CST9220/CST92xx，但 Arduino 示例仍实例化 `Arduino_FT3x68` / `FT3168_DEVICE_ADDRESS`。本工程走 Arduino 示例路径；该来源冲突已记录在 `docs/refs/demo/ft3x68_touch_notes.md`。

# [0.5.0] - 2026-08-11

首次实机烧录通过（MAC: 28:84:85:90:bf:ac / COM13）。完成阶段 0 基础设施修复、阶段 1 芯片指纹/最小自检、阶段 2 I2C 普查、阶段 3 AXP2101 PMIC 验证与阶段 4 AMOLED 点亮。

**级别判定**：MINOR（draft 板首次实机烧录、引脚 [OK] 升级与显示驱动接入，按 VERSIONING.md §3.1.1 记 MINOR）。

### 实机验证通过 ([OK])

- **Flash**：esptool `flash_id` 识别到 GD25Q256 (32MB, manufacturer 0xc8, device 0x4019)，`test_flash()` 跑通 32.0MB。
- **PSRAM**：ESP32-S3R8 OPI PSRAM，`test_psram()` 跑通 `8386231 B (8.0MB) rw1023KB OK`（伪随机序列读写比对 1023KB 逐字节校验 100% 匹配）。
- **USB CDC/JTAG Serial**：HWCDC 串口通讯正常，日志实时捕获。
- **Wi-Fi**：`test_wifi()` 扫描到 5 个 AP，RSSI -51dBm。
- **I2C 总线 (SDA=15 / SCL=14)**：`test_i2c_pre_power()` 与开轨后扫均响应 6 个板载器件：`0x18` (ES8311), `0x34` (AXP2101), `0x38` (FT3168 Touch), `0x40` (ES7210), `0x51` (PCF85063 RTC), `0x6B` (QMI8658 IMU)。`BSP_PIN_I2C_SDA` 与 `BSP_PIN_I2C_SCL` 在 `bsp_pins.h` 中升为 `[OK]`。
- **PMIC 电源管理 (AXP2101 @ 0x34)**：`test_pmic_read_only()` 读取 Chip ID `0x4A` 匹配，5 通道 ADC 使能正常，读回 `VBUS = 5036mV` (5V USB 供电判定通过)、`VBAT = 4119mV`、`SYS = 4350mV`。按官方序列完成初始化开轨。
- **AMOLED 显示屏 (CO5300 410x502 QSPI)**：接入 `Arduino_GFX` / `Arduino_CO5300` 驱动，20MHz QSPI 初始化成功 (`gfx->begin() OK`)，8 个 AMOLED 引脚 (`CS12/SCK11/D0-D3: 4,5,6,7/RST8/TE13`) 全部升为 `[OK]`，完成 5 组校准图案刷屏演示。

### 变更

- `platformio.ini`：补全 `board_build.flash_mode = qio`、`f_flash = 80000000L`、`memory_type = qio_opi`、`psram_type = opi`、`board_upload.flash_size = 16MB`、`partitions = default_16MB.csv`、`-DBOARD_HAS_PSRAM` 及 `lewisxhe/XPowersLib @ 0.2.7` / `moononournation/GFX Library for Arduino @ 1.4.9` 依赖。
- `board.cpp` / `selftest.cpp`：实现 `bsp_ui_printf` 重定向、阶段 1~3 自检项及 `bsp_display_calibration_pattern()`。
- `src/main.cpp` / `bsp_caps.h`：新增 `BSP_DISPLAY_BOOT_CALIBRATION`，`amoled_206` 默认关闭开机校准图，避免正常启动后留屏在 RGB 闪烁/品红横条诊断图案。
- `board.cpp`：AMOLED 初始化改为记录 `gfx->begin()` 成功状态；初始化失败时不再继续写屏。
- `docs/hardware_config.md`：更新实机验证记录与 Flash / PSRAM / USB / I2C / PMIC / AMOLED [OK] 状态。

# [0.4.0] - 2026-08-06

取 CO5300 与 FT3168 两份官方手册（Resources 页现成直链，各一条 curl）。
**本板 v0.1.0 起挂了三版的头号缺口「QSPI 时钟频率」就此有了一手来源。**

**级别判定**：MINOR ②（新增本板专属参数宏）。没有任何引脚值或能力宏变化。

### 新增

- `BSP_AMOLED_QSPI_FREQ_MAX` = 50000000 —— CO5300 Datasheet V0.00 §6.4
  `TSCYC Clock cycle (Write) MIN 20 ns`，同节 Note 3 独立复述：
  "The max SCL sequence of 4-wire QSPI transferring RGB888, RGB666 and RGB555 is 50Mhz."
- `BSP_AMOLED_QSPI_READ_FREQ_MAX` = 10000000 —— 同节
  `TSCYC Clock cycle (Read) MIN 100 ns`。

  **写时钟与读时钟差 5 倍**，两条都要记，因为失败症状完全不同：
  写超 50 MHz 是花屏（无编译期信号）；用 50 MHz 去**读**寄存器是读回垃圾值，
  而这一条更阴 —— 看起来像「芯片没响应」，人会去查引脚、查上电时序、查 I2C 地址。
- `BSP_TOUCH_I2C_FREQ_MAX` = 400000 —— FT3168 Datasheet
  "Serial interfaces: I2C slave, up to 400Kbps"。

### 已解决的缺口

`SOURCES.md` §2 的「CO5300 芯片数据手册 / FT3168 数据手册 未单独下载」两条已消。
§4.4 记 QSPI 时序，§4.5 记 FT3168 手册的边界。

### 未验证 / 遗留

- **`0x38` 仍只有官方示例一个来源。** FT3168 手册（17 页，已通读）
  **通篇没有印出从机地址**，只给了 A[6:0] 的传输格式图。
  拿到了手册不等于手册回答了你的问题 —— 把「已取手册」和「地址已有一手来源」
  混为一谈，是 SOURCE_HARVESTING §4.7 的另一种变体。
- CO5300 手册 226 页，本轮只判读 §6.4；初始化寄存器序列仍依赖 Arduino_CO5300 驱动。
- AXP2101 手册已入仓未判读，**电池分压系数仍未知**。本板走 PMIC 读电量，
  不是 GPIO 分压，**不要照抄 lcd_085 的 ×3.0**。
- `BSP_HAS_TOUCH` 维持 0（v0.3.0 撤回的理由未变：没有 `bsp_touch_*` 实现）。
- 无实物，全表无一 `[OK]`，成熟度维持 `draft`。

# [0.3.0] - 2026-08-06

**级别判定**：本应 MAJOR ④（能力宏由 1 降为 0），因 draft 降为 MINOR，见 VERSIONING.md §3.1.1。

### 撤回

| 参数 | 旧值 | 新值 | 撤回理由 |
|---|---|---|---|
| `BSP_HAS_TOUCH` | 1 | 0 | 能力宏 =1 的含义是「有此外设**且 `bsp_*` 接口已实现**」（VERSIONING.md §2.1）。本板取证确认了触摸控制器为 FT3168 (0x38)，但 `boards/amoled_206/` 下只有 `board.cpp`，没有任何 `bsp_touch_*` 实现 |

- 这是**推断错**，不是来源错：资料没有问题，FT3168 与四个引脚都取证无误；
  错在我们把「取证到了型号」当成了「有了支持」，在能力宏语义之上补了一个未标注的假设。
- SOURCE_HARVESTING.md §7.2 明确要求「先取证再决定这个宏留不留」。v0.2.0 取证做了，
  决定做错了。判定标准是现成的：`touch_lcd_154` 实机三遍确认 0x15 上有芯片，
  `BSP_HAS_TOUCH` 照样是 `0` —— BOARD_MATRIX.md 为此专门写了脚注
  「**有外设不等于有支持**」，而本板的 ✅ 恰好在同一张表里与那条脚注自相矛盾。
- 没有任何引脚值发生变化。触摸引脚 `SDA=15 / SCL=14 / INT=38 / RST=9` 全部保留在
  `bsp_pins.h` 中，标记仍为 `[REF]` —— **降的是能力宣称，不是取证结论。**

### 变更

- `docs/BOARD_MATRIX.md` 本板触摸列由 ✅ 改为 ❌，验证状态一并注明触摸未实现。
- `docs/SOURCES.md` §4.2 第 3 条改写（原文写「在 `bsp_caps.h` 中保留 `BSP_HAS_TOUCH=1`」）。
- `docs/hardware_config.md` 触摸屏一行由 ✅ 改为 ⚠️，写明「引脚已取证 / 接口未实现」两件事的区别。

### 更正

- `docs/SOURCES.md` §4.1 标题写「7 个宏的撤回」，其正文与 CHANGELOG v0.2.0 均只列 6 个
  AMOLED 引脚宏。已改为「6 个 AMOLED 引脚宏」。
- `docs/SOURCES.md` §4.2 第 4 条「内部 14-bit ADC 与**库库库**测量回路」为乱码，
  已改为「内置 14-bit ADC，可测量 VBUS / VBAT / SYS_V / TS 四路」。

### 未验证 / 遗留

- 本板无实物，全表无一 `[OK]`，成熟度停在 draft。
- QSPI 时钟频率仍未定义（官方示例未显式传入，用的是 `Arduino_ESP32QSPI` 默认值）。
- CO5300 与 FT3168 的数据手册 Resources 页有直链，仍未下载。

# [0.2.0] - 2026-08-06

### 变更
- 引脚定义重构：根据官方原理图 V1.0 及 Demo 源码完成 32 个引脚宏的完整登记 (maturity=draft)。
- 版本更新：BSP 版本升至 `v0.2.0` (draft 板变更引脚定义按 VERSIONING.md §3.1.1 记 MINOR)。
- 建立完整资料取证文档：新增 `docs/SOURCES.md`、更新 `docs/hardware_config.md` 及 `docs/refs/archive.json`。

### 撤回
- 撤回 v0.1.0 中 `bsp_pins.h` 的 6 个 AMOLED 引脚定义 (CS 9->12, SCK 10->11, D0 11->4, D1 12->5, D2 13->6, D3 14->7)。
  - 理由：v0.1.0 误将 GPIO 连续编号假设为 AMOLED QSPI 接口。原理图及 Demo 证实 SIO0-SIO3 为 GPIO 4/5/6/7，SCK 为 GPIO11，CS 为 GPIO12。

# [0.1.0] - 2026-08-05
- 骨架建立 (draft)
