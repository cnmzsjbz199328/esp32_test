#pragma once
#include <stdint.h>

// Minimal 5x7 bitmap-font text renderer, board.cpp. Added in v0.7.0 purely
// on top of the existing raw ST7789 primitives (lcd_pixel et al.) -- does
// not touch lcd_init()/geometry/the A-E probe suite. Uppercase + digits +
// a handful of symbols only; unknown/lowercase characters render as space
// or get uppercased. See board.cpp's FONT5X7 comment for why.
void geek_gfx_text(uint16_t x, uint16_t y, const char* s, uint16_t fg, uint16_t bg, uint8_t scale);
void geek_gfx_fill(uint16_t color);
void geek_gfx_fill_rect(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint16_t color);
