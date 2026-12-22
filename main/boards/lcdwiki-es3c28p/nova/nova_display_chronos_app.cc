#include "nova_display_internal.h"
#include "faces_bridge.h"

#include <esp_chip_info.h>
#include <esp_flash.h>
#include <esp_psram.h>

// ==========================================================================
// Chronos app inside Nova, following the official Chronos LVGL structure.
// XiaoZhi/Nova remain intact; this is a self-contained app page.
// ==========================================================================

namespace {
enum ChronosAction {
    CH_CLOCK = 0,
    CH_APPS = 1,
    CH_WEATHER = 2,
    CH_SETTINGS = 3,
    CH_NOTIFICATIONS = 4,
    CH_INFO = 5,
    CH_FACES = 6,
    CH_QR = 7,
    CH_FILES = 8,
    CH_NAVIGATION = 9,
    CH_TOGGLE_24H = 200,
    CH_FACE_CYAN = 300,
    CH_FACE_AMBER = 301,
    CH_FACE_MINT = 302,
    CH_FACE_ANALOG = 303,
    CH_NOVA_PAGE = 1000
};

constexpr int ANALOG_CX = 120;
constexpr int ANALOG_CY = 152;
}  // namespace

static void ChronosRowStyle(lv_obj_t* row, int w, int h) {
    lv_obj_set_size(row, w, h);
    lv_obj_set_style_bg_color(row, C_PANEL, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(row, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_border_color(row, C_BORDER, LV_PART_MAIN);
    lv_obj_set_style_border_width(row, 1, LV_PART_MAIN);
    lv_obj_set_style_border_side(row, LV_BORDER_SIDE_BOTTOM, LV_PART_MAIN);
    lv_obj_set_style_radius(row, 0, LV_PART_MAIN);
    lv_obj_set_style_shadow_width(row, 0, LV_PART_MAIN);
    lv_obj_set_style_pad_all(row, 0, LV_PART_MAIN);
    lv_obj_clear_flag(row, LV_OBJ_FLAG_SCROLLABLE);
}

static void ChronosIcon(lv_obj_t* parent, const lv_image_dsc_t* icon, int x, int y, int target_px) {
    if (!icon) return;
    const lv_image_dsc_t* cached = NovaGetScaledIconDsc(icon, target_px);
    lv_obj_t* img = lv_image_create(parent);
    lv_image_set_src(img, cached);
    if (cached == icon &&
        ((int)icon->header.w != target_px || (int)icon->header.h != target_px)) {
        lv_obj_set_size(img, target_px, target_px);
        lv_image_set_inner_align(img, LV_IMAGE_ALIGN_CONTAIN);
        lv_image_set_antialias(img, false);
    } else {
        lv_image_set_scale(img, LV_SCALE_NONE);
    }
    int ox = x + (target_px - (int)cached->header.w) / 2;
    int oy = y + (target_px - (int)cached->header.h) / 2;
    lv_obj_set_pos(img, (cached != icon) ? ox : x, (cached != icon) ? oy : y);
}

lv_obj_t* NovaDisplay::ChronosRow(lv_obj_t* parent, int y, const lv_image_dsc_t* icon,
                                 const char* name, const char* desc, int action) {
    lv_obj_t* row = lv_btn_create(parent);
    lv_obj_set_pos(row, 20, y);
    ChronosRowStyle(row, 200, 64);
    ChronosIcon(row, icon, 10, 14, 36);
    MakeLabel(row, name, 54, 8, 138, 20, FONT_14, C_TEXT);
    if (desc) MakeLabel(row, desc, 54, 32, 138, 16, FONT_10, C_MUTED);
    lv_obj_set_user_data(row, (void*)(intptr_t)action);
    lv_obj_add_event_cb(row, [](lv_event_t* e) {
        auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(e));
        auto* target = (lv_obj_t*)lv_event_get_target(e);
        if (self && target) self->ChronosHandleAction((int)(intptr_t)lv_obj_get_user_data(target));
    }, LV_EVENT_CLICKED, this);
    return row;
}

lv_obj_t* NovaDisplay::ChronosAppRow(lv_obj_t* parent, int y, const lv_image_dsc_t* icon,
                                    const char* name, int action) {
    lv_obj_t* row = lv_btn_create(parent);
    lv_obj_set_pos(row, 20, y);
    ChronosRowStyle(row, 200, 64);
    lv_obj_t* img = lv_image_create(row);
    lv_image_set_src(img, icon);
    lv_image_set_scale(img, 150);
    lv_obj_align(img, LV_ALIGN_CENTER, -74, 2);
    lv_obj_t* lbl = lv_label_create(row);
    lv_label_set_text(lbl, name);
    lv_obj_set_style_text_font(lbl, &lv_font_montserrat_20, LV_PART_MAIN);
    lv_obj_set_style_text_color(lbl, C_TEXT, LV_PART_MAIN);
    lv_obj_set_width(lbl, 140);
    lv_label_set_long_mode(lbl, LV_LABEL_LONG_CLIP);
    lv_obj_align(lbl, LV_ALIGN_LEFT_MID, 54, 3);
    lv_obj_set_user_data(row, (void*)(intptr_t)action);
    lv_obj_add_event_cb(row, [](lv_event_t* e) {
        auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(e));
        auto* target = (lv_obj_t*)lv_event_get_target(e);
        if (self && target) self->ChronosHandleAction((int)(intptr_t)lv_obj_get_user_data(target));
    }, LV_EVENT_CLICKED, this);
    return row;
}

void NovaDisplay::ChronosHandleAction(int action) {
    switch (action) {
        case CH_TOGGLE_24H: {
            use_24hour_ = !use_24hour_;
            Settings prefs("nova", true);
            prefs.SetInt("24hour", use_24hour_ ? 1 : 0);
            BuildCurrentPage();
            return;
        }
        case CH_FACE_CYAN:
        case CH_FACE_AMBER:
        case CH_FACE_MINT:
        case CH_FACE_ANALOG: {
            int face = (action == CH_FACE_AMBER) ? 2 : (action == CH_FACE_MINT) ? 3 : (action == CH_FACE_ANALOG) ? 1 : 0;
            chronos_face_ = face;
            chronos_accent_ = (face == 2) ? 0xF59E0B : (face == 3) ? 0x22C55E : 0x00E5FF;
            Settings("chronos", true).SetInt("face", chronos_face_);
            Settings("chronos", true).SetInt("accent", (int32_t)chronos_accent_);
            BuildCurrentPage();
            return;
        }
        case CH_NOVA_PAGE + (int)PAGE_APPS: NavigateTo(PAGE_APPS); return;
        case CH_NOVA_PAGE + (int)PAGE_DISPLAY: NavigateTo(PAGE_DISPLAY); return;
        case CH_NOVA_PAGE + (int)PAGE_AUDIO: NavigateTo(PAGE_AUDIO); return;
        case CH_NOVA_PAGE + (int)PAGE_WIFI: NavigateTo(PAGE_WIFI); return;
        default: break;
    }
    ChronosGo(action);
}

void NovaDisplay::ChronosGo(int screen) {
    ChronosTimerStop();
    if (screen == CH_NOTIFICATIONS) { NavigateTo(PAGE_NOTIF); return; }
    if (screen == CH_WEATHER) { NavigateTo(PAGE_WEATHER); return; }
    chronos_screen_ = screen;
    BuildCurrentPage();
}
void NovaDisplay::ChronosBack() {
    ChronosTimerStop();
    if (chronos_screen_ == CH_CLOCK) NavigateTo(PAGE_HOME);
    else ChronosGo(CH_CLOCK);
}
void NovaDisplay::ChronosHome() { ChronosGo(CH_CLOCK); }

void NovaDisplay::ChronosTopBar(lv_obj_t* root, const char* title) {
    lv_obj_t* bar = lv_obj_create(root);
    lv_obj_set_pos(bar, 0, 0);
    lv_obj_set_size(bar, 240, 28);
    lv_obj_set_style_bg_color(bar, C_DARK, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_border_color(bar, C_BORDER, LV_PART_MAIN);
    lv_obj_set_style_border_width(bar, 1, LV_PART_MAIN);
    lv_obj_set_style_border_side(bar, LV_BORDER_SIDE_BOTTOM, LV_PART_MAIN);
    lv_obj_set_style_radius(bar, 0, LV_PART_MAIN);
    lv_obj_set_style_pad_all(bar, 0, LV_PART_MAIN);
    lv_obj_clear_flag(bar, LV_OBJ_FLAG_SCROLLABLE);
    MakeLabel(bar, title, 10, 6, 120, 16, FONT_12, ChronosAccent());

    int level = 0, mv = 0, raw = 0;
    bool charging = false;
    if (callbacks_.get_battery) callbacks_.get_battery(level, charging, mv, raw);
    char buf[24];
    snprintf(buf, sizeof(buf), "%d%%%s", level, charging ? "+" : "");
    lv_obj_t* bat = MakeLabel(bar, buf, 150, 6, 80, 16, FONT_12, C_TEXT);
    lv_obj_set_style_text_align(bat, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN);
}

void NovaDisplay::ChronosBottomBar(lv_obj_t* root, int active) {
    lv_obj_t* bar = lv_obj_create(root);
    lv_obj_set_pos(bar, 0, height_ - 30);
    lv_obj_set_size(bar, 240, 30);
    lv_obj_set_style_bg_color(bar, C_DARK, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_border_color(bar, C_BORDER, LV_PART_MAIN);
    lv_obj_set_style_border_width(bar, 1, LV_PART_MAIN);
    lv_obj_set_style_border_side(bar, LV_BORDER_SIDE_TOP, LV_PART_MAIN);
    lv_obj_set_style_radius(bar, 0, LV_PART_MAIN);
    lv_obj_set_style_pad_all(bar, 0, LV_PART_MAIN);
    lv_obj_set_flex_flow(bar, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(bar, LV_FLEX_ALIGN_SPACE_EVENLY, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_clear_flag(bar, LV_OBJ_FLAG_SCROLLABLE);

    const char* names[] = {"BACK", "HOME", "APPS", "SET"};
    for (int i = 0; i < 4; i++) {
        lv_obj_t* btn = MakeButton(bar, names[i], 0, 0, 56, 24,
                                   active == i ? C_PANEL_2 : C_PANEL,
                                   active == i ? ChronosAccent() : C_BORDER,
                                   C_TEXT, FONT_10);
        lv_obj_set_user_data(btn, (void*)(intptr_t)i);
        lv_obj_add_event_cb(btn, [](lv_event_t* e) {
            auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(e));
            auto* target = (lv_obj_t*)lv_event_get_target(e);
            if (!self || !target) return;
            int i = (int)(intptr_t)lv_obj_get_user_data(target);
            if (i == 0) self->ChronosBack();
            else if (i == 1) self->ChronosHome();
            else if (i == 2) self->ChronosGo(CH_APPS);
            else self->ChronosGo(CH_SETTINGS);
        }, LV_EVENT_CLICKED, this);
    }
}

void NovaDisplay::UpdateChronosAnalog(int hour, int minute, int second) {
    if (!analog_hour_line_ || !analog_min_line_ || !analog_sec_line_ ||
        !lv_obj_is_valid(analog_hour_line_) || !lv_obj_is_valid(analog_min_line_) ||
        !lv_obj_is_valid(analog_sec_line_)) return;
    const float pi = 3.14159265f;
    float ha = ((hour % 12) + minute / 60.0f) * 30.0f * pi / 180.0f;
    float ma = (minute + second / 60.0f) * 6.0f * pi / 180.0f;
    float sa = second * 6.0f * pi / 180.0f;
    analog_hour_pts_[0] = {ANALOG_CX, ANALOG_CY};
    analog_hour_pts_[1] = {ANALOG_CX + (int)(48 * sinf(ha)), ANALOG_CY - (int)(48 * cosf(ha))};
    analog_min_pts_[0] = {ANALOG_CX, ANALOG_CY};
    analog_min_pts_[1] = {ANALOG_CX + (int)(70 * sinf(ma)), ANALOG_CY - (int)(70 * cosf(ma))};
    analog_sec_pts_[0] = {ANALOG_CX, ANALOG_CY};
    analog_sec_pts_[1] = {ANALOG_CX + (int)(80 * sinf(sa)), ANALOG_CY - (int)(80 * cosf(sa))};
    lv_line_set_points(analog_hour_line_, analog_hour_pts_, 2);
    lv_line_set_points(analog_min_line_, analog_min_pts_, 2);
    lv_line_set_points(analog_sec_line_, analog_sec_pts_, 2);
}

void NovaDisplay::BuildChronosClock() {
    lv_obj_t* root = NewRoot();
    lv_obj_set_style_bg_color(root, lv_color_hex(0x000000), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(root, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_add_flag(root, LV_OBJ_FLAG_CLICKABLE);
    analog_hour_line_ = analog_min_line_ = analog_sec_line_ = nullptr;

    const bool is_land = (width_ > 240);
    const int host_w = 240;
    const int host_h = is_land ? 240 : ((chronos_face_ == 1) ? 240 : 280);
    const int host_x = is_land ? 0 : (width_ - host_w) / 2;
    const int host_y = is_land ? 0 : ((height_ > host_h + 20) ? (height_ - host_h - 18) / 2 : 0);
    lv_obj_t* host = lv_obj_create(root);
    lv_obj_set_pos(host, host_x, host_y);
    lv_obj_set_size(host, host_w, host_h);
    lv_obj_set_style_bg_color(host, lv_color_hex(0x000000), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(host, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_border_width(host, 0, LV_PART_MAIN);
    lv_obj_set_style_pad_all(host, 0, LV_PART_MAIN);
    lv_obj_clear_flag(host, (lv_obj_flag_t)(LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE));

    official_watchface_host_ = MountOfficialWatchface(chronos_face_, host);

    if (is_land) {
        // Right utility rail on 2.8" Landscape (320x240) so screen has no dead black gap
        lv_obj_t* rail = MakePanel(root, 242, 6, width_ - 248, height_ - 12, C_PANEL, C_BORDER, 10);
        MakeCenteredLabel(rail, GetOfficialWatchfaceName(chronos_face_), 2, 10, width_ - 252, 26,
                          FONT_10, ChronosAccent());
        MakeButton(
            rail, "TEMA", 6, height_ - 94, width_ - 260, 32, C_PANEL_2, C_BORDER, C_TEXT, FONT_10,
            [](lv_event_t* e) {
                if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
                auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(e));
                if (self) self->NavigateTo(PAGE_WATCHFACES);
            },
            this);
        MakeButton(
            rail, "KEMBALI", 6, height_ - 54, width_ - 260, 34, C_CYAN, C_CYAN, C_BG, FONT_10,
            [](lv_event_t* e) {
                if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
                auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(e));
                if (self) self->GoBack();
            },
            this);
    } else {
        // Subtle bottom gesture hint on 2.8" Portrait (240x320)
        MakeCenteredLabel(root, "Geser atas / ketuk 2x utk kembali", 8, height_ - 18, width_ - 16,
                          14, FONT_10, C_MUTED);
    }

    static int32_t press_y = 0;
    static uint32_t last_tap_ms = 0;
    static bool gesture_handled = false;
    lv_obj_add_event_cb(root, [](lv_event_t* e) {
        auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(e));
        if (!self) return;
        lv_event_code_t code = lv_event_get_code(e);
        lv_indev_t* indev = lv_indev_active();
        if (code == LV_EVENT_PRESSED) {
            gesture_handled = false;
            if (indev) {
                lv_point_t pt{};
                lv_indev_get_point(indev, &pt);
                press_y = pt.y;
            }
        } else if (code == LV_EVENT_GESTURE) {
            if (indev && lv_indev_get_gesture_dir(indev) == LV_DIR_TOP) {
                gesture_handled = true;
                last_tap_ms = 0;
                if (self->callbacks_.trigger_click) self->callbacks_.trigger_click();
                self->GoBack();
            }
        } else if (code == LV_EVENT_RELEASED) {
            if (!gesture_handled && indev) {
                lv_point_t pt{};
                lv_indev_get_point(indev, &pt);
                if (press_y - pt.y >= 35) {
                    gesture_handled = true;
                    last_tap_ms = 0;
                    if (self->callbacks_.trigger_click) self->callbacks_.trigger_click();
                    self->GoBack();
                }
            }
        } else if (code == LV_EVENT_CLICKED) {
            if (gesture_handled) {
                gesture_handled = false;
                return;
            }
            uint32_t now_ms = lv_tick_get();
            if (last_tap_ms != 0 && lv_tick_elaps(last_tap_ms) <= 450) {
                last_tap_ms = 0;
                if (self->callbacks_.trigger_click) self->callbacks_.trigger_click();
                self->GoBack();
            } else {
                last_tap_ms = now_ms;
            }
        }
    }, LV_EVENT_ALL, this);

    time_t now = time(nullptr);
    struct tm info;
    localtime_r(&now, &info);
    bool ble_ok = false;
    std::string ble_n, ble_m;
    if (callbacks_.get_ble_status) {
        callbacks_.get_ble_status(ble_ok, ble_n, ble_m);
    }
    int bat = 100;
    if (callbacks_.get_battery) {
        int lvl = 100, mv = 0, raw = 0;
        bool chg = false;
        if (callbacks_.get_battery(lvl, chg, mv, raw) && lvl >= 0 && lvl <= 100) {
            bat = lvl;
        }
    }
    UpdateOfficialWatchface(chronos_face_, official_watchface_host_, info.tm_sec, info.tm_min,
                            info.tm_hour, use_24hour_, info.tm_hour < 12, info.tm_mday,
                            info.tm_mon + 1, info.tm_year + 1900, info.tm_wday,
                            (int)chronos_temp_, 0, bat, ble_ok, 0, 0, 0, 0, 0);
}

void NovaDisplay::BuildChronosApps() {
    lv_obj_t* root = NewRoot();
    MakeHeader(root, "Aplikasi");
    lv_obj_t* list = lv_obj_create(root);
    lv_obj_set_pos(list, (width_ - 240) / 2, 38);
    lv_obj_set_size(list, 240, height_ - 72);
    lv_obj_set_style_bg_opa(list, LV_OPA_TRANSP, LV_PART_MAIN);
    lv_obj_set_style_border_width(list, 0, LV_PART_MAIN);
    lv_obj_set_style_pad_all(list, 0, LV_PART_MAIN);
    lv_obj_set_style_pad_bottom(list, 46, LV_PART_MAIN);
    lv_obj_set_scrollbar_mode(list, LV_SCROLLBAR_MODE_OFF);
    lv_obj_set_scroll_dir(list, LV_DIR_VER);

    struct Item { const lv_image_dsc_t* icon; const char* name; int action; };
    const Item items[] = {
        {&chronos_img_notifications, "Notifications", CH_NOTIFICATIONS},
        {&chronos_img_weather_app, "Weather", CH_WEATHER},
        {&chronos_img_info, "App Info", CH_INFO},
        {&chronos_img_file_manager, "Files", CH_FILES},
        {&chronos_img_game, "Apps", CH_NOVA_PAGE + (int)PAGE_APPS},
        {&chronos_img_watchface, "Watchfaces", CH_FACES},
        {&chronos_img_settings, "QR Codes", CH_QR},
        {&chronos_img_search, "Find Phone", CH_NOVA_PAGE + (int)PAGE_PHONE},
        {&chronos_img_settings, "Settings", CH_SETTINGS},
    };
    int y = 8;
    for (const auto& it : items) { ChronosAppRow(list, y, it.icon, it.name, it.action); y += 64; }
    MakeBottomNav(root, PAGE_APPS);
}

static lv_obj_t* ChronosSettingRow(lv_obj_t* list, int y, const lv_image_dsc_t* icon, const char* name) {
    lv_obj_t* row = lv_btn_create(list);
    lv_obj_set_pos(row, 12, y);
    ChronosRowStyle(row, 216, 66);
    lv_obj_set_style_bg_color(row, C_PANEL, LV_PART_MAIN);
    lv_obj_set_style_border_color(row, C_BORDER, LV_PART_MAIN);
    lv_obj_set_style_border_width(row, 1, LV_PART_MAIN);
    lv_obj_set_style_border_side(row, LV_BORDER_SIDE_FULL, LV_PART_MAIN);
    lv_obj_set_style_radius(row, 10, LV_PART_MAIN);
    ChronosIcon(row, icon, 10, 17, 32);
    lv_obj_t* lbl = lv_label_create(row);
    lv_label_set_text(lbl, name);
    lv_obj_set_style_text_font(lbl, &lv_font_montserrat_14, LV_PART_MAIN);
    lv_obj_set_style_text_color(lbl, C_TEXT, LV_PART_MAIN);
    lv_obj_set_pos(lbl, 50, 6);
    lv_obj_set_size(lbl, 158, 18);
    lv_label_set_long_mode(lbl, LV_LABEL_LONG_DOT);
    return row;
}

void NovaDisplay::ApplyExtremePowerSave(bool enabled, bool persist) {
    extreme_power_save_ = enabled;
    if (persist) {
        Settings("chronos", true).SetInt("power", enabled ? 1 : 0);
    }
    if (callbacks_.set_power_save) {
        callbacks_.set_power_save(enabled);
    }
    uint8_t target_br = enabled ? std::min<uint8_t>(brightness_, 35) : brightness_;
    ApplyBrightness(target_br, false);
}

void NovaDisplay::BuildChronosSettings() {
    Settings s("chronos", true);
    lv_obj_t* root = NewRoot();
    MakeHeader(root, "Pengaturan");
    lv_obj_t* list = lv_obj_create(root);
    lv_obj_set_pos(list, (width_ > 240) ? (width_ - 240) / 2 : 0, 38);
    lv_obj_set_size(list, 240, height_ - 70);
    lv_obj_set_style_bg_opa(list, LV_OPA_TRANSP, LV_PART_MAIN);
    lv_obj_set_style_border_width(list, 0, LV_PART_MAIN);
    lv_obj_set_style_pad_all(list, 0, LV_PART_MAIN);
    lv_obj_set_style_pad_bottom(list, 24, LV_PART_MAIN);
    lv_obj_set_scrollbar_mode(list, LV_SCROLLBAR_MODE_ACTIVE);
    lv_obj_set_scroll_dir(list, LV_DIR_VER);

    auto add_switch = [&](int y, const lv_image_dsc_t* icon, const char* name, const char* key,
                          bool def, const char* on_txt, const char* off_txt) {
        lv_obj_t* row = ChronosSettingRow(list, y, icon, name);
        lv_obj_t* sw = lv_switch_create(row);
        lv_obj_set_size(sw, 48, 24);
        lv_obj_set_pos(sw, 50, 32);
        std::string k(key);
        bool val = false;
        if (k == "24hour") {
            val = use_24hour_;
        } else if (k == "power") {
            val = extreme_power_save_;
        } else {
            val = Settings("chronos", true).GetInt(key, def ? 1 : 0) != 0;
        }
        if (val) lv_obj_add_state(sw, LV_STATE_CHECKED);
        MakeLabel(row, val ? on_txt : off_txt, 106, 36, 102, 16, FONT_12,
                  val ? ((k == "power") ? C_MINT : C_CYAN) : C_MUTED);
        lv_obj_set_user_data(sw, (void*)(intptr_t)key);
        lv_obj_add_event_cb(sw, [](lv_event_t* e) {
            auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(e));
            auto* target = (lv_obj_t*)lv_event_get_target(e);
            const char* key = (const char*)lv_obj_get_user_data(target);
            if (!self || !key) return;
            bool on = lv_obj_has_state(target, LV_STATE_CHECKED);
            std::string k(key);
            if (k == "24hour") {
                self->use_24hour_ = on;
                Settings("nova", true).SetInt("24hour", on ? 1 : 0);
                self->BuildCurrentPage();
                return;
            }
            if (k == "power") {
                self->ApplyExtremePowerSave(on, true);
                self->BuildCurrentPage();
                return;
            }
            Settings("chronos", true).SetInt(key, on ? 1 : 0);
            self->BuildCurrentPage();
        }, LV_EVENT_VALUE_CHANGED, this);
    };

    add_switch(6, &chronos_img_settings, "24-Hour Time", "24hour", use_24hour_, "24 Jam", "12 Jam");
    add_switch(78, &chronos_img_notifications, "Alert State", "alert", true, "Bunyi & Getar", "Senyap");
    add_switch(150, &chronos_img_status, "Extreme Power Save", "power", false, "Hemat Daya", "Normal");

    // Screen timeout dropdown
    lv_obj_t* trow = ChronosSettingRow(list, 222, &chronos_img_timer, "Screen Timeout");
    lv_obj_t* dd = lv_dropdown_create(trow);
    lv_dropdown_set_options(dd, "5 Detik\n10 Detik\n20 Detik\n30 Detik\n45 Detik\n60 Detik\nSelalu Nyala");
    lv_dropdown_set_selected(dd, timeout_idx_ <= 6 ? timeout_idx_ : 6);
    lv_obj_set_size(dd, 154, 28);
    lv_obj_set_pos(dd, 50, 31);
    lv_obj_set_style_text_font(dd, FONT_12, LV_PART_MAIN);
    lv_obj_set_style_pad_top(dd, 4, LV_PART_MAIN);
    lv_obj_set_style_pad_bottom(dd, 4, LV_PART_MAIN);
    lv_obj_set_style_bg_color(dd, C_PANEL_2, LV_PART_MAIN);
    lv_obj_set_style_text_color(dd, C_TEXT, LV_PART_MAIN);
    lv_obj_set_style_border_color(dd, C_BORDER, LV_PART_MAIN);
    lv_obj_add_event_cb(dd, [](lv_event_t* e) {
        auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(e));
        auto* dd2 = (lv_obj_t*)lv_event_get_target(e);
        int idx = (int)lv_dropdown_get_selected(dd2);
        Settings("chronos", true).SetInt("timeout_idx", idx);
        Settings("nova", true).SetInt("timeout_idx", idx);
        if (self) self->timeout_idx_ = (uint8_t)idx;
    }, LV_EVENT_VALUE_CHANGED, this);

    // Rotate Display
    lv_obj_t* rrow = ChronosSettingRow(list, 294, &chronos_img_settings, "Putar Layar");
    lv_obj_t* rbtn = MakeButton(rrow, "PUTAR 90°", 50, 31, 154, 28, C_PANEL_2, ChronosAccent(), C_TEXT, FONT_10);
    lv_obj_add_event_cb(rbtn, [](lv_event_t* e) {
        (void)e;
        Board::GetInstance().RotateDisplay();
    }, LV_EVENT_CLICKED, nullptr);

    auto add_nav_row = [&](int y, const lv_image_dsc_t* icon, const char* name, Page target_page) {
        lv_obj_t* row = ChronosSettingRow(list, y, icon, name);
        lv_obj_t* btn = MakeButton(row, "ATUR  >", 50, 31, 154, 28, C_PANEL_2, ChronosAccent(), C_TEXT, FONT_10);
        lv_obj_set_user_data(btn, (void*)(intptr_t)target_page);
        lv_obj_add_event_cb(btn, [](lv_event_t* e) {
            if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
            auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(e));
            auto* t = (lv_obj_t*)lv_event_get_target(e);
            if (self && t) self->NavigateTo((Page)(intptr_t)lv_obj_get_user_data(t));
        }, LV_EVENT_CLICKED, this);
    };
    add_nav_row(366, &chronos_img_notifications, "Notif Pembayaran", PAGE_PAYMENT_NOTIF);
    add_nav_row(438, &chronos_img_timer, "Jangan Ganggu", PAGE_DND);
    add_nav_row(510, &chronos_img_brightness, "LED RGB", PAGE_LED);

    MakeBottomNav(root, PAGE_SETTINGS);
}

const lv_image_dsc_t* NovaDisplay::ChronosAppIcon(const std::string& app, int icon_id) {
    // Official Chronos appId -> notification icon mapping (src/ui/ui.c getNotificationIconIndex)
    switch (icon_id) {
        case 0x03: return &chronos_img_sms;
        case 0x04: case 0x0B: return &chronos_img_mail;
        case 0x0A: return &chronos_img_whatsapp;
        case 0x10: return &chronos_img_facebook;
        case 0x11: return &chronos_img_messenger;
        case 0x12: return &chronos_img_instagram;
        case 0x18: return &chronos_img_telegram;
        case 0x09: return &chronos_img_wechat;
        case 0xC0: return &chronos_img_chronos_logo;
        default: break;
    }

    std::string a = app;
    for (char& c : a) c = (char)tolower((unsigned char)c);
    if (a.find("whatsapp") != std::string::npos || a == "wa") return &chronos_img_whatsapp;
    if (a.find("telegram") != std::string::npos) return &chronos_img_telegram;
    if (a.find("instagram") != std::string::npos) return &chronos_img_instagram;
    if (a.find("orca") != std::string::npos || a.find("messenger") != std::string::npos) return &chronos_img_messenger;
    if (a.find("facebook") != std::string::npos || a == "fb") return &chronos_img_facebook;
    if (a.find("wechat") != std::string::npos || a.find("tencent.mm") != std::string::npos) return &chronos_img_wechat;
    if (a.find("sms") != std::string::npos || a.find("mms") != std::string::npos ||
        a.find("messaging") != std::string::npos || a.find("pesan") != std::string::npos) return &chronos_img_sms;
    if (a.find("mail") != std::string::npos || a.find("gmail") != std::string::npos ||
        a.find("email") != std::string::npos || a.find("outlook") != std::string::npos) return &chronos_img_mail;
    return &chronos_img_notifications;
}

void NovaDisplay::BuildChronosFiles() {
    lv_obj_t* root = NewRoot();
    MakeHeader(root, "Berkas");
    lv_obj_t* list = lv_obj_create(root);
    lv_obj_set_pos(list, 0, 38);
    lv_obj_set_size(list, 240, height_ - 60);
    lv_obj_set_style_bg_opa(list, LV_OPA_TRANSP, LV_PART_MAIN);
    lv_obj_set_style_border_width(list, 0, LV_PART_MAIN);
    lv_obj_set_style_pad_all(list, 0, LV_PART_MAIN);
    lv_obj_set_scrollbar_mode(list, LV_SCROLLBAR_MODE_OFF);
    lv_obj_set_scroll_dir(list, LV_DIR_VER);

    SdCardStatus st;
    if (callbacks_.get_sd_status) st = callbacks_.get_sd_status();
    if (!st.inserted || !st.mounted) {
        lv_obj_t* lbl = MakeLabel(root, "No SD card detected.\nInsert a card to browse files.", 30, 130, 180, 40, FONT_12, C_MUTED);
        lv_obj_set_style_text_align(lbl, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN);
    } else {
        MakeLabel(list, st.card_name, 20, 4, 200, 16, FONT_10, ChronosAccent());
        int y = 24;
        for (size_t i = 0; i < st.files.size() && i < 12; i++) {
            lv_obj_t* row = lv_btn_create(list);
            lv_obj_set_pos(row, 20, y);
            ChronosRowStyle(row, 200, 42);
            ChronosIcon(row, &chronos_img_file_manager, 8, 6, 26);
            MakeLabel(row, st.files[i].first.c_str(), 42, 6, 120, 18, FONT_12, C_TEXT);
            char sz[24];
            snprintf(sz, sizeof(sz), "%u KB", (unsigned)(st.files[i].second / 1024));
            lv_obj_t* s = MakeLabel(row, sz, 160, 6, 34, 18, FONT_10, C_MUTED);
            lv_obj_set_style_text_align(s, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN);
            y += 46;
        }
    }
    MakeBottomNav(root, PAGE_APPS);
}

void NovaDisplay::BuildChronosInfo() {
    lv_obj_t* root = NewRoot();
    MakeHeader(root, "Info Aplikasi", true);

    esp_chip_info_t chip{};
    esp_chip_info(&chip);
    uint32_t flash_size = 0;
    esp_flash_get_size(nullptr, &flash_size);
    size_t psram_size = 0;
#if CONFIG_SPIRAM
    psram_size = esp_psram_get_size();
#endif

    struct Row { const char* key; char value[40]; };
    Row rows[7];
    rows[0] = {"CHIP", "ESP32-S3"};
    snprintf(rows[1].value, sizeof(rows[1].value), "%d core", chip.cores);
    rows[1].key = "CPU";
    snprintf(rows[2].value, sizeof(rows[2].value), "%u MB", (unsigned)(flash_size / (1024 * 1024)));
    rows[2].key = "FLASH";
    snprintf(rows[3].value, sizeof(rows[3].value), "%u MB", (unsigned)(psram_size / (1024 * 1024)));
    rows[3].key = "PSRAM";
    snprintf(rows[4].value, sizeof(rows[4].value), "%u KB", (unsigned)(esp_get_free_heap_size() / 1024));
    rows[4].key = "FREE RAM";
    snprintf(rows[5].value, sizeof(rows[5].value), "%s", esp_get_idf_version());
    rows[5].key = "IDF";
    snprintf(rows[6].value, sizeof(rows[6].value), "Chronos 1.0");
    rows[6].key = "UI";

    for (int i = 0; i < 7; i++) {
        lv_obj_t* row = lv_obj_create(root);
        lv_obj_set_pos(row, 20, 42 + i * 32);
        lv_obj_set_size(row, 200, 30);
        lv_obj_set_style_bg_color(row, C_PANEL, LV_PART_MAIN);
        lv_obj_set_style_bg_opa(row, LV_OPA_COVER, LV_PART_MAIN);
        lv_obj_set_style_border_color(row, C_BORDER, LV_PART_MAIN);
        lv_obj_set_style_border_width(row, 1, LV_PART_MAIN);
        lv_obj_set_style_border_side(row, LV_BORDER_SIDE_BOTTOM, LV_PART_MAIN);
        lv_obj_set_style_radius(row, 0, LV_PART_MAIN);
        lv_obj_set_style_pad_all(row, 0, LV_PART_MAIN);
        lv_obj_clear_flag(row, LV_OBJ_FLAG_SCROLLABLE);

        lv_obj_t* k = lv_label_create(row);
        lv_label_set_text(k, rows[i].key);
        lv_obj_set_style_text_font(k, &lv_font_montserrat_12, LV_PART_MAIN);
        lv_obj_set_style_text_color(k, C_MUTED, LV_PART_MAIN);
        lv_obj_align(k, LV_ALIGN_LEFT_MID, 8, 0);

        lv_obj_t* v = lv_label_create(row);
        lv_label_set_text(v, rows[i].value);
        lv_obj_set_style_text_font(v, &lv_font_montserrat_12, LV_PART_MAIN);
        lv_obj_set_style_text_color(v, C_TEXT, LV_PART_MAIN);
        lv_obj_align(v, LV_ALIGN_RIGHT_MID, -8, 0);
    }
    MakeBottomNav(root, PAGE_APPS);
}

void NovaDisplay::BuildChronosFaces() {
    lv_obj_t* root = NewRoot();
    MakeHeader(root, "Tema Jam");

    time_t now = time(nullptr);
    struct tm info;
    localtime_r(&now, &info);
    int hh = info.tm_hour;
    if (!use_24hour_) { hh = hh % 12; if (hh == 0) hh = 12; }
    char time_buf[16];
    snprintf(time_buf, sizeof(time_buf), "%02d:%02d", hh, info.tm_min);

    int cur = (chronos_face_ >= 0 && chronos_face_ < 4) ? chronos_face_ : 0;

    struct Face { const char* name; const char* short_name; int action; int face; lv_color_t color; };
    const Face faces[] = {
        {"FACE 174 (TECH)", "Tech 174", CH_FACE_CYAN, 0, C_CYAN},
        {"ANALOG 75_2", "Analog 75", CH_FACE_ANALOG, 1, C_TEXT},
        {"FACE 1167 (CYBER)", "Cyber 1167", CH_FACE_AMBER, 2, C_AMBER},
        {"FACE 2151 (SPORT)", "Sport 2151", CH_FACE_MINT, 3, C_MINT},
    };

    auto on_face_click = [](lv_event_t* e) {
        if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
        auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(e));
        auto* target = (lv_obj_t*)lv_event_get_current_target(e);
        if (self && target) {
            if (self->callbacks_.trigger_click) self->callbacks_.trigger_click();
            self->ChronosHandleAction((int)(intptr_t)lv_obj_get_user_data(target));
        }
    };

    if (width_ > 240) {
        // === LANDSCAPE 2.8" (320x240): Left Preview Card + Right 4 Face Rows ===
        lv_obj_t* preview = MakePanel(root, 10, 38, 134, 166, C_PANEL, ChronosAccent(), 12);
        lv_obj_set_style_border_width(preview, 2, LV_PART_MAIN);
        if (const lv_image_dsc_t* pimg = GetOfficialWatchfacePreview(cur)) {
            lv_obj_t* p = lv_image_create(preview);
            lv_image_set_src(p, pimg);
            lv_obj_set_size(p, 64, 64);
            lv_image_set_inner_align(p, LV_IMAGE_ALIGN_CONTAIN);
            lv_obj_set_pos(p, 35, 8);
        }
        MakeCenteredLabel(preview, time_buf, 6, 76, 122, 24, FONT_20, C_TEXT);
        lv_obj_t* cur_lbl = MakeCenteredLabel(preview, GetOfficialWatchfaceName(cur), 6, 102, 122,
                                              16, FONT_10, ChronosAccent());
        lv_label_set_long_mode(cur_lbl, LV_LABEL_LONG_DOT);
        MakeButton(
            preview, "BUKA JAM", 10, 126, 114, 30, C_CYAN, C_CYAN, C_BG, FONT_12,
            [](lv_event_t* e) {
                if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
                auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(e));
                if (self) self->OpenChronos(0);
            },
            this);

        int y = 38;
        for (const auto& f : faces) {
            lv_obj_t* row = lv_btn_create(root);
            lv_obj_set_pos(row, 152, y);
            lv_obj_set_size(row, 158, 38);
            StyleButton(row, C_PANEL, (f.face == chronos_face_) ? f.color : C_BORDER, 10);
            if (f.face == chronos_face_) {
                lv_obj_set_style_border_width(row, 2, LV_PART_MAIN);
            }
            if (const lv_image_dsc_t* thumb = GetOfficialWatchfacePreview(f.face)) {
                lv_obj_t* timg = lv_image_create(row);
                lv_image_set_src(timg, thumb);
                lv_obj_set_size(timg, 26, 26);
                lv_image_set_inner_align(timg, LV_IMAGE_ALIGN_CONTAIN);
                lv_obj_set_pos(timg, 6, 6);
                lv_obj_clear_flag(timg, LV_OBJ_FLAG_CLICKABLE);
            }
            lv_obj_t* flbl = MakeLabel(row, f.short_name, 38, 10, 112, 18, FONT_12,
                                       (f.face == chronos_face_) ? f.color : C_TEXT);
            lv_label_set_long_mode(flbl, LV_LABEL_LONG_DOT);
            lv_obj_set_user_data(row, (void*)(intptr_t)f.action);
            lv_obj_add_event_cb(row, on_face_click, LV_EVENT_CLICKED, this);
            y += 42;
        }
    } else {
        // === PORTRAIT 2.8" (240x320): Active Preview + 2x2 Watchface Grid ===
        lv_obj_t* list = lv_obj_create(root);
        lv_obj_set_pos(list, 0, 36);
        lv_obj_set_size(list, 240, height_ - 67);
        lv_obj_set_style_bg_opa(list, LV_OPA_TRANSP, LV_PART_MAIN);
        lv_obj_set_style_border_width(list, 0, LV_PART_MAIN);
        lv_obj_set_style_pad_all(list, 0, LV_PART_MAIN);
        lv_obj_set_style_pad_bottom(list, 14, LV_PART_MAIN);
        lv_obj_set_scrollbar_mode(list, LV_SCROLLBAR_MODE_AUTO);
        lv_obj_set_scroll_dir(list, LV_DIR_VER);

        lv_obj_t* preview = MakePanel(list, 12, 4, 216, 66, C_PANEL, ChronosAccent(), 12);
        lv_obj_set_style_border_width(preview, 2, LV_PART_MAIN);
        if (const lv_image_dsc_t* pimg = GetOfficialWatchfacePreview(cur)) {
            lv_obj_t* p = lv_image_create(preview);
            lv_image_set_src(p, pimg);
            lv_obj_set_size(p, 48, 48);
            lv_image_set_inner_align(p, LV_IMAGE_ALIGN_CONTAIN);
            lv_obj_set_pos(p, 8, 8);
        }
        MakeLabel(preview, time_buf, 64, 8, 84, 26, FONT_20, C_TEXT);
        lv_obj_t* nm = MakeLabel(preview, GetOfficialWatchfaceName(cur), 64, 38, 84, 16, FONT_10,
                                 ChronosAccent());
        lv_label_set_long_mode(nm, LV_LABEL_LONG_DOT);
        MakeButton(
            preview, "BUKA", 152, 17, 54, 30, C_CYAN, C_CYAN, C_BG, FONT_12,
            [](lv_event_t* e) {
                if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
                auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(e));
                if (self) self->OpenChronos(0);
            },
            this);

        for (int i = 0; i < 4; ++i) {
            const auto& f = faces[i];
            int col = i % 2;
            int row_idx = i / 2;
            int cx = 12 + col * 112;
            int cy = 78 + row_idx * 86;

            lv_obj_t* card = lv_btn_create(list);
            lv_obj_set_pos(card, cx, cy);
            lv_obj_set_size(card, 104, 78);
            StyleButton(card, C_PANEL, (f.face == chronos_face_) ? f.color : C_BORDER, 12);
            if (f.face == chronos_face_) {
                lv_obj_set_style_border_width(card, 2, LV_PART_MAIN);
            }
            if (const lv_image_dsc_t* thumb = GetOfficialWatchfacePreview(f.face)) {
                lv_obj_t* timg = lv_image_create(card);
                lv_image_set_src(timg, thumb);
                lv_obj_set_size(timg, 42, 42);
                lv_image_set_inner_align(timg, LV_IMAGE_ALIGN_CONTAIN);
                lv_obj_set_pos(timg, 31, 6);
                lv_obj_clear_flag(timg, LV_OBJ_FLAG_CLICKABLE);
            }
            lv_obj_t* flbl = MakeCenteredLabel(card, f.short_name, 4, 54, 96, 16, FONT_12,
                                               (f.face == chronos_face_) ? f.color : C_TEXT);
            lv_label_set_long_mode(flbl, LV_LABEL_LONG_DOT);
            lv_obj_set_user_data(card, (void*)(intptr_t)f.action);
            lv_obj_add_event_cb(card, on_face_click, LV_EVENT_CLICKED, this);
        }
    }
    MakeBottomNav(root, PAGE_APPS);
}

void NovaDisplay::BuildChronosNavigation() {
    lv_obj_t* root = NewRoot();
    MakeHeader(root, "Navigasi");

    lv_obj_t* panel = lv_obj_create(root);
    lv_obj_set_size(panel, 240, 240);
    lv_obj_align(panel, LV_ALIGN_CENTER, 0, 6);
    lv_obj_set_style_radius(panel, 120, LV_PART_MAIN);
    lv_obj_set_style_bg_color(panel, C_PANEL, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(panel, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_border_color(panel, C_BORDER, LV_PART_MAIN);
    lv_obj_set_style_border_width(panel, 1, LV_PART_MAIN);
    lv_obj_clear_flag(panel, LV_OBJ_FLAG_SCROLLABLE);

    chronos_nav_text_ = lv_label_create(panel);
    lv_obj_set_width(chronos_nav_text_, 180);
    lv_obj_align(chronos_nav_text_, LV_ALIGN_TOP_MID, 0, 21);
    lv_obj_set_style_text_align(chronos_nav_text_, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN);
    lv_obj_set_style_text_font(chronos_nav_text_, &lv_font_montserrat_20, LV_PART_MAIN);
    lv_obj_set_style_text_color(chronos_nav_text_, C_TEXT, LV_PART_MAIN);
    lv_label_set_text(chronos_nav_text_, "Navigation\nESP32 only");

    lv_obj_t* icon = lv_image_create(panel);
    lv_image_set_src(icon, &chronos_img_arrow);
    lv_obj_align(icon, LV_ALIGN_TOP_MID, 0, 68);

    chronos_nav_dist_ = lv_label_create(panel);
    lv_obj_align(chronos_nav_dist_, LV_ALIGN_TOP_MID, 0, 121);
    lv_obj_set_style_text_font(chronos_nav_dist_, &lv_font_montserrat_24, LV_PART_MAIN);
    lv_obj_set_style_text_color(chronos_nav_dist_, C_TEXT, LV_PART_MAIN);
    lv_label_set_text(chronos_nav_dist_, "Chronos");

    chronos_nav_dir_ = lv_label_create(panel);
    lv_obj_set_width(chronos_nav_dir_, 180);
    lv_obj_align(chronos_nav_dir_, LV_ALIGN_TOP_MID, 0, 156);
    lv_obj_set_style_text_align(chronos_nav_dir_, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN);
    lv_obj_set_style_text_font(chronos_nav_dir_, &lv_font_montserrat_16, LV_PART_MAIN);
    lv_obj_set_style_text_color(chronos_nav_dir_, C_MUTED, LV_PART_MAIN);
    lv_label_set_text(chronos_nav_dir_, "Available on v3.7.5+");

    MakeBottomNav(root, PAGE_HOME);
}

void NovaDisplay::BuildChronosQr() {
    lv_obj_t* root = NewRoot();
    MakeHeader(root, "Kode QR");
    bool connected = false;
    std::string ble_name = "Chronos";
    std::string ble_mac = "-";
    if (callbacks_.get_ble_status) callbacks_.get_ble_status(connected, ble_name, ble_mac);

    lv_obj_t* card = lv_obj_create(root);
    lv_obj_set_pos(card, 24, 52);
    lv_obj_set_size(card, 192, 150);
    lv_obj_set_style_bg_color(card, lv_color_white(), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(card, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_border_color(card, ChronosAccent(), LV_PART_MAIN);
    lv_obj_set_style_border_width(card, 2, LV_PART_MAIN);
    lv_obj_set_style_radius(card, 10, LV_PART_MAIN);
    lv_obj_clear_flag(card, LV_OBJ_FLAG_SCROLLABLE);

    static uint8_t qr_buf[140 * 140 * 2];
    static lv_image_dsc_t qr_dsc;
    memset(qr_buf, 0xFF, sizeof(qr_buf));
    uint8_t qrcode[qrcodegen_BUFFER_LEN_FOR_VERSION(5)];
    uint8_t temp[qrcodegen_BUFFER_LEN_FOR_VERSION(5)];
    const char* qr_text = (!ble_mac.empty() && ble_mac != "-") ? ble_mac.c_str() : "https://chronos.ke/";
    if (qrcodegen_encodeText(qr_text, temp, qrcode, qrcodegen_Ecc_LOW, 1, 5, qrcodegen_Mask_AUTO, true)) {
        int modules = qrcodegen_getSize(qrcode);
        int border = 2, total = modules + border * 2, scale = 130 / total;
        if (scale < 1) scale = 1;
        int offset = (140 - total * scale) / 2 + border * scale;
        uint16_t* pixels = (uint16_t*)qr_buf;
        for (int yy = 0; yy < modules; yy++)
            for (int xx = 0; xx < modules; xx++) {
                if (!qrcodegen_getModule(qrcode, xx, yy)) continue;
                for (int dy = 0; dy < scale; dy++)
                    for (int dx = 0; dx < scale; dx++) {
                        int px = offset + xx * scale + dx;
                        int py = offset + yy * scale + dy;
                        if (px >= 0 && px < 140 && py >= 0 && py < 140) pixels[py * 140 + px] = 0x0000;
                    }
            }
    }
    memset(&qr_dsc, 0, sizeof(qr_dsc));
    qr_dsc.header.magic = LV_IMAGE_HEADER_MAGIC;
    qr_dsc.header.cf = LV_COLOR_FORMAT_RGB565;
    qr_dsc.header.w = 140;
    qr_dsc.header.h = 140;
    qr_dsc.header.stride = 280;
    qr_dsc.data_size = sizeof(qr_buf);
    qr_dsc.data = qr_buf;
    lv_obj_t* qr = lv_image_create(card);
    lv_image_set_src(qr, &qr_dsc);
    lv_obj_center(qr);

    MakeLabel(root, connected ? "Terhubung ke Chronos" : "Scan QR di Chronos (Pair > QR)",
              14, 214, 212, 18, FONT_12, connected ? lv_color_hex(0x22C55E) : C_TEXT);
    char info[96];
    snprintf(info, sizeof(info), "%s  |  %s", ble_name.c_str(), ble_mac.c_str());
    MakeLabel(root, info, 14, 236, 212, 18, FONT_10, C_MUTED);
    MakeBottomNav(root, PAGE_SETTINGS);
}


void NovaDisplay::OpenChronos(int screen) {
    chronos_screen_ = screen;
    NavigateTo(PAGE_CHRONOS);
}

void NovaDisplay::AppTileChronos(lv_obj_t* root, int x, int y, const char* name,
                                const char* description, IconKind icon, lv_color_t accent, int screen) {
    lv_obj_t* tile = lv_btn_create(root);
    lv_obj_set_pos(tile, x, y);
    lv_obj_set_size(tile, 102, 54);
    StyleButton(tile, C_PANEL, C_BORDER, 12);
    lv_obj_add_flag(tile, LV_OBJ_FLAG_SCROLL_CHAIN);
    MakeIcon(tile, icon, 8, 13, accent, 26);
    lv_obj_t* name_lbl = MakeLabel(tile, name, 40, 7, 58, 19, FONT_14, C_TEXT);
    lv_label_set_long_mode(name_lbl, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_obj_t* desc_lbl = MakeLabel(tile, description, 40, 27, 58, 18, FONT_10, C_MUTED);
    lv_label_set_long_mode(desc_lbl, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_obj_set_user_data(tile, (void*)(intptr_t)screen);
    lv_obj_add_event_cb(tile, [](lv_event_t* e) {
        auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(e));
        auto* target = (lv_obj_t*)lv_event_get_target(e);
        if (self && target) self->OpenChronos((int)(intptr_t)lv_obj_get_user_data(target));
    }, LV_EVENT_CLICKED, this);
}


static int ChronosDaysInMonth(int year, int month) {  // month 0..11
    static const int days[] = {31,28,31,30,31,30,31,31,30,31,30,31};
    if (month == 1 && ((year % 4 == 0 && year % 100 != 0) || year % 400 == 0)) return 29;
    return days[month];
}

void NovaDisplay::ChronosCalendarShift(int delta) {
    int y = chronos_cal_year_, m = chronos_cal_month_;
    m += delta;
    if (m < 0) { m = 11; y--; }
    if (m > 11) { m = 0; y++; }
    chronos_cal_year_ = y;
    chronos_cal_month_ = m;
    int max_d = ChronosDaysInMonth(y, m);
    if (chronos_cal_selected_day_ > max_d) chronos_cal_selected_day_ = max_d;
    if (chronos_cal_selected_day_ < 1) chronos_cal_selected_day_ = 1;
    BuildCurrentPage();
}

void NovaDisplay::BuildChronosCalendar() {
    time_t now = time(nullptr);
    struct tm today;
    localtime_r(&now, &today);
    int real_year = today.tm_year + 1900;
    bool time_valid = (real_year >= 2024);

    if (chronos_cal_year_ < 0 || (!time_valid && chronos_cal_year_ < 2024)) {
        chronos_cal_year_ = time_valid ? real_year : 2026;
        chronos_cal_month_ = time_valid ? today.tm_mon : 11;
        chronos_cal_selected_day_ = time_valid ? today.tm_mday : 16;
    }
    int days = ChronosDaysInMonth(chronos_cal_year_, chronos_cal_month_);
    if (chronos_cal_selected_day_ < 1 || chronos_cal_selected_day_ > days) {
        chronos_cal_selected_day_ = 1;
    }

    lv_obj_t* root = NewRoot();
    MakeHeader(root, "Kalender");

    static const char* kMonthsId[] = {
        "Januari", "Februari", "Maret", "April", "Mei", "Juni",
        "Juli", "Agustus", "September", "Oktober", "November", "Desember"
    };
    static const char* kMonthsShort[] = {
        "Jan", "Feb", "Mar", "Apr", "Mei", "Jun", "Jul", "Agu", "Sep", "Okt", "Nov", "Des"
    };
    static const char* kDowShort[] = {"Min", "Sen", "Sel", "Rab", "Kam", "Jum", "Sab"};

    struct tm first{};
    first.tm_year = chronos_cal_year_ - 1900;
    first.tm_mon = chronos_cal_month_;
    first.tm_mday = 1;
    mktime(&first);
    int start_wday = first.tm_wday;

    struct tm sel_tm{};
    sel_tm.tm_year = chronos_cal_year_ - 1900;
    sel_tm.tm_mon = chronos_cal_month_;
    sel_tm.tm_mday = chronos_cal_selected_day_;
    mktime(&sel_tm);

    int today_day = (time_valid && real_year == chronos_cal_year_ && today.tm_mon == chronos_cal_month_)
                        ? today.tm_mday : -1;

    const bool land = (width_ > 240);
    const int top_y = 32;
    const int bot_y = height_ - 30;
    const int avail_h = bot_y - top_y;
    const int cal_w = land ? 296 : 224;
    const int cal_h = land ? 170 : 230;
    const int cal_x = (width_ - cal_w) / 2;
    const int cal_y = top_y + (avail_h - cal_h) / 2;

    lv_obj_t* card = MakePanel(root, cal_x, cal_y, cal_w, cal_h, C_PANEL, C_BORDER, 12);

    auto jump_today_cb = [](lv_event_t* e) {
        if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
        auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(e));
        if (!self) return;
        time_t t = time(nullptr);
        struct tm info;
        localtime_r(&t, &info);
        if (info.tm_year + 1900 >= 2024) {
            self->chronos_cal_year_ = info.tm_year + 1900;
            self->chronos_cal_month_ = info.tm_mon;
            self->chronos_cal_selected_day_ = info.tm_mday;
        } else {
            self->chronos_cal_year_ = 2026;
            self->chronos_cal_month_ = 11;
            self->chronos_cal_selected_day_ = 16;
        }
        self->BuildCurrentPage();
    };

    char header_txt[32];
    if (land) {
        snprintf(header_txt, sizeof(header_txt), "%s %d", kMonthsShort[chronos_cal_month_], chronos_cal_year_);
    } else {
        snprintf(header_txt, sizeof(header_txt), "%s %d", kMonthsId[chronos_cal_month_], chronos_cal_year_);
    }

    int nav_y = land ? 5 : 8;
    int nav_h = land ? 22 : 26;
    lv_obj_t* prev = MakeButton(card, "<", 8, nav_y, 28, nav_h, C_PANEL_2, C_BORDER, C_TEXT, FONT_12);
    lv_obj_set_user_data(prev, (void*)(intptr_t)-1);
    lv_obj_add_event_cb(prev, [](lv_event_t* e) {
        auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(e));
        auto* target = (lv_obj_t*)lv_event_get_target(e);
        if (self && target) self->ChronosCalendarShift((int)(intptr_t)lv_obj_get_user_data(target));
    }, LV_EVENT_CLICKED, this);

    int title_w = land ? 116 : (cal_w - 80);
    lv_obj_t* title = MakeLabel(card, header_txt, 40, nav_y + (land ? 2 : 4), title_w, 20, FONT_14, C_TEXT);
    lv_obj_set_style_text_align(title, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN);
    lv_obj_add_flag(title, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(title, jump_today_cb, LV_EVENT_CLICKED, this);

    int next_x = land ? 160 : (cal_w - 36);
    lv_obj_t* next = MakeButton(card, ">", next_x, nav_y, 28, nav_h, C_PANEL_2, C_BORDER, C_TEXT, FONT_12);
    lv_obj_set_user_data(next, (void*)(intptr_t)1);
    lv_obj_add_event_cb(next, [](lv_event_t* e) {
        auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(e));
        auto* target = (lv_obj_t*)lv_event_get_target(e);
        if (self && target) self->ChronosCalendarShift((int)(intptr_t)lv_obj_get_user_data(target));
    }, LV_EVENT_CLICKED, this);

    char sel_buf[40];
    snprintf(sel_buf, sizeof(sel_buf), "%s, %d %s %d",
             kDowShort[sel_tm.tm_wday % 7], chronos_cal_selected_day_,
             kMonthsShort[chronos_cal_month_], chronos_cal_year_);

    if (land) {
        lv_obj_t* today_btn = MakeButton(card, sel_buf, 194, 5, 94, 22, C_PANEL_2, ChronosAccent(),
                                         ChronosAccent(), FONT_10);
        lv_obj_add_event_cb(today_btn, jump_today_cb, LV_EVENT_CLICKED, this);
    }

    const int cell_w = land ? 40 : 30;
    const int grid_x0 = (cal_w - cell_w * 7) / 2;
    const int dow_y = land ? 30 : 38;
    for (int i = 0; i < 7; i++) {
        lv_color_t d_clr = (i == 0) ? C_RED : C_MUTED;
        lv_obj_t* d = MakeLabel(card, kDowShort[i], grid_x0 + i * cell_w, dow_y, cell_w, 14, FONT_10, d_clr);
        lv_obj_set_style_text_align(d, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN);
    }

    const int grid_y0 = land ? 46 : 56;
    const int row_h = land ? 20 : 23;
    const int btn_w = cell_w - 2;
    const int btn_h = row_h - 2;

    for (int cell = 0; cell < 42; cell++) {
        int day = cell - start_wday + 1;
        if (day < 1 || day > days) continue;
        int col = cell % 7, row = cell / 7;
        bool is_today = (day == today_day);
        bool is_sel = (day == chronos_cal_selected_day_);
        bool is_sun = (col == 0);

        lv_obj_t* dbtn = lv_btn_create(card);
        lv_obj_set_pos(dbtn, grid_x0 + col * cell_w + 1, grid_y0 + row * row_h);
        lv_obj_set_size(dbtn, btn_w, btn_h);
        lv_color_t bg = is_today ? ChronosAccent() : (is_sel ? C_PANEL_2 : C_PANEL);
        lv_color_t br = is_sel ? C_CYAN : (is_today ? ChronosAccent() : C_PANEL);
        StyleButton(dbtn, bg, br, 6);
        lv_obj_set_style_border_width(dbtn, (is_sel || is_today) ? 1 : 0, LV_PART_MAIN);
        lv_obj_set_style_pad_all(dbtn, 0, LV_PART_MAIN);

        char buf[16];
        snprintf(buf, sizeof(buf), "%d", day);
        lv_color_t txt_clr = is_today ? C_DARK : (is_sel ? C_CYAN : (is_sun ? C_RED : C_TEXT));
        lv_obj_t* lbl = lv_label_create(dbtn);
        lv_label_set_text(lbl, buf);
        lv_obj_set_style_text_font(lbl, FONT_12, LV_PART_MAIN);
        lv_obj_set_style_text_color(lbl, txt_clr, LV_PART_MAIN);
        lv_obj_center(lbl);

        lv_obj_set_user_data(dbtn, (void*)(intptr_t)day);
        lv_obj_add_event_cb(dbtn, [](lv_event_t* e) {
            if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
            auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(e));
            auto* target = (lv_obj_t*)lv_event_get_current_target(e);
            if (!self || !target) return;
            self->chronos_cal_selected_day_ = (int)(intptr_t)lv_obj_get_user_data(target);
            self->BuildCurrentPage();
        }, LV_EVENT_CLICKED, this);
    }

    if (!land) {
        MakeLabel(card, sel_buf, 10, cal_h - 28, cal_w - 84, 18, FONT_12, C_TEXT);
        lv_obj_t* today_btn = MakeButton(card, "Hari Ini", cal_w - 70, cal_h - 30, 62, 22,
                                         C_PANEL_2, ChronosAccent(), ChronosAccent(), FONT_10);
        lv_obj_add_event_cb(today_btn, jump_today_cb, LV_EVENT_CLICKED, this);
    }

    MakeBottomNav(root, PAGE_APPS);
}

void NovaDisplay::ChronosTimerStop() {
    if (chronos_timer_obj_) {
        lv_timer_del(chronos_timer_obj_);
        chronos_timer_obj_ = nullptr;
    }
    chronos_timer_running_ = false;
}

void NovaDisplay::ChronosTimerSet(int seconds) {
    ChronosTimerStop();
    chronos_timer_remaining_ = seconds;
    if (chronos_timer_lbl_ && lv_obj_is_valid(chronos_timer_lbl_)) {
        lv_label_set_text_fmt(chronos_timer_lbl_, "%02d:%02d", seconds / 60, seconds % 60);
    }
}

void NovaDisplay::ChronosTimerToggle() {
    if (chronos_timer_running_) {
        ChronosTimerStop();
        return;
    }
    if (chronos_timer_remaining_ <= 0) chronos_timer_remaining_ = 300;
    chronos_timer_running_ = true;
    chronos_timer_obj_ = lv_timer_create([](lv_timer_t* t) {
        auto* self = static_cast<NovaDisplay*>(lv_timer_get_user_data(t));
        if (!self) { lv_timer_del(t); return; }
        if (self->chronos_timer_remaining_ > 0) self->chronos_timer_remaining_--;
        if (self->chronos_timer_lbl_ && lv_obj_is_valid(self->chronos_timer_lbl_)) {
            lv_label_set_text_fmt(self->chronos_timer_lbl_, "%02d:%02d",
                                  self->chronos_timer_remaining_ / 60,
                                  self->chronos_timer_remaining_ % 60);
        }
        if (self->chronos_timer_remaining_ <= 0) {
            self->ChronosTimerStop();
        }
    }, 1000, this);
}

void NovaDisplay::BuildChronosTimer() {
    lv_obj_t* root = NewRoot();
    MakeHeader(root, "Timer");

    chronos_timer_lbl_ = MakeLabel(root, "00:00", 0, 54, 240, 60, &lv_font_montserrat_48, C_TEXT);
    lv_obj_set_style_text_align(chronos_timer_lbl_, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN);
    if (chronos_timer_remaining_ >= 0) {
        lv_label_set_text_fmt(chronos_timer_lbl_, "%02d:%02d",
                              chronos_timer_remaining_ / 60, chronos_timer_remaining_ % 60);
    }

    struct Preset { const char* label; int seconds; };
    const Preset presets[] = {{"1 MIN", 60}, {"5 MIN", 300}, {"10 MIN", 600}, {"25 MIN", 1500}};
    for (int i = 0; i < 4; i++) {
        lv_obj_t* b = MakeButton(root, presets[i].label, 14 + (i % 2) * 108, 124 + (i / 2) * 36,
                                 104, 30, C_PANEL_2, C_BORDER, C_TEXT, FONT_10);
        lv_obj_set_user_data(b, (void*)(intptr_t)presets[i].seconds);
        lv_obj_add_event_cb(b, [](lv_event_t* e) {
            auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(e));
            auto* target = (lv_obj_t*)lv_event_get_target(e);
            if (self && target) self->ChronosTimerSet((int)(intptr_t)lv_obj_get_user_data(target));
        }, LV_EVENT_CLICKED, this);
    }

    lv_obj_t* start = MakeButton(root, "START / STOP", 14, 204, 212, 38, C_PANEL_2, ChronosAccent(), C_TEXT, FONT_14);
    lv_obj_add_event_cb(start, [](lv_event_t* e) {
        auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(e));
        if (self) self->ChronosTimerToggle();
    }, LV_EVENT_CLICKED, this);
    lv_obj_t* reset = MakeButton(root, "RESET", 14, 250, 212, 32, C_PANEL_2, C_BORDER, C_TEXT, FONT_12);
    lv_obj_add_event_cb(reset, [](lv_event_t* e) {
        auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(e));
        if (self) self->ChronosTimerSet(0);
    }, LV_EVENT_CLICKED, this);

    MakeBottomNav(root, PAGE_APPS);
}
