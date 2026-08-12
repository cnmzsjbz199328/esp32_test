#include "text_entry.h"

namespace ecp {
namespace cardputer {

void TextEntrySession::start(const char* session_name, const char* label, bool is_password, bool submit_on_enter)
{
    m_session_name = session_name;
    m_label = label;
    m_is_password = is_password;
    m_submit_on_enter = submit_on_enter;
    m_text = "";
    m_active = true;
    Serial.printf("[cardputer] TextEntrySession::start session=%s label=%s password=%u submit_on_enter=%u\n",
                  m_session_name.c_str(), m_label.c_str(), m_is_password ? 1U : 0U, m_submit_on_enter ? 1U : 0U);
}

String TextEntrySession::masked_text() const
{
    if (!m_is_password) return m_text;
    String masked = "";
    for (size_t i = 0; i < m_text.length(); ++i) {
        masked += '*';
    }
    return masked;
}

bool TextEntrySession::handle_key(char c, bool is_enter, bool is_backspace)
{
    if (!m_active) return false;

    if (is_enter) {
        // Confirm text session, unless this session declared Enter a no-op
        // (e.g. a free-typing field where reopening a blank session on the
        // next keystroke would silently wipe what's already been typed).
        return m_submit_on_enter;
    }

    if (is_backspace || c == '\b' || c == 127) {
        if (m_text.length() > 0) {
            m_text.remove(m_text.length() - 1);
        }
        return false;
    }

    if (c == '`') { // cancel
        reset();
        return false;
    }

    if (c >= 32 && c <= 126 && m_text.length() < 96) {
        m_text += c;
    }
    return false;
}

}  // namespace cardputer
}  // namespace ecp
