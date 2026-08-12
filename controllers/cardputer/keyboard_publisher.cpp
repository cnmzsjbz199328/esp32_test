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

    // wasd is deliberately NOT aliased to directions here: `; . , /` already
    // cover up/down/left/right, and letting a stateless, peer-agnostic
    // mapper steal w/a/s/d breaks any text-entry field whose char fallback
    // relies on those keys arriving as plain characters (see WifiModal).
    switch (c) {
        case ';':
            out_ev.key = "up";
            return true;
        case '.':
            out_ev.key = "down";
            return true;
        case ',':
            out_ev.key = "left";
            return true;
        case '/':
            out_ev.key = "right";
            return true;
        case ' ':
            out_ev.key = "space";
            return true;
        case '`': // Backtick (top-left key; M5Cardputer has no physical ESC)
            out_ev.key = "back";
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
