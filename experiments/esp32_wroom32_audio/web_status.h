#pragma once

#include <Arduino.h>

enum class WebStatusStage {
    Boot,
    WifiConnect,
    PodcastResolve,
    BtConnect,
    StreamPlay,
    Retry,
    Error,
};

enum class WebStatusStreamCodec {
    None,
    Unsupported,
    Pcm,
    Mp3,
};

enum class WebControlAction {
    None,
    ReconnectBt,
    RestartPipeline,
};

void web_status_begin(void);
void web_status_start_server(void);
void web_status_pause_server(void);
void web_status_resume_server(void);

void web_status_set_stage(WebStatusStage stage);
void web_status_set_retry(WebStatusStage target, uint32_t delay_ms);
void web_status_clear_retry(void);
void web_status_set_resolve(int status_code, bool ok, const String& content_type, const char* error);
void web_status_set_stream(bool open, WebStatusStreamCodec codec, const String& content_type);
void web_status_note_control_action(WebControlAction action);
WebControlAction web_status_take_control_action(void);

const char* web_status_stage_name(WebStatusStage stage);
