#pragma once

#include <Arduino.h>
#include "Arduino_GFX_Library.h"
#include "ui_widget.h"

namespace amoled_ui {
namespace pages {

void render_wifi_modal(Arduino_GFX& gfx, Palette& palette, AmoledButton fields[2],
                       String& ssid, const String& pass, int field_focus,
                       bool& widgets_ready, bool text_event_seen, bool direct_key_seen);
void set_wifi_focus(AmoledButton fields[2], int field_focus, bool immediate);

void render_sysinfo_modal(Arduino_GFX& gfx, bool scanning_hw);
void render_touch_test(Arduino_GFX& gfx);
void render_runner_app(Arduino_GFX& gfx, int dino_y, int obstacle_x, int obstacle_w,
                       int obstacle_h, uint32_t score, uint32_t best_score,
                       bool playing, bool game_over, bool blink);
void render_racing_app(Arduino_GFX& gfx);
void render_note_app(Arduino_GFX& gfx, const String& note_text);

}  // namespace pages
}  // namespace amoled_ui
