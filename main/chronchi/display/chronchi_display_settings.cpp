#include "chronchi_display_internal.h"

namespace {
enum SettingsAction {
    SET_BRIGHTNESS = 0,
    SET_VOLUME,
    SET_THEME,
    SET_ASSISTANT,
};

void set_row_icon_height(lv_obj_t* image, const lv_image_dsc_t* dsc, int target_px) {
    int width = (dsc && dsc->header.w) ? (int)dsc->header.w : 64;
    lv_image_set_scale(image, (256 * target_px) / width);
}

lv_obj_t* add_settings_row(lv_obj_t* parent, ChronchiDisplay* owner,
                          const lv_image_dsc_t* icon_dsc, const char* text, int action) {
    lv_obj_t* row = lv_button_create(parent);
    lv_obj_set_size(row, 224, 44);
    lv_obj_set_style_radius(row, 8, 0);
    lv_obj_set_style_bg_color(row, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(row, LV_OPA_COVER, 0);
    lv_obj_set_style_border_color(row, lv_color_hex(0x3F3F46), 0);
    lv_obj_set_style_border_width(row, 1, 0);
    lv_obj_set_style_shadow_width(row, 0, 0);
    lv_obj_set_style_pad_all(row, 0, 0);
    lv_obj_clear_flag(row, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t* icon = lv_image_create(row);
    lv_image_set_src(icon, icon_dsc);
    set_row_icon_height(icon, icon_dsc, 26);
    lv_obj_align(icon, LV_ALIGN_LEFT_MID, 10, 0);

    lv_obj_t* label = lv_label_create(row);
    lv_label_set_text(label, text);
    lv_obj_set_style_text_font(label, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(label, lv_color_white(), 0);
    lv_obj_align(label, LV_ALIGN_LEFT_MID, 44, 0);

    lv_obj_set_user_data(row, (void*)(intptr_t)action);
    lv_obj_add_event_cb(row, [](lv_event_t* e) {
        auto* disp = static_cast<ChronchiDisplay*>(lv_event_get_user_data(e));
        auto* target = static_cast<lv_obj_t*>(lv_event_get_target(e));
        if (disp && target) {
            disp->onSettingsAction((int)(intptr_t)lv_obj_get_user_data(target));
        }
    }, LV_EVENT_CLICKED, owner);

    return row;
}
}  // namespace

void ChronchiDisplay::createSettingsScreen() {
    settings_screen_ = lv_obj_create(NULL);
    lv_obj_set_style_text_font(settings_screen_, &lv_font_montserrat_14, 0);
    lv_obj_set_size(settings_screen_, width_, height_);
    lv_obj_set_style_bg_color(settings_screen_, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(settings_screen_, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(settings_screen_, 0, 0);
    lv_obj_set_style_radius(settings_screen_, 0, 0);
    lv_obj_set_style_pad_all(settings_screen_, 0, 0);
    lv_obj_clear_flag(settings_screen_, LV_OBJ_FLAG_SCROLLABLE);

    settings_title_ = lv_label_create(settings_screen_);
    lv_label_set_text(settings_title_, "SETTINGS");
    lv_obj_set_style_text_font(settings_title_, &lv_font_montserrat_20, 0);
    lv_obj_align(settings_title_, LV_ALIGN_TOP_LEFT, 14, 40);

    settings_list_ = lv_obj_create(settings_screen_);
    lv_obj_set_pos(settings_list_, 8, 68);
    lv_obj_set_size(settings_list_, 224, 214);
    lv_obj_set_style_bg_opa(settings_list_, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(settings_list_, 0, 0);
    lv_obj_set_style_pad_all(settings_list_, 0, 0);
    lv_obj_set_style_pad_row(settings_list_, 6, 0);
    lv_obj_set_flex_flow(settings_list_, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(settings_list_, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_scroll_dir(settings_list_, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(settings_list_, LV_SCROLLBAR_MODE_OFF);

    add_settings_row(settings_list_, this, &chronos_img_brightness, "Brightness", SET_BRIGHTNESS);
    add_settings_row(settings_list_, this, &chronos_img_volume, "Volume", SET_VOLUME);
    add_settings_row(settings_list_, this, &chronos_img_watchface, "Theme Color", SET_THEME);

    // 24-hour switch row
    lv_obj_t* row = lv_button_create(settings_list_);
    lv_obj_set_size(row, 224, 44);
    lv_obj_set_style_radius(row, 8, 0);
    lv_obj_set_style_bg_color(row, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(row, LV_OPA_COVER, 0);
    lv_obj_set_style_border_color(row, lv_color_hex(0x3F3F46), 0);
    lv_obj_set_style_border_width(row, 1, 0);
    lv_obj_set_style_shadow_width(row, 0, 0);
    lv_obj_set_style_pad_all(row, 0, 0);
    lv_obj_clear_flag(row, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t* clock_icon = lv_image_create(row);
    lv_image_set_src(clock_icon, &chronos_img_timer);
    set_row_icon_height(clock_icon, &chronos_img_timer, 26);
    lv_obj_align(clock_icon, LV_ALIGN_LEFT_MID, 10, 0);

    lv_obj_t* clock_label = lv_label_create(row);
    lv_label_set_text(clock_label, "24-Hour Time");
    lv_obj_set_style_text_font(clock_label, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(clock_label, lv_color_white(), 0);
    lv_obj_align(clock_label, LV_ALIGN_LEFT_MID, 44, 0);

    settings_24h_switch_ = lv_switch_create(row);
    lv_obj_set_size(settings_24h_switch_, 40, 22);
    lv_obj_align(settings_24h_switch_, LV_ALIGN_RIGHT_MID, -10, 0);
    if (is_24h_format_) lv_obj_add_state(settings_24h_switch_, LV_STATE_CHECKED);
    lv_obj_add_event_cb(settings_24h_switch_, [](lv_event_t* e) {
        auto* disp = static_cast<ChronchiDisplay*>(lv_event_get_user_data(e));
        auto* sw = static_cast<lv_obj_t*>(lv_event_get_target(e));
        if (disp && sw) {
            disp->set24HourFormat(lv_obj_has_state(sw, LV_STATE_CHECKED));
        }
    }, LV_EVENT_VALUE_CHANGED, this);

    add_settings_row(settings_list_, this, &chronos_img_assistant, "XiaoZhi Assistant", SET_ASSISTANT);
}

void ChronchiDisplay::showSettings() {
    lv_lock();
    if (settings_24h_switch_ && lv_obj_is_valid(settings_24h_switch_)) {
        if (is_24h_format_) {
            lv_obj_add_state(settings_24h_switch_, LV_STATE_CHECKED);
        } else {
            lv_obj_remove_state(settings_24h_switch_, LV_STATE_CHECKED);
        }
    }
    setScreenState(SETTINGS);
    lv_unlock();
}

void ChronchiDisplay::onSettingsAction(int action) {
    switch (action) {
        case SET_BRIGHTNESS: showBrightnessOverlay(); break;
        case SET_VOLUME: showVolumeOverlay(); break;
        case SET_THEME: cycleTheme(); break;
        case SET_ASSISTANT: Board::GetInstance().SwitchToMode(0); break;
        default: break;
    }
}
