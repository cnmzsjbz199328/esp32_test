// Host entry point for the amoled_206 Notepad simulator
// (env:amoled_206_sim_note). Runs the exact note_logic.cpp buffer code and
// ui_pages/note_page.cpp drawing code the real board uses, against an SDL
// window instead of the CO5300 AMOLED panel. Typing (SDL text input) plays
// the same role as the Cardputer's local input.key char/backspace path --
// covers only the Notepad page, not the home menu, settings, WiFi, audio,
// IMU, touch, or BLE parts of interactive_test.cpp. See sim/README.md.

#include <SDL.h>
#include <stdio.h>
#include "host_gfx.h"
#include "../note_logic.h"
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
        "amoled_206 Notepad sim", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
        PANEL_W * SCALE, PANEL_H * SCALE, SDL_WINDOW_SHOWN);
    SDL_Renderer* renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_ACCELERATED);
    SDL_RenderSetScale(renderer, (float)SCALE, (float)SCALE);

    Arduino_GFX gfx(renderer, PANEL_W, PANEL_H);

    NoteState state = {};
    note_reset(state);
    SDL_StartTextInput();

    printf("amoled_206 notepad sim -- type to enter text, Backspace to delete, Esc/close: exit\n");
    printf("Buffer contents are logged here as they change, not drawn with real glyphs -- see sim/README.md\n");

    bool running = true;
    bool need_redraw = true;
    size_t last_logged_len = (size_t)-1;
    while (running) {
        SDL_Event ev;
        while (SDL_PollEvent(&ev)) {
            if (ev.type == SDL_QUIT) running = false;
            if (ev.type == SDL_TEXTINPUT) {
                note_append_char(state, ev.text.text);
                need_redraw = true;
            } else if (ev.type == SDL_KEYDOWN) {
                const SDL_Keycode k = ev.key.keysym.sym;
                if (k == SDLK_BACKSPACE) {
                    note_backspace(state);
                    need_redraw = true;
                } else if (k == SDLK_ESCAPE) {
                    running = false;
                }
            }
        }

        if (state.len != last_logged_len) {
            last_logged_len = state.len;
            printf("[note] (%u chars) %s\n", (unsigned)state.len, state.text);
        }

        if (need_redraw) {
            need_redraw = false;
            SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
            SDL_RenderClear(renderer);
            amoled_ui::pages::render_note_app(gfx, state.text);
            SDL_RenderPresent(renderer);
        }

        SDL_Delay(8);
    }

    SDL_StopTextInput();
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}
