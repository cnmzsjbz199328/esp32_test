#include "keyboard_publisher.h"

namespace ecp {
namespace cardputer {

bool map_cardputer_key(char c, bool is_enter, KeyEvent& out_ev)
{
    out_ev.char_val = '\0';
    out_ev.event = "press";

    if (is_enter) {
        out_ev.key = "enter";
        return true;
    }

    switch (c) {
        case ';': case 'w':
            out_ev.key = "up";
            return true;
        case '.': case 's':
            out_ev.key = "down";
            return true;
        case ',': case 'a':
            out_ev.key = "left";
            return true;
        case '/': case 'd':
            out_ev.key = "right";
            return true;
        case ' ':
            out_ev.key = "space";
            return true;
        case '`': case 27: // ESC or Backtick
            out_ev.key = "back";
            return true;
        case 'z': case 'k':
            out_ev.key = "action";
            return true;
        default:
            if (c >= 32 && c <= 126) {
                out_ev.key = "char";
                out_ev.char_val = c;
                return true;
            }
            break;
    }
    return false;
}

}  // namespace cardputer
}  // namespace ecp
