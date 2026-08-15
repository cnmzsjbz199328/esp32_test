#include "ui_pages.h"

#include "ui_draw_utils.h"

// Split out of ui_pages.cpp: this function only touches Arduino_GFX +
// ui_draw_utils.h, unlike the rest of ui_pages.cpp which needs AmoledButton/
// icons/fonts. Keeping it in its own translation unit lets the amoled_206
// host simulator (boards/amoled_206/sim/) link just this file plus
// runner_logic.cpp, without pulling in the wifi/settings/touch-test pages.

namespace amoled_ui {
namespace pages {

void render_runner_app(Arduino_GFX& gfx, int dino_y, int obstacle_x, int obstacle_w,
                       int obstacle_h, uint32_t score, uint32_t best_score,
                       bool playing, bool game_over, bool blink)
{
    const uint16_t bg = c565(gfx, 3, 7, 18);
    const uint16_t panel = c565(gfx, 9, 12, 20);
    const uint16_t muted = c565(gfx, 148, 163, 184);
    const uint16_t grid = c565(gfx, 30, 41, 59);
    const uint16_t accent = c565(gfx, 52, 211, 153);
    const uint16_t danger = c565(gfx, 248, 113, 113);
    const uint16_t amber = c565(gfx, 245, 158, 11);
    // Must match runner_logic.cpp's ground_dino_y (410) + dino_h (32):
    // sized for the real 410x502 panel, not the ~240x280 screen this was
    // originally guessed for.
    const int ground_y = 442;
    const int dino_x = 34;
    const int dino_w = 24;
    const int dino_h = 32;

    gfx.fillRect(0, 25, gfx.width(), gfx.height() - 25, bg);

    gfx.fillRoundRect(10, 34, gfx.width() - 20, 40, 8, panel);
    gfx.drawRoundRect(10, 34, gfx.width() - 20, 40, 8, grid);
    ui_pixel_text(gfx, 18, 44, "RUNNER", accent, panel, 2);

    char line[32];
    snprintf(line, sizeof(line), "%lu", (unsigned long)score);
    ui_pixel_text(gfx, 136, 40, "SCORE", muted, panel);
    ui_pixel_text(gfx, 136, 54, line, WHITE, panel, 1);
    snprintf(line, sizeof(line), "%lu", (unsigned long)best_score);
    ui_pixel_text(gfx, 184, 40, "BEST", muted, panel);
    ui_pixel_text(gfx, 184, 54, line, amber, panel, 1);

    for (int x = (score / 3) % 24; x < gfx.width(); x += 24) {
        gfx.drawFastVLine(x, 86, ground_y - 86, c565(gfx, 13, 20, 34));
    }
    gfx.drawFastHLine(0, ground_y, gfx.width(), grid);
    gfx.drawFastHLine(0, ground_y + 1, gfx.width(), c565(gfx, 56, 189, 248));
    for (int x = -((int)(score * 2) % 18); x < gfx.width(); x += 18) {
        gfx.drawFastHLine(x, ground_y + 10, 7, c565(gfx, 71, 85, 105));
    }

    const int ox = obstacle_x;
    const int oy = ground_y - obstacle_h;
    if (ox + obstacle_w >= 0 && ox < gfx.width()) {
        gfx.fillRoundRect(ox, oy, obstacle_w, obstacle_h, 3, danger);
        gfx.fillRect(ox + obstacle_w / 2 - 2, oy - 6, 4, 8, danger);
        gfx.fillRect(ox - 4, oy + 8, 6, 4, danger);
        gfx.fillRect(ox + obstacle_w - 2, oy + 15, 6, 4, danger);
    }

    gfx.fillRoundRect(dino_x, dino_y, dino_w, dino_h, 4, accent);
    gfx.fillRoundRect(dino_x + 14, dino_y - 7, 16, 15, 3, accent);
    gfx.fillCircle(dino_x + 25, dino_y - 2, 2, bg);
    gfx.fillRect(dino_x + 2, dino_y + 25, 7, 10, accent);
    gfx.fillRect(dino_x + 15, dino_y + 25, 7, 10, accent);
    if (playing && !game_over && blink) {
        gfx.fillRect(dino_x + 3, dino_y + 35, 7, 4, bg);
    } else {
        gfx.fillRect(dino_x + 16, dino_y + 35, 7, 4, bg);
    }

    if (!playing || game_over) {
        const int box_y = 104;
        gfx.fillRoundRect(20, box_y, gfx.width() - 40, 72, 8, panel);
        gfx.drawRoundRect(20, box_y, gfx.width() - 40, 72, 8, game_over ? danger : accent);
        ui_pixel_text(gfx, 42, box_y + 14, game_over ? "CRASH!" : "READY?", game_over ? danger : accent,
                      panel, 2);
        ui_pixel_text(gfx, 36, box_y + 44, game_over ? "Enter / Space: retry" : "Enter / Space: jump",
                      WHITE, panel);
    }

    ui_pixel_text(gfx, 12, gfx.height() - 24, "[Esc] Home   Space/Enter/Up Jump", muted, bg);
}

}  // namespace pages
}  // namespace amoled_ui
