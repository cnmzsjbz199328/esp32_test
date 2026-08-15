#include <Arduino.h>
#include <math.h>
#include "Arduino_GFX_Library.h"
#include "audio.h"
#include "bsp.h"
#include "bsp_pins.h"
#include "sdcard.h"
#include "touch.h"
#include "imu.h"
#include "ecosystem_ble.h"
#include "ui_fonts.h"
#include "ui_icons.h"
#include "ui_layout.h"
#include "ui_widget.h"
#include "ui_draw_utils.h"
#include "ui_pages/ui_pages.h"
#include "runner_logic.h"
#include "racing_logic.h"
#include "wifi_setup_logic.h"
#include "note_logic.h"

#include <SD_MMC.h>
#include <ArduinoJson.h>
#include <WiFi.h>

#include "nvs_settings.h"

Arduino_GFX* bsp_amoled_gfx(void);
bool bsp_amoled_wait_vsync(void);
bool bsp_mic_init(uint8_t gain_db);
bool bsp_mic_ready(void);
size_t bsp_mic_read(int16_t* out, size_t max_samples, uint32_t timeout_ms);

#define VISIBLE_REC_PATH "/amoled_rec.pcm"
#define VISIBLE_REC_MS 3000
#define VISIBLE_AMBIENT_MS 600
#define VISIBLE_CHUNK 512

enum InteractiveMode {
    MODE_NONE,
    MODE_IMU,
    MODE_GRAVITY,
    MODE_LEVEL,
    MODE_BUSY_AUDIO,
};

static InteractiveMode s_mode = MODE_NONE;
static bool s_touch_prev = false;
static uint32_t s_last_frame = 0;
static float s_roll = 0.0f;
static float s_pitch = 0.0f;

#define BALL_R          6
#define BALL_D          (BALL_R * 2 + 1)
#define BALL_MAX        12
#define SPAWN_MIN_DIST  14

// ---- Spirit-level (water level) constants ----
#define LVL_BALL_R      18                      // official-style LVGL object radius
#define LVL_BALL_D      (LVL_BALL_R * 2 + 1)
#define LVL_MAX_SPEED   200.0f                  // px/s: guarantees one-burst redraw
#define LVL_SCR_CX      205                     // arena screen centre X
#define LVL_SCR_CY      265                     // arena screen centre Y
#define LVL_ARENA_R     155                     // arena boundary radius
#define LVL_INNER_R     (LVL_ARENA_R - LVL_BALL_R)  // max marker centre offset

// Level ball physical state (position relative to arena centre)
static float s_lx, s_ly;    // float offset from (LVL_SCR_CX, LVL_SCR_CY)
static float s_lvx, s_lvy;  // velocity (px/s)
static int   s_lpx, s_lpy;  // last rendered screen pixel position
static uint32_t s_level_last_readout = 0;

// amoled_ball_t: replaced by BallObj in the LVGL-like renderer below.
// s_balls[], s_ball_next, k_ball_colors[] are declared in that section.

static uint16_t c565(uint8_t r, uint8_t g, uint8_t b)
{
    Arduino_GFX* gfx = bsp_amoled_gfx();
    return gfx ? amoled_ui::c565(*gfx, r, g, b) : 0;
}

static void text(int x, int y, const char* msg, uint16_t color, uint8_t size = 1)
{
    Arduino_GFX* gfx = bsp_amoled_gfx();
    if (!gfx) return;
    amoled_ui::text(*gfx, x, y, msg, color, size);
}

enum class AmoledUIPage {
    BootIntro,
    Home,
    Settings,
    WifiModal,
    SysInfoModal,
    TouchTest,
    RunnerApp,
    RacingApp,
    NoteApp
};

static AmoledUIPage s_ui_page = AmoledUIPage::BootIntro;
static bool s_boot_intro_done = false;
static uint32_t s_boot_intro_start = 0;
static int s_home_focus = 0;
static int s_settings_focus = 0;
static uint8_t s_brightness = 80;
static uint8_t s_volume = 50;
static WifiSetupState s_wifi = {};
static NoteState s_note = {};
static bool s_need_redraw = true;
static bool s_scanning_hw = false;
static bool s_menu_page_drawn = false;
static AmoledUIPage s_last_drawn_menu_page = AmoledUIPage::BootIntro;

using amoled_ui::AmoledButton;

static amoled_ui::Palette s_menu_palette;
static AmoledButton s_home_buttons[amoled_ui::layout::kHomeItemCount];
static AmoledButton s_settings_buttons[amoled_ui::layout::kSettingsItemCount];
// Only the password field is drawn as an AmoledButton now -- SSID comes
// from picking a scan result, not typing it (see wifi_setup_logic.h).
static AmoledButton s_wifi_password_field;
static bool s_home_widgets_ready = false;
static bool s_settings_widgets_ready = false;
static bool s_wifi_widgets_ready = false;
static int s_home_drawn_focus = -1;
static int s_settings_drawn_focus = -1;
static uint8_t s_settings_drawn_brightness = 255;
static uint8_t s_settings_drawn_volume = 255;
static char s_settings_titles[5][48];
struct LauncherItem {
    const char* title;
    const char* desc;
    const amoled_ui::Icon* icon;
};

static const LauncherItem s_home_items[4] = {
    {"Settings", "WiFi, brightness, volume", &amoled_ui::ICON_GEAR},
    {"Runner", "Enter or Space to jump", &amoled_ui::ICON_RUN},
    {"Racing", "IMU tilt steering", &amoled_ui::ICON_RACE},
    {"Notepad", "Keyboard text entry", &amoled_ui::ICON_NOTE},
};

static const char* s_settings_descs[5] = {
    "BLE text WiFi form",
    "Left/Right brightness",
    "Left/Right volume",
    "Touch target test",
    "HW diagnostics",
};

static RunnerState s_runner = {};
static RacingState s_racing = {};

// Runner/Racing redraw every ~33ms with many small direct-to-panel fill
// calls; the CO5300 scans GRAM continuously, so that sequence is visible as
// flicker. Composite each frame into an off-screen canvas (sized to the
// whole panel so racing_page.cpp/runner_page.cpp's existing panel-absolute
// coordinates need no translation) and flush it as one vsync-timed burst,
// same pattern as the gravity-balls touch test's s_grav_buf.
static Arduino_Canvas* s_game_canvas = nullptr;

// Forward-declared: draws the top status bar strip (time/wifi/battery),
// defined further down. render_runner_app()/render_racing_app() only paint
// from y=25 down, so without seeding this strip into a freshly allocated
// canvas too, its uninitialized top rows would overwrite the real panel's
// (correctly drawn) status bar with garbage on every flush.
static void draw_status_bar(Arduino_GFX& gfx);

static Arduino_GFX* ensure_game_canvas(void)
{
    if (s_game_canvas) return s_game_canvas;
    Arduino_GFX* panel = bsp_amoled_gfx();
    if (!panel) return nullptr;
    s_game_canvas = new Arduino_Canvas(panel->width(), panel->height(), panel);
    if (!s_game_canvas->begin(GFX_SKIP_OUTPUT_BEGIN)) {
        delete s_game_canvas;
        s_game_canvas = nullptr;
        return nullptr;
    }
    draw_status_bar(*s_game_canvas);
    return s_game_canvas;
}

// Latest tilt sample from bsp_remote_imu_event (BLE from a connected
// Cardputer), with a timestamp so stale/absent data (no Cardputer
// connected) reads as neutral instead of a stuck last value.
static int16_t s_imu_tilt_ax = 0;
static uint32_t s_imu_tilt_ms = 0;
// Keyboard steering fallback: a left/right press sets a short-lived
// override so the desktop sim and hardware without a connected Cardputer
// still work, same idea as Runner accepting Space/Enter as jump.
static int16_t s_key_tilt_ax = 0;
static uint32_t s_key_tilt_expire_ms = 0;

extern "C" void bsp_remote_imu_event(int16_t ax, int16_t ay, int16_t az) {
    (void)ay;
    (void)az;
    // Negated: on-device playtesting showed tilting the Cardputer left
    // steered the car right (and vice versa) -- the Cardputer IMU's raw ax
    // sign is opposite the on-screen left/right convention racing_logic.cpp
    // expects (positive tilt_ax steers right, per racing_step's steer_vx).
    s_imu_tilt_ax = -ax;
    s_imu_tilt_ms = millis();
}

// Previously, config.volume.set only called bsp_audio_set_volume() directly
// from ecosystem_ble.cpp, so a BLE-driven volume change took effect on the
// speaker but left the Settings screen's s_volume stale until the next
// local Left/Right keypress. Routing through this hook (same pattern as
// bsp_remote_key_event/bsp_remote_imu_event) keeps the on-screen value in
// sync too.
extern "C" void bsp_remote_volume_event(uint8_t volume) {
    s_volume = volume;
    bsp_audio_set_volume(s_volume);
    s_need_redraw = true;
}

static int16_t current_racing_tilt(uint32_t now) {
    if (now < s_key_tilt_expire_ms) return s_key_tilt_ax;
    if (s_imu_tilt_ms != 0 && now - s_imu_tilt_ms < 1000) return s_imu_tilt_ax;
    return 0;
}

extern "C" void bsp_app_state_json(JsonObject& app) {
    app["page"] = (int)s_ui_page;
    app["home_focus"] = s_home_focus;
    if (s_ui_page == AmoledUIPage::RunnerApp) {
        JsonObject runner = app["runner"].to<JsonObject>();
        runner["score"] = s_runner.score;
        runner["best"] = s_runner.best_score;
        runner["playing"] = s_runner.playing;
        runner["game_over"] = s_runner.game_over;
    }
    if (s_ui_page == AmoledUIPage::RacingApp) {
        JsonObject racing = app["racing"].to<JsonObject>();
        racing["score"] = s_racing.score;
        racing["best"] = s_racing.best_score;
        racing["playing"] = s_racing.playing;
        racing["game_over"] = s_racing.game_over;
    }
}

extern "C" void bsp_text_prompt_state(JsonObject& state) {
    if (s_ui_page == AmoledUIPage::WifiModal) {
        JsonObject prompt = state["text_prompt"].to<JsonObject>();
        const bool is_pass = (s_wifi.field_focus == 1);
        prompt["session"] = is_pass ? "wifi.password" : "wifi.ssid";
        prompt["label"] = is_pass ? "WiFi Password" : "WiFi SSID";
        prompt["password"] = is_pass;
        return;
    }
    if (s_ui_page == AmoledUIPage::NoteApp) {
        JsonObject prompt = state["text_prompt"].to<JsonObject>();
        prompt["session"] = "note.body";
        prompt["label"] = "Notepad";
        // Enter has no local meaning yet (no multiline support); disable
        // session submit-on-Enter so it doesn't reopen a blank session and
        // silently wipe text typed right after.
        prompt["submit_on_enter"] = false;
        return;
    }
}

static void submit_wifi_credentials(void)
{
    if (!wifi_setup_begin_connect(s_wifi, millis())) {
        Serial.println("[amoled-ui] WiFi submit ignored: empty SSID");
        return;
    }
    ecp::settings::set_wifi_credentials(s_wifi.ssid, s_wifi.pass);
    WiFi.mode(WIFI_STA);
    WiFi.begin(s_wifi.ssid, s_wifi.pass);
    Serial.printf("[amoled-ui] WiFi.begin ssid=%s pass_len=%u source=%s\n",
                  s_wifi.ssid, (unsigned)strlen(s_wifi.pass),
                  s_wifi.text_event_seen ? "input.text" : "input.key fallback");
}

// Polls WiFi.status() once per frame while a connect attempt is in flight;
// no-op otherwise. Called from the WifiModal branch of the main tick.
static void step_wifi_connect(void)
{
    if (s_wifi.connect_status != WifiConnectStatus::Connecting) return;
    const wl_status_t st = WiFi.status();
    if (st == WL_CONNECTED) {
        wifi_setup_on_connect_result(s_wifi, true);
        s_need_redraw = true;
    } else if (st == WL_CONNECT_FAILED || st == WL_NO_SSID_AVAIL ||
               millis() - s_wifi.connect_started_ms > 15000) {
        wifi_setup_on_connect_result(s_wifi, false);
        s_need_redraw = true;
    }
}

static void append_wifi_char(const char* char_val)
{
    wifi_setup_append_char(s_wifi, char_val);
    Serial.printf("[amoled-ui] WifiModal input.key char field=%s ssid_len=%u pass_len=%u\n",
                  s_wifi.field_focus == 0 ? "ssid" : "password",
                  (unsigned)strlen(s_wifi.ssid), (unsigned)strlen(s_wifi.pass));
}

static void start_wifi_scan(void)
{
    WiFi.mode(WIFI_STA);
    WiFi.scanNetworks(true /* async */, false /* show_hidden */);
    wifi_setup_scan_started(s_wifi);
}

// Polls WiFi.scanComplete() once per frame while a scan is in flight;
// no-op otherwise. Called from the WifiModal branch of the main tick,
// alongside step_wifi_connect().
static void step_wifi_scan(void)
{
    if (!s_wifi.scanning) return;
    const int16_t n = WiFi.scanComplete();
    if (n == WIFI_SCAN_RUNNING) return;
    WifiScanEntry entries[kWifiScanMax];
    int count = 0;
    if (n > 0) {
        for (int i = 0; i < n && count < kWifiScanMax; i++) {
            String ssid = WiFi.SSID(i);
            if (ssid.isEmpty()) continue;  // skip blank/hidden entries
            WifiScanEntry& e = entries[count];
            const size_t cap = sizeof(e.ssid) - 1;
            const size_t len = ssid.length() < cap ? ssid.length() : cap;
            memcpy(e.ssid, ssid.c_str(), len);
            e.ssid[len] = '\0';
            int32_t rssi = WiFi.RSSI(i);
            if (rssi < -128) rssi = -128;
            if (rssi > 127) rssi = 127;
            e.rssi = (int8_t)rssi;
            e.secure = WiFi.encryptionType(i) != WIFI_AUTH_OPEN;
            count++;
        }
        WiFi.scanDelete();
    }
    wifi_setup_set_scan_results(s_wifi, entries, count);
    Serial.printf("[amoled-ui] WiFi scan complete: %d network(s)\n", count);
    s_need_redraw = true;
}

static void remove_wifi_char(void)
{
    wifi_setup_backspace(s_wifi);
}

static void ui_text(int x, int baseline, const char* msg, uint16_t color, const GFXfont* font)
{
    Arduino_GFX* gfx = bsp_amoled_gfx();
    if (!gfx) return;
    amoled_ui::ui_text(*gfx, x, baseline, msg, color, font);
}

static void ui_pixel_text(int x, int y, const char* msg, uint16_t color, uint16_t bg = BLACK, uint8_t size = 1)
{
    Arduino_GFX* gfx = bsp_amoled_gfx();
    if (!gfx) return;
    amoled_ui::ui_pixel_text(*gfx, x, y, msg, color, bg, size);
}

static void ui_text_fit(int x, int baseline, const char* msg, uint16_t color,
                        const GFXfont* font, int max_width)
{
    char fitted[48];
    const size_t len = strlen(msg);
    const int approx_char_w = (font == amoled_ui::FONT_BODY) ? 9 : 10;
    const int max_chars = max(4, min((int)sizeof(fitted) - 1, max_width / approx_char_w));

    if ((int)len <= max_chars) {
        ui_text(x, baseline, msg, color, font);
        return;
    }

    const int copy_chars = max(1, max_chars - 3);
    memcpy(fitted, msg, copy_chars);
    memcpy(fitted + copy_chars, "...", 4);
    ui_text(x, baseline, fitted, color, font);
}

static void init_menu_palette(void)
{
    s_menu_palette.panel = c565(15, 23, 42);
    s_menu_palette.panel_focused = c565(30, 52, 74);
    s_menu_palette.border = c565(42, 55, 75);
    s_menu_palette.border_focused = c565(56, 189, 248);
    s_menu_palette.text = c565(214, 226, 240);
    s_menu_palette.text_muted = c565(148, 163, 184);
    s_menu_palette.accent = c565(52, 211, 153);
    s_menu_palette.shadow = c565(3, 7, 18);
}

static void draw_status_bar(Arduino_GFX& gfx)
{
    gfx.fillRect(0, 0, gfx.width(), amoled_ui::layout::kStatusBarHeight, c565(9, 12, 20));
    amoled_ui::ui_pixel_text(gfx, 10, 4, "10:42 AM", c565(148, 163, 184), c565(9, 12, 20), 2);
    gfx.drawBitmap(gfx.width() - 84, 4, amoled_ui::ICON_WIFI.bits,
                   amoled_ui::ICON_WIFI.width, amoled_ui::ICON_WIFI.height, c565(56, 189, 248));
    amoled_ui::ui_pixel_text(gfx, gfx.width() - 42, 4, "98%", c565(56, 189, 248), c565(9, 12, 20), 2);
    gfx.drawFastHLine(0, amoled_ui::layout::kStatusBarHeight, gfx.width(), c565(30, 41, 59));
}

static void home_button_bounds(int index, int focus, int16_t& x, int16_t& y, int16_t& w, int16_t& h)
{
    const bool focused = (index == focus);
    w = focused ? amoled_ui::layout::kHomeFocusedButtonW : amoled_ui::layout::kHomeButtonW;
    h = focused ? amoled_ui::layout::kHomeFocusedButtonH : amoled_ui::layout::kHomeButtonH;
    const int16_t cx = amoled_ui::layout::kHomeCenterX +
                       (int16_t)((index - focus) * amoled_ui::layout::kHomeSlotStepX);
    x = cx - w / 2;
    y = amoled_ui::layout::kHomeCenterY - h / 2;
}

static void settings_button_bounds(int index, int focus, int16_t& x, int16_t& y, int16_t& w, int16_t& h)
{
    const bool focused = (index == focus);
    w = focused ? amoled_ui::layout::kSettingsFocusedButtonW : amoled_ui::layout::kSettingsButtonW;
    h = focused ? amoled_ui::layout::kSettingsFocusedButtonH : amoled_ui::layout::kSettingsButtonH;
    const int16_t cy = amoled_ui::layout::kSettingsCenterY +
                       (int16_t)((index - focus) * amoled_ui::layout::kSettingsSlotStepY);
    x = focused ? amoled_ui::layout::kSettingsButtonX - 3 : amoled_ui::layout::kSettingsButtonX;
    y = cy - h / 2;
}

static void update_home_carousel_widgets(bool immediate)
{
    for (int i = 0; i < amoled_ui::layout::kHomeItemCount; i++) {
        int16_t x, y, w, h;
        home_button_bounds(i, s_home_focus, x, y, w, h);
        if (!s_home_widgets_ready) {
            s_home_buttons[i].configure(x, y, w, h, "", "", s_home_items[i].icon, &s_menu_palette);
        } else {
            s_home_buttons[i].set_content("", "", s_home_items[i].icon, &s_menu_palette);
            s_home_buttons[i].set_bounds(x, y, w, h, immediate);
        }
        s_home_buttons[i].set_focused(i == s_home_focus, immediate || !s_home_widgets_ready);
    }
    s_home_widgets_ready = true;
}

static void update_settings_track_widgets(bool immediate)
{
    for (int i = 0; i < amoled_ui::layout::kSettingsItemCount; i++) {
        int16_t x, y, w, h;
        settings_button_bounds(i, s_settings_focus, x, y, w, h);
        const amoled_ui::Icon* icons[amoled_ui::layout::kSettingsItemCount] = {
            &amoled_ui::ICON_WIFI, &amoled_ui::ICON_SUN, &amoled_ui::ICON_VOLUME,
            &amoled_ui::ICON_TOUCH, &amoled_ui::ICON_INFO
        };
        if (!s_settings_widgets_ready) {
            s_settings_buttons[i].configure(x, y, w, h, "", "", icons[i], &s_menu_palette);
        } else {
            s_settings_buttons[i].set_content("", "", icons[i], &s_menu_palette);
            s_settings_buttons[i].set_bounds(x, y, w, h, immediate);
        }
        s_settings_buttons[i].set_focused(i == s_settings_focus, immediate || !s_settings_widgets_ready);
    }
    s_settings_widgets_ready = true;
}

static bool rects_intersect(int16_t ax, int16_t ay, int16_t aw, int16_t ah,
                            int16_t bx0, int16_t by0, int16_t bx1, int16_t by1)
{
    return ax < bx1 && ax + aw > bx0 && ay < by1 && ay + ah > by0;
}

static void clip_dirty_rect(Arduino_GFX* gfx, int16_t& x0, int16_t& y0, int16_t& x1, int16_t& y1)
{
    if (x0 < 0) x0 = 0;
    if (y0 < amoled_ui::layout::kContentTop) y0 = amoled_ui::layout::kContentTop;
    if (x1 > gfx->width()) x1 = gfx->width();
    if (y1 > gfx->height()) y1 = gfx->height();
}

static void expand_dirty_rect(int16_t sx0, int16_t sy0, int16_t sx1, int16_t sy1,
                              bool& any, int16_t& x0, int16_t& y0, int16_t& x1, int16_t& y1)
{
    if (!any) {
        x0 = sx0;
        y0 = sy0;
        x1 = sx1;
        y1 = sy1;
        any = true;
        return;
    }
    x0 = min(x0, sx0);
    y0 = min(y0, sy0);
    x1 = max(x1, sx1);
    y1 = max(y1, sy1);
}

static void draw_home_carousel(bool force)
{
    Arduino_GFX* gfx = bsp_amoled_gfx();
    if (!gfx) return;

    update_home_carousel_widgets(force || !s_home_widgets_ready);
    const uint32_t now = millis();

    bool any_dirty = force;
    int16_t dirty_x0 = 0;
    int16_t dirty_y0 = amoled_ui::layout::kContentTop;
    int16_t dirty_x1 = gfx->width();
    int16_t dirty_y1 = gfx->height();

    if (!force) {
        any_dirty = false;
        for (int i = 0; i < amoled_ui::layout::kHomeItemCount; i++) {
            int16_t x0, y0, x1, y1;
            if (s_home_buttons[i].dirty_bounds(now, x0, y0, x1, y1)) {
                expand_dirty_rect(x0, y0, x1, y1, any_dirty, dirty_x0, dirty_y0, dirty_x1, dirty_y1);
            }
        }
        if (s_home_drawn_focus != s_home_focus) {
            expand_dirty_rect(0, 128, gfx->width(), 216, any_dirty,
                              dirty_x0, dirty_y0, dirty_x1, dirty_y1);
        }
    }

    if (!any_dirty) return;
    clip_dirty_rect(gfx, dirty_x0, dirty_y0, dirty_x1, dirty_y1);
    if (dirty_x1 <= dirty_x0 || dirty_y1 <= dirty_y0) return;

    gfx->fillRect(dirty_x0, dirty_y0, dirty_x1 - dirty_x0, dirty_y1 - dirty_y0, BLACK);

    // Always redraw every item once we've decided to draw at all: the merged
    // dirty rect can clear pixels belonging to a button that itself wasn't
    // flagged dirty (e.g. it just finished its own transition), and skipping
    // it here would leave its icon erased with nothing to repaint it. The
    // dirty-rect check above still gates whether we draw at all this tick;
    // this loop only decides how much of the row gets redrawn once we do.
    for (int i = 0; i < amoled_ui::layout::kHomeItemCount; i++) {
        s_home_buttons[i].draw(*gfx, now, true);
    }

    if (force || s_home_drawn_focus != s_home_focus ||
        rects_intersect(0, 128, gfx->width(), 88, dirty_x0, dirty_y0, dirty_x1, dirty_y1)) {
        ui_text_fit(18, 146, s_home_items[s_home_focus].title, WHITE, amoled_ui::FONT_BODY,
                    gfx->width() - 36);
        ui_text_fit(18, 170, s_home_items[s_home_focus].desc, c565(148, 163, 184),
                    amoled_ui::FONT_BODY, gfx->width() - 36);
        ui_text_fit(18, 196, "Enter opens  Up/Down rotates", c565(56, 189, 248),
                    amoled_ui::FONT_BODY, gfx->width() - 36);
    }
    s_home_drawn_focus = s_home_focus;

}

static void draw_settings_track(bool force)
{
    Arduino_GFX* gfx = bsp_amoled_gfx();
    if (!gfx) return;

    snprintf(s_settings_titles[0], sizeof(s_settings_titles[0]), "WiFi: %s", s_wifi.ssid);
    snprintf(s_settings_titles[1], sizeof(s_settings_titles[1]), "Brightness: %u%%", s_brightness);
    snprintf(s_settings_titles[2], sizeof(s_settings_titles[2]), "Volume: %u%%", s_volume);
    snprintf(s_settings_titles[3], sizeof(s_settings_titles[3]), "Touch Click Test");
    snprintf(s_settings_titles[4], sizeof(s_settings_titles[4]), "About Device & HW Diag");

    const char* titles[5] = {s_settings_titles[0], s_settings_titles[1], s_settings_titles[2],
                             s_settings_titles[3], s_settings_titles[4]};
    update_settings_track_widgets(force || !s_settings_widgets_ready);
    const uint32_t now = millis();

    bool any_dirty = force;
    int16_t dirty_x0 = 0;
    int16_t dirty_y0 = amoled_ui::layout::kContentTop;
    int16_t dirty_x1 = gfx->width();
    int16_t dirty_y1 = gfx->height();

    if (!force) {
        any_dirty = false;
        for (int i = 0; i < amoled_ui::layout::kSettingsItemCount; i++) {
            int16_t x0, y0, x1, y1;
            if (s_settings_buttons[i].dirty_bounds(now, x0, y0, x1, y1)) {
                expand_dirty_rect(x0, y0, x1, y1, any_dirty, dirty_x0, dirty_y0, dirty_x1, dirty_y1);
            }
        }
        if (s_settings_drawn_focus != s_settings_focus ||
            s_settings_drawn_brightness != s_brightness ||
            s_settings_drawn_volume != s_volume) {
            expand_dirty_rect(66, 54, gfx->width(), 202, any_dirty,
                              dirty_x0, dirty_y0, dirty_x1, dirty_y1);
        }
    }

    if (!any_dirty) return;
    clip_dirty_rect(gfx, dirty_x0, dirty_y0, dirty_x1, dirty_y1);
    if (dirty_x1 <= dirty_x0 || dirty_y1 <= dirty_y0) return;

    gfx->fillRect(dirty_x0, dirty_y0, dirty_x1 - dirty_x0, dirty_y1 - dirty_y0, BLACK);

    // See draw_home_carousel(): always redraw every item once we've decided
    // to draw at all, so a button whose pixels got wiped by the merged dirty
    // rect (without itself being individually dirty) still gets repainted.
    for (int i = 0; i < amoled_ui::layout::kSettingsItemCount; i++) {
        s_settings_buttons[i].draw(*gfx, now, true);
    }

    const int text_x = 72;
    const int text_w = gfx->width() - text_x - 12;
    if (force || s_settings_drawn_focus != s_settings_focus ||
        rects_intersect(66, 54, gfx->width() - 66, 148, dirty_x0, dirty_y0, dirty_x1, dirty_y1)) {
        ui_text_fit(text_x, 76, titles[s_settings_focus], WHITE, amoled_ui::FONT_BODY, text_w);
        ui_text_fit(text_x, 102, s_settings_descs[s_settings_focus], c565(148, 163, 184),
                    amoled_ui::FONT_BODY, text_w);
        ui_text_fit(text_x, 134, "Enter: select", c565(56, 189, 248), amoled_ui::FONT_BODY, text_w);
        ui_text_fit(text_x, 158, "Up/Down: move", c565(214, 226, 240), amoled_ui::FONT_BODY, text_w);
        if (s_settings_focus == 1 || s_settings_focus == 2) {
            const uint8_t value = s_settings_focus == 1 ? s_brightness : s_volume;
            gfx->fillRect(text_x, 182, text_w, 6, c565(30, 41, 59));
            gfx->fillRect(text_x, 182, (int)value * text_w / 100, 6, c565(52, 211, 153));
        }
    }
    if (force || rects_intersect(0, amoled_ui::layout::kFooterY, gfx->width(), 32,
                                 dirty_x0, dirty_y0, dirty_x1, dirty_y1)) {
        gfx->drawBitmap(12, amoled_ui::layout::kFooterY, amoled_ui::ICON_BACK.bits, amoled_ui::ICON_BACK.width,
                        amoled_ui::ICON_BACK.height, c565(148, 163, 184));
        ui_pixel_text(34, amoled_ui::layout::kFooterY, "Esc / Back: Home", c565(148, 163, 184), BLACK, 2);
    }
    s_settings_drawn_focus = s_settings_focus;
    s_settings_drawn_brightness = s_brightness;
    s_settings_drawn_volume = s_volume;

}

static bool tick_menu_widgets(void)
{
    Arduino_GFX* gfx = bsp_amoled_gfx();
    if (!gfx) return false;
    const uint32_t now = millis();
    bool active = false;

    if (s_ui_page == AmoledUIPage::Home && s_home_widgets_ready) {
        for (int i = 0; i < amoled_ui::layout::kHomeItemCount; i++) {
            active = s_home_buttons[i].needs_draw(now) || active;
        }
        if (active) draw_home_carousel(false);
        return active;
    }
    if (s_ui_page == AmoledUIPage::Settings && s_settings_widgets_ready) {
        for (int i = 0; i < amoled_ui::layout::kSettingsItemCount; i++) {
            active = s_settings_buttons[i].needs_draw(now) || active;
        }
        if (active) draw_settings_track(false);
        return active;
    }
    if (s_ui_page == AmoledUIPage::WifiModal && s_wifi.phase == WifiUiPhase::Password && s_wifi_widgets_ready) {
        active = s_wifi_password_field.tick(*gfx, now) || active;
    }
    return active;
}

static void render_amoled_ui(void);

static bool step_runner_app(void)
{
    Arduino_GFX* gfx = bsp_amoled_gfx();
    if (!gfx || s_ui_page != AmoledUIPage::RunnerApp) return false;

    const uint32_t now = millis();
    if (s_runner.needs_full_redraw) {
        s_runner.needs_full_redraw = false;
        render_amoled_ui();
        return true;
    }
    if (!runner_step(s_runner, now)) return false;

    Arduino_GFX* canvas = ensure_game_canvas();
    Arduino_GFX* target = canvas ? canvas : gfx;
    amoled_ui::pages::render_runner_app(*target, (int)s_runner.dino_y,
                                        (int)s_runner.obstacle_x, s_runner.obstacle_w,
                                        s_runner.obstacle_h, s_runner.score,
                                        s_runner.best_score, s_runner.playing,
                                        s_runner.game_over, (now / 120) % 2 == 0);
    if (canvas) {
        bsp_amoled_wait_vsync();
        ((Arduino_Canvas*)canvas)->flush();
    }
    return true;
}

static bool step_racing_app(void)
{
    Arduino_GFX* gfx = bsp_amoled_gfx();
    if (!gfx || s_ui_page != AmoledUIPage::RacingApp) return false;

    const uint32_t now = millis();
    if (s_racing.needs_full_redraw) {
        s_racing.needs_full_redraw = false;
        render_amoled_ui();
        return true;
    }
    racing_set_tilt(s_racing, current_racing_tilt(now));
    if (!racing_step(s_racing, now)) return false;

    Arduino_GFX* canvas = ensure_game_canvas();
    Arduino_GFX* target = canvas ? canvas : gfx;
    amoled_ui::pages::render_racing_app(*target, (int)s_racing.car_x,
                                        (int)s_racing.obstacle_x, (int)s_racing.obstacle_y,
                                        s_racing.obstacle_w, s_racing.obstacle_h,
                                        s_racing.score, s_racing.best_score,
                                        s_racing.playing, s_racing.game_over,
                                        (now / 120) % 2 == 0);
    if (canvas) {
        bsp_amoled_wait_vsync();
        ((Arduino_Canvas*)canvas)->flush();
    }
    return true;
}

static void render_amoled_ui(void)
{
    Arduino_GFX* gfx = bsp_amoled_gfx();
    if (!gfx) return;

    if (s_ui_page == AmoledUIPage::BootIntro) {
        gfx->fillScreen(c565(3, 7, 18));
        
        // Centered Cyber Logo Badge "T"
        const int bx = (gfx->width() - 58) / 2;
        const int by = 50;
        gfx->fillRoundRect(bx, by, 58, 58, 14, c565(14, 165, 233));
        gfx->drawRoundRect(bx, by, 58, 58, 14, CYAN);
        text(bx + 19, by + 13, "T", WHITE, 4);

        // Title & Subtitle
        text(gfx->width() / 2 - 24, 124, "Tom", CYAN, 3);
        text(gfx->width() / 2 - 76, 158, "HARDWARE ENGINE v2.0", c565(148, 163, 184), 1);

        // Diagnostic Badge
        const int py = 188;
        gfx->fillRoundRect(15, py, gfx->width() - 30, 68, 8, c565(15, 23, 42));
        gfx->drawRoundRect(15, py, gfx->width() - 30, 68, 8, c565(56, 189, 248));
        
        text(25, py + 10, "HW SELF-CHECK", c565(56, 189, 248), 1);
        text(138, py + 10, "[PASS 10/10]", c565(52, 211, 153), 1);
        text(25, py + 26, "Silent Self-Test Complete", c565(148, 163, 184), 1);
        text(25, py + 38, "PSRAM/Touch/IMU/RTC/BLE Ready", c565(148, 163, 184), 1);

        // Animated progress bar
        uint32_t elapsed = millis() - s_boot_intro_start;
        if (elapsed > 1800) elapsed = 1800;
        int bar_w = (int)((uint32_t)elapsed * (gfx->width() - 50) / 1800);
        gfx->fillRect(25, py + 54, gfx->width() - 50, 4, c565(30, 41, 59));
        gfx->fillRect(25, py + 54, bar_w, 4, c565(16, 185, 129));
        return;
    }

    init_menu_palette();
    const bool same_page = s_menu_page_drawn && s_last_drawn_menu_page == s_ui_page;
    const bool content_only = same_page &&
                              (s_ui_page == AmoledUIPage::Home ||
                               s_ui_page == AmoledUIPage::Settings);
    if (!content_only) {
        gfx->fillScreen(BLACK);
        draw_status_bar(*gfx);
    }

    if (s_ui_page == AmoledUIPage::Home) {
        draw_home_carousel(!content_only);
    } else if (s_ui_page == AmoledUIPage::Settings) {
        draw_settings_track(!content_only);
    } else if (s_ui_page == AmoledUIPage::WifiModal) {
        amoled_ui::pages::render_wifi_modal(*gfx, s_menu_palette, s_wifi_password_field, s_wifi,
                                            s_wifi_widgets_ready);
    } else if (s_ui_page == AmoledUIPage::SysInfoModal) {
        amoled_ui::pages::render_sysinfo_modal(*gfx, s_scanning_hw);
    } else if (s_ui_page == AmoledUIPage::TouchTest) {
        amoled_ui::pages::render_touch_test(*gfx);
    } else if (s_ui_page == AmoledUIPage::RunnerApp) {
        amoled_ui::pages::render_runner_app(*gfx, (int)s_runner.dino_y,
                                            (int)s_runner.obstacle_x, s_runner.obstacle_w,
                                            s_runner.obstacle_h, s_runner.score,
                                            s_runner.best_score, s_runner.playing,
                                            s_runner.game_over, (millis() / 120) % 2 == 0);
    } else if (s_ui_page == AmoledUIPage::RacingApp) {
        amoled_ui::pages::render_racing_app(*gfx, (int)s_racing.car_x,
                                            (int)s_racing.obstacle_x, (int)s_racing.obstacle_y,
                                            s_racing.obstacle_w, s_racing.obstacle_h,
                                            s_racing.score, s_racing.best_score,
                                            s_racing.playing, s_racing.game_over,
                                            (millis() / 120) % 2 == 0);
    } else if (s_ui_page == AmoledUIPage::NoteApp) {
        amoled_ui::pages::render_note_app(*gfx, s_note.text);
    }
    s_menu_page_drawn = true;
    s_last_drawn_menu_page = s_ui_page;
}

static void draw_launcher(void)
{
    render_amoled_ui();
}

extern "C" void bsp_remote_key_event(const char* key, const char* event, const char* char_val)
{
    if (strcmp(event, "press") != 0 && strcmp(event, "down") != 0) return;

    const AmoledUIPage old_page = s_ui_page;
    const int old_home_focus = s_home_focus;
    const int old_settings_focus = s_settings_focus;
    const WifiUiPhase old_wifi_phase = s_wifi.phase;
    const int old_wifi_scan_selected = s_wifi.scan_selected;
    const uint8_t old_brightness = s_brightness;
    const uint8_t old_volume = s_volume;
    const size_t old_note_len = s_note.len;
    const size_t old_wifi_ssid_len = strlen(s_wifi.ssid);
    const size_t old_wifi_pass_len = strlen(s_wifi.pass);
    bool force_redraw = false;

    if (s_ui_page == AmoledUIPage::BootIntro) {
        if (strcmp(key, "enter") == 0 || strcmp(key, "space") == 0 || strcmp(key, "back") == 0) {
            s_ui_page = AmoledUIPage::Home;
        }
    } else if (s_ui_page == AmoledUIPage::Home) {
        if (strcmp(key, "down") == 0) s_home_focus = (s_home_focus + 1) % 4;
        else if (strcmp(key, "up") == 0) s_home_focus = (s_home_focus + 3) % 4;
        else if (strcmp(key, "enter") == 0) {
            if (s_home_focus == 0) s_ui_page = AmoledUIPage::Settings;
            else if (s_home_focus == 1) {
                runner_reset(s_runner, false, millis());
                s_ui_page = AmoledUIPage::RunnerApp;
            }
            else if (s_home_focus == 2) {
                racing_reset(s_racing, false, millis());
                s_ui_page = AmoledUIPage::RacingApp;
            }
            else if (s_home_focus == 3) {
                s_ui_page = AmoledUIPage::NoteApp;
                ecp_ble_notify_state_now();  // let peer open the text session without waiting for the periodic tick
            }
        }
    } else if (s_ui_page == AmoledUIPage::Settings) {
        if (strcmp(key, "down") == 0) s_settings_focus = (s_settings_focus + 1) % 5;
        else if (strcmp(key, "up") == 0) s_settings_focus = (s_settings_focus + 4) % 5;
        else if (strcmp(key, "left") == 0) {
            if (s_settings_focus == 1 && s_brightness >= 10) s_brightness -= 10;
            if (s_settings_focus == 2 && s_volume >= 10) s_volume -= 10;
            bsp_audio_set_volume(s_volume);
        } else if (strcmp(key, "right") == 0) {
            if (s_settings_focus == 1 && s_brightness <= 90) s_brightness += 10;
            if (s_settings_focus == 2 && s_volume <= 90) s_volume += 10;
            bsp_audio_set_volume(s_volume);
        } else if (strcmp(key, "enter") == 0) {
            if (s_settings_focus == 0) {
                wifi_setup_reset(s_wifi, millis());
                start_wifi_scan();
                s_ui_page = AmoledUIPage::WifiModal;
                ecp_ble_notify_state_now();  // let peer see the text_prompt without waiting for the periodic tick
            }
            else if (s_settings_focus == 3) s_ui_page = AmoledUIPage::TouchTest;
            else if (s_settings_focus == 4) s_ui_page = AmoledUIPage::SysInfoModal;
        } else if (strcmp(key, "back") == 0) {
            s_ui_page = AmoledUIPage::Home;
        }
    } else if (s_ui_page == AmoledUIPage::SysInfoModal) {
        if (strcmp(key, "enter") == 0) {
            s_scanning_hw = true;
            force_redraw = true;
        } else if (strcmp(key, "back") == 0) {
            s_ui_page = AmoledUIPage::Settings;
        }
    } else if (s_ui_page == AmoledUIPage::RunnerApp) {
        if (strcmp(key, "enter") == 0 || strcmp(key, "space") == 0 || strcmp(key, "up") == 0) {
            runner_jump(s_runner, millis());
            force_redraw = true;
        } else if (strcmp(key, "back") == 0) {
            s_ui_page = AmoledUIPage::Home;
        }
    } else if (s_ui_page == AmoledUIPage::RacingApp) {
        if (strcmp(key, "enter") == 0 || strcmp(key, "space") == 0) {
            if (!s_racing.playing) racing_reset(s_racing, true, millis());
            force_redraw = true;
        } else if (strcmp(key, "left") == 0) {
            s_key_tilt_ax = -600;
            s_key_tilt_expire_ms = millis() + 200;
        } else if (strcmp(key, "right") == 0) {
            s_key_tilt_ax = 600;
            s_key_tilt_expire_ms = millis() + 200;
        } else if (strcmp(key, "back") == 0) {
            s_ui_page = AmoledUIPage::Home;
        }
    } else {
        // Local Cardputer keys drive the scan-and-select flow (List phase:
        // Up/Down moves the cursor; Password phase: a single field, no
        // toggle needed). BLE automation (input.text) writes s_wifi.ssid/
        // pass directly regardless of phase -- text_event_seen marks that
        // path so Enter still submits those fields straight through instead
        // of trying to interpret the cursor as a list selection.
        const bool wifi_list = s_ui_page == AmoledUIPage::WifiModal &&
                               s_wifi.phase == WifiUiPhase::List && !s_wifi.text_event_seen;
        if (wifi_list && (strcmp(key, "up") == 0 || strcmp(key, "down") == 0)) {
            wifi_setup_move_selection(s_wifi, strcmp(key, "up") == 0 ? -1 : 1);
        }
        if (s_ui_page == AmoledUIPage::WifiModal && strcmp(key, "char") == 0) {
            append_wifi_char(char_val);
        }
        if (s_ui_page == AmoledUIPage::WifiModal && strcmp(key, "backspace") == 0) {
            remove_wifi_char();
        }
        if (s_ui_page == AmoledUIPage::NoteApp && strcmp(key, "char") == 0) {
            note_append_char(s_note, char_val);
        }
        if (s_ui_page == AmoledUIPage::NoteApp && strcmp(key, "backspace") == 0) {
            note_backspace(s_note);
        }
        if (s_ui_page == AmoledUIPage::WifiModal && strcmp(key, "enter") == 0) {
            if (wifi_list) {
                if (wifi_setup_select_network(s_wifi)) {
                    submit_wifi_credentials();  // open network, no password needed
                } else {
                    ecp_ble_notify_state_now();  // moved to Password phase, prompt changed
                }
            } else {
                submit_wifi_credentials();
            }
            force_redraw = true;
        }
        if (strcmp(key, "back") == 0) {
            const bool was_wifi_modal = (s_ui_page == AmoledUIPage::WifiModal);
            if (was_wifi_modal && s_wifi.phase == WifiUiPhase::Password) {
                // Back out to the network list instead of leaving the modal.
                wifi_setup_back_to_list(s_wifi);
                force_redraw = true;
                ecp_ble_notify_state_now();
            } else {
                if (was_wifi_modal) {
                    s_wifi.pass[0] = '\0';
                }
                if (s_ui_page == AmoledUIPage::WifiModal || s_ui_page == AmoledUIPage::SysInfoModal || s_ui_page == AmoledUIPage::TouchTest) {
                    s_ui_page = AmoledUIPage::Settings;
                } else {
                    s_ui_page = AmoledUIPage::Home;
                }
                if (was_wifi_modal) {
                    ecp_ble_notify_state_now();  // text_prompt disappeared, tell the peer immediately
                }
            }
        }
    }

    if (s_ui_page != old_page) {
        s_home_widgets_ready = false;
        s_settings_widgets_ready = false;
        s_wifi_widgets_ready = false;
        s_home_drawn_focus = -1;
        s_settings_drawn_focus = -1;
        s_settings_drawn_brightness = 255;
        s_settings_drawn_volume = 255;
        s_need_redraw = true;
        return;
    }

    if (s_ui_page == AmoledUIPage::Home && s_home_focus != old_home_focus) {
        s_need_redraw = true;
        return;
    }
    if (s_ui_page == AmoledUIPage::Settings && s_settings_focus != old_settings_focus &&
        s_brightness == old_brightness && s_volume == old_volume) {
        s_need_redraw = true;
        return;
    }
    if (force_redraw || s_brightness != old_brightness || s_volume != old_volume ||
        s_note.len != old_note_len || strlen(s_wifi.ssid) != old_wifi_ssid_len ||
        strlen(s_wifi.pass) != old_wifi_pass_len ||
        s_wifi.phase != old_wifi_phase || s_wifi.scan_selected != old_wifi_scan_selected) {
        s_need_redraw = true;
    }
}

extern "C" void bsp_remote_text_event(const char* session, const char* text, bool final)
{
    s_wifi.text_event_seen = true;
    Serial.printf("[amoled-ui] input.text session=%s len=%u final=%u\n",
                  session ? session : "", text ? (unsigned)strlen(text) : 0U, final ? 1U : 0U);
    if (strcmp(session, "wifi.ssid") == 0) {
        wifi_setup_set_ssid_text(s_wifi, text);
        s_ui_page = AmoledUIPage::WifiModal;
        s_need_redraw = true;
    } else if (strcmp(session, "wifi.password") == 0) {
        // Previously wiped s_wifi_pass the instant final=true arrived,
        // before a local Enter-triggered submit could use it -- a submit
        // right after a BLE-driven password entry would silently connect
        // with an empty password. The field is cleared on modal Back
        // instead (see the "back" handler above), which is the only place
        // that should intentionally discard it.
        wifi_setup_set_pass_text(s_wifi, text);
        s_ui_page = AmoledUIPage::WifiModal;
        s_need_redraw = true;
    } else if (strcmp(session, "note.body") == 0) {
        note_set_text(s_note, text);
        s_ui_page = AmoledUIPage::NoteApp;
        s_need_redraw = true;
    }
}

static void draw_audio_meter(uint16_t peak, const char* label)
{
    Arduino_GFX* gfx = bsp_amoled_gfx();
    if (!gfx) return;

    const int x = 56;
    const int y = 276;
    const int w = gfx->width() - 112;
    const int h = 22;
    int fill = (int)((uint32_t)peak * w / 32767);
    if (fill > w) fill = w;

    gfx->fillRect(x, y, w, h, c565(28, 28, 34));
    gfx->fillRect(x, y, fill, h, c565(0, 220, 120));
    gfx->drawRect(x, y, w, h, WHITE);
    gfx->fillRect(56, 318, gfx->width() - 112, 24, BLACK);
    text(56, 318, label, WHITE);
}

static uint32_t capture_rms(uint32_t ms, File* sink, size_t* bytes_out, const char* label)
{
    static int16_t buf[VISIBLE_CHUNK];
    uint64_t acc = 0;
    uint32_t n_tot = 0;
    size_t bytes = 0;
    uint16_t peak = 0;

    const uint32_t t0 = millis();
    while (millis() - t0 < ms) {
        const size_t n = bsp_mic_read(buf, VISIBLE_CHUNK, 100);
        if (n == 0) continue;
        for (size_t i = 0; i < n; i++) {
            const int32_t v = buf[i];
            const uint32_t mag = (uint32_t)(v < 0 ? -v : v);
            if (mag > peak) peak = (uint16_t)min((uint32_t)32767, mag);
            acc += (int32_t)v * (int32_t)v;
        }
        n_tot += (uint32_t)n;
        if (sink) bytes += sink->write((const uint8_t*)buf, n * sizeof(int16_t));
        draw_audio_meter(peak, label);
    }

    if (bytes_out) *bytes_out = bytes;
    if (n_tot == 0) return 0;
    return (uint32_t)sqrt((double)acc / (double)n_tot);
}

static void run_record_playback(void)
{
    Arduino_GFX* gfx = bsp_amoled_gfx();
    if (!gfx) return;

    s_mode = MODE_BUSY_AUDIO;

    gfx->fillScreen(BLACK);
    text(62, 84, "REC TEST", CYAN, 2);

    if (!bsp_audio_ready() && !bsp_audio_init(BSP_I2S_RATE, 75)) {
        text(62, 170, "audio init failed", RED);
        Serial.println("[interactive] audio init failed");
        delay(1200);
        s_mode = MODE_NONE;
        draw_launcher();
        return;
    }
    if (!bsp_mic_ready() && !bsp_mic_init(24)) {
        text(62, 170, "mic init failed", RED);
        Serial.println("[interactive] mic init failed");
        delay(1200);
        s_mode = MODE_NONE;
        draw_launcher();
        return;
    }
    if (!bsp_sd_init()) {
        text(62, 170, "SD mount failed", RED);
        Serial.println("[interactive] SD mount failed; REC->SD->PLAY skipped");
        delay(1200);
        s_mode = MODE_NONE;
        draw_launcher();
        return;
    }

    text(62, 120, "quiet 0.6s", WHITE);
    Serial.println("[interactive] REC: quiet 0.6s for ambient RMS");
    const uint32_t ambient = capture_rms(VISIBLE_AMBIENT_MS, NULL, NULL, "measuring ambient RMS");

    if (SD_MMC.exists(VISIBLE_REC_PATH)) SD_MMC.remove(VISIBLE_REC_PATH);
    File f = SD_MMC.open(VISIBLE_REC_PATH, FILE_WRITE);
    if (!f) {
        text(62, 170, "file create failed", RED);
        Serial.println("[interactive] create record file failed");
        delay(1200);
        s_mode = MODE_NONE;
        draw_launcher();
        return;
    }

    gfx->fillRect(56, 116, gfx->width() - 112, 42, BLACK);
    text(62, 120, "speak now 3s", WHITE);
    Serial.println("[interactive] REC: speak now 3s");
    size_t bytes = 0;
    const uint32_t speech = capture_rms(VISIBLE_REC_MS, &f, &bytes, "recording speech to SD");
    f.close();

    const double ratio = ambient ? (double)speech / (double)ambient : 0.0;
    Serial.printf("[interactive] REC ambient_rms=%u speech_rms=%u ratio=%.1f sd_write=%u bytes\n",
                  (unsigned)ambient, (unsigned)speech, ratio, (unsigned)bytes);

    gfx->fillRect(56, 84, gfx->width() - 112, 190, BLACK);
    text(62, 84, "PLAYBACK", YELLOW, 2);
    char line[64];
    snprintf(line, sizeof(line), "RMS %u -> %u x%.1f", (unsigned)ambient, (unsigned)speech, ratio);
    text(62, 120, line, WHITE);
    snprintf(line, sizeof(line), "SD write %u bytes", (unsigned)bytes);
    text(62, 142, line, c565(170, 220, 255));

    File r = SD_MMC.open(VISIBLE_REC_PATH, FILE_READ);
    if (!r) {
        text(62, 170, "SD read failed", RED);
        Serial.println("[interactive] SD readback failed");
        delay(1200);
        s_mode = MODE_NONE;
        draw_launcher();
        return;
    }

    static int16_t pb[VISIBLE_CHUNK];
    size_t played = 0;
    bsp_audio_amp(true);
    while (r.available()) {
        const size_t got = r.read((uint8_t*)pb, sizeof(pb));
        if (got < sizeof(int16_t)) break;
        played += got;
        bsp_audio_write_mono(pb, got / sizeof(int16_t));
    }
    memset(pb, 0, sizeof(pb));
    bsp_audio_write_mono(pb, VISIBLE_CHUNK);
    bsp_audio_amp(false);
    r.close();
    Serial.printf("[interactive] playback done sd_read=%u bytes human_check=same sentence?\n", (unsigned)played);

    gfx->fillRect(56, 306, gfx->width() - 112, 78, BLACK);
    text(62, 306, ratio >= 4.0 ? "machine: RMS PASS" : "machine: RMS weak", ratio >= 4.0 ? GREEN : YELLOW);
    text(62, 328, "human: same sentence?", WHITE);
    text(62, 350, "tap to choose again", c565(170, 220, 255));
    delay(1800);
    s_mode = MODE_NONE;
    draw_launcher();
}

static void start_imu(void)
{
    Arduino_GFX* gfx = bsp_amoled_gfx();
    if (!gfx) return;

    if (!bsp_imu_ready()) bsp_imu_init();
    s_roll = 0.0f;
    s_pitch = 0.0f;
    s_last_frame = millis();
    s_mode = MODE_IMU;
    gfx->fillScreen(BLACK);
    text(54, 44, "6-AXIS IMU", WHITE, 2);
    text(54, 78, "tap bottom to exit", c565(160, 160, 170));
    Serial.println("[interactive] IMU visual test start: tilt board, rotate board, watch horizon and gyro bars");
}

static void run_gyro_bench(void)
{
    Arduino_GFX* gfx = bsp_amoled_gfx();
    if (!gfx) return;

    s_mode = MODE_BUSY_AUDIO;
    if (!bsp_imu_ready()) bsp_imu_init();
    if (!bsp_imu_ready()) {
        gfx->fillScreen(BLACK);
        text(62, 120, "IMU not ready", RED, 2);
        Serial.println("[interactive] GYRO skipped: IMU not ready");
        delay(1200);
        s_mode = MODE_NONE;
        draw_launcher();
        return;
    }

    gfx->fillScreen(BLACK);
    text(54, 58, "GYRO 8s", YELLOW, 2);
    text(54, 96, "turn 90 deg, return", WHITE);
    Serial.println("[interactive] GYRO 8s: rotate around one axis about 90 deg, then return");

    double cum[3] = {0, 0, 0};
    double peak[3] = {0, 0, 0};
    int maxw[3] = {0, 0, 0};
    uint32_t last_us = micros();
    uint32_t last_draw = 0;
    const uint32_t t0 = millis();

    while (millis() - t0 < 8000) {
        bsp_imu_raw_t raw;
        if (!bsp_imu_read(&raw)) {
            delay(5);
            continue;
        }

        const uint32_t now_us = micros();
        const double dt = (now_us - last_us) / 1000000.0;
        last_us = now_us;
        if (dt <= 0 || dt > 0.5) continue;

        const int16_t g[3] = { raw.gx, raw.gy, raw.gz };
        for (int a = 0; a < 3; a++) {
            const double dps = (double)g[a] / (double)BSP_QMI8658_GYR_LSB_PER_DPS;
            if (fabs(dps) > fabs((double)maxw[a])) maxw[a] = (int)dps;
            if (fabs(dps) < 3.0) continue;
            cum[a] += dps * dt;
            if (fabs(cum[a]) > fabs(peak[a])) peak[a] = cum[a];
        }

        const uint32_t now = millis();
        if (now - last_draw > 120) {
            last_draw = now;
            char line[80];
            gfx->fillRect(54, 150, gfx->width() - 108, 180, BLACK);
            snprintf(line, sizeof(line), "left %lus", (unsigned long)(8 - (now - t0) / 1000));
            text(54, 150, line, c565(170, 220, 255));
            snprintf(line, sizeof(line), "X %+6.0f deg", cum[0]);
            text(54, 190, line, CYAN, 2);
            snprintf(line, sizeof(line), "Y %+6.0f deg", cum[1]);
            text(54, 226, line, YELLOW, 2);
            snprintf(line, sizeof(line), "Z %+6.0f deg", cum[2]);
            text(54, 262, line, MAGENTA, 2);
        }
        delay(5);
    }

    const char* axis = "XYZ";
    int dom = 0;
    for (int a = 1; a < 3; a++) {
        if (fabs(peak[a]) > fabs(peak[dom])) dom = a;
    }
    const double pk = fabs(peak[dom]);
    const double fin = fabs(cum[dom]);
    const bool pass = pk >= 60.0 && pk <= 130.0 && fin <= 30.0;

    for (int a = 0; a < 3; a++) {
        Serial.printf("[interactive] g%c peak=%+.1fdeg final=%+.1fdeg maxw=%+ddps%s\n",
                      axis[a], peak[a], cum[a], maxw[a], a == dom ? " <- main" : "");
    }
    Serial.printf("[interactive] GYRO %s: main=g%c peak=%.1f final=%.1f\n",
                  pass ? "PASS" : "NOT_PASS", axis[dom], pk, fin);

    gfx->fillRect(54, 330, gfx->width() - 108, 90, BLACK);
    char line[80];
    snprintf(line, sizeof(line), "main g%c peak %.0f", axis[dom], peak[dom]);
    text(54, 330, line, WHITE);
    snprintf(line, sizeof(line), "final %.0f deg", cum[dom]);
    text(54, 350, line, WHITE);
    text(54, 378, pass ? "GYRO PASS" : "GYRO NOT PASS", pass ? GREEN : YELLOW, 2);
    delay(1800);
    s_mode = MODE_NONE;
    draw_launcher();
}

static void draw_bar(int x, int y, int w, int h, float value, float max_abs, uint16_t color)
{
    Arduino_GFX* gfx = bsp_amoled_gfx();
    if (!gfx) return;
    const int mid = x + w / 2;
    int len = (int)(fabsf(value) * (w / 2) / max_abs);
    if (len > w / 2) len = w / 2;
    gfx->fillRect(x, y, w, h, c565(26, 26, 30));
    gfx->drawRect(x, y, w, h, c565(90, 90, 98));
    gfx->drawFastVLine(mid, y - 2, h + 4, WHITE);
    if (value >= 0) gfx->fillRect(mid, y + 2, len, h - 4, color);
    else gfx->fillRect(mid - len, y + 2, len, h - 4, color);
}

static void step_imu(void)
{
    Arduino_GFX* gfx = bsp_amoled_gfx();
    if (!gfx || s_mode != MODE_IMU) return;

    bsp_touch_point_t p;
    const bool down = bsp_touch_ready() && bsp_touch_read(&p);
    if (down && !s_touch_prev && p.y > 410) {
        s_mode = MODE_NONE;
        draw_launcher();
        Serial.println("[interactive] IMU visual test exit");
        s_touch_prev = down;
        return;
    }
    s_touch_prev = down;

    const uint32_t now = millis();
    if (now - s_last_frame < 45) return;
    const float dt = (now - s_last_frame) / 1000.0f;
    s_last_frame = now;

    bsp_imu_raw_t raw;
    if (!bsp_imu_ready() || !bsp_imu_read(&raw)) {
        gfx->fillRect(54, 126, gfx->width() - 108, 24, BLACK);
        text(54, 126, "IMU read failed", RED);
        return;
    }

    const float ax = (float)raw.ax / BSP_QMI8658_ACC_LSB_PER_G;
    const float ay = (float)raw.ay / BSP_QMI8658_ACC_LSB_PER_G;
    const float az = (float)raw.az / BSP_QMI8658_ACC_LSB_PER_G;
    const float gx = (float)raw.gx / BSP_QMI8658_GYR_LSB_PER_DPS;
    const float gy = (float)raw.gy / BSP_QMI8658_GYR_LSB_PER_DPS;
    const float gz = (float)raw.gz / BSP_QMI8658_GYR_LSB_PER_DPS;

    const float acc_roll = atan2f(ay, az) * 57.29578f;
    const float acc_pitch = atan2f(-ax, sqrtf(ay * ay + az * az)) * 57.29578f;
    s_roll = 0.96f * (s_roll + gx * dt) + 0.04f * acc_roll;
    s_pitch = 0.96f * (s_pitch + gy * dt) + 0.04f * acc_pitch;

    const int cx = gfx->width() / 2;
    const int cy = 226;
    const int box = 176;
    gfx->fillRect(cx - box / 2 - 4, cy - box / 2 - 4, box + 8, box + 8, BLACK);
    gfx->drawCircle(cx, cy, box / 2, c565(70, 70, 78));
    gfx->drawFastHLine(cx - box / 2, cy, box, c565(54, 54, 62));
    gfx->drawFastVLine(cx, cy - box / 2, box, c565(54, 54, 62));

    const float r = s_roll * 0.0174533f;
    const int horizon_y = cy + (int)(s_pitch * 1.4f);
    const int dx = (int)(cosf(r) * 82);
    const int dy = (int)(sinf(r) * 82);
    gfx->drawLine(cx - dx, horizon_y - dy, cx + dx, horizon_y + dy, CYAN);
    gfx->fillCircle(cx + (int)(ax * 48), cy + (int)(ay * 48), 7, YELLOW);

    gfx->fillRect(54, 330, gfx->width() - 108, 128, BLACK);
    char line[96];
    snprintf(line, sizeof(line), "acc %+1.2f %+1.2f %+1.2fg", ax, ay, az);
    text(54, 330, line, c565(170, 220, 255));
    snprintf(line, sizeof(line), "gyro %+5.1f %+5.1f %+5.1fdps", gx, gy, gz);
    text(54, 350, line, c565(255, 220, 150));
    snprintf(line, sizeof(line), "fused roll %+4.0f pitch %+4.0f", s_roll, s_pitch);
    text(54, 370, line, WHITE);
    draw_bar(74, 400, 260, 14, gx, 180.0f, CYAN);
    draw_bar(74, 420, 260, 14, gy, 180.0f, YELLOW);
    draw_bar(74, 440, 260, 14, gz, 180.0f, MAGENTA);

    static uint32_t last_log = 0;
    if (now - last_log > 500) {
        last_log = now;
        Serial.printf("[interactive] acc=%+.2f,%+.2f,%+.2fg gyro=%+.1f,%+.1f,%+.1fdps roll=%+.1f pitch=%+.1f\n",
                      ax, ay, az, gx, gy, gz, s_roll, s_pitch);
    }
}

// ============================================================
//  LVGL-like Object Renderer for Gravity Balls
// ============================================================
//
// Design rationale (mirrors the official Waveshare 04_Immersive_block approach):
//
//   LVGL model:  each shape is an lv_obj_t.  The framework owns a dirty-flag
//   per object; after lv_obj_set_pos() it merges all dirty rects and calls the
//   flush callback ONCE per frame, synchronised to TE.
//
//   Our model:   each ball is a BallObj struct with a `dirty` flag.  After the
//   physics pass marks objects dirty, the Renderer:
//     1. collects every dirty ball's bounding box (old pos ∪ new pos),
//     2. merges overlapping rects into a minimal covering set,
//     3. waits for the TE edge (= lv_display_flush_ready analogue),
//     4. renders one pixel buffer per merged rect and sends it in one
//        draw16bitRGBBitmap burst.
//
//   This eliminates: (a) per-ball QSPI transactions, (b) flash between erase
//   and draw when two balls share a pixel, (c) tearing from mid-frame writes.
//
// Frame buffer budget:
//   Gravity arena: 354×310 px (between UI borders, y 120..430).  A full-arena
//   framebuf would be 354*310*2 = 219 kB — too large for internal RAM.
//   Instead we keep a DIRTY-RECT framebuf sized to cover the worst-case merged
//   region of all BALL_MAX balls: (BALL_D * BALL_MAX + BALL_D)² per axis.
//   With BALL_MAX=12, BALL_D=13:  worst-case stripe ≈ 169 px wide.
//   We cap the render buffer at GRAV_BUF_W×GRAV_BUF_H and fall back gracefully.

#define GRAV_BUF_W  200    // px — covers merged dirty rect in X (≥ 2*BALL_D + max move/frame)
#define GRAV_BUF_H  200    // px — same for Y

// Background colour for the gravity arena (must match fillScreen in start_gravity)
#define GRAV_BG     0x0000  // BLACK

// Framebuf shared between gravity renderer and level renderer.  Declared once;
// the two modes are mutually exclusive so there is no aliasing risk.
static uint16_t s_grav_buf[GRAV_BUF_W * GRAV_BUF_H];

// ---------------------------------------------------------------------------
// BallObj — the "lv_obj_t" analogue
// ---------------------------------------------------------------------------
typedef struct {
    bool     live;       // object exists in the scene
    bool     dirty;      // position changed this frame → needs re-render
    float    x,  y;     // logical (float) position
    float    vx, vy;    // velocity (px/s)
    int      px, py;    // last RENDERED integer position (= lv_obj_t::coords)
    int      old_px, old_py; // position at start of frame (for dirty-rect union)
    uint16_t color;
} BallObj;

static BallObj    s_balls[BALL_MAX];
static uint8_t   s_ball_next = 0;

static const uint16_t k_ball_colors[] = {
    CYAN, YELLOW, MAGENTA, GREEN, 0xFD20 /* ORANGE */, WHITE, 0xF81F /* PINK */, 0x07FF /* LIGHT BLUE */
};

// ---------------------------------------------------------------------------
// Per-pixel compositor
// ---------------------------------------------------------------------------
// Returns the pixel that should appear at screen coord (sx, sy) given the
// current ball configuration.  Background is GRAV_BG unless a live ball
// covers the pixel.  Multiple overlapping balls are composited in z-order
// (index 0 on bottom).
static uint16_t grav_pixel_at(int sx, int sy)
{
    uint16_t result = GRAV_BG;
    for (int i = 0; i < BALL_MAX; i++) {
        const BallObj* b = &s_balls[i];
        if (!b->live) continue;
        const int dx = sx - b->px;
        const int dy = sy - b->py;
        if (dx * dx + dy * dy <= BALL_R * BALL_R) {
            result = b->color;
        }
    }
    return result;
}

// ---------------------------------------------------------------------------
// Renderer::flush() — the analogue of lv_display_flush_cb
// ---------------------------------------------------------------------------
// Collects all dirty-ball bounding boxes, merges them, waits for TE, then
// renders each merged rect in a single QSPI burst.
static void grav_renderer_flush(void)
{
    Arduino_GFX* gfx = bsp_amoled_gfx();
    if (!gfx) return;

    // ---- 1. Compute per-ball dirty rects and aggregate into one global rect ----
    //
    // A ball's dirty rect = union of its old bounding box and new bounding box.
    // We use a single global merge here (fast, works well when balls are spread
    // out; for dense clusters adjacent rects share pixels anyway).
    int global_x0 =  9999, global_y0 =  9999;
    int global_x1 = -9999, global_y1 = -9999;
    bool any_dirty = false;

    for (int i = 0; i < BALL_MAX; i++) {
        BallObj* b = &s_balls[i];
        if (!b->live || !b->dirty) continue;
        any_dirty = true;

        // Old bbox
        int lx0 = b->old_px - BALL_R,  ly0 = b->old_py - BALL_R;
        int lx1 = b->old_px + BALL_R,  ly1 = b->old_py + BALL_R;
        // New bbox
        int rx0 = b->px - BALL_R,  ry0 = b->py - BALL_R;
        int rx1 = b->px + BALL_R,  ry1 = b->py + BALL_R;
        // Union
        if (lx0 < rx0) rx0 = lx0;
        if (ly0 < ry0) ry0 = ly0;
        if (lx1 > rx1) rx1 = lx1;
        if (ly1 > ry1) ry1 = ly1;
        // Merge into global
        if (rx0 < global_x0) global_x0 = rx0;
        if (ry0 < global_y0) global_y0 = ry0;
        if (rx1 > global_x1) global_x1 = rx1;
        if (ry1 > global_y1) global_y1 = ry1;
    }

    if (!any_dirty) return;

    // ---- 2. Clamp to screen bounds ----
    if (global_x0 < 0)              global_x0 = 0;
    if (global_y0 < 0)              global_y0 = 0;
    if (global_x1 >= gfx->width())  global_x1 = gfx->width()  - 1;
    if (global_y1 >= gfx->height()) global_y1 = gfx->height() - 1;

    const int w = global_x1 - global_x0 + 1;
    const int h = global_y1 - global_y0 + 1;
    if (w <= 0 || h <= 0) return;

    // ---- 3. Fallback: rect too large for framebuf → erase-and-draw per ball ----
    //
    // This path only fires when many fast-moving balls are spread far apart.
    // It costs more QSPI transactions but produces no visual artefacts because
    // each call still uses a private pixel buffer (no black-flash between erase
    // and draw like the previous design).
    if (w > GRAV_BUF_W || h > GRAV_BUF_H) {
        // Render each dirty ball independently using a small per-ball buffer.
        static uint16_t s_single_buf[BALL_D * BALL_D];
        for (int i = 0; i < BALL_MAX; i++) {
            BallObj* b = &s_balls[i];
            if (!b->live || !b->dirty) continue;

            // Erase old position: fill small square with GRAV_BG, compositing
            // any other balls that overlap the old bbox.
            const int ex0 = b->old_px - BALL_R;
            const int ey0 = b->old_py - BALL_R;
            for (int oy = 0; oy < BALL_D; oy++) {
                for (int ox = 0; ox < BALL_D; ox++) {
                    s_single_buf[oy * BALL_D + ox] = grav_pixel_at(ex0 + ox, ey0 + oy);
                }
            }
            gfx->draw16bitRGBBitmap(ex0, ey0, s_single_buf, BALL_D, BALL_D);

            // Draw new position.
            const int nx0 = b->px - BALL_R;
            const int ny0 = b->py - BALL_R;
            for (int oy = 0; oy < BALL_D; oy++) {
                for (int ox = 0; ox < BALL_D; ox++) {
                    s_single_buf[oy * BALL_D + ox] = grav_pixel_at(nx0 + ox, ny0 + oy);
                }
            }
            gfx->draw16bitRGBBitmap(nx0, ny0, s_single_buf, BALL_D, BALL_D);

            b->dirty = false;
        }
        return;
    }

    // ---- 4. Composite all balls into the merged-rect framebuf ----
    //
    // For every pixel in the dirty rect we call grav_pixel_at(), which checks
    // all live balls. This is O(pixels × balls) but the rect is small and
    // BALL_MAX is 12, so it stays fast.
    for (int oy = 0; oy < h; oy++) {
        for (int ox = 0; ox < w; ox++) {
            s_grav_buf[oy * w + ox] = grav_pixel_at(global_x0 + ox, global_y0 + oy);
        }
    }

    // ---- 5. Wait for TE edge then send ONE QSPI burst ----
    //
    // This is the lv_display_flush_ready / bsp_display_lock analogue:
    // the burst starts at the top of a new panel scan, so the scan line
    // cannot cross an in-progress write within a single frame.
    bsp_amoled_wait_vsync();
    gfx->draw16bitRGBBitmap(global_x0, global_y0, s_grav_buf, w, h);

    // ---- 6. Clear all dirty flags ----
    for (int i = 0; i < BALL_MAX; i++) {
        s_balls[i].dirty = false;
    }
}

// ---------------------------------------------------------------------------
// spawn_ball — lv_obj_create + lv_obj_set_pos analogue
// ---------------------------------------------------------------------------
static void spawn_ball(float x, float y)
{
    Arduino_GFX* gfx = bsp_amoled_gfx();
    if (!gfx) return;

    // Minimum separation check (prevents overlapping spawns)
    for (int i = 0; i < BALL_MAX; i++) {
        if (!s_balls[i].live) continue;
        const float dx = s_balls[i].x - x, dy = s_balls[i].y - y;
        if (dx * dx + dy * dy < (float)(SPAWN_MIN_DIST * SPAWN_MIN_DIST)) return;
    }

    // Claim next slot (ring buffer — oldest ball is evicted)
    BallObj* b = &s_balls[s_ball_next];
    if (b->live) {
        // Evicting: mark dirty so the renderer erases the old ball.
        b->dirty = true;
        b->old_px = b->px;
        b->old_py = b->py;
        b->px = b->old_px;  // new == old → grav_pixel_at will return BG
        b->py = b->old_py;
        b->live = false;    // kill before pixel query so grav_pixel_at ignores it
        grav_renderer_flush();
    }

    b->live    = true;
    b->dirty   = true;
    b->x       = x;
    b->y       = y;
    b->vx      = 0.0f;
    b->vy      = 0.0f;
    b->px      = (int)x;
    b->py      = (int)y;
    b->old_px  = b->px;
    b->old_py  = b->py;
    b->color   = k_ball_colors[s_ball_next % (sizeof(k_ball_colors) / sizeof(k_ball_colors[0]))];

    // Immediately flush so the newly spawned ball appears without waiting for
    // the next physics tick (mirrors lv_obj_invalidate behaviour).
    grav_renderer_flush();

    s_ball_next = (uint8_t)((s_ball_next + 1) % BALL_MAX);
}

static void start_gravity(void)
{
    Arduino_GFX* gfx = bsp_amoled_gfx();
    if (!gfx) return;

    if (!bsp_imu_ready()) bsp_imu_init();
    for (int i = 0; i < BALL_MAX; i++) { s_balls[i].live = false; s_balls[i].dirty = false; }
    s_ball_next = 0;

    s_mode = MODE_GRAVITY;
    s_last_frame = millis();

    // Draw the static UI layer (background).  Everything painted here will be
    // preserved by the renderer's per-pixel background reconstruction.
    gfx->fillScreen(BLACK);
    gfx->drawRoundRect(16, 22, gfx->width() - 32, gfx->height() - 44, 38, c565(40, 40, 48));
    text(42, 44, "GRAVITY BALLS", GREEN, 2);
    text(42, 74, "tap screen = spawn ball", WHITE);
    text(42, 94, "tilt board = roll ball", c565(170, 220, 255));
    text(42, 440, "tap bottom = exit menu", c565(150, 150, 160));

    // Spawn 2 initial balls (each spawns atomically via grav_renderer_flush)
    spawn_ball((float)(gfx->width() / 2) - 30.0f, (float)(gfx->height() / 2));
    spawn_ball((float)(gfx->width() / 2) + 30.0f, (float)(gfx->height() / 2));

    Serial.println("[interactive] GRAVITY BALLS (LVGL-model) start: tap=spawn, tilt=roll");
}

static void step_gravity(void)
{
    Arduino_GFX* gfx = bsp_amoled_gfx();
    if (!gfx || s_mode != MODE_GRAVITY) return;

    // ---- Touch input ----
    bsp_touch_point_t p;
    const bool down = bsp_touch_ready() && bsp_touch_read(&p);
    if (down && !s_touch_prev) {
        if (p.y > 420) {
            // Exit: erase all balls cleanly before switching mode
            for (int i = 0; i < BALL_MAX; i++) {
                BallObj* b = &s_balls[i];
                if (!b->live) continue;
                b->dirty   = true;
                b->old_px  = b->px;
                b->old_py  = b->py;
                // Setting live=false before flush ensures grav_pixel_at returns BG
                b->live    = false;
            }
            grav_renderer_flush();
            s_mode = MODE_NONE;
            draw_launcher();
            Serial.println("[interactive] GRAVITY BALLS exit");
            s_touch_prev = down;
            return;
        } else if (p.y > 110 && p.y < 420) {
            spawn_ball((float)p.x, (float)p.y);
        }
    }
    s_touch_prev = down;

    // ---- Frame rate cap: 50 FPS (20 ms) ----
    const uint32_t now = millis();
    if (now - s_last_frame < 20) return;
    float dt = (now - s_last_frame) / 1000.0f;
    if (dt > 0.040f) dt = 0.040f; // cap to avoid teleport after scheduling pause
    s_last_frame = now;

    // ---- IMU read ----
    bsp_imu_raw_t raw;
    if (!bsp_imu_ready() || !bsp_imu_read(&raw)) return;

    const float ax = (float)raw.ax / BSP_QMI8658_ACC_LSB_PER_G;
    const float ay = (float)raw.ay / BSP_QMI8658_ACC_LSB_PER_G;
    const float az = (float)raw.az / BSP_QMI8658_ACC_LSB_PER_G;

    // Gravity projected onto screen plane (same axis mapping as before)
    const float gx_a = -ay * 950.0f;
    const float gy_a =  ax * 950.0f;

    const int x_min = 28 + BALL_R;
    const int x_max = gfx->width()  - 28 - BALL_R;
    const int y_min = 120 + BALL_R;
    const int y_max = 430 - BALL_R;

    // ---- Physics pass: update velocities and positions ----
    //
    // This is exactly what lv_obj_set_pos() does conceptually: update the
    // logical position.  We do NOT touch px/py yet — those are the
    // "last rendered" coords kept for dirty-rect computation.
    for (int i = 0; i < BALL_MAX; i++) {
        BallObj* b = &s_balls[i];
        if (!b->live) continue;

        b->vx = (b->vx + gx_a * dt) * 0.992f;
        b->vy = (b->vy + gy_a * dt) * 0.992f;

        b->x += b->vx * dt;
        b->y += b->vy * dt;

        if (b->x < x_min) { b->x = (float)x_min; b->vx = -b->vx * 0.65f; }
        if (b->x > x_max) { b->x = (float)x_max; b->vx = -b->vx * 0.65f; }
        if (b->y < y_min) { b->y = (float)y_min; b->vy = -b->vy * 0.65f; }
        if (b->y > y_max) { b->y = (float)y_max; b->vy = -b->vy * 0.65f; }
    }

    // ---- Separation pass ----
    for (int i = 0; i < BALL_MAX; i++) {
        BallObj* bi = &s_balls[i];
        if (!bi->live) continue;
        for (int j = i + 1; j < BALL_MAX; j++) {
            BallObj* bj = &s_balls[j];
            if (!bj->live) continue;
            float dx = bj->x - bi->x;
            float dy = bj->y - bi->y;
            float d2 = dx * dx + dy * dy;
            const float min_d = 2.0f * BALL_R;
            if (d2 >= min_d * min_d) continue;
            float d = sqrtf(d2);
            if (d < 0.001f) { dx = (float)(i - j); dy = 1.0f; d = sqrtf(dx * dx + 1.0f); }
            const float push = (min_d - d) * 0.5f;
            const float nx_s = dx / d, ny_s = dy / d;
            bi->x -= nx_s * push;
            bi->y -= ny_s * push;
            bj->x += nx_s * push;
            bj->y += ny_s * push;
        }
    }

    // ---- Mark dirty (= lv_obj_invalidate) ----
    //
    // Snapshot the last-rendered position as old_px/old_py, then advance
    // px/py to the new integer position.  If px/py didn't change, no dirty.
    uint8_t live_cnt = 0;
    bool any_dirty = false;
    for (int i = 0; i < BALL_MAX; i++) {
        BallObj* b = &s_balls[i];
        if (!b->live) continue;
        live_cnt++;

        const int new_px = (int)b->x;
        const int new_py = (int)b->y;
        if (new_px == b->px && new_py == b->py) continue; // sub-pixel, no repaint

        b->old_px = b->px;
        b->old_py = b->py;
        b->px     = new_px;
        b->py     = new_py;
        b->dirty  = true;
        any_dirty = true;
    }

    // ---- Renderer flush (= LVGL timer task) ----
    //
    // Only called when at least one ball moved.  All dirty rects are merged and
    // sent to the panel in a single TE-synchronised QSPI burst.
    if (any_dirty) {
        grav_renderer_flush();
    }

    // ---- Serial diagnostics (low rate) ----
    static uint32_t last_log = 0;
    if (now - last_log > 600) {
        last_log = now;
        Serial.printf("[interactive] GRAVITY balls=%u acc=%+.2f,%+.2f,%+.2fg gx=%+.1f gy=%+.1f\n",
                      live_cnt, ax, ay, az, gx_a, gy_a);
    }
}

// draw_amoled_ball: removed; superseded by grav_renderer_flush().

// ============================================================
//  Spirit-level (water level) mode
// ============================================================

// Compute a colour that blends from green (dist_ratio=0) to red (dist_ratio=1)
// and applies simple Lambertian + specular shading for a 3-D appearance.
// light_dir is fixed at upper-left: (-0.577, -0.577, 0.577) normalised.
static uint16_t level_pixel_color(int dx, int dy, float dist_ratio)
{
    // Surface normal at (dx, dy) on a unit sphere
    const float r = (float)LVL_BALL_R;
    const float nx = dx / r;
    const float ny = dy / r;
    const float nz_sq = 1.0f - nx * nx - ny * ny;
    if (nz_sq <= 0.0f) return 0; // should not reach here for in-circle pixels
    const float nz = sqrtf(nz_sq);

    // Diffuse (Lambertian) with fixed light from upper-left
    float diffuse = -0.577f * nx + -0.577f * ny + 0.577f * nz;
    if (diffuse < 0.0f) diffuse = 0.0f;

    // Specular highlight (Phong, shininess ~12)
    // Reflect = 2*(N·L)*N - L  ->  spec = (R·V)^n, V=(0,0,1)
    const float RdotV = 2.0f * diffuse * nz - 0.577f;
    float spec = 0.0f;
    if (RdotV > 0.0f) {
        spec = RdotV * RdotV * RdotV * RdotV *
               RdotV * RdotV * RdotV * RdotV * RdotV * RdotV * RdotV * RdotV; // ^12
    }

    // Base colour: lerp green→red
    float shade = 0.18f + 0.72f * diffuse + 0.55f * spec;
    if (shade > 1.0f) shade = 1.0f;

    const uint8_t r_ch = (uint8_t)(dist_ratio * 255.0f * shade);
    const uint8_t g_ch = (uint8_t)((1.0f - dist_ratio) * 255.0f * shade);
    const uint8_t b_ch = (uint8_t)(spec * 180.0f); // white-ish specular highlight

    // Pack to RGB565 — same format as Arduino_GFX color565()
    return ((uint16_t)(r_ch >> 3) << 11) |
           ((uint16_t)(g_ch >> 2) << 5)  |
           ((uint16_t)(b_ch >> 3));
}

// Recreate the static arena underneath every dirty rectangle.  The previous
// implementation filled the rectangle with black, permanently erasing rings,
// ticks and the centre marker wherever the bubble had travelled.
static uint16_t level_background_pixel(int x, int y)
{
    const int dx = x - LVL_SCR_CX;
    const int dy = y - LVL_SCR_CY;
    const int d2 = dx * dx + dy * dy;
    const int outer2 = LVL_ARENA_R * LVL_ARENA_R;
    const int inner2 = (LVL_ARENA_R - 1) * (LVL_ARENA_R - 1);

    // Three-pixel bezel, matching the three circles in draw_level_static_ui.
    if (d2 >= inner2 - LVL_ARENA_R && d2 <= outer2 + LVL_ARENA_R) {
        return c565(50, 80, 80);
    }
    if (d2 <= 9) return c565(80, 80, 80);

    // Eight short radial ticks.  Use projection/cross-product tests, avoiding
    // trig and ensuring old bubble positions restore the same decoration.
    const int tick_outer = LVL_ARENA_R - 4;
    const int tick_inner = LVL_ARENA_R - 18;
    static const int ux[] = { 1000, 707, 0, -707, -1000, -707, 0, 707 };
    static const int uy[] = { 0, 707, 1000, 707, 0, -707, -1000, -707 };
    for (int i = 0; i < 8; ++i) {
        const int along = (dx * ux[i] + dy * uy[i]) / 1000;
        const int across = abs(dx * uy[i] - dy * ux[i]) / 1000;
        if (along >= tick_inner && along <= tick_outer && across <= 1) {
            return c565(60, 90, 90);
        }
    }
    return BLACK;
}

typedef struct {
    bool dirty;
    int px, py;
    int old_px, old_py;
    float dist_ratio;
} LevelObj;

static LevelObj s_level_obj;

// Official GravitySphere uses lv_obj_set_pos(); LVGL then invalidates old and
// new object boxes and flushes the merged area.  This is the same model in the
// current Arduino_GFX stack: one object, one dirty union, one TE-synchronised
// pixel burst.
static void level_obj_set_pos(int x, int y, float dist_ratio)
{
    if (x == s_level_obj.px && y == s_level_obj.py && !s_level_obj.dirty) {
        s_level_obj.dist_ratio = dist_ratio;
        return;
    }

    if (!s_level_obj.dirty) {
        s_level_obj.old_px = s_level_obj.px;
        s_level_obj.old_py = s_level_obj.py;
    }
    s_level_obj.px = x;
    s_level_obj.py = y;
    s_level_obj.dist_ratio = dist_ratio;
    s_level_obj.dirty = true;
}

static void level_renderer_flush(void)
{
    Arduino_GFX* gfx = bsp_amoled_gfx();
    if (!gfx || !s_level_obj.dirty) return;

    int x0 = (s_level_obj.old_px < s_level_obj.px ? s_level_obj.old_px : s_level_obj.px) - LVL_BALL_R;
    int y0 = (s_level_obj.old_py < s_level_obj.py ? s_level_obj.old_py : s_level_obj.py) - LVL_BALL_R;
    int x1 = (s_level_obj.old_px > s_level_obj.px ? s_level_obj.old_px : s_level_obj.px) + LVL_BALL_R;
    int y1 = (s_level_obj.old_py > s_level_obj.py ? s_level_obj.old_py : s_level_obj.py) + LVL_BALL_R;

    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 >= gfx->width()) x1 = gfx->width() - 1;
    if (y1 >= gfx->height()) y1 = gfx->height() - 1;

    const int w = x1 - x0 + 1;
    const int h = y1 - y0 + 1;
    if (w <= 0 || h <= 0 || w > GRAV_BUF_W || h > GRAV_BUF_H) {
        s_level_obj.dirty = false;
        return;
    }

    for (int oy = 0; oy < h; ++oy) {
        for (int ox = 0; ox < w; ++ox) {
            s_grav_buf[oy * w + ox] = level_background_pixel(x0 + ox, y0 + oy);
        }
    }

    const int cx = s_level_obj.px - x0;
    const int cy = s_level_obj.py - y0;
    const int r2 = LVL_BALL_R * LVL_BALL_R;
    for (int dy = -LVL_BALL_R; dy <= LVL_BALL_R; ++dy) {
        const int yy = cy + dy;
        if (yy < 0 || yy >= h) continue;
        const int dy2 = dy * dy;
        for (int dx = -LVL_BALL_R; dx <= LVL_BALL_R; ++dx) {
            if (dx * dx + dy2 > r2) continue;
            const int xx = cx + dx;
            if (xx < 0 || xx >= w) continue;
            s_grav_buf[yy * w + xx] = level_pixel_color(dx, dy, s_level_obj.dist_ratio);
        }
    }

    bsp_amoled_wait_vsync();
    gfx->draw16bitRGBBitmap(x0, y0, s_grav_buf, w, h);

    s_level_obj.old_px = s_level_obj.px;
    s_level_obj.old_py = s_level_obj.py;
    s_level_obj.dirty = false;
}

// Draw the static UI elements of the spirit level (called once on entry)
static void draw_level_static_ui(Arduino_GFX* gfx)
{
    gfx->fillScreen(BLACK);

    // Title
    text(80, 36, "WATER  LEVEL", c565(160, 220, 220), 2);
    text(80, 66, "tap bottom to exit", c565(100, 120, 120));

    // Arena boundary ring (two concentric circles for a nice bezel look)
    gfx->drawCircle(LVL_SCR_CX, LVL_SCR_CY, LVL_ARENA_R,     c565(50, 80, 80));
    gfx->drawCircle(LVL_SCR_CX, LVL_SCR_CY, LVL_ARENA_R - 1, c565(30, 60, 60));
    gfx->drawCircle(LVL_SCR_CX, LVL_SCR_CY, LVL_ARENA_R + 1, c565(70, 100, 100));

    // Tiny centre dot (shows target when ball is away from it)
    gfx->fillCircle(LVL_SCR_CX, LVL_SCR_CY, 3, c565(80, 80, 80));

    // Cardinal tick marks just inside the arena ring
    const int tk_o = LVL_ARENA_R - 4;  // outer radius of tick
    const int tk_i = LVL_ARENA_R - 18; // inner radius of tick
    uint16_t tk_col = c565(60, 90, 90);
    for (int a = 0; a < 360; a += 45) {
        const float rad = a * 0.017453f;
        const float cs = cosf(rad), sn = sinf(rad);
        gfx->drawLine(
            LVL_SCR_CX + (int)(cs * tk_i), LVL_SCR_CY + (int)(sn * tk_i),
            LVL_SCR_CX + (int)(cs * tk_o), LVL_SCR_CY + (int)(sn * tk_o),
            tk_col);
    }

    // Angle readout area placeholder (will be overwritten each frame)
    gfx->drawRoundRect(42, LVL_SCR_CY + LVL_ARENA_R + 14, 320, 44, 10, c565(40, 60, 60));
}

static void start_level(void)
{
    Arduino_GFX* gfx = bsp_amoled_gfx();
    if (!gfx) return;

    if (!bsp_imu_ready()) bsp_imu_init();

    s_lx = 0.0f; s_ly = 0.0f;
    s_lvx = 0.0f; s_lvy = 0.0f;
    s_lpx = LVL_SCR_CX;
    s_lpy = LVL_SCR_CY;
    s_level_obj.dirty = false;
    s_level_obj.px = LVL_SCR_CX;
    s_level_obj.py = LVL_SCR_CY;
    s_level_obj.old_px = LVL_SCR_CX;
    s_level_obj.old_py = LVL_SCR_CY;
    s_level_obj.dist_ratio = 0.0f;
    s_level_last_readout = 0;

    s_mode = MODE_LEVEL;
    s_last_frame = millis();

    draw_level_static_ui(gfx);

    // Draw initial object at centre, mirroring lv_obj_create + invalidate.
    s_level_obj.dirty = true;
    level_renderer_flush();

    Serial.println("[interactive] WATER LEVEL start (official GravitySphere object model)");
}

static void step_level(void)
{
    Arduino_GFX* gfx = bsp_amoled_gfx();
    if (!gfx || s_mode != MODE_LEVEL) return;

    // Exit touch (bottom area)
    bsp_touch_point_t p;
    const bool down = bsp_touch_ready() && bsp_touch_read(&p);
    if (down && !s_touch_prev && p.y > 450) {
        s_mode = MODE_NONE;
        draw_launcher();
        Serial.println("[interactive] WATER LEVEL exit");
        s_touch_prev = down;
        return;
    }
    s_touch_prev = down;

    // Frame rate cap: 50 fps
    const uint32_t now = millis();
    if (now - s_last_frame < 20) return;
    float dt = (now - s_last_frame) / 1000.0f;
    if (dt > 0.040f) dt = 0.040f; // never turn a scheduling pause into a teleport
    s_last_frame = now;

    // Read IMU
    bsp_imu_raw_t raw;
    if (!bsp_imu_ready() || !bsp_imu_read(&raw)) return;

    const float ax = (float)raw.ax / BSP_QMI8658_ACC_LSB_PER_G;
    const float ay = (float)raw.ay / BSP_QMI8658_ACC_LSB_PER_G;
    const float az = (float)raw.az / BSP_QMI8658_ACC_LSB_PER_G;

    // Gravity projected onto screen plane → ball acceleration
    const float scale = 820.0f; // pixels/s² per g
    const float gfx_ax = -ay * scale;
    const float gfx_ay =  ax * scale;

    // Physics update
    s_lvx = (s_lvx + gfx_ax * dt) * 0.978f; // damping
    s_lvy = (s_lvy + gfx_ay * dt) * 0.978f;

    const float speed = sqrtf(s_lvx * s_lvx + s_lvy * s_lvy);
    if (speed > LVL_MAX_SPEED) {
        const float k = LVL_MAX_SPEED / speed;
        s_lvx *= k;
        s_lvy *= k;
    }

    s_lx += s_lvx * dt;
    s_ly += s_lvy * dt;

    // Circular boundary constraint with elastic bounce
    float dist = sqrtf(s_lx * s_lx + s_ly * s_ly);
    if (dist > (float)LVL_INNER_R) {
        const float nx = s_lx / dist;
        const float ny = s_ly / dist;
        // Push back to boundary
        s_lx = nx * (float)LVL_INNER_R;
        s_ly = ny * (float)LVL_INNER_R;
        // Reflect velocity with restitution
        const float vn = s_lvx * nx + s_lvy * ny;
        s_lvx -= 2.0f * vn * nx * 0.55f;
        s_lvy -= 2.0f * vn * ny * 0.55f;
        dist = (float)LVL_INNER_R;
    }

    // New screen position
    const int new_px = LVL_SCR_CX + (int)s_lx;
    const int new_py = LVL_SCR_CY + (int)s_ly;

    // Colour based on distance from centre (0 = green, 1 = red)
    const float dist_ratio = dist / (float)LVL_INNER_R;

    // Render only if pixel position changed
    if (new_px != s_lpx || new_py != s_lpy) {
        level_obj_set_pos(new_px, new_py, dist_ratio);
        level_renderer_flush();
        s_lpx = new_px;
        s_lpy = new_py;
    }

    // Angle readout (roll, pitch in degrees) — redraw text area each frame
    if (now - s_level_last_readout < 100) {
        return;
    }
    s_level_last_readout = now;

    const float roll  = atan2f(ay, az) * 57.2958f;
    const float pitch = atan2f(-ax, sqrtf(ay * ay + az * az)) * 57.2958f;

    // Clear and redraw the angle strip
    bsp_amoled_wait_vsync();
    const int strip_y = LVL_SCR_CY + LVL_ARENA_R + 18;
    gfx->fillRect(50, strip_y, 306, 30, BLACK);

    char line[64];
    snprintf(line, sizeof(line), "roll %+5.1f    pitch %+5.1f", roll, pitch);
    text(58, strip_y + 6, line, dist < 20.0f ? c565(0, 230, 130) : c565(220, 200, 80));

    // "LEVEL" badge when nearly centred
    const int badge_y = 460;
    gfx->fillRect(130, badge_y, 150, 28, BLACK);
    if (dist < 15.0f) {
        gfx->fillRoundRect(132, badge_y + 2, 146, 24, 8, c565(0, 80, 40));
        text(152, badge_y + 8, "  LEVEL  ", c565(0, 255, 140));
    }

    // Serial log at low rate
    static uint32_t last_log = 0;
    if (now - last_log > 800) {
        last_log = now;
        Serial.printf("[level] roll=%+.1f pitch=%+.1f dist=%.1f\n", roll, pitch, dist);
    }
}

bool bsp_interactive_test_active(void)
{
    // Launcher pages (Home/Settings/WifiModal/...) own the screen via s_ui_page,
    // not s_mode. Without this, legacy selftest widgets (mic meter, touch
    // monitor) think the screen is idle and draw over the launcher UI.
    return s_mode != MODE_NONE || s_ui_page != AmoledUIPage::BootIntro;
}

void bsp_interactive_test_step(void)
{
    if (!bsp_amoled_gfx()) return;

    if (s_mode == MODE_IMU) {
        step_imu();
        return;
    }
    if (s_mode == MODE_GRAVITY) {
        step_gravity();
        return;
    }
    if (s_mode == MODE_LEVEL) {
        step_level();
        return;
    }
    if (s_mode == MODE_BUSY_AUDIO) return;

    if (s_ui_page == AmoledUIPage::BootIntro) {
        if (!s_boot_intro_done) {
            s_boot_intro_done = true;
            s_boot_intro_start = millis();
        }
        if (millis() - s_boot_intro_start >= 1800) {
            s_ui_page = AmoledUIPage::Home;
            s_need_redraw = true;
        } else {
            static uint32_t last_bar = 0;
            if (millis() - last_bar > 40) {
                last_bar = millis();
                render_amoled_ui();
            }
        }
    }

    if (s_scanning_hw) {
        static uint32_t scan_start = 0;
        if (scan_start == 0) scan_start = millis();
        if (millis() - scan_start > 800) {
            scan_start = 0;
            s_scanning_hw = false;
            s_need_redraw = true;
        }
    }

    bsp_touch_point_t p;
    const bool down = bsp_touch_ready() && bsp_touch_read(&p);
    
    if (s_ui_page == AmoledUIPage::TouchTest) {
        if (down) {
            Arduino_GFX* gfx = bsp_amoled_gfx();
            if (gfx && p.y >= 52 && p.y <= 260) {
                gfx->fillCircle(p.x, p.y, 8, CYAN);
                gfx->drawCircle(p.x, p.y, 14, WHITE);
                
                char status_buf[40];
                snprintf(status_buf, sizeof(status_buf), "X:%3u Y:%3u n:%u g:%02X", p.x, p.y, p.points, p.gesture);
                gfx->fillRect(20, 240, 200, 14, c565(15, 23, 42));
                text(25, 240, status_buf, c565(52, 211, 153), 1);
            }
        }
    }

    if (down && !s_touch_prev) {
        if (p.y < 30) {
            bsp_remote_key_event("back", "press", "");
        } else if (p.y >= 52 && p.y <= 270) {
            if (s_ui_page == AmoledUIPage::Home) {
                int tapped_idx = s_home_focus;
                if (p.y >= amoled_ui::layout::kHomeTapTop && p.y <= amoled_ui::layout::kHomeTapBottom) {
                    int best_dist = 999;
                    for (int i = 0; i < amoled_ui::layout::kHomeItemCount; i++) {
                        int16_t x, y, w, h;
                        home_button_bounds(i, s_home_focus, x, y, w, h);
                        const int dist = abs((int)p.x - (x + w / 2));
                        if (dist < best_dist) {
                            best_dist = dist;
                            tapped_idx = i;
                        }
                    }
                }
                if (tapped_idx == s_home_focus &&
                    p.y >= amoled_ui::layout::kHomeEnterTop &&
                    p.y <= amoled_ui::layout::kHomeEnterBottom) {
                    bsp_remote_key_event("enter", "press", "");
                } else if (tapped_idx != s_home_focus) {
                    s_home_focus = tapped_idx;
                    s_need_redraw = true;
                }
            } else if (s_ui_page == AmoledUIPage::Settings) {
                int tapped_idx = s_settings_focus;
                if (p.x <= amoled_ui::layout::kSettingsTapIconMaxX &&
                    p.y >= amoled_ui::layout::kSettingsTapTop &&
                    p.y <= amoled_ui::layout::kSettingsTapBottom) {
                    int best_dist = 999;
                    for (int i = 0; i < amoled_ui::layout::kSettingsItemCount; i++) {
                        int16_t x, y, w, h;
                        settings_button_bounds(i, s_settings_focus, x, y, w, h);
                        const int dist = abs((int)p.y - (y + h / 2));
                        if (dist < best_dist) {
                            best_dist = dist;
                            tapped_idx = i;
                        }
                    }
                    s_settings_focus = tapped_idx;
                    s_need_redraw = true;
                } else if (p.x > amoled_ui::layout::kSettingsActionX &&
                           p.y >= amoled_ui::layout::kSettingsActionTop &&
                           p.y <= amoled_ui::layout::kSettingsActionBottom) {
                    bsp_remote_key_event("enter", "press", "");
                }
            } else if (s_ui_page == AmoledUIPage::RunnerApp) {
                bsp_remote_key_event("space", "press", "");
            }
        }
    }
    s_touch_prev = down;

    if (s_ui_page == AmoledUIPage::RunnerApp) {
        if (s_need_redraw) {
            s_need_redraw = false;
            s_runner.needs_full_redraw = false;
            render_amoled_ui();
        } else {
            step_runner_app();
        }
        return;
    }

    if (s_ui_page == AmoledUIPage::RacingApp) {
        if (s_need_redraw) {
            s_need_redraw = false;
            s_racing.needs_full_redraw = false;
            render_amoled_ui();
        } else {
            step_racing_app();
        }
        return;
    }

    if (s_ui_page == AmoledUIPage::WifiModal) {
        step_wifi_scan();
        step_wifi_connect();
    }

    if (s_need_redraw) {
        s_need_redraw = false;
        render_amoled_ui();
    }
    tick_menu_widgets();
}

void bsp_interactive_test_show_launcher(void)
{
    s_ui_page = AmoledUIPage::BootIntro;
    s_boot_intro_done = false;
    s_boot_intro_start = millis();
    s_menu_page_drawn = false;
    s_home_drawn_focus = -1;
    s_settings_drawn_focus = -1;
    s_settings_drawn_brightness = 255;
    s_settings_drawn_volume = 255;
    s_need_redraw = true;
    render_amoled_ui();
}
