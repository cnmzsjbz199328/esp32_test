#include "web_status.h"

#include <ArduinoJson.h>
#include <ESPAsyncWebServer.h>
#include <WiFi.h>
#include "bsp.h"
#include "bt_audio.h"

struct WebStatusState {
    WebStatusStage stage = WebStatusStage::Boot;
    WebStatusStage retry_target = WebStatusStage::WifiConnect;
    bool retry_active = false;
    uint32_t retry_delay_ms = 0;
    uint32_t stage_entered_ms = 0;
    uint32_t heap_at_stage_entry[7] = {};

    int resolve_status_code = 0;
    bool resolve_ok = false;
    String resolve_content_type;
    String resolve_error;

    bool stream_open = false;
    WebStatusStreamCodec stream_codec = WebStatusStreamCodec::None;
    String stream_content_type;

    WebControlAction pending_control = WebControlAction::None;
};

static AsyncWebServer s_server(80);
static WebStatusState s_status;
static SemaphoreHandle_t s_status_mutex = nullptr;

static constexpr size_t kStageCount = 7;

static size_t stage_index(WebStatusStage stage)
{
    return static_cast<size_t>(stage);
}

const char* web_status_stage_name(WebStatusStage stage)
{
    switch (stage) {
        case WebStatusStage::Boot: return "BOOT";
        case WebStatusStage::WifiConnect: return "WIFI_CONNECT";
        case WebStatusStage::PodcastResolve: return "PODCAST_RESOLVE";
        case WebStatusStage::BtConnect: return "BT_CONNECT";
        case WebStatusStage::StreamPlay: return "STREAM_PLAY";
        case WebStatusStage::Retry: return "RETRY";
        case WebStatusStage::Error: return "ERROR";
    }
    return "?";
}

static const char* codec_name(WebStatusStreamCodec codec)
{
    switch (codec) {
        case WebStatusStreamCodec::None: return nullptr;
        case WebStatusStreamCodec::Unsupported: return "unsupported";
        case WebStatusStreamCodec::Pcm: return "pcm";
        case WebStatusStreamCodec::Mp3: return "mp3";
    }
    return nullptr;
}

static WebStatusState snapshot_status()
{
    if (s_status_mutex) xSemaphoreTake(s_status_mutex, portMAX_DELAY);
    WebStatusState copy = s_status;
    if (s_status_mutex) xSemaphoreGive(s_status_mutex);
    return copy;
}

static void send_json(AsyncWebServerRequest* request, JsonDocument& doc, int status = 200)
{
    String body;
    serializeJson(doc, body);
    request->send(status, "application/json", body);
}

static void send_error(AsyncWebServerRequest* request, int status, const String& error)
{
    JsonDocument doc;
    doc["ok"] = false;
    doc["error"] = error;
    send_json(request, doc, status);
}

static const char kHtmlPage[] PROGMEM = R"HTMLDOC(
<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>esp32_wroom32_audio Debug Console</title>
<style>
:root {
  --color-bg: #0b0e11;
  --color-surface: #161b22;
  --color-border: #2a3138;
  --color-text: #e6edf3;
  --color-text-dim: #8b949e;
  --color-stage-done: #3fb950;
  --color-stage-active: #58a6ff;
  --color-stage-pending: #30363d;
  --color-stage-error: #f85149;
  --color-warn: #d29922;
  --radius: 8px;
  --space-1: 4px;
  --space-2: 8px;
  --space-3: 16px;
  --space-4: 24px;
}
* { box-sizing: border-box; }
body {
  margin: 0;
  background: var(--color-bg);
  color: var(--color-text);
  font-family: system-ui, -apple-system, BlinkMacSystemFont, "Segoe UI", sans-serif;
  font-size: 15px;
  letter-spacing: 0;
}
main { width: min(1120px, 100%); margin: 0 auto; padding: var(--space-3); }
header { display: flex; flex-wrap: wrap; align-items: baseline; justify-content: space-between; gap: var(--space-2); padding: var(--space-2) 0 var(--space-3); border-bottom: 1px solid var(--color-border); }
h1 { margin: 0; font-size: 22px; font-weight: 700; }
.meta { display: flex; flex-wrap: wrap; gap: var(--space-2); color: var(--color-text-dim); }
.banner { display: none; margin: var(--space-3) 0; padding: var(--space-2) var(--space-3); border-radius: var(--radius); font-weight: 650; }
.banner.warn { display: block; background: rgba(210,153,34,.14); color: #f0c36a; border: 1px solid rgba(210,153,34,.45); }
.banner.error { display: block; background: rgba(248,81,73,.14); color: #ff9b95; border: 1px solid rgba(248,81,73,.45); }
.stale main { opacity: .72; }
.stepper { display: grid; grid-template-columns: repeat(5, 1fr); gap: var(--space-2); margin: var(--space-4) 0; }
.step { min-height: 64px; border: 1px solid var(--color-border); border-radius: var(--radius); background: var(--color-surface); padding: var(--space-2); display: flex; flex-direction: column; justify-content: center; gap: var(--space-1); }
.step .dot { width: 12px; height: 12px; border-radius: 50%; background: var(--color-stage-pending); }
.step.done .dot { background: var(--color-stage-done); }
.step.active { border-color: var(--color-stage-active); }
.step.active .dot { background: var(--color-stage-active); }
.step.error { border-color: var(--color-stage-error); }
.step.error .dot { background: var(--color-stage-error); }
.step small, .label { color: var(--color-text-dim); }
.grid { display: grid; grid-template-columns: repeat(4, minmax(0, 1fr)); gap: var(--space-3); }
.card { border: 1px solid var(--color-border); border-radius: var(--radius); background: var(--color-surface); padding: var(--space-3); min-height: 170px; }
.card h2 { margin: 0 0 var(--space-2); font-size: 16px; }
.metric { display: flex; justify-content: space-between; gap: var(--space-2); padding: 6px 0; border-top: 1px solid rgba(42,49,56,.7); }
.metric:first-of-type { border-top: 0; }
.value { text-align: right; overflow-wrap: anywhere; }
.ok { color: var(--color-stage-done); }
.bad { color: var(--color-stage-error); }
.warnText { color: var(--color-warn); }
.bar { height: 10px; border-radius: 999px; background: var(--color-stage-pending); overflow: hidden; margin-top: var(--space-2); }
.bar > span { display: block; height: 100%; width: 0; background: var(--color-stage-active); }
.controls { display: flex; flex-wrap: wrap; gap: var(--space-2); margin: var(--space-4) 0; }
button { min-height: 44px; border: 1px solid var(--color-border); border-radius: var(--radius); color: var(--color-text); background: var(--color-surface); padding: 0 var(--space-3); font: inherit; font-weight: 650; cursor: pointer; }
button:hover:not(:disabled) { border-color: var(--color-stage-active); }
button:disabled { opacity: .45; cursor: not-allowed; }
button.danger[data-confirm="true"] { border-color: var(--color-stage-error); color: #ff9b95; }
.skeleton .value, .skeleton h1 { color: transparent; background: linear-gradient(90deg, #20262d, #303842, #20262d); border-radius: 4px; }
@media (max-width: 480px) {
  main { padding: var(--space-2); }
  .stepper, .grid { grid-template-columns: 1fr; }
  .step { min-height: 52px; }
}
</style>
</head>
<body class="skeleton">
<main>
  <header>
    <h1 id="board">esp32_wroom32_audio</h1>
    <div class="meta">
      <span id="version">loading</span>
      <span id="ip">ip unknown</span>
      <span id="uptime">uptime unknown</span>
    </div>
  </header>
  <div id="banner" class="banner" role="status"></div>
  <section class="stepper" aria-live="polite" id="stepper"></section>
  <section class="grid">
    <article class="card"><h2>Firmware</h2><div id="firmware"></div></article>
    <article class="card"><h2>WiFi</h2><div id="wifi"></div></article>
    <article class="card"><h2>Resolve</h2><div id="resolve"></div></article>
    <article class="card"><h2>Bluetooth</h2><div id="bt"></div></article>
    <article class="card"><h2>Stream</h2><div id="stream"></div><div class="bar"><span id="bufferBar"></span></div></article>
  </section>
  <section class="controls">
    <button data-action="reconnect_bt">Reconnect Bluetooth</button>
    <button class="danger" data-action="restart_pipeline">Restart Pipeline</button>
  </section>
</main>
<script>
const stages = ["BOOT", "WIFI_CONNECT", "PODCAST_RESOLVE", "BT_CONNECT", "STREAM_PLAY"];

const store = (() => {
  const state = { data: null, mode: "loading", failures: 0, lastError: "" };
  const listeners = [];
  return {
    get: () => state,
    subscribe: fn => listeners.push(fn),
    set: patch => { Object.assign(state, patch); listeners.forEach(fn => fn(state)); }
  };
})();

const api = (() => {
  async function fetchJson(path, options = {}) {
    const controller = new AbortController();
    const timer = setTimeout(() => controller.abort(), 2500);
    try {
      const res = await fetch(path, { ...options, signal: controller.signal });
      const text = await res.text();
      const data = text ? JSON.parse(text) : {};
      if (!res.ok || data.ok === false) throw new Error(data.error || `HTTP ${res.status}`);
      return data;
    } finally {
      clearTimeout(timer);
    }
  }
  return {
    status: () => fetchJson("/status"),
    control: action => fetchJson("/control", {
      method: "POST",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify({ action })
    })
  };
})();

const view = (() => {
  const $ = id => document.getElementById(id);
  const metric = (label, value, cls = "") => `<div class="metric"><span class="label">${label}</span><span class="value ${cls}">${value ?? "n/a"}</span></div>`;
  const fmtMs = ms => ms == null ? "n/a" : `${Math.round(ms / 1000)}s`;
  const fmtBytes = n => n == null ? "n/a" : `${n} B`;
  const esc = value => String(value ?? "n/a").replace(/[&<>"']/g, c => ({ "&":"&amp;","<":"&lt;",">":"&gt;","\"":"&quot;","'":"&#39;" }[c]));

  function renderSteps(data) {
    const current = data?.stage?.name;
    const idx = stages.indexOf(current);
    $("stepper").innerHTML = stages.map((name, i) => {
      const isError = current === "ERROR" || current === "RETRY";
      const cls = isError && i === Math.max(idx, 0) ? "error" : i < idx ? "done" : name === current ? "active" : "";
      return `<div class="step ${cls}"><span class="dot"></span><strong>${name}</strong><small>${name === current ? "current" : i < idx ? "done" : "pending"}</small></div>`;
    }).join("");
  }

  function render(state) {
    const data = state.data;
    document.body.className = state.mode === "loading" ? "skeleton" : state.mode;
    $("banner").className = "banner";
    $("banner").textContent = "";
    if (state.mode === "stale") {
      $("banner").className = "banner warn";
      $("banner").textContent = "Data may be stale. Reconnecting to the board.";
    } else if (state.mode === "disconnected") {
      $("banner").className = "banner error";
      $("banner").textContent = "Unable to connect to the board.";
    }
    document.querySelectorAll("button").forEach(btn => btn.disabled = state.mode === "disconnected" || state.mode === "loading");
    if (!data) {
      renderSteps(null);
      return;
    }
    $("board").textContent = data.firmware.board_id;
    $("version").textContent = data.firmware.version;
    $("ip").textContent = data.wifi.ip || "ip unknown";
    $("uptime").textContent = fmtMs(data.firmware.uptime_ms);
    renderSteps(data);
    $("firmware").innerHTML =
      metric("Free heap", fmtBytes(data.firmware.free_heap)) +
      metric("Min heap", fmtBytes(data.firmware.min_free_heap_ever)) +
      metric("Stage age", fmtMs(data.stage.entered_ms_ago));
    $("wifi").innerHTML =
      metric("Connected", data.wifi.connected ? "yes" : "no", data.wifi.connected ? "ok" : "bad") +
      metric("SSID", esc(data.wifi.ssid)) +
      metric("RSSI", data.wifi.rssi, data.wifi.rssi < -75 ? "warnText" : "");
    $("resolve").innerHTML =
      metric("Status", data.resolve.last_status_code || "n/a") +
      metric("OK", data.resolve.last_ok ? "true" : "false", data.resolve.last_ok ? "ok" : "bad") +
      metric("Error", esc(data.resolve.last_error));
    $("bt").innerHTML =
      metric("State", esc(data.bt.state), data.bt.state === "CONNECTED" ? "ok" : "") +
      metric("Target", esc(data.bt.target_name));
    const used = data.stream.buffered_bytes || 0;
    const cap = data.stream.buffer_capacity_bytes || 1;
    $("stream").innerHTML =
      metric("Open", data.stream.open ? "yes" : "no") +
      metric("Codec", esc(data.stream.codec)) +
      metric("Content type", esc(data.stream.content_type)) +
      metric("Buffered", `${used} / ${cap} B`) +
      metric("Dropped", fmtBytes(data.stream.dropped_bytes_total)) +
      metric("MP3 rate", data.stream.mp3_sample_rate || "n/a", data.stream.sample_rate_mismatch ? "warnText" : "");
    $("bufferBar").style.width = `${Math.min(100, Math.round(used * 100 / cap))}%`;
  }
  return { render };
})();

store.subscribe(view.render);

async function poll() {
  if (document.hidden) return;
  try {
    const data = await api.status();
    store.set({ data, failures: 0, mode: "live", lastError: "" });
  } catch (err) {
    const failures = store.get().failures + 1;
    store.set({ failures, mode: failures >= 4 ? "disconnected" : store.get().data ? "stale" : "loading", lastError: err.message });
  }
}

let timer = null;
function schedule() {
  clearTimeout(timer);
  const failures = store.get().failures;
  const delay = failures ? Math.min(15000, 1500 * Math.pow(2, failures)) : 1500;
  timer = setTimeout(async () => { await poll(); schedule(); }, delay);
}

document.addEventListener("visibilitychange", () => {
  if (!document.hidden) { poll(); schedule(); }
});

document.querySelectorAll("button").forEach(btn => {
  btn.addEventListener("click", async () => {
    if (btn.dataset.confirm !== "true") {
      btn.dataset.confirm = "true";
      const original = btn.textContent;
      btn.textContent = "Click again to confirm";
      setTimeout(() => { btn.dataset.confirm = "false"; btn.textContent = original; }, 3000);
      return;
    }
    btn.dataset.confirm = "false";
    await api.control(btn.dataset.action);
    await poll();
  });
});

poll();
schedule();
</script>
</body>
</html>
)HTMLDOC";

static void handle_status(AsyncWebServerRequest* request)
{
    const WebStatusState status = snapshot_status();
    JsonDocument doc;
    JsonObject firmware = doc["firmware"].to<JsonObject>();
    firmware["board_id"] = BSP_BOARD_ID;
    firmware["version"] = BSP_VERSION_STRING;
    firmware["uptime_ms"] = millis();
    firmware["free_heap"] = ESP.getFreeHeap();
    firmware["min_free_heap_ever"] = ESP.getMinFreeHeap();
    JsonObject heap = firmware["heap_at_stage_entry"].to<JsonObject>();
    for (size_t i = 0; i < kStageCount; ++i) {
        heap[web_status_stage_name(static_cast<WebStatusStage>(i))] = status.heap_at_stage_entry[i];
    }

    JsonObject stage = doc["stage"].to<JsonObject>();
    stage["name"] = web_status_stage_name(status.stage);
    stage["entered_ms_ago"] = millis() - status.stage_entered_ms;
    if (status.retry_active) {
        stage["retry_target"] = web_status_stage_name(status.retry_target);
        stage["retry_delay_ms"] = status.retry_delay_ms;
    } else {
        stage["retry_target"] = nullptr;
        stage["retry_delay_ms"] = nullptr;
    }

    JsonObject wifi = doc["wifi"].to<JsonObject>();
    const bool connected = WiFi.status() == WL_CONNECTED;
    wifi["connected"] = connected;
    wifi["ssid"] = connected ? WiFi.SSID() : "";
    wifi["ip"] = connected ? WiFi.localIP().toString() : "";
    if (connected) {
        wifi["rssi"] = WiFi.RSSI();
    } else {
        wifi["rssi"] = nullptr;
    }

    JsonObject resolve = doc["resolve"].to<JsonObject>();
    resolve["last_status_code"] = status.resolve_status_code;
    resolve["last_ok"] = status.resolve_ok;
    resolve["last_content_type"] = status.resolve_content_type;
    if (status.resolve_error.length()) {
        resolve["last_error"] = status.resolve_error;
    } else {
        resolve["last_error"] = nullptr;
    }

    JsonObject bt = doc["bt"].to<JsonObject>();
    bt["state"] = bt_audio_state_name(bt_audio_state());
    bt["target_name"] = BSP_BT_SPEAKER_NAME;

    JsonObject stream = doc["stream"].to<JsonObject>();
    stream["open"] = status.stream_open;
    const char* codec = codec_name(status.stream_codec);
    stream["codec"] = codec ? codec : nullptr;
    stream["content_type"] = status.stream_content_type;
    stream["buffered_bytes"] = bt_audio_buffered_bytes();
    stream["buffer_capacity_bytes"] = bt_audio_buffer_capacity_bytes();
    stream["dropped_bytes_total"] = bt_audio_dropped_bytes_total();
    const int sample_rate = bt_audio_mp3_sample_rate();
    stream["mp3_sample_rate"] = sample_rate > 0 ? sample_rate : 0;
    stream["sample_rate_mismatch"] = sample_rate > 0 && sample_rate != 44100;

    send_json(request, doc);
}

static WebControlAction parse_control_action(const char* action)
{
    if (!action) return WebControlAction::None;
    if (strcmp(action, "reconnect_bt") == 0) return WebControlAction::ReconnectBt;
    if (strcmp(action, "restart_pipeline") == 0) return WebControlAction::RestartPipeline;
    return WebControlAction::None;
}

static void handle_control_body(AsyncWebServerRequest* request, uint8_t* data, size_t len, size_t index, size_t total)
{
    if (index + len != total) return;
    if (total > 256) {
        send_error(request, 400, "request body too large");
        return;
    }

    char body[257];
    memcpy(body, data, len);
    body[len] = '\0';

    JsonDocument doc;
    DeserializationError err = deserializeJson(doc, body);
    if (err) {
        send_error(request, 400, String("invalid json: ") + err.c_str());
        return;
    }

    const char* action_name = doc["action"].is<const char*>() ? doc["action"].as<const char*>() : nullptr;
    const WebControlAction action = parse_control_action(action_name);
    if (action == WebControlAction::None) {
        send_error(request, 400, String("unknown action: ") + (action_name ? action_name : ""));
        return;
    }

    web_status_note_control_action(action);
    JsonDocument res;
    res["ok"] = true;
    send_json(request, res);
}

void web_status_begin(void)
{
    if (!s_status_mutex) {
        s_status_mutex = xSemaphoreCreateMutex();
    }
    s_server.on("/", HTTP_GET, [](AsyncWebServerRequest* request) {
        request->send(200, "text/html", kHtmlPage);
    });
    s_server.on("/status", HTTP_GET, handle_status);
    s_server.on(
        "/control",
        HTTP_POST,
        [](AsyncWebServerRequest* request) {
            if (request->contentLength() == 0) {
                send_error(request, 400, "missing json body");
            }
        },
        nullptr,
        handle_control_body);
    s_server.onNotFound([](AsyncWebServerRequest* request) {
        send_error(request, 404, "not found");
    });
}

static bool s_server_started = false;
static bool s_server_paused = false;

void web_status_start_server(void)
{
    if (s_server_started) return;
    s_server_started = true;
    s_server.begin();
    Serial.println("[web] debug console listening on http://<board-ip>/");
}

// STREAM_PLAY is the tightest point in the board's heap budget (WiFi + Classic
// BT A2DP + libhelix MP3 decode all resident at once); AsyncTCP/AsyncWebServer
// connection state is the one consumer here that can be shed for that window
// without losing anything the user is actually using the board for.
void web_status_pause_server(void)
{
    if (!s_server_started || s_server_paused) return;
    s_server_paused = true;
    s_server.end();
    Serial.println("[web] debug console paused for STREAM_PLAY");
}

void web_status_resume_server(void)
{
    if (!s_server_started || !s_server_paused) return;
    s_server_paused = false;
    s_server.begin();
    Serial.println("[web] debug console resumed");
}

void web_status_set_stage(WebStatusStage stage)
{
    const size_t idx = stage_index(stage);
    if (s_status_mutex) xSemaphoreTake(s_status_mutex, portMAX_DELAY);
    s_status.stage = stage;
    s_status.stage_entered_ms = millis();
    if (idx < kStageCount) {
        s_status.heap_at_stage_entry[idx] = ESP.getFreeHeap();
    }
    if (stage != WebStatusStage::Retry) {
        s_status.retry_active = false;
    }
    if (s_status_mutex) xSemaphoreGive(s_status_mutex);
}

void web_status_set_retry(WebStatusStage target, uint32_t delay_ms)
{
    if (s_status_mutex) xSemaphoreTake(s_status_mutex, portMAX_DELAY);
    s_status.retry_target = target;
    s_status.retry_delay_ms = delay_ms;
    s_status.retry_active = true;
    if (s_status_mutex) xSemaphoreGive(s_status_mutex);
}

void web_status_clear_retry(void)
{
    if (s_status_mutex) xSemaphoreTake(s_status_mutex, portMAX_DELAY);
    s_status.retry_active = false;
    s_status.retry_delay_ms = 0;
    if (s_status_mutex) xSemaphoreGive(s_status_mutex);
}

void web_status_set_resolve(int status_code, bool ok, const String& content_type, const char* error)
{
    if (s_status_mutex) xSemaphoreTake(s_status_mutex, portMAX_DELAY);
    s_status.resolve_status_code = status_code;
    s_status.resolve_ok = ok;
    s_status.resolve_content_type = content_type;
    s_status.resolve_error = error ? error : "";
    if (s_status_mutex) xSemaphoreGive(s_status_mutex);
}

void web_status_set_stream(bool open, WebStatusStreamCodec codec, const String& content_type)
{
    if (s_status_mutex) xSemaphoreTake(s_status_mutex, portMAX_DELAY);
    s_status.stream_open = open;
    s_status.stream_codec = codec;
    s_status.stream_content_type = content_type;
    if (s_status_mutex) xSemaphoreGive(s_status_mutex);
}

void web_status_note_control_action(WebControlAction action)
{
    if (s_status_mutex) xSemaphoreTake(s_status_mutex, portMAX_DELAY);
    s_status.pending_control = action;
    if (s_status_mutex) xSemaphoreGive(s_status_mutex);
}

WebControlAction web_status_take_control_action(void)
{
    if (s_status_mutex) xSemaphoreTake(s_status_mutex, portMAX_DELAY);
    const WebControlAction action = s_status.pending_control;
    s_status.pending_control = WebControlAction::None;
    if (s_status_mutex) xSemaphoreGive(s_status_mutex);
    return action;
}
