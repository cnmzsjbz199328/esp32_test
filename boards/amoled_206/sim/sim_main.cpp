// Host entry point for the amoled_206 dino-jump runner simulator
// (env:amoled_206_sim). Runs the exact runner_logic.cpp physics/collision
// code and ui_pages/runner_page.cpp drawing code the real board uses,
// against an SDL window instead of the CO5300 AMOLED panel. Covers only
// the runner game -- not the home menu, settings, WiFi, audio, IMU, touch,
// or BLE parts of interactive_test.cpp. See sim/README.md.

#include <SDL.h>
#include <stdio.h>
#include "host_gfx.h"
#include "../runner_logic.h"
#include "../ui_pages/ui_pages.h"

static const int PANEL_W = 410;
static const int PANEL_H = 502;
static const int SCALE = 2;

int main(int, char**)
{
    if (SDL_Init(SDL_INIT_VIDEO) != 0) {
        fprintf(stderr, "SDL_Init failed: %s\n", SDL_GetError());
        return 1;
    }

    SDL_Window* window = SDL_CreateWindow(
        "amoled_206 Runner sim", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
        PANEL_W * SCALE, PANEL_H * SCALE, SDL_WINDOW_SHOWN);
    SDL_Renderer* renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_ACCELERATED);
    SDL_RenderSetScale(renderer, (float)SCALE, (float)SCALE);

    Arduino_GFX gfx(renderer, PANEL_W, PANEL_H);

    RunnerState state = {};
    runner_reset(state, false, SDL_GetTicks());

    printf("amoled_206 runner sim -- Space/Enter/Up: jump, Esc/close: exit\n");
    printf("Score/labels are logged here, not drawn on screen -- see sim/README.md\n");

    bool running = true;
    bool need_redraw = true;
    while (running) {
        SDL_Event ev;
        while (SDL_PollEvent(&ev)) {
            if (ev.type == SDL_QUIT) running = false;
            if (ev.type == SDL_KEYDOWN) {
                const SDL_Keycode k = ev.key.keysym.sym;
                if (k == SDLK_SPACE || k == SDLK_RETURN || k == SDLK_UP) {
                    runner_jump(state, SDL_GetTicks());
                    need_redraw = true;
                } else if (k == SDLK_ESCAPE) {
                    running = false;
                }
            }
        }

        const uint32_t now = SDL_GetTicks();
        if (runner_step(state, now)) need_redraw = true;

        if (need_redraw) {
            need_redraw = false;
            SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
            SDL_RenderClear(renderer);
            amoled_ui::pages::render_runner_app(gfx, (int)state.dino_y,
                (int)state.obstacle_x, state.obstacle_w, state.obstacle_h,
                state.score, state.best_score, state.playing, state.game_over,
                (now / 120) % 2 == 0);
            SDL_RenderPresent(renderer);
        }

        SDL_Delay(8);
    }

    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}
