#include "racing_logic.h"

static uint32_t racing_rand(RacingState& s)
{
    s.rng = s.rng * 1664525UL + 1013904223UL;
    return s.rng;
}

// Track/car/obstacle geometry -- must match the sprite drawn in
// ui_pages/racing_page.cpp (car_w/car_h in particular), or the hitbox
// silently extends past the drawn sprite on one side. Kept as literal
// constants here rather than shared #defines to match the runner_logic.cpp
// convention (dino_x/dino_w are likewise duplicated in runner_page.cpp).
// Track/car geometry sized for the real CO5300 panel (410x502, see
// board.cpp) -- these were previously sized for an assumed ~240x280 screen,
// which left the right/bottom of the actual panel blank.
static const float kTrackLeft = 20.0f;
static const float kTrackRight = 390.0f;
static const int kCarW = 28;
static const int kCarH = 34;
static const float kCarY = 408.0f;
static const int kObstacleW = 28;
// Fixed obstacle size (only spawn lane/x-offset varies) -- same "speed is
// the only difficulty ramp" convention as runner_logic.cpp's obstacle
// height: a randomized size meant later rolls could need a bigger dodge
// than any fixed tuning could give, spiking difficulty unpredictably.
static const int kObstacleH = 22;
static const float kObstacleSpawnY = 40.0f;

static void racing_spawn_obstacle(RacingState& s)
{
    const int lane_span = (int)(kTrackRight - kTrackLeft) - kObstacleW;
    s.obstacle_x = kTrackLeft + (float)(racing_rand(s) % (uint32_t)(lane_span + 1));
    s.obstacle_y = kObstacleSpawnY;
    s.obstacle_w = kObstacleW;
    s.obstacle_h = kObstacleH;
}

void racing_reset(RacingState& s, bool start_playing, uint32_t now_ms)
{
    s.playing = start_playing;
    s.game_over = false;
    s.needs_full_redraw = true;
    s.last_step_ms = now_ms;
    s.score = 0;
    s.tilt_ax = 0;
    if (s.rng == 0) s.rng = now_ms ^ 0x5EC0FFEEUL;
    s.car_x = (kTrackLeft + kTrackRight) / 2.0f - kCarW / 2.0f;
    s.speed = 70.0f;
    racing_spawn_obstacle(s);
}

void racing_set_tilt(RacingState& s, int16_t tilt_ax)
{
    s.tilt_ax = tilt_ax;
}

bool racing_step(RacingState& s, uint32_t now_ms)
{
    if (now_ms - s.last_step_ms < 33) return false;

    float dt = (now_ms - s.last_step_ms) / 1000.0f;
    s.last_step_ms = now_ms;
    if (dt > 0.08f) dt = 0.08f;

    if (s.playing && !s.game_over) {
        // Deadzone matches the Cardputer's imu_publisher.cpp (+-30 milli-g
        // ax deadzone); steering speed scales linearly with tilt beyond it.
        const int16_t dz = 30;
        int16_t tilt = s.tilt_ax;
        if (tilt > -dz && tilt < dz) tilt = 0;
        else if (tilt > 0) tilt -= dz;
        else tilt += dz;
        const float steer_vx = (float)tilt * 0.35f;
        s.car_x += steer_vx * dt;
        if (s.car_x < kTrackLeft) s.car_x = kTrackLeft;
        if (s.car_x > kTrackRight - kCarW) s.car_x = kTrackRight - kCarW;

        s.speed += 4.0f * dt;
        s.obstacle_y += s.speed * dt;
        if (s.obstacle_y > kCarY + kCarH) {
            s.score += 10;
            racing_spawn_obstacle(s);
        }

        const int car_x = (int)s.car_x;
        const int car_y = (int)kCarY;
        const int obstacle_x = (int)s.obstacle_x;
        const int obstacle_y = (int)s.obstacle_y;
        const bool hit = car_x + kCarW - 4 > obstacle_x &&
                         car_x + 4 < obstacle_x + s.obstacle_w &&
                         car_y + kCarH - 4 > obstacle_y &&
                         car_y + 4 < obstacle_y + s.obstacle_h;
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
