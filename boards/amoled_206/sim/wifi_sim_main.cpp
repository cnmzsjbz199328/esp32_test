// Host entry point for the amoled_206 WiFi-setup simulator
// (env:amoled_206_sim_wifi). Runs the exact wifi_setup_logic.cpp state
// machine the real board uses (field text, focus, connect-result states)
// against an SDL window instead of the CO5300 AMOLED panel. A PC obviously
// can't do a real WiFi association, so C/F simulate a connect result --
// everything else (typing, focus switching, submit, the Idle/Connecting/
// Connected/Failed states and their rendering) is the real logic. This
// sim draws its own simplified panel (fillRect boxes, no AmoledButton
// widgets) rather than reusing render_wifi_modal, since that function
// still depends on AmoledButton/Palette which aren't host-portable -- only
// the *state machine* is shared with the real board here, not the
// real-hardware rendering. Covers only the WiFi modal, not the home menu,
// settings, Runner/Racing/Notepad, audio, IMU, touch, or BLE parts of
// interactive_test.cpp. See sim/README.md.

#include <SDL.h>
#include <stdio.h>
#include <string.h>
#include "host_gfx.h"
#include "../wifi_setup_logic.h"
#include "../ui_draw_utils.h"

static const int PANEL_W = 410;
static const int PANEL_H = 502;
static const int SCALE = 2;

static void render_wifi_sim(Arduino_GFX& gfx, const WifiSetupState& s)
{
    using namespace amoled_ui;
    const uint16_t bg = c565(gfx, 3, 7, 18);
    const uint16_t panel = c565(gfx, 17, 24, 39);
    const uint16_t border = c565(gfx, 56, 189, 248);
    const uint16_t focus_border = c565(gfx, 245, 158, 11);
    const uint16_t muted = c565(gfx, 148, 163, 184);

    gfx.fillRect(0, 0, gfx.width(), gfx.height(), bg);
    text(gfx, 12, 20, "WiFi Setup (sim)", YELLOW, 2);

    gfx.fillRoundRect(20, 60, gfx.width() - 40, 48, 6, panel);
    gfx.drawRoundRect(20, 60, gfx.width() - 40, 48, 6, s.field_focus == 0 ? focus_border : border);
    text(gfx, 28, 78, "SSID:", muted);
    text(gfx, 28, 92, s.ssid[0] ? s.ssid : "(empty)", WHITE);

    char masked[97];
    size_t n = 0;
    for (; s.pass[n] != '\0' && n < sizeof(masked) - 1; n++) masked[n] = '*';
    masked[n] = '\0';
    gfx.fillRoundRect(20, 116, gfx.width() - 40, 48, 6, panel);
    gfx.drawRoundRect(20, 116, gfx.width() - 40, 48, 6, s.field_focus == 1 ? focus_border : border);
    text(gfx, 28, 134, "Password:", muted);
    text(gfx, 28, 148, n > 0 ? masked : "(empty)", WHITE);

    const char* status = s.text_event_seen ? "input.text receiving" :
                         (s.direct_key_seen ? "input.key fallback" : "waiting for text session");
    text(gfx, 28, 180, status, muted);

    const char* connect_text;
    uint16_t connect_color;
    switch (s.connect_status) {
        case WifiConnectStatus::Connecting:
            connect_text = "Connect: connecting... (C=success, F=fail)";
            connect_color = c565(gfx, 245, 158, 11);
            break;
        case WifiConnectStatus::Connected:
            connect_text = "Connect: connected";
            connect_color = c565(gfx, 52, 211, 153);
            break;
        case WifiConnectStatus::Failed:
            connect_text = "Connect: failed, Enter to retry";
            connect_color = c565(gfx, 248, 113, 113);
            break;
        default:
            connect_text = "Connect: idle (Enter to submit)";
            connect_color = muted;
            break;
    }
    text(gfx, 28, 200, connect_text, connect_color);
    text(gfx, 12, 276, "Tab: field  Enter: submit  Esc: exit", muted);
}

int main(int, char**)
{
    if (SDL_Init(SDL_INIT_VIDEO) != 0) {
        fprintf(stderr, "SDL_Init failed: %s\n", SDL_GetError());
        return 1;
    }

    SDL_Window* window = SDL_CreateWindow(
        "amoled_206 WiFi sim", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
        PANEL_W * SCALE, PANEL_H * SCALE, SDL_WINDOW_SHOWN);
    SDL_Renderer* renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_ACCELERATED);
    SDL_RenderSetScale(renderer, (float)SCALE, (float)SCALE);

    Arduino_GFX gfx(renderer, PANEL_W, PANEL_H);

    WifiSetupState state = {};
    wifi_setup_reset(state, SDL_GetTicks());
    SDL_StartTextInput();

    printf("amoled_206 wifi sim -- Tab: switch field, type to enter text, Backspace to delete,\n");
    printf("Enter: submit, while Connecting press C to simulate success or F to simulate failure, Esc/close: exit\n");

    bool running = true;
    bool need_redraw = true;
    while (running) {
        SDL_Event ev;
        while (SDL_PollEvent(&ev)) {
            if (ev.type == SDL_QUIT) running = false;
            if (ev.type == SDL_TEXTINPUT) {
                if (state.connect_status == WifiConnectStatus::Connecting &&
                    (ev.text.text[0] == 'c' || ev.text.text[0] == 'C')) {
                    wifi_setup_on_connect_result(state, true);
                } else if (state.connect_status == WifiConnectStatus::Connecting &&
                           (ev.text.text[0] == 'f' || ev.text.text[0] == 'F')) {
                    wifi_setup_on_connect_result(state, false);
                } else {
                    wifi_setup_append_char(state, ev.text.text);
                }
                need_redraw = true;
            } else if (ev.type == SDL_KEYDOWN) {
                const SDL_Keycode k = ev.key.keysym.sym;
                if (k == SDLK_BACKSPACE) {
                    wifi_setup_backspace(state);
                    need_redraw = true;
                } else if (k == SDLK_TAB) {
                    wifi_setup_set_focus(state, 1 - state.field_focus);
                    need_redraw = true;
                } else if (k == SDLK_RETURN) {
                    if (wifi_setup_begin_connect(state, SDL_GetTicks())) {
                        printf("[wifi] begin_connect ssid=%s pass_len=%u\n",
                               state.ssid, (unsigned)strlen(state.pass));
                    } else {
                        printf("[wifi] submit ignored: empty SSID\n");
                    }
                    need_redraw = true;
                } else if (k == SDLK_ESCAPE) {
                    running = false;
                }
            }
        }

        if (need_redraw) {
            need_redraw = false;
            render_wifi_sim(gfx, state);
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
