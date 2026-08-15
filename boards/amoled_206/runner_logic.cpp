#include "runner_logic.h"

static uint32_t runner_rand(RunnerState& s)
{
    s.rng = s.rng * 1664525UL + 1013904223UL;
    return s.rng;
}

static void runner_spawn_obstacle(RunnerState& s)
{
    // Spawns just off the right edge of the 410px-wide panel (see
    // runner_page.cpp/board.cpp) so it scrolls into view.
    s.obstacle_x = 420.0f + (float)(runner_rand(s) % 58);
    s.obstacle_w = 12 + (int)(runner_rand(s) % 8);
    // Fixed height (only width/spacing vary) -- classic runner convention:
    // jump height only ever needs to clear one known obstacle height, and
    // speed is the sole difficulty ramp. A randomized height meant later
    // (taller) rolls needed a bigger jump than any fixed tuning could give,
    // so difficulty spiked randomly instead of ramping predictably.
    s.obstacle_h = 28;
}

void runner_reset(RunnerState& s, bool start_playing, uint32_t now_ms)
{
    s.playing = start_playing;
    s.game_over = false;
    s.needs_full_redraw = true;
    s.last_step_ms = now_ms;
    s.score = 0;
    if (s.rng == 0) s.rng = now_ms ^ 0xA2065EEDUL;
    s.dino_y = 410.0f;
    s.dino_vy = 0.0f;
    s.speed = 96.0f;
    runner_spawn_obstacle(s);
}

void runner_jump(RunnerState& s, uint32_t now_ms)
{
    // Must match runner_page.cpp's ground_y (442): sized for the real
    // 410x502 panel, not the ~240x280 screen this was originally guessed for.
    const float ground_dino_y = 410.0f;
    if (s.game_over) {
        runner_reset(s, true, now_ms);
        return;
    }
    if (!s.playing) {
        s.playing = true;
        s.last_step_ms = now_ms;
    }
    if (s.dino_y >= ground_dino_y - 0.5f) {
        // -235 only cleared ~38px of rise, less than the tallest obstacle
        // (up to 41px) -- unclearable even with perfect timing. -270 gives
        // ~51px, leaving margin for imperfect jump timing too.
        s.dino_vy = -270.0f;
    }
}

bool runner_step(RunnerState& s, uint32_t now_ms)
{
    if (now_ms - s.last_step_ms < 33) return false;

    float dt = (now_ms - s.last_step_ms) / 1000.0f;
    s.last_step_ms = now_ms;
    if (dt > 0.08f) dt = 0.08f;

    // Must match runner_page.cpp's ground_y (442): sized for the real
    // 410x502 panel, not the ~240x280 screen this was originally guessed for.
    const float ground_dino_y = 410.0f;
    if (s.playing && !s.game_over) {
        s.dino_vy += 720.0f * dt;
        s.dino_y += s.dino_vy * dt;
        if (s.dino_y > ground_dino_y) {
            s.dino_y = ground_dino_y;
            s.dino_vy = 0.0f;
        }

        s.speed += 3.5f * dt;
        s.obstacle_x -= s.speed * dt;
        if (s.obstacle_x + s.obstacle_w < -6.0f) {
            s.score += 10;
            runner_spawn_obstacle(s);
        }

        const int dino_x = 34;
        const int dino_y = (int)s.dino_y;
        // Must match the visual sprite width in runner_page.cpp (24), or the
        // hitbox silently extends past the drawn sprite on one side.
        const int dino_w = 24;
        const int dino_h = 32;
        const int obstacle_x = (int)s.obstacle_x;
        // ground_y in runner_page.cpp == ground_dino_y + dino_h.
        const int ground_y = (int)ground_dino_y + dino_h;
        const int obstacle_y = ground_y - s.obstacle_h;
        const bool hit = dino_x + dino_w - 4 > obstacle_x &&
                         dino_x + 4 < obstacle_x + s.obstacle_w &&
                         dino_y + dino_h > obstacle_y + 2 &&
                         dino_y + 2 < ground_y;
        if (hit) {
            s.game_over = true;
            s.playing = false;
            if (s.score > s.best_score) s.best_score = s.score;
        } else {
            s.score += 1;
        }
    }

    return true;
}
