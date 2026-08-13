#include "podcast_app.h"

#include <Arduino.h>
#include <ArduinoJson.h>
#include <HTTPClient.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include "bsp.h"
#include "bsp_pins.h"
#include "bt_audio.h"
#include "web_status.h"

#if __has_include("wifi_secret.h")
#include "wifi_secret.h"
#endif

#ifndef BSP_RADIO_BACKEND_BASE_URL
#define BSP_RADIO_BACKEND_BASE_URL "https://esp32-cyber-backend.tj15982183241.workers.dev"
#endif

#ifndef BSP_RADIO_ID
#define BSP_RADIO_ID "bbc_global_podcast"
#endif

enum class AppStage {
    Boot,
    WifiConnect,
    PodcastResolve,
    BtConnect,
    StreamPlay,
    Retry,
    Error,
};

static AppStage s_stage = AppStage::Boot;
static AppStage s_retry_target = AppStage::WifiConnect;
static uint32_t s_stage_entered_ms = 0;
static uint32_t s_next_action_ms = 0;
static uint32_t s_retry_delay_ms = 5000;
static String s_stream_url;
static String s_stream_content_type;
static WiFiClientSecure s_secure_client;
static HTTPClient s_stream_http;
static bool s_stream_open = false;

enum class StreamCodec {
    Unsupported,
    Pcm,
    Mp3,
};
static StreamCodec s_stream_codec = StreamCodec::Unsupported;
static bool s_boot_prev = false;
static uint32_t s_boot_down_ms = 0;
static bool s_long_press_fired = false;

static const char* stage_name(AppStage stage)
{
    switch (stage) {
        case AppStage::Boot: return "BOOT";
        case AppStage::WifiConnect: return "WIFI_CONNECT";
        case AppStage::PodcastResolve: return "PODCAST_RESOLVE";
        case AppStage::BtConnect: return "BT_CONNECT";
        case AppStage::StreamPlay: return "STREAM_PLAY";
        case AppStage::Retry: return "RETRY";
        case AppStage::Error: return "ERROR";
    }
    return "?";
}

static WebStatusStage to_web_stage(AppStage stage)
{
    switch (stage) {
        case AppStage::Boot: return WebStatusStage::Boot;
        case AppStage::WifiConnect: return WebStatusStage::WifiConnect;
        case AppStage::PodcastResolve: return WebStatusStage::PodcastResolve;
        case AppStage::BtConnect: return WebStatusStage::BtConnect;
        case AppStage::StreamPlay: return WebStatusStage::StreamPlay;
        case AppStage::Retry: return WebStatusStage::Retry;
        case AppStage::Error: return WebStatusStage::Error;
    }
    return WebStatusStage::Error;
}

static WebStatusStreamCodec to_web_codec(StreamCodec codec)
{
    switch (codec) {
        case StreamCodec::Unsupported: return WebStatusStreamCodec::Unsupported;
        case StreamCodec::Pcm: return WebStatusStreamCodec::Pcm;
        case StreamCodec::Mp3: return WebStatusStreamCodec::Mp3;
    }
    return WebStatusStreamCodec::None;
}

static void enter_stage(AppStage stage)
{
    s_stage = stage;
    s_stage_entered_ms = millis();
    web_status_set_stage(to_web_stage(stage));
    Serial.printf("[app] stage=%s\n", stage_name(stage));
}

static bool content_type_has(const String& content_type, const char* needle)
{
    String lower = content_type;
    lower.toLowerCase();
    return lower.indexOf(needle) >= 0;
}

static bool content_type_acceptable(const String& content_type)
{
    return content_type_has(content_type, "audio/mpeg") ||
           content_type_has(content_type, "audio/mp3") ||
           content_type_has(content_type, "audio/aac") ||
           content_type_has(content_type, "audio/aacp") ||
           content_type_has(content_type, "audio/wav") ||
           content_type_has(content_type, "audio/x-wav") ||
           content_type_has(content_type, "audio/l16") ||
           content_type_has(content_type, "audio/pcm") ||
           content_type_has(content_type, "application/octet-stream");
}

static bool content_type_pcm_compatible(const String& content_type)
{
    return content_type_has(content_type, "audio/l16") ||
           content_type_has(content_type, "audio/pcm") ||
           content_type_has(content_type, "audio/wav") ||
           content_type_has(content_type, "audio/x-wav") ||
           content_type_has(content_type, "application/octet-stream");
}

static bool content_type_mp3(const String& content_type)
{
    return content_type_has(content_type, "audio/mpeg") ||
           content_type_has(content_type, "audio/mp3");
}

static void schedule_retry(AppStage target)
{
    s_retry_target = target;
    s_next_action_ms = millis() + s_retry_delay_ms;
    web_status_set_retry(to_web_stage(target), s_retry_delay_ms);
    Serial.printf("[app] retry target=%s in %ums\n",
                  stage_name(target), (unsigned)s_retry_delay_ms);
    s_retry_delay_ms = min<uint32_t>(s_retry_delay_ms * 2, 20000);
    enter_stage(AppStage::Retry);
}

static void reset_retry_delay()
{
    s_retry_delay_ms = 5000;
    web_status_clear_retry();
}

static void close_stream()
{
    if (!s_stream_open) return;
    s_stream_http.end();
    s_stream_open = false;
    web_status_set_stream(false, WebStatusStreamCodec::None, "");
}

static bool wifi_start_or_poll()
{
#if defined(BSP_WIFI_SSID) && defined(BSP_WIFI_PASS)
    static bool begun = false;
    static uint32_t started_ms = 0;
    if (!begun) {
        Serial.printf("[wifi] begin ssid=\"%s\"\n", BSP_WIFI_SSID);
        WiFi.mode(WIFI_STA);
        WiFi.setAutoReconnect(true);
        WiFi.persistent(false);
        WiFi.begin(BSP_WIFI_SSID, BSP_WIFI_PASS);
        started_ms = millis();
        begun = true;
    }

    if (WiFi.status() == WL_CONNECTED) {
        Serial.printf("[wifi] connected ip=%s rssi=%d\n",
                      WiFi.localIP().toString().c_str(), WiFi.RSSI());
        begun = false;
        reset_retry_delay();
        web_status_start_server();
        return true;
    }

    if (millis() - started_ms > 20000) {
        Serial.printf("[wifi] connect timeout status=%d\n", (int)WiFi.status());
        begun = false;
        schedule_retry(AppStage::WifiConnect);
    }
    return false;
#else
    Serial.println("[wifi] wifi_secret.h missing: define BSP_WIFI_SSID/BSP_WIFI_PASS");
    enter_stage(AppStage::Error);
    return false;
#endif
}

static bool resolve_podcast()
{
    WiFiClientSecure client;
    client.setInsecure();

    HTTPClient http;
    const String url = String(BSP_RADIO_BACKEND_BASE_URL) + "/api/radio/resolve?id=" + BSP_RADIO_ID;
    Serial.printf("[resolve] GET %s\n", url.c_str());
    if (!http.begin(client, url)) {
        Serial.println("[resolve] HTTP begin failed");
        web_status_set_resolve(0, false, "", "HTTP begin failed");
        return false;
    }

    const int status = http.GET();
    const String body = status > 0 ? http.getString() : "";
    http.end();

    JsonDocument doc;
    const DeserializationError err = deserializeJson(doc, body);
    const bool success = !err && doc["success"].is<bool>() && doc["success"].as<bool>();
    const char* stream_url = !err && doc["url"].is<const char*>() ? doc["url"].as<const char*>() : "";
    const char* json_content_type =
        !err && doc["content-type"].is<const char*>() ? doc["content-type"].as<const char*>() :
        (!err && doc["contentType"].is<const char*>() ? doc["contentType"].as<const char*>() : "");

    s_stream_url = stream_url;
    if (s_stream_url.startsWith("/")) {
        s_stream_url = String(BSP_RADIO_BACKEND_BASE_URL) + s_stream_url;
    }
    // json_content_type is a hint from the resolve API's JSON body, if it ever
    // provides one. header_content_type belongs to the resolve response
    // itself (e.g. "application/json"), not the audio stream, so it is not a
    // usable fallback here — the definitive content-type check happens in
    // open_stream() against the actual stream URL's response headers.
    s_stream_content_type = json_content_type;

    const bool ok = status == 200 &&
                    success &&
                    s_stream_url.length() > 0;

    Serial.printf("[resolve] status=%d success=%s url_len=%u content-type=\"%s\" ok=%s\n",
                  status, success ? "true" : "false", (unsigned)s_stream_url.length(),
                  s_stream_content_type.c_str(), ok ? "true" : "false");
    if (!ok && err) {
        Serial.printf("[resolve] json error=%s\n", err.c_str());
    }
    web_status_set_resolve(status, ok, s_stream_content_type, ok ? nullptr : (err ? err.c_str() : "resolve failed"));
    return ok;
}

static bool open_stream()
{
    close_stream();
    s_secure_client.setInsecure();
    Serial.printf("[stream] open %s\n", s_stream_url.c_str());
    if (!s_stream_http.begin(s_secure_client, s_stream_url)) {
        Serial.println("[stream] HTTP begin failed");
        web_status_set_stream(false, WebStatusStreamCodec::None, s_stream_content_type);
        return false;
    }

    const int status = s_stream_http.GET();
    const String header_content_type = s_stream_http.header("Content-Type");
    if (header_content_type.length() > 0) {
        s_stream_content_type = header_content_type;
    }

    if (content_type_pcm_compatible(s_stream_content_type)) {
        s_stream_codec = StreamCodec::Pcm;
    } else if (content_type_mp3(s_stream_content_type)) {
        s_stream_codec = StreamCodec::Mp3;
        bt_audio_reset_mp3();
    } else {
        s_stream_codec = StreamCodec::Unsupported;
    }
    Serial.printf("[stream] status=%d content-type=\"%s\" codec=%s\n",
                  status, s_stream_content_type.c_str(),
                  s_stream_codec == StreamCodec::Pcm ? "pcm" :
                  s_stream_codec == StreamCodec::Mp3 ? "mp3" : "unsupported");
    web_status_set_stream(false, to_web_codec(s_stream_codec), s_stream_content_type);

    if (status != 200 || !content_type_acceptable(s_stream_content_type)) {
        close_stream();
        return false;
    }

    if (s_stream_codec == StreamCodec::Unsupported) {
        Serial.println("[stream] compressed stream resolved; only MP3 has a decoder wired (AAC does not)");
    }

    s_stream_open = true;
    web_status_set_stream(true, to_web_codec(s_stream_codec), s_stream_content_type);
    return true;
}

static void pump_stream()
{
    if (!s_stream_open) {
        if (!open_stream()) {
            schedule_retry(AppStage::PodcastResolve);
        }
        return;
    }

    if (s_stream_codec == StreamCodec::Unsupported) {
        delay(20);
        return;
    }

    WiFiClient* stream = s_stream_http.getStreamPtr();
    uint8_t buf[512];
    const int available = stream->available();
    if (available <= 0) {
        if (!stream->connected()) {
            Serial.println("[stream] disconnected");
            close_stream();
            schedule_retry(AppStage::PodcastResolve);
        }
        delay(5);
        return;
    }

    const int want = min<int>(available, sizeof(buf));
    const int got = stream->readBytes(buf, want);
    if (got <= 0) return;

    if (s_stream_codec == StreamCodec::Mp3) {
        if (!bt_audio_feed_mp3(buf, got)) {
            Serial.println("[stream] mp3 decoder rejected data");
        }
        return;
    }

    const size_t written = bt_audio_write_pcm(buf, got);
    if (written < (size_t)got) {
        Serial.printf("[stream] pcm buffer full dropped=%uB buffered=%uB\n",
                      (unsigned)(got - written), (unsigned)bt_audio_buffered_bytes());
    }
}

static void reconnect_bt()
{
    Serial.println("[app] reconnect BT");
    bt_audio_restart();
    enter_stage(AppStage::BtConnect);
}

static void reset_pipeline()
{
    Serial.println("[app] reset pipeline");
    close_stream();
    bt_audio_clear_buffer();
    s_stream_url = "";
    s_stream_content_type = "";
    reset_retry_delay();
    enter_stage(AppStage::WifiConnect);
}

static void poll_boot_button()
{
    const bool now = digitalRead(BSP_PIN_BTN_BOOT) == LOW;
    if (now && !s_boot_prev) {
        s_boot_down_ms = millis();
        s_long_press_fired = false;
        Serial.println("[btn] BOOT DOWN");
    } else if (!now && s_boot_prev) {
        Serial.println("[btn] BOOT UP");
        if (!s_long_press_fired) {
            Serial.println("[btn] short: reconnect BT");
            reconnect_bt();
        }
    } else if (now && !s_long_press_fired && millis() - s_boot_down_ms > 1500) {
        s_long_press_fired = true;
        Serial.println("[btn] long: restart pipeline");
        reset_pipeline();
    }
    s_boot_prev = now;
}

void podcast_app_begin(void)
{
    Serial.println("[app] esp32_wroom32_audio podcast pipeline");
    Serial.println("[app] BOOT->WIFI_CONNECT->PODCAST_RESOLVE->BT_CONNECT->STREAM_PLAY->RETRY/ERROR");
    s_secure_client.setInsecure();
    pinMode(BSP_PIN_BTN_BOOT, INPUT_PULLUP);
    web_status_begin();
    enter_stage(AppStage::Boot);
    enter_stage(AppStage::WifiConnect);
}

void podcast_app_loop(void)
{
    switch (web_status_take_control_action()) {
        case WebControlAction::ReconnectBt:
            reconnect_bt();
            break;
        case WebControlAction::RestartPipeline:
            reset_pipeline();
            break;
        case WebControlAction::None:
            break;
    }

    poll_boot_button();
    bt_audio_loop();

    if (WiFi.status() != WL_CONNECTED &&
        (s_stage == AppStage::PodcastResolve || s_stage == AppStage::BtConnect || s_stage == AppStage::StreamPlay)) {
        Serial.printf("[wifi] lost status=%d\n", (int)WiFi.status());
        close_stream();
        schedule_retry(AppStage::WifiConnect);
    }

    switch (s_stage) {
        case AppStage::Boot:
            enter_stage(AppStage::WifiConnect);
            break;
        case AppStage::WifiConnect:
            if (wifi_start_or_poll()) enter_stage(AppStage::PodcastResolve);
            break;
        case AppStage::PodcastResolve:
            if (resolve_podcast()) {
                reset_retry_delay();
                enter_stage(AppStage::BtConnect);
            } else {
                schedule_retry(AppStage::PodcastResolve);
            }
            break;
        case AppStage::BtConnect:
            if (!bt_audio_begin()) {
                enter_stage(AppStage::Error);
                break;
            }
            if (bt_audio_state() == BtAudioState::Connected || millis() - s_stage_entered_ms > 30000) {
                Serial.printf("[bt] proceeding with state=%s\n", bt_audio_state_name(bt_audio_state()));
                enter_stage(AppStage::StreamPlay);
            }
            break;
        case AppStage::StreamPlay:
            pump_stream();
            break;
        case AppStage::Retry:
            if ((int32_t)(millis() - s_next_action_ms) >= 0) {
                enter_stage(s_retry_target);
            }
            break;
        case AppStage::Error:
            delay(100);
            break;
    }
}
