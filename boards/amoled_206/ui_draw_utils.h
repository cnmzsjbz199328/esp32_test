#pragma once

// Shared text-drawing primitives for amoled_206 UI code. Kept header-only so both
// interactive_test.cpp (implicit global gfx) and ui_pages/*.cpp (explicit gfx param)
// draw through one implementation instead of maintaining parallel copies.

#if defined(BSP_HOST_SIM)
#include "host_gfx.h"
#else
#include "Arduino_GFX_Library.h"
#endif

namespace amoled_ui {

inline uint16_t c565(Arduino_GFX& gfx, uint8_t r, uint8_t g, uint8_t b)
{
    return gfx.color565(r, g, b);
}

inline void text(Arduino_GFX& gfx, int x, int y, const char* msg, uint16_t color, uint8_t size = 1)
{
    gfx.setFont(nullptr);
    gfx.setTextSize(size);
    gfx.setTextColor(color, BLACK);
    gfx.setCursor(x, y);
    gfx.print(msg);
}

inline void ui_text(Arduino_GFX& gfx, int x, int baseline, const char* msg, uint16_t color,
                     const GFXfont* font)
{
    gfx.setFont(font);
    gfx.setTextSize(1);
    gfx.setTextColor(color, BLACK);
    gfx.setCursor(x, baseline);
    gfx.print(msg);
    gfx.setFont(nullptr);
}

inline void ui_pixel_text(Arduino_GFX& gfx, int x, int y, const char* msg, uint16_t color,
                           uint16_t bg = BLACK, uint8_t size = 1)
{
    gfx.setFont(nullptr);
    gfx.setTextSize(size);
    gfx.setTextColor(color, bg);
    gfx.setCursor(x, y);
    gfx.print(msg);
}

}  // namespace amoled_ui
