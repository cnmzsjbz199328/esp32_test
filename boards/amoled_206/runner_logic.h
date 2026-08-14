#pragma once
#include <stdint.h>

// Dino-jump game state and physics, split out of interactive_test.cpp so it
// has no Arduino/BSP dependency (just stdint + a caller-supplied millis
// value) and can be linked into both the real board build and the
// boards/amoled_206/sim host simulator without dragging in WiFi/BLE/SD/audio.

struct RunnerState {
    bool playing;
    bool game_over;
    bool needs_full_redraw;
    uint32_t last_step_ms;
    uint32_t score;
    uint32_t best_score;
    uint32_t rng;
    float dino_y;
    float dino_vy;
    float obstacle_x;
    int obstacle_w;
    int obstacle_h;
    float speed;
};

void runner_reset(RunnerState& s, bool start_playing, uint32_t now_ms);
void runner_jump(RunnerState& s, uint32_t now_ms);

// Advances physics by one tick if enough time has passed since the last
// step (33ms cadence, same as the original inline code). Returns true if a
// redraw is needed (a step happened or a full redraw was pending) -- caller
// is still responsible for calling amoled_ui::pages::render_runner_app.
bool runner_step(RunnerState& s, uint32_t now_ms);
