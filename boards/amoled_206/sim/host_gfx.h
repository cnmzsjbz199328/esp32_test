#pragma once

// Minimal host stand-in for Arduino_GFX (moononournation's GFX Library),
// implementing only the drawing primitives that
// boards/amoled_206/ui_pages/runner_page.cpp and ui_draw_utils.h's
// ui_pixel_text()/text()/ui_text() actually call. Backed by an SDL2
// renderer instead of the real CO5300 AMOLED panel.
//
// Two deliberate simplifications, since this is a debug tool, not a pixel-
// perfect renderer:
//   - fillRoundRect/drawRoundRect ignore the corner radius (plain rect).
//     The collision/physics code operates on rectangular bounds regardless
//     of how rounded the corners are drawn, so this doesn't affect what
//     the tool is for.
//   - No font glyphs are rasterized. print() logs the string to stdout
//     (with cursor position) and draws a translucent placeholder bar so
//     on-screen text layout is still visible. Score/labels are read from
//     the terminal, not the window.

#include <SDL.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <math.h>

struct GFXfont;  // opaque, unused on host -- only appears as a pointer type

#define BLACK   0x0000
#define WHITE   0xFFFF
#define RED     0xF800
#define GREEN   0x07E0
#define BLUE    0x001F
#define YELLOW  0xFFE0
#define CYAN    0x07FF
#define MAGENTA 0xF81F

class Arduino_GFX {
public:
    Arduino_GFX(SDL_Renderer* renderer, int w, int h) : _r(renderer), _w(w), _h(h) {}

    int width() const { return _w; }
    int height() const { return _h; }

    uint16_t color565(uint8_t r, uint8_t g, uint8_t b) const
    {
        return (uint16_t)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
    }

    void fillRect(int x, int y, int w, int h, uint16_t color)
    {
        setDrawColor(color, 255);
        SDL_Rect rect{x, y, w, h};
        SDL_RenderFillRect(_r, &rect);
    }

    void drawRect(int x, int y, int w, int h, uint16_t color)
    {
        setDrawColor(color, 255);
        SDL_Rect rect{x, y, w, h};
        SDL_RenderDrawRect(_r, &rect);
    }

    void fillRoundRect(int x, int y, int w, int h, int /*radius*/, uint16_t color)
    {
        fillRect(x, y, w, h, color);
    }

    void drawRoundRect(int x, int y, int w, int h, int /*radius*/, uint16_t color)
    {
        drawRect(x, y, w, h, color);
    }

    void drawFastHLine(int x, int y, int w, uint16_t color)
    {
        setDrawColor(color, 255);
        SDL_RenderDrawLine(_r, x, y, x + w - 1, y);
    }

    void drawFastVLine(int x, int y, int h, uint16_t color)
    {
        setDrawColor(color, 255);
        SDL_RenderDrawLine(_r, x, y, x, y + h - 1);
    }

    void fillCircle(int cx, int cy, int radius, uint16_t color)
    {
        setDrawColor(color, 255);
        for (int dy = -radius; dy <= radius; dy++) {
            int dx = (int)(sqrt((double)(radius * radius - dy * dy)) + 0.5);
            SDL_RenderDrawLine(_r, cx - dx, cy + dy, cx + dx, cy + dy);
        }
    }

    void setFont(const GFXfont*) { /* no glyph rendering on host */ }
    void setTextSize(uint8_t size) { _text_size = size ? size : 1; }
    void setTextColor(uint16_t fg, uint16_t bg) { _text_fg = fg; _text_bg = bg; }
    void setCursor(int x, int y) { _cx = x; _cy = y; }

    void print(const char* msg)
    {
        if (!msg) return;
        printf("[amoled_sim text @%d,%d sz=%u] %s\n", _cx, _cy, _text_size, msg);
        const int len = (int)strlen(msg);
        const int adv_x = 6 * _text_size;
        const int adv_y = 8 * _text_size;
        setDrawColor(_text_fg, 70);
        SDL_SetRenderDrawBlendMode(_r, SDL_BLENDMODE_BLEND);
        SDL_Rect rect{_cx, _cy, len * adv_x, adv_y};
        SDL_RenderFillRect(_r, &rect);
        SDL_SetRenderDrawBlendMode(_r, SDL_BLENDMODE_NONE);
        _cx += len * adv_x;
    }

private:
    void setDrawColor(uint16_t c565, uint8_t alpha)
    {
        const uint8_t r = (uint8_t)(((c565 >> 11) & 0x1F) * 255 / 31);
        const uint8_t g = (uint8_t)(((c565 >> 5) & 0x3F) * 255 / 63);
        const uint8_t b = (uint8_t)((c565 & 0x1F) * 255 / 31);
        SDL_SetRenderDrawColor(_r, r, g, b, alpha);
    }

    SDL_Renderer* _r;
    int _w, _h;
    int _cx = 0, _cy = 0;
    uint8_t _text_size = 1;
    uint16_t _text_fg = WHITE;
    uint16_t _text_bg = BLACK;
};
