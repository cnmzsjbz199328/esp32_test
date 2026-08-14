// Host entry point for the lcd_085 SDL simulator (env:lcd_085_sim).
// Exercises the same bsp_ui_* / bsp_display_* calls display.cpp implements
// for the real GC9107 panel, just against an SDL window instead.
#define LGFX_USE_V1
#include <LovyanGFX.hpp>
#include <lgfx/v1/platforms/sdl/Panel_sdl.hpp>
#include "bsp.h"

void bsp_display_calibration_pattern(void);

static void setup(void)
{
    bsp_ui_init();
    bsp_display_calibration_pattern();
    bsp_ui_status(0, "lcd_085 host sim (BSP_HOST_SIM)");
    bsp_ui_status(1, "close the window to exit");
    bsp_ui_printf("bsp_ui_printf() line\n");
    bsp_ui_bar(0, 70, 100);
}

static void loop(void)
{
    SDL_Delay(16);
}

#if defined(SDL_h_)
static int user_func(bool* running)
{
    setup();
    do {
        loop();
    } while (*running);
    return 0;
}

int main(int, char**)
{
    return lgfx::Panel_sdl::main(user_func);
}
#endif
