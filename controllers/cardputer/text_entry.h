#pragma once

#include <Arduino.h>

namespace ecp {
namespace cardputer {

class TextEntrySession {
public:
    void start(const char* session_name, const char* label, bool is_password = false, bool submit_on_enter = true);
    bool handle_key(char c, bool is_enter, bool is_backspace);
    
    bool active() const { return m_active; }
    const String& session_name() const { return m_session_name; }
    const String& text() const { return m_text; }
    String masked_text() const;
    const char* label() const { return m_label.c_str(); }
    bool is_password() const { return m_is_password; }
    
    void reset() {
        m_active = false;
        m_text = "";
        m_session_name = "";
        m_label = "";
        m_submit_on_enter = true;
    }

private:
    bool m_active{false};
    bool m_is_password{false};
    bool m_submit_on_enter{true};
    String m_session_name;
    String m_label;
    String m_text;
};

}  // namespace cardputer
}  // namespace ecp
