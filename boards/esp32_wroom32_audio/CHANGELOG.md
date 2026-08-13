# Unreleased

### Added

- LAN debug console for `BSP_AUDIO_PIPELINE_APP`: embedded `/` page,
  structured `GET /status` JSON, and `POST /control` actions for Bluetooth
  reconnect and pipeline restart.
- `web_status.*` single status source with stage entry heap snapshots,
  current free heap, minimum free heap, resolve result, WiFi, Bluetooth, and
  stream diagnostics.
- Stream diagnostics now expose buffer capacity, dropped byte count, and MP3
  sample rate so the current TLS + A2DP + MP3 heap pressure can be observed
  without USB serial.

### Notes

- The debug console uses plaintext LAN HTTP with no authentication, matching
  the current design scope. Real-hardware coexistence with active A2DP playback
  still needs validation.

# [0.1.0] - 2026-08-13

骨架建立 (draft)。第六个板级：ESP32-WROOM-32 Audio Bridge，唯一的经典
ESP32（非 S3），无屏，价值定位是 Classic Bluetooth（SPP + A2DP Source）
无屏能力扩展节点。

### 新增

- `boards/esp32_wroom32_audio/`：`bsp_caps.h`（全部 `BSP_HAS_*` 置 0，仅
  `BSP_HAS_WIFI=1`）、`bsp_pins.h`（BOOT + 板载 LED，均 `[DOC]`）、
  `board.cpp`（最小 `bsp_*` 实现：串口 UI 转发、BOOT 按键、LED 心跳闪烁）、
  `selftest.cpp`（Chip 身份、Flash、BOOT、LED 占位、WiFi 扫描、Classic BT
  栈可用性）
- `platformio.ini` 新增 `[common_esp32]`（不带 S3 专属的
  `ARDUINO_USB_MODE`/`ARDUINO_USB_CDC_ON_BOOT` 宏）与 `[env:esp32_wroom32_audio]`
  （`board = esp32dev`）
- `docs/hardware_config.md`、`docs/SOURCES.md`、`docs/bringup_log.md` 骨架

### 未验证 / 遗留

- 全部。本板无实机自检记录，全表无一 `[OK]`，成熟度维持 `draft`。
- 板载 LED 引脚（GPIO2）只是通行约定，未经本板实测确认。
- Flash 容量、PSRAM 存在性、供电稳定性、模组丝印均未核实。
- Classic BT 仅验证栈能否 `begin()`，SPP/A2DP 收发、配对、播放测试均未实现。
- BLE advertising、UART 命令协议（`audio.status` 等）、与
  `lib/ecosystem_protocol/` 的对接均未开始。
# [0.2.0] - 2026-08-13

Pipeline app skeleton for the ESP32-WROOM-32 Audio Bridge.

### Added

- `BSP_AUDIO_PIPELINE_APP` mode for `[env:esp32_wroom32_audio]`; boot now enters
  the serial-logged app state machine instead of the generic BSP selftest path.
- WiFi auto-connect state with `wifi_secret.h` credentials and 5s/10s/20s
  retry backoff.
- Podcast resolver for `/api/radio/resolve?id=bbc_global_podcast`, including
  `success`, non-empty URL, and content-type validation.
- `bt_audio.*` board module using ESP32-A2DP Source with a hard-coded target
  name (`BSP_BT_SPEAKER_NAME`, default `"Your Speaker"`), reconnect handling,
  and a small PCM ring buffer.
- `podcast_app.*` state machine:
  `BOOT -> WIFI_CONNECT -> PODCAST_RESOLVE -> BT_CONNECT -> STREAM_PLAY -> RETRY/ERROR`.

### Notes

- `STREAM_PLAY` can pump direct PCM-like streams into A2DP. MP3/AAC streams are
  detected and logged, but the decoder boundary is intentionally left explicit
  for the next step.

# [0.3.0] - 2026-08-13

### Fixed

- `resolve_podcast()` now joins a host-relative `url` field (as returned by
  the current backend, e.g. `/api/radio/stream?id=...`) against
  `BSP_RADIO_BACKEND_BASE_URL` before opening it. `HTTPClient::begin()`
  rejects any URL without a `scheme://` outright, so this previously made
  `STREAM_PLAY` fail every attempt against the real backend.
- `BSP_BT_SPEAKER_NAME` default wired to the real target speaker
  (`anko43650682`) as a build flag on `[env:esp32_wroom32_audio]`.

### Added

- On-device MP3 decode path: `bt_audio_feed_mp3()` wraps
  `arduino-libhelix`'s `MP3DecoderHelix`, decoding compressed frames to PCM
  and pushing them into the existing ring buffer. `podcast_app.cpp` routes
  `audio/mpeg` streams here instead of idling with a "decoder not wired" log.

### 未验证 / 遗留

- A2DP source output is fixed at 44.1kHz stereo 16-bit; there is no
  resampler. A stream encoded at any other rate plays back at the wrong
  pitch/speed (`bt_audio.cpp` logs a warning once per stream if this
  happens, but does not correct it).
- AAC (`audio/aac`, `audio/aacp`) is still unsupported — only MP3 has a
  decoder wired.
- The full pipeline (WiFi -> resolve -> BT connect -> MP3 decode -> audible
  playback) has not yet been verified on real hardware against a paired
  speaker; only build success and static gates have been checked.
