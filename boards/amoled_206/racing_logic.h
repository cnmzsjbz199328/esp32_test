#pragma once
#include <stdint.h>

// Tilt-steered lane-dodge game state and physics, split out of
// interactive_test.cpp so it has no Arduino/BSP dependency (just stdint + a
// caller-supplied millis value) and can be linked into both the real board
// build and the boards/amoled_206/sim host simulator, mirroring the
// runner_logic.h/.cpp split.

struct RacingState {
    bool playing;
    bool game_over;
    bool needs_full_redraw;
    uint32_t last_step_ms;
    uint32_t score;
    uint32_t best_score;
    uint32_t rng;
    float car_x;
    int16_t tilt_ax;
    float obstacle_x;
    float obstacle_y;
    int obstacle_w;
    int obstacle_h;
    float speed;
};

void racing_reset(RacingState& s, bool start_playing, uint32_t now_ms);

// Steering input: tilt_ax is the Cardputer's ax axis in milli-g (or a
// keyboard/arrow-key substitute of similar magnitude); positive steers
// right. Caller applies its own deadzone/staleness policy before calling
// this -- racing_step applies the game's own deadzone on top.
void racing_set_tilt(RacingState& s, int16_t tilt_ax);

// Advances physics by one tick if enough time has passed since the last
// step (33ms cadence, same as runner_step). Returns true if a redraw is
// needed (a step happened or a full redraw was pending) -- caller is still
// responsible for calling amoled_ui::pages::render_racing_app.
bool racing_step(RacingState& s, uint32_t now_ms);
