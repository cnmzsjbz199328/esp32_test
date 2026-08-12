#pragma once

#include <Arduino.h>

namespace ecp {
namespace cardputer {

struct KeyEvent {
    const char* key;    // "up", "down", "left", "right", "enter", "back", "space", "action", "char", "backspace"
    const char* event;  // "press", "down", "up", "repeat"
    char char_val;      // Single character if key is "char"
};

bool map_cardputer_key(char c, bool is_enter, KeyEvent& out_ev);

}  // namespace cardputer
}  // namespace ecp
