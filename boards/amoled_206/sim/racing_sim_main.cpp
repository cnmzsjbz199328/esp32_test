// Host entry point for the amoled_206 tilt-racing simulator
// (env:amoled_206_sim_racing). Runs the exact racing_logic.cpp
// physics/collision code and ui_pages/racing_page.cpp drawing code the real
// board uses, against an SDL window instead of the CO5300 AMOLED panel.
// Left/Right arrow keys substitute for Cardputer tilt (held = fixed
// magnitude, released = 0) -- covers only the Racing game, not the home
// menu, settings, WiFi, audio, IMU, touch, or BLE parts of
// interactive_test.cpp. See sim/README.md.

#include <SDL.h>
#include <stdio.h>
#include "host_gfx.h"
#include "../racing_logic.h"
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
        "amoled_206 Racing sim", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
        PANEL_W * SCALE, PANEL_H * SCALE, SDL_WINDOW_SHOWN);
    SDL_Renderer* renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_ACCELERATED);
    SDL_RenderSetScale(renderer, (float)SCALE, (float)SCALE);

    Arduino_GFX gfx(renderer, PANEL_W, PANEL_H);

    RacingState state = {};
    racing_reset(state, false, SDL_GetTicks());

    printf("amoled_206 racing sim -- Left/Right: steer (held = tilt), Enter/Space: start/retry, Esc/close: exit\n");
    printf("Score/labels are logged here, not drawn on screen -- see sim/README.md\n");

    bool running = true;
    bool need_redraw = true;
    int16_t held_tilt = 0;
    while (running) {
        SDL_Event ev;
        while (SDL_PollEvent(&ev)) {
            if (ev.type == SDL_QUIT) running = false;
            if (ev.type == SDL_KEYDOWN) {
                const SDL_Keycode k = ev.key.keysym.sym;
                if (k == SDLK_LEFT) {
                    held_tilt = -600;
                } else if (k == SDLK_RIGHT) {
                    held_tilt = 600;
                } else if (k == SDLK_RETURN || k == SDLK_SPACE) {
                    if (!state.playing) racing_reset(state, true, SDL_GetTicks());
                    need_redraw = true;
                } else if (k == SDLK_ESCAPE) {
                    running = false;
                }
            } else if (ev.type == SDL_KEYUP) {
                const SDL_Keycode k = ev.key.keysym.sym;
                if ((k == SDLK_LEFT && held_tilt < 0) || (k == SDLK_RIGHT && held_tilt > 0)) {
                    held_tilt = 0;
                }
            }
        }

        const uint32_t now = SDL_GetTicks();
        racing_set_tilt(state, held_tilt);
        if (racing_step(state, now)) need_redraw = true;

        if (need_redraw) {
            need_redraw = false;
            SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
            SDL_RenderClear(renderer);
            amoled_ui::pages::render_racing_app(gfx, (int)state.car_x,
                (int)state.obstacle_x, (int)state.obstacle_y, state.obstacle_w, state.obstacle_h,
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
