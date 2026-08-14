#include "note_logic.h"
#include <string.h>

static const size_t CAP = sizeof(NoteState::text) - 1;  // leave room for '\0'

void note_reset(NoteState& s)
{
    s.text[0] = '\0';
    s.len = 0;
}

void note_append_char(NoteState& s, const char* char_val)
{
    if (!char_val || char_val[0] == '\0') return;
    for (size_t i = 0; char_val[i] != '\0' && s.len < CAP; i++) {
        s.text[s.len++] = char_val[i];
    }
    s.text[s.len] = '\0';
}

void note_backspace(NoteState& s)
{
    if (s.len > 0) {
        s.len--;
        s.text[s.len] = '\0';
    }
}

void note_set_text(NoteState& s, const char* text)
{
    s.len = 0;
    note_append_char(s, text);
}
