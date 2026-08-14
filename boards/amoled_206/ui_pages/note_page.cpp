#include "ui_pages.h"

#include <string.h>

#include "ui_draw_utils.h"

// Split out of ui_pages.cpp for the same reason as runner_page.cpp/
// racing_page.cpp: only touches Arduino_GFX + ui_draw_utils.h, so the
// amoled_206 host simulator (boards/amoled_206/sim/) can link just this file
// plus note_logic.cpp without pulling in the wifi/settings/touch-test pages.

namespace amoled_ui {
namespace pages {

void render_note_app(Arduino_GFX& gfx, const char* note_text)
{
    text(gfx, 12, 32, "Notepad App", YELLOW, 2);
    gfx.fillRoundRect(10, 64, gfx.width() - 20, 180, 10, c565(gfx, 17, 24, 39));
    gfx.drawRoundRect(10, 64, gfx.width() - 20, 180, 10, c565(gfx, 56, 189, 248));

    const bool empty = (note_text == nullptr || note_text[0] == '\0');
    if (empty) {
        text(gfx, 20, 80, "Type on keyboard...", WHITE);
    } else {
        // Fixed-width wrap within the panel; if the note is taller than the
        // panel can show, only the tail (most recently typed lines) is
        // drawn -- there's no scrolling, matching this page's existing
        // "no cursor/no scroll" scope.
        const int chars_per_line = 33;
        const int line_h = 14;
        const int max_lines = 11;
        const size_t len = strlen(note_text);
        const int total_lines = (int)((len + chars_per_line - 1) / chars_per_line);
        const int start_line = (total_lines > max_lines) ? (total_lines - max_lines) : 0;

        char line_buf[64];
        int drawn = 0;
        for (int line = start_line; line < total_lines; line++) {
            const size_t offset = (size_t)line * chars_per_line;
            size_t n = len - offset;
            if (n > (size_t)chars_per_line) n = chars_per_line;
            if (n >= sizeof(line_buf)) n = sizeof(line_buf) - 1;
            memcpy(line_buf, note_text + offset, n);
            line_buf[n] = '\0';
            text(gfx, 20, 80 + drawn * line_h, line_buf, WHITE);
            drawn++;
        }
    }
    text(gfx, 12, 276, "[Esc] Exit to Home", c565(gfx, 148, 163, 184));
}

}  // namespace pages
}  // namespace amoled_ui
