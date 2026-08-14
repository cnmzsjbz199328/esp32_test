#pragma once
#include <stdint.h>
#include <stddef.h>

// Notepad buffer state, split out of interactive_test.cpp so it has no
// Arduino/BSP dependency (plain char[] instead of Arduino String) and can
// be linked into both the real board build and the boards/amoled_206/sim
// host simulator, mirroring runner_logic.h/.cpp and racing_logic.h/.cpp.

struct NoteState {
    char text[161];
    size_t len;
};

void note_reset(NoteState& s);

// Local Cardputer keyboard path (input.key char/backspace). char_val may
// carry more than one byte (a multi-byte UTF-8 key); the whole string is
// appended up to the buffer cap, matching how wifi_setup_append_char works.
void note_append_char(NoteState& s, const char* char_val);
void note_backspace(NoteState& s);

// BLE input.text session path: replaces the whole buffer, matching how a
// remote text-entry UI sends its current buffer on every edit.
void note_set_text(NoteState& s, const char* text);
