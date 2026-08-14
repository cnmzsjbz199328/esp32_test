# esp32_wroom32_audio 调试控制台 —— 设计文档

状态：设计阶段，未开始实现。本文档是下一步开发的依据；实现时若与本文档出现分歧，先回来改文档，再动代码。

## 1. 背景与目标

`podcast_app.cpp` 现在的状态机（`BOOT -> WIFI_CONNECT -> PODCAST_RESOLVE -> BT_CONNECT ->
STREAM_PLAY -> RETRY/ERROR`）目前只能通过 USB 串口日志观察，调试必须物理接线、且信息是滚动日志而非结构化状态。今天的两次实测已经证明：这类问题（相对 URL 未拼接、content-type 误判）如果没有清晰的分阶段状态视图，很容易被淹没在日志里。

**2026-08-13 实机验证补充**：resolve 修复验证通过（`status=200 ok=true`），BT_CONNECT 也验证通过（`anko43650682` 成功 `CONNECTED`），但 `STREAM_PLAY` 打开 HTTPS 流时出现 `SSL - Memory allocation failed`，随后连 resolve 阶段也开始复现同样的内存分配失败。这与本板 ESP32-WROOM-32（无 PSRAM，仅 320KB 片上 SRAM）同时维持 WiFi + `WiFiClientSecure`（mbedTLS 单条 TLS 连接约需 40~50KB 堆）+ Classic BT A2DP + MP3 解码缓冲区（12KB 环形缓冲）的堆内存压力吻合，而不是内容类型判断的逻辑问题。这条发现直接提高了 `free_heap` 这类诊断字段的优先级——见 6.1/6.2 节调整。

目标：做一个局域网内可访问的网页调试控制台，让开发者不接 USB 也能看到板子当前处于哪个阶段、关键指标是否正常、并能触发少量控制动作。范围边界（已在讨论中定下）：

- 传输层用 WiFi，不新增 BLE 通道（Classic BT A2DP 音频链路与浏览器可控的 Web Bluetooth 不兼容，见前序讨论）。
- 板子本地直接提供 HTTP 服务，不经 Cloudflare 中转；离开局域网的远程访问是明确排除在本期之外的 backlog 项。
- 前端虽然功能量不大，但按成熟前端工程的架构和设计规范来做，不是"能跑就行"的一次性脚本。

## 2. 总体架构

```
┌─────────────────────────────┐        HTTP (LAN only)        ┌──────────────────────┐
│  esp32_wroom32_audio         │ <────────────────────────────> │  浏览器 (手机/电脑)   │
│                               │                                 │                        │
│  podcast_app.cpp (状态机)     │──writes──▶ AppStatus (单一状态源) │  Debug Console SPA    │
│  bt_audio.cpp (BT/解码状态)   │──writes──▶                        │  state / api / render │
│                               │                                 │  三层分离              │
│  web_status.cpp (新增)        │◀─reads──  HTTP handler          │                        │
│    - GET  /status  (JSON)     │                                 │                        │
│    - POST /control (JSON)     │                                 │                        │
│    - GET  /        (内嵌页面) │                                 │                        │
└─────────────────────────────┘                                 └──────────────────────┘
```

关键决策与理由：

1. **异步 HTTP server（`ESPAsyncWebServer` + `AsyncTCP`），不用阻塞式 `WebServer`。**
   `podcast_app_loop()` 里 `pump_stream()` / `bt_audio_loop()` 对时序敏感（环形缓冲区一旦跟不上会丢帧），阻塞式 HTTP server 在处理请求时会卡住整个 `loop()`，直接影响播放。异步 server 把请求处理放到独立任务/回调里，不占用主循环时间片。
2. **单一状态源（single source of truth）：新增一个 `AppStatus` 结构体，由状态机在关键节点写入，HTTP handler 只读不算。**
   现状是数据分散在各个 `static` 变量和 `Serial.printf` 里。要做结构化 API，必须先把这些状态收敛成一个显式结构体（`web_status.h` 里定义），状态机在 `enter_stage()` / `resolve_podcast()` / `bt_audio_loop()` 等已有的埋点位置顺手写入，不新增业务逻辑，只是把"已经知道的事"暴露出去。
3. **前端页面以 C++11 原始字符串字面量（`R"HTMLDOC(...)HTMLDOC"`）整页内嵌进固件，不用 LittleFS/SPIFFS。**
   页面预计几 KB，用文件系统分区（还要改 `huge_app.csv` 分区表、处理挂载失败兜底）纯属过度设计。原始字符串字面量不需要转义引号，可以整段粘贴标准 HTML/CSS/JS，源码可读性和普通 `.html` 文件几乎一样，且没有运行时挂载失败的失败模式。
4. **不引入任何外部 CDN 依赖（字体、图标库、框架 CDN 链接）。**
   这是一个局域网调试工具，必须在"能连上板子但连不上外网"的场景下依然可用（这恰恰是调试网络问题时最常见的场景）。所有 CSS/JS 必须内联在同一个响应里。

## 3. 后端 API 契约

### 3.1 `GET /status`

```jsonc
{
  "firmware": {
    "board_id": "esp32_wroom32_audio",
    "version": "0.3.0",
    "uptime_ms": 128340,
    "free_heap": 142880,
    "min_free_heap_ever": 18240,   // ESP.getMinFreeHeap()：开机以来见过的最低水位，
                                    // 是定位间歇性 OOM（如 SSL 分配失败）的关键字段——
                                    // 出问题那一刻的瞬时值往往抓不到，水位线能抓到
    "heap_at_stage_entry": {        // 每次 enter_stage() 时快照一次 free_heap，
      "wifi_connect": 148200,       // 用于回答"是哪个阶段把内存吃掉的"
      "podcast_resolve": 145960,
      "bt_connect": 121440,
      "stream_play": 79680
    }
  },
  "stage": {
    "name": "STREAM_PLAY",       // BOOT | WIFI_CONNECT | PODCAST_RESOLVE | BT_CONNECT | STREAM_PLAY | RETRY | ERROR
    "entered_ms_ago": 4210,
    "retry_target": null,         // 仅 stage == "RETRY" 时非空，取值同 stage.name 枚举
    "retry_delay_ms": null
  },
  "wifi": {
    "connected": true,
    "ssid": "Laban",
    "ip": "192.168.1.42",
    "rssi": -54
  },
  "resolve": {
    "last_status_code": 200,
    "last_ok": true,
    "last_content_type": "",
    "last_error": null
  },
  "bt": {
    "state": "CONNECTED",         // STOPPED | STARTING | CONNECTING | CONNECTED | ERROR
    "target_name": "anko43650682"
  },
  "stream": {
    "open": true,
    "codec": "mp3",               // pcm | mp3 | unsupported | null(未打开)
    "content_type": "audio/mpeg",
    "buffered_bytes": 3072,
    "buffer_capacity_bytes": 12288,
    "dropped_bytes_total": 0,
    "mp3_sample_rate": 44100,
    "sample_rate_mismatch": false // true 时说明源码不是 44.1kHz，音调/速度会偏
  }
}
```

字段设计原则：

- 所有"当前是否正常"的判断（如 `sample_rate_mismatch`、`resolve.last_ok`）在后端算好、以布尔值给出，前端不重复实现判断逻辑——避免前后端对同一件事有两套标准。
- 时间字段统一用"距现在多少毫秒"（`*_ms_ago`）而不是绝对时间戳：板子没有 RTC，绝对时间没有意义，且这样前端不用处理时区/时钟漂移。
- 错误一律 `string | null`，不用空字符串表示"无错误"，避免前端要猜 `""` 和"没有这个字段"是否等价。

### 3.2 `POST /control`

请求体：

```json
{ "action": "reconnect_bt" }
```

或

```json
{ "action": "restart_pipeline" }
```

这两个动作直接复用 `poll_boot_button()` 里已有的短按/长按逻辑（`bt_audio_restart()` + `enter_stage(BtConnect)`；`reset_pipeline()`），不新增业务分支，网络只是物理按键之外的第二个入口。

响应：

```json
{ "ok": true }
```

失败（未知 action / 板子暂不能处理）：

```json
{ "ok": false, "error": "unknown action: foo" }
```

对应 HTTP 400。所有错误响应都是这个 `{ "ok": false, "error": string }` 的形状，前端只需要一个统一的错误解析路径。

### 3.3 `GET /`

返回内嵌的调试页面（`text/html`），无查询参数、无鉴权。

### 3.4 明确排除的内容（v1 不做，记录在案避免遗忘）

- 鉴权：默认信任同一局域网，不加密码/token。前提是这块板子的 WiFi 环境本身可信；如果不是，需要先补鉴权再上线，这一条会写进 CHANGELOG 的"未验证/遗留"。
- CORS：默认同源（页面和 API 都来自板子自己），不开跨域头。
- 历史数据/时间序列：`/status` 只反映"此刻"，不做日志缓冲区/图表。
- 远程（离开局域网）访问：需要 Cloudflare Worker 中转 + 板子主动上报，属于独立的后续任务。

## 4. 前端架构

### 4.1 分层

不引入构建工具（没有 npm/webpack/vite）——页面要整体内嵌进固件源码，构建链越简单，越不容易在"写 HTML 的人"和"编译固件的人"之间产生同步问题。但**不用构建工具不等于不分层**，单文件内部仍按职责拆成三层，用注释分节，各层之间只通过明确的接口通信：

```
┌────────────────────────────────────────────┐
│ render.js  —— 纯函数：state -> DOM 更新       │
│   只做 DOM 读写，不发请求、不存状态            │
├────────────────────────────────────────────┤
│ state.js   —— 唯一状态存储 + 订阅/通知          │
│   { data, connMode, lastError } + subscribe() │
├────────────────────────────────────────────┤
│ api.js     —— fetch 封装：超时、重试、退避       │
│   与固件的 5s/10s/20s 退避策略保持同一节奏感     │
└────────────────────────────────────────────┘
```

- `api.js` 只负责"发请求、处理网络层失败"，不知道 DOM 是什么样。
- `state.js` 是唯一可写状态的地方，`render.js` 订阅它、状态变了就重渲染，`render.js` 本身不持有状态。
- `render.js` 用有针对性的 `textContent`/`classList` 更新，而不是整页 `innerHTML` 重写——页面小，性能不是主要理由，主要理由是避免每次轮询都重建 DOM 导致按钮焦点丢失、动画/过渡被打断。

这三层加起来预计不超过 200 行 JS，之所以仍要分层，是因为这是后续任何人接手时判断"这个 bug 是网络层还是渲染层"的最低成本方式，而不是因为规模需要。

### 4.2 轮询策略（呼应固件已有的退避设计）

- 基础轮询间隔 1.5s。
- 页面不可见时（`document.visibilitychange`）暂停轮询——板子的 HTTP server 和音频管线共享同一颗 CPU，没必要在没人看的时候还占资源。
- 连续请求失败时退避（1.5s → 3s → 6s → 上限 15s），失败期间显示"与板子断开，正在重连"，恢复后立即回到 1.5s。这个退避节奏和 `podcast_app.cpp` 里 `s_retry_delay_ms` 的 5s/10s/20s 是同一种设计语言，方便任何看过固件代码的人立刻理解前端在干什么。

### 4.3 页面状态（不是 API 状态，是"页面自己知道什么"）

| 页面状态 | 触发条件 | 界面表现 |
|---|---|---|
| `loading` | 首次加载，还没拿到第一次 `/status` 成功响应 | 骨架屏，不显示任何具体数值 |
| `live` | 最近一次轮询成功 | 正常展示所有数据 |
| `stale` | 曾经成功过，现在连续失败但未超过断线阈值 | 保留最后一次已知数据，整体变灰 + 顶部黄色横幅"数据可能已过期" |
| `disconnected` | 连续失败超过阈值（如 4 次） | 顶部红色横幅"无法连接到板子"，控制按钮禁用 |

这四态是前端和"后端连不连得上"这件事解耦的关键：调试控制台自己失联和板子内部处于 `ERROR` stage 是两件完全不同的事，UI 上必须能区分（前者是黄/红banner，后者是 stage stepper 里的红色节点）。

## 5. UI 设计

### 5.1 信息架构（从上到下）

1. **顶部栏**：板子 ID、固件版本、IP、uptime——一眼确认"我连的是哪块板子、连了多久"。
2. **管线进度条（stepper）**：横向排列 `BOOT / WIFI_CONNECT / PODCAST_RESOLVE / BT_CONNECT / STREAM_PLAY`，当前阶段高亮，`RETRY`/`ERROR` 时对应节点变红并显示原因。这是整个页面最重要的区域，必须不滚动就能看到。
3. **指标卡片区**（响应式网格，宽屏 4 列/窄屏 1 列）：
   - WiFi 卡：SSID、IP、RSSI（带信号强度图标，弱信号有视觉预警）
   - Resolve 卡：最近一次状态码、ok/失败原因
   - Bluetooth 卡：连接状态、目标设备名
   - Stream 卡：codec、缓冲区占用（进度条形式）、丢弃字节累计、采样率是否匹配 44.1kHz
4. **控制区**：两个按钮"重连蓝牙" / "重启管线"，`restart_pipeline` 会打断当前播放，按钮需要二次确认（不是浏览器原生 `confirm()`，用页面内的小型确认态，避免原生弹窗打断轮询体验）。

### 5.2 视觉设计 token

用 CSS 自定义属性集中定义，不在各处硬编码颜色值：

```css
:root {
  --color-bg: #0b0e11;
  --color-surface: #161b22;
  --color-border: #2a3138;
  --color-text: #e6edf3;
  --color-text-dim: #8b949e;

  --color-stage-done: #3fb950;    /* 已完成的管线节点 */
  --color-stage-active: #58a6ff;  /* 当前节点 */
  --color-stage-pending: #30363d; /* 未到达的节点 */
  --color-stage-error: #f85149;   /* RETRY / ERROR */
  --color-warn: #d29922;          /* stale banner、弱信号等 */

  --radius: 8px;
  --space-1: 4px; --space-2: 8px; --space-3: 16px; --space-4: 24px;
}
```

暗色为默认（调试工具通常在设备附近夜间/机柜环境使用），不做亮色适配——这是刻意的取舍，为一个内部调试页做双主题切换的投入产出比不划算，比自建 palette 更值得把精力花在状态语义的一致性上（同一个颜色永远只代表一件事：绿=完成/正常，蓝=进行中，红=错误，黄=警告/过期，不能在指标卡里挪作他用）。

### 5.3 可访问性（即使是内部工具也不能忽略）

- Stage stepper 的状态变化用 `aria-live="polite"` 区域同步播报，不依赖颜色单一维度传达信息（每个节点同时有文字标签，不是纯图标/纯颜色）。
- 所有可交互元素（按钮）原生 `<button>`，保证键盘可达和默认的 focus 样式,不用 `<div onclick>`。
- 颜色对比度按 WCAG AA（正文文字对背景 ≥ 4.5:1）核对，上面 token 里的 `--color-text` / `--color-bg` 组合需要用对比度工具复核一遍（设计阶段先记这一条，实现时用浏览器 DevTools 的 contrast checker 过一遍）。

### 5.4 响应式

- 断点只设一个（480px），因为使用场景就两种：电脑浏览器（宽屏网格）和手机浏览器（单列堆叠），不需要中间态。
- 触控目标（按钮）最小 44×44px，照顾手机上操作。

## 6. 非功能性约束

### 6.1 Flash / RAM 预算

当前 `esp32_wroom32_audio` 构建：Flash 54.8%、RAM 22.7%（`huge_app.csv` 分区）。新增 `ESPAsyncWebServer` + `AsyncTCP` + 内嵌页面字符串，预估 Flash 增量在个位数百分比。实现阶段第一件事就是跑一次 `pio run -e esp32_wroom32_audio` 看实际增量，如果 Flash 占用超过 80%，需要回来重新评估（比如页面内容做 gzip 预压缩再内嵌，`ESPAsyncWebServer` 本身支持直接 serve 预压缩内容）。

### 6.2 与音频管线的资源竞争

`web_status.cpp` 里的 HTTP handler 只读 `AppStatus` 结构体、不做阻塞操作（不在 handler 里发起新的 HTTP 请求或做耗时计算），避免和 `pump_stream()` 抢 CPU。`AppStatus` 结构体的读写需要和现有 `s_pcm_mux`（`bt_audio.cpp` 里已有的临界区模式）保持一致的并发保护思路，防止 HTTP 任务和主循环任务同时读写产生撕裂数据。

**2026-08-13 更新——这一节的风险已经从"理论上要注意"变成"已经在实机上炸了"**：`STREAM_PLAY` 阶段的 `SSL - Memory allocation failed` 证实了 WiFi TLS + Classic BT A2DP + MP3 解码缓冲同时活跃时堆内存吃紧是真实存在的问题，不是假设。这对本调试控制台的设计有两点直接影响：

1. **调试 server 本身必须是这场内存竞争里最轻的一个消费者**，而不是再加一个重的。`/status`、`/control` 走明文 HTTP（不是 HTTPS），`ESPAsyncWebServer` 的连接数上限设小（比如同时只接受 1 个客户端），避免调试工具自己把本就紧张的堆挤爆、甚至掩盖或加重正在追查的 bug。
2. **`heap_at_stage_entry` 和 `min_free_heap_ever` 这两个字段不再是"锦上添花"，而是 Phase 0 就要做出来的核心診斷能力**——现在这个 heap 耗尽 bug 本身就需要这份数据才能定位是哪一步、涨到多少字节时崩的。见 8 节 Phase 0 优先级调整。

## 7. 验证计划

- 静态门禁：和现有流程一致，`tools/check_layering.py` + `tools/check_status_sync.py` + `pio run -e esp32_wroom32_audio`。
- 实机验证清单（追加进 `docs/bringup_log.md` 同一份记录里，不单独开一份）：
  - 手机和电脑各开一次页面，确认 stepper 实时反映阶段切换。
  - 断开板子 WiFi 再恢复，确认页面能从 `disconnected` 自动回到 `live`，不需要手动刷新。
  - 点击"重连蓝牙"/"重启管线"，确认效果和物理短按/长按 BOOT 键一致。
  - 播放中打开页面，确认没有明显卡顿/掉字（交叉验证 6.2 的资源竞争假设）。

## 8. 分阶段实现计划

1. **Phase 0 —— 打通链路，且优先做 heap 诊断字段**：`AppStatus` 结构体 + 最小 `GET /status`（先不做页面，用 `curl`/浏览器直接看 JSON），第一批字段就包含 `free_heap` / `min_free_heap_ever` / `heap_at_stage_entry`，因为这份数据现在就能直接用于追查 `STREAM_PLAY` 的 `SSL - Memory allocation failed`。同时确认异步 server 和现有状态机共存不会让本就紧张的堆更紧张（这是 6.2 节强调的风险，必须先测，不能假设没事）。
2. **Phase 1 —— 完整 API**：补全 `/status` 全部字段、`/control` 两个动作、统一错误格式。
3. **Phase 2 —— 前端**：按第 4、5 节实现三层 JS + 设计 token，内嵌进固件。
4. **Phase 3（backlog，本期不做）**：Cloudflare Worker 中转的远程访问、鉴权、日志时间线。

## 9. 待确认问题

- `ESPAsyncWebServer`/`AsyncTCP` 作为新 `lib_deps` 引入是否可以接受（会略微增加 Flash 占用，见 6.1）——**鉴于 heap 已经紧张，这个问题现在多一层分量**：调试 server 本身的堆占用需要在 Phase 0 就测出具体数字，如果它自己就要占用大几 KB～十几 KB，可能需要考虑更轻量的 HTTP 实现（比如不用 `ESPAsyncWebServer` 而是极简的手写 socket handler），这个取舍要等 Phase 0 数据出来再定，不提前假设哪个方案更好。
- Phase 0 需要先做一次"HTTP server 与 A2DP 音频共存"的最小验证，如果发现明显卡顿或加剧内存压力，回退到"仅在非 STREAM_PLAY 阶段响应 HTTP 请求"这种降级方案——**结论：现在就把这条降级路径写进设计**（而不是等 Phase 0 后再决定），因为已经有实机证据表明 STREAM_PLAY 阶段的堆本来就处于临界状态，调试 server 在这个阶段更应该保守。
- 是否要把 heap 耗尽本身列为独立于本文档的一个 P0 bug 优先修（`WiFiClientSecure` 生命周期、A2DP 启动后 heap 基线、`BluetoothA2DPSource` 内部缓冲区大小是否可调、backend 是否能代理成更小的连接数），本文档不覆盖这部分修复方案，只覆盖"如何用调试控制台观测它"。
