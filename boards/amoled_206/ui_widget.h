#pragma once

#include <Arduino.h>
#include "Arduino_GFX_Library.h"
#include "ui_icons.h"

namespace amoled_ui {

struct Palette {
    uint16_t panel;
    uint16_t panel_focused;
    uint16_t border;
    uint16_t border_focused;
    uint16_t text;
    uint16_t text_muted;
    uint16_t accent;
    uint16_t shadow;
};

class AmoledButton {
public:
    void configure(int16_t x, int16_t y, int16_t w, int16_t h, const char* title,
                   const char* subtitle, const Icon* icon, const Palette* palette);
    void set_focused(bool focused, bool immediate = false);
    void set_bounds(int16_t x, int16_t y, int16_t w, int16_t h, bool immediate = false);
    void set_content(const char* title, const char* subtitle, const Icon* icon,
                     const Palette* palette);
    bool needs_draw(uint32_t now) const;
    void current_bounds(uint32_t now, int16_t& x, int16_t& y, int16_t& w, int16_t& h) const;
    bool dirty_bounds(uint32_t now, int16_t& x0, int16_t& y0, int16_t& x1, int16_t& y1,
                      int16_t pad = 3) const;
    bool tick(Arduino_GFX& gfx, uint32_t now);
    void draw(Arduino_GFX& gfx, uint32_t now, bool force = false);
    bool focused() const { return _focused; }

private:
    uint8_t blend_amount(uint32_t now) const;
    int16_t blend_coord(int16_t from, int16_t to, uint8_t amount) const;
    uint16_t mix565(uint16_t from, uint16_t to, uint8_t amount) const;
    void draw_scaled_icon(Arduino_GFX& gfx, int16_t cx, int16_t cy, const Icon& icon,
                          uint8_t pixel, uint16_t color);
    void draw_text(Arduino_GFX& gfx, int16_t x, int16_t baseline, const char* msg, uint16_t color,
                   uint16_t bg, const GFXfont* font);

    int16_t _x = 0;
    int16_t _y = 0;
    int16_t _w = 0;
    int16_t _h = 0;
    int16_t _from_x = 0;
    int16_t _from_y = 0;
    int16_t _from_w = 0;
    int16_t _from_h = 0;
    int16_t _last_draw_x = 0;
    int16_t _last_draw_y = 0;
    int16_t _last_draw_w = 0;
    int16_t _last_draw_h = 0;
    const char* _title = nullptr;
    const char* _subtitle = nullptr;
    const Icon* _icon = nullptr;
    const Palette* _palette = nullptr;
    bool _focused = false;
    bool _from_focused = false;
    bool _has_last_draw = false;
    uint32_t _transition_start = 0;
    bool _dirty = true;
};

}  // namespace amoled_ui
