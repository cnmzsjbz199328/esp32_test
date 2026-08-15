#include "ui_pages.h"

#include "ui_draw_utils.h"

// Split out of ui_pages.cpp: this function only touches Arduino_GFX +
// ui_draw_utils.h, unlike the rest of ui_pages.cpp which needs AmoledButton/
// icons/fonts. Keeping it in its own translation unit lets the amoled_206
// host simulator (boards/amoled_206/sim/) link just this file plus
// racing_logic.cpp, without pulling in the wifi/settings/touch-test pages --
// mirrors the runner_page.cpp split.

namespace amoled_ui {
namespace pages {

void render_racing_app(Arduino_GFX& gfx, int car_x, int obstacle_x, int obstacle_y,
                       int obstacle_w, int obstacle_h, uint32_t score, uint32_t best_score,
                       bool playing, bool game_over, bool blink)
{
    const uint16_t bg = c565(gfx, 3, 7, 18);
    const uint16_t panel = c565(gfx, 9, 12, 20);
    const uint16_t muted = c565(gfx, 148, 163, 184);
    const uint16_t grid = c565(gfx, 30, 41, 59);
    const uint16_t accent = c565(gfx, 56, 189, 248);
    const uint16_t danger = c565(gfx, 248, 113, 113);
    const uint16_t amber = c565(gfx, 245, 158, 11);
    // Must match racing_logic.cpp's kTrackLeft/kTrackRight/kCarY: sized for
    // the real 410x502 panel, not the ~240x280 screen this was originally
    // guessed for.
    const int track_left = 20;
    const int track_right = 390;
    const int car_w = 28;
    const int car_h = 34;
    const int car_y = 408;
    const int track_bottom = 462;

    gfx.fillRect(0, 25, gfx.width(), gfx.height() - 25, bg);

    gfx.fillRoundRect(10, 34, gfx.width() - 20, 40, 8, panel);
    gfx.drawRoundRect(10, 34, gfx.width() - 20, 40, 8, grid);
    ui_pixel_text(gfx, 18, 44, "RACING", accent, panel, 2);

    char line[32];
    snprintf(line, sizeof(line), "%lu", (unsigned long)score);
    ui_pixel_text(gfx, 136, 40, "SCORE", muted, panel);
    ui_pixel_text(gfx, 136, 54, line, WHITE, panel, 1);
    snprintf(line, sizeof(line), "%lu", (unsigned long)best_score);
    ui_pixel_text(gfx, 184, 40, "BEST", muted, panel);
    ui_pixel_text(gfx, 184, 54, line, amber, panel, 1);

    const int track_h = track_bottom - 82;
    gfx.fillRoundRect(track_left - 4, 82, (track_right - track_left) + 8, track_h, 6, c565(gfx, 9, 12, 20));
    gfx.drawFastVLine(track_left, 82, track_h, grid);
    gfx.drawFastVLine(track_right, 82, track_h, grid);
    for (int y = -((int)(score * 2) % 20); y < track_h; y += 20) {
        gfx.drawFastHLine(track_left + 2, 82 + y, (track_right - track_left) - 4, c565(gfx, 20, 28, 43));
    }

    const int ox = obstacle_x;
    const int oy = obstacle_y;
    if (oy + obstacle_h >= 82 && oy < track_bottom) {
        gfx.fillRoundRect(ox, oy, obstacle_w, obstacle_h, 3, danger);
        gfx.fillRect(ox + 3, oy - 4, obstacle_w - 6, 4, danger);
    }

    gfx.fillRoundRect(car_x, car_y, car_w, car_h, 5, accent);
    gfx.fillRoundRect(car_x + 5, car_y - 6, car_w - 10, 12, 3, accent);
    gfx.fillRect(car_x + 2, car_y + 4, 4, 8, bg);
    gfx.fillRect(car_x + car_w - 6, car_y + 4, 4, 8, bg);
    if (playing && !game_over && blink) {
        gfx.fillRect(car_x + 4, car_y + car_h - 8, 6, 4, bg);
        gfx.fillRect(car_x + car_w - 10, car_y + car_h - 8, 6, 4, bg);
    }

    if (!playing || game_over) {
        const int box_y = 104;
        gfx.fillRoundRect(20, box_y, gfx.width() - 40, 72, 8, panel);
        gfx.drawRoundRect(20, box_y, gfx.width() - 40, 72, 8, game_over ? danger : accent);
        ui_pixel_text(gfx, 42, box_y + 14, game_over ? "CRASH!" : "READY?", game_over ? danger : accent,
                      panel, 2);
        ui_pixel_text(gfx, 24, box_y + 44, game_over ? "Enter/Space: retry" : "Enter/Space: start",
                      WHITE, panel);
    }

    ui_pixel_text(gfx, 12, gfx.height() - 24, "[Esc] Home  Left/Right/Tilt Steer", muted, bg);
}

}  // namespace pages
}  // namespace amoled_ui
