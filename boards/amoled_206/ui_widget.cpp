#include "ui_widget.h"

#include "ui_fonts.h"

namespace amoled_ui {
namespace {
constexpr uint32_t kFocusTransitionMs = 100;
}

void AmoledButton::configure(int16_t x, int16_t y, int16_t w, int16_t h, const char* title,
                             const char* subtitle, const Icon* icon, const Palette* palette)
{
    _x = x;
    _y = y;
    _w = w;
    _h = h;
    _from_x = x;
    _from_y = y;
    _from_w = w;
    _from_h = h;
    _has_last_draw = false;
    _title = title;
    _subtitle = subtitle;
    _icon = icon;
    _palette = palette;
    _dirty = true;
}

void AmoledButton::set_focused(bool focused, bool immediate)
{
    if (_focused == focused && !immediate) return;
    _from_focused = immediate ? focused : _focused;
    _focused = focused;
    _transition_start = millis();
    _dirty = true;
}

void AmoledButton::set_bounds(int16_t x, int16_t y, int16_t w, int16_t h, bool immediate)
{
    if (_x == x && _y == y && _w == w && _h == h && !immediate) return;
    _from_x = immediate ? x : _x;
    _from_y = immediate ? y : _y;
    _from_w = immediate ? w : _w;
    _from_h = immediate ? h : _h;
    _x = x;
    _y = y;
    _w = w;
    _h = h;
    _transition_start = millis();
    _dirty = true;
}

void AmoledButton::set_content(const char* title, const char* subtitle, const Icon* icon,
                               const Palette* palette)
{
    if (_title == title && _subtitle == subtitle && _icon == icon && _palette == palette) return;
    _title = title;
    _subtitle = subtitle;
    _icon = icon;
    _palette = palette;
    _dirty = true;
}

bool AmoledButton::needs_draw(uint32_t now) const
{
    return _dirty || ((now - _transition_start) < kFocusTransitionMs);
}

void AmoledButton::current_bounds(uint32_t now, int16_t& x, int16_t& y, int16_t& w, int16_t& h) const
{
    const uint8_t t = blend_amount(now);
    x = blend_coord(_from_x, _x, t);
    y = blend_coord(_from_y, _y, t);
    w = blend_coord(_from_w, _w, t);
    h = blend_coord(_from_h, _h, t);
}

bool AmoledButton::dirty_bounds(uint32_t now, int16_t& x0, int16_t& y0, int16_t& x1, int16_t& y1,
                                int16_t pad) const
{
    if (!needs_draw(now)) return false;

    int16_t x, y, w, h;
    current_bounds(now, x, y, w, h);
    x0 = x - pad;
    y0 = y - pad;
    x1 = x + w + pad;
    y1 = y + h + pad;

    if (_has_last_draw) {
        x0 = min(x0, (int16_t)(_last_draw_x - pad));
        y0 = min(y0, (int16_t)(_last_draw_y - pad));
        x1 = max(x1, (int16_t)(_last_draw_x + _last_draw_w + pad));
        y1 = max(y1, (int16_t)(_last_draw_y + _last_draw_h + pad));
    }
    return true;
}

bool AmoledButton::tick(Arduino_GFX& gfx, uint32_t now)
{
    if (!_dirty) return false;
    draw(gfx, now);
    return (now - _transition_start) < kFocusTransitionMs;
}

void AmoledButton::draw(Arduino_GFX& gfx, uint32_t now, bool force)
{
    if (!_palette) return;
    if (!force && !_dirty) return;

    const uint8_t t = blend_amount(now);
    const bool from = _from_focused;
    const bool to = _focused;

    const uint16_t bg_from = from ? _palette->panel_focused : _palette->panel;
    const uint16_t bg_to = to ? _palette->panel_focused : _palette->panel;
    const uint16_t bd_from = from ? _palette->border_focused : _palette->border;
    const uint16_t bd_to = to ? _palette->border_focused : _palette->border;
    const uint16_t fg_from = from ? 0xFFFF : _palette->text;
    const uint16_t fg_to = to ? 0xFFFF : _palette->text;

    const uint16_t bg = mix565(bg_from, bg_to, t);
    const uint16_t border = mix565(bd_from, bd_to, t);
    const uint16_t title_color = mix565(fg_from, fg_to, t);
    const int16_t x = blend_coord(_from_x, _x, t);
    const int16_t y = blend_coord(_from_y, _y, t);
    const int16_t w = blend_coord(_from_w, _w, t);
    const int16_t h = blend_coord(_from_h, _h, t);

    gfx.fillRoundRect(x, y, w, h, 7, _palette->shadow);
    gfx.fillRoundRect(x + 1, y + 1, w - 2, h - 2, 7, bg);
    gfx.drawRoundRect(x, y, w, h, 7, border);

    const int16_t icon_x = x + 10;
    const int16_t icon_y = y + (h - 16) / 2;
    if (_icon && _icon->bits) {
        gfx.fillRoundRect(icon_x - 4, icon_y - 4, 24, 24, 5, mix565(bg, _palette->accent, to ? 56 : 24));
        gfx.drawBitmap(icon_x, icon_y, _icon->bits, _icon->width, _icon->height, _palette->accent);
    }

    const int16_t text_x = x + (_icon ? 42 : 12);
    draw_text(gfx, text_x, y + 18, _title ? _title : "", title_color, bg, FONT_BODY);
    if (_subtitle && _subtitle[0]) {
        draw_text(gfx, text_x, y + h - 9, _subtitle, _palette->text_muted, bg, nullptr);
    }

    _last_draw_x = x;
    _last_draw_y = y;
    _last_draw_w = w;
    _last_draw_h = h;
    _has_last_draw = true;
    _dirty = (now - _transition_start) < kFocusTransitionMs;
}

uint8_t AmoledButton::blend_amount(uint32_t now) const
{
    const uint32_t elapsed = now - _transition_start;
    if (elapsed >= kFocusTransitionMs) return 255;
    return (uint8_t)((elapsed * 255U) / kFocusTransitionMs);
}

int16_t AmoledButton::blend_coord(int16_t from, int16_t to, uint8_t amount) const
{
    return (int16_t)(from + ((int32_t)(to - from) * amount) / 255);
}

uint16_t AmoledButton::mix565(uint16_t from, uint16_t to, uint8_t amount) const
{
    const uint8_t fr = (from >> 11) & 0x1F;
    const uint8_t fg = (from >> 5) & 0x3F;
    const uint8_t fb = from & 0x1F;
    const uint8_t tr = (to >> 11) & 0x1F;
    const uint8_t tg = (to >> 5) & 0x3F;
    const uint8_t tb = to & 0x1F;
    const uint8_t r = fr + ((int16_t)(tr - fr) * amount) / 255;
    const uint8_t g = fg + ((int16_t)(tg - fg) * amount) / 255;
    const uint8_t b = fb + ((int16_t)(tb - fb) * amount) / 255;
    return (uint16_t)((r << 11) | (g << 5) | b);
}

void AmoledButton::draw_text(Arduino_GFX& gfx, int16_t x, int16_t baseline, const char* msg,
                             uint16_t color, uint16_t bg, const GFXfont* font)
{
    gfx.setFont(font);
    gfx.setTextSize(1);
    gfx.setTextColor(color, bg);
    gfx.setCursor(x, baseline);
    gfx.print(msg);
    gfx.setFont(nullptr);
}

}  // namespace amoled_ui
