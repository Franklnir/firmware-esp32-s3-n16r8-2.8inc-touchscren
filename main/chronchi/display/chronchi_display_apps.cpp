#include "chronchi_display_internal.h"

namespace {
enum GridAction {
    GRID_WEATHER = 0,
    GRID_NOTIFICATIONS,
    GRID_MUSIC,
    GRID_STATUS,
    GRID_QR,
    GRID_WATCHFACE,
    GRID_BRIGHTNESS,
    GRID_VOLUME,
    GRID_SETTINGS,
    GRID_ASSISTANT,
    GRID_NOVA,
};

struct GridItem {
    const lv_image_dsc_t* icon;
    const char* label;
    int action;
};

void set_icon_height(lv_obj_t* image, const lv_image_dsc_t* dsc, int target_px) {
    int width = (dsc && dsc->header.w) ? (int)dsc->header.w : 64;
    lv_image_set_scale(image, (256 * target_px) / width);
}
}  // namespace

void ChronchiDisplay::createAppGridScreen() {
    app_grid_screen_ = lv_obj_create(NULL);
    lv_obj_set_style_text_font(app_grid_screen_, &lv_font_montserrat_14, 0);
    lv_obj_set_size(app_grid_screen_, width_, height_);
    lv_obj_set_style_bg_color(app_grid_screen_, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(app_grid_screen_, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(app_grid_screen_, 0, 0);
    lv_obj_set_style_radius(app_grid_screen_, 0, 0);
    lv_obj_set_style_pad_all(app_grid_screen_, 0, 0);
    lv_obj_clear_flag(app_grid_screen_, LV_OBJ_FLAG_SCROLLABLE);

    app_grid_title_ = lv_label_create(app_grid_screen_);
    lv_label_set_text(app_grid_title_, "APPS");
    lv_obj_set_style_text_font(app_grid_title_, &lv_font_montserrat_20, 0);
    lv_obj_align(app_grid_title_, LV_ALIGN_TOP_LEFT, 14, 40);

    app_grid_container_ = lv_obj_create(app_grid_screen_);
    lv_obj_set_pos(app_grid_container_, 8, 68);
    lv_obj_set_size(app_grid_container_, 224, 214);
    lv_obj_set_style_bg_opa(app_grid_container_, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(app_grid_container_, 0, 0);
    lv_obj_set_style_pad_all(app_grid_container_, 0, 0);
    lv_obj_set_style_pad_row(app_grid_container_, 8, 0);
    lv_obj_set_style_pad_column(app_grid_container_, 8, 0);
    lv_obj_set_flex_flow(app_grid_container_, LV_FLEX_FLOW_ROW_WRAP);
    lv_obj_set_flex_align(app_grid_container_, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
    lv_obj_set_scroll_dir(app_grid_container_, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(app_grid_container_, LV_SCROLLBAR_MODE_OFF);

    const GridItem items[] = {
        {&chronos_img_weather_app, "Weather", GRID_WEATHER},
        {&chronos_img_notifications, "Notifications", GRID_NOTIFICATIONS},
        {&chronos_img_music, "Music", GRID_MUSIC},
        {&chronos_img_status, "Status", GRID_STATUS},
        {&chronos_img_settings, "QR Pairing", GRID_QR},
        {&chronos_img_watchface, "Watchface", GRID_WATCHFACE},
        {&chronos_img_brightness, "Brightness", GRID_BRIGHTNESS},
        {&chronos_img_volume, "Volume", GRID_VOLUME},
        {&chronos_img_settings, "Settings", GRID_SETTINGS},
        {&chronos_img_assistant, "Assistant", GRID_ASSISTANT},
        {&chronos_img_watchface, "Nova OS", GRID_NOVA},
    };

    for (const auto& item : items) {
        lv_obj_t* tile = lv_button_create(app_grid_container_);
        lv_obj_set_size(tile, 104, 74);
        lv_obj_set_style_radius(tile, 10, 0);
        lv_obj_set_style_bg_color(tile, lv_color_black(), 0);
        lv_obj_set_style_bg_opa(tile, LV_OPA_COVER, 0);
        lv_obj_set_style_border_color(tile, lv_color_hex(0x3F3F46), 0);
        lv_obj_set_style_border_width(tile, 1, 0);
        lv_obj_set_style_shadow_width(tile, 0, 0);
        lv_obj_set_style_pad_all(tile, 0, 0);
        lv_obj_clear_flag(tile, LV_OBJ_FLAG_SCROLLABLE);

        lv_obj_t* icon = lv_image_create(tile);
        lv_image_set_src(icon, item.icon);
        set_icon_height(icon, item.icon, 52);
        lv_obj_align(icon, LV_ALIGN_CENTER, 0, -12);

        lv_obj_t* label = lv_label_create(tile);
        lv_label_set_text(label, item.label);
        lv_obj_set_width(label, 96);
        lv_label_set_long_mode(label, LV_LABEL_LONG_DOT);
        lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_set_style_text_font(label, &lv_font_montserrat_14, 0);
        lv_obj_set_style_text_color(label, lv_color_white(), 0);
        lv_obj_align(label, LV_ALIGN_BOTTOM_MID, 0, -8);

        lv_obj_set_user_data(tile, (void*)(intptr_t)item.action);
        lv_obj_add_event_cb(tile, [](lv_event_t* e) {
            auto* disp = static_cast<ChronchiDisplay*>(lv_event_get_user_data(e));
            auto* target = static_cast<lv_obj_t*>(lv_event_get_target(e));
            if (disp && target) {
                disp->onAppGridAction((int)(intptr_t)lv_obj_get_user_data(target));
            }
        }, LV_EVENT_CLICKED, this);
    }
}

void ChronchiDisplay::showAppGrid() {
    lv_lock();
    setScreenState(APP_GRID);
    lv_unlock();
}

void ChronchiDisplay::onAppGridAction(int action) {
    switch (action) {
        case GRID_WEATHER: setScreenState(WEATHER); break;
        case GRID_NOTIFICATIONS: setScreenState(NOTIFICATION); break;
        case GRID_MUSIC: setScreenState(MUSIC); break;
        case GRID_STATUS: setScreenState(STATUS); break;
        case GRID_QR: showQrPairing(); break;
        case GRID_WATCHFACE: cycleTheme(); break;
        case GRID_BRIGHTNESS: showBrightnessOverlay(); break;
        case GRID_VOLUME: showVolumeOverlay(); break;
        case GRID_SETTINGS: showSettings(); break;
        case GRID_ASSISTANT: Board::GetInstance().SwitchToMode(0); break;
        case GRID_NOVA: Board::GetInstance().SwitchToMode(2); break;
        default: break;
    }
}
