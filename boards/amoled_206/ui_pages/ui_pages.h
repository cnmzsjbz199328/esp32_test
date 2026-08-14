#pragma once

// BSP_HOST_SIM (boards/amoled_206/sim/) only links runner_page.cpp, so it
// only needs the Arduino_GFX-shaped type from host_gfx.h -- pulling in real
// Arduino.h/ui_widget.h (AmoledButton, String) isn't possible on host and
// isn't needed since render_wifi_modal/etc. aren't compiled for the sim.
#if defined(BSP_HOST_SIM)
#include "host_gfx.h"
#else
#include <Arduino.h>
#include "Arduino_GFX_Library.h"
#include "ui_widget.h"
#endif

#if !defined(BSP_HOST_SIM)
#include "../wifi_setup_logic.h"
#endif

namespace amoled_ui {
namespace pages {

#if !defined(BSP_HOST_SIM)
void render_wifi_modal(Arduino_GFX& gfx, Palette& palette, AmoledButton fields[2],
                       const char* ssid, const char* pass, int field_focus,
                       bool& widgets_ready, bool text_event_seen, bool direct_key_seen,
                       WifiConnectStatus connect_status);
void set_wifi_focus(AmoledButton fields[2], int field_focus, bool immediate);

void render_sysinfo_modal(Arduino_GFX& gfx, bool scanning_hw);
void render_touch_test(Arduino_GFX& gfx);
#endif

void render_runner_app(Arduino_GFX& gfx, int dino_y, int obstacle_x, int obstacle_w,
                       int obstacle_h, uint32_t score, uint32_t best_score,
                       bool playing, bool game_over, bool blink);

void render_racing_app(Arduino_GFX& gfx, int car_x, int obstacle_x, int obstacle_y,
                       int obstacle_w, int obstacle_h, uint32_t score, uint32_t best_score,
                       bool playing, bool game_over, bool blink);

void render_note_app(Arduino_GFX& gfx, const char* note_text);

}  // namespace pages
}  // namespace amoled_ui
