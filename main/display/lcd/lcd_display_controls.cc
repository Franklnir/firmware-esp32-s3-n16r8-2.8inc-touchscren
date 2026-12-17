#include "lcd_display_internal.h"

void LcdDisplay::SetBrightness(uint8_t brightness) {
    auto backlight = Board::GetInstance().GetBacklight();
    if (backlight) {
        backlight->SetBrightness(brightness);
    }
}

void LcdDisplay::CreateControlCenter() {
    auto screen = lv_screen_active();
    if (!screen)
        return;

    const auto eff = GetEffectiveUiThemeColors(0x0B1220, 0x141F31, 0x2B3B52, 0x63DDF2,
                                               header_icon_color_);
    uint32_t panel_hex = eff.panel_color;
    uint32_t panel2_hex = eff.panel2_color;
    uint32_t border_hex = eff.border_color;
    uint32_t text_hex = eff.text_color;
    uint32_t accent_hex = eff.accent_color;
    int chip_r = (eff.mode == UI_THEME_MODE_NEOBRUTALISM) ? 0
                 : (eff.mode == UI_THEME_MODE_EPAPER)     ? 2
                                                          : 6;
    int card_r = (eff.mode == UI_THEME_MODE_NEOBRUTALISM) ? 0
                 : (eff.mode == UI_THEME_MODE_EPAPER)     ? 2
                                                          : 12;
    int card_bw = (eff.mode == UI_THEME_MODE_NEOBRUTALISM) ? 2 : 1;

    // 1. Semi-transparent backdrop (click to dismiss)
    cp_backdrop_ = lv_obj_create(screen);
    lv_obj_set_size(cp_backdrop_, LV_HOR_RES, LV_VER_RES);
    lv_obj_set_style_bg_color(cp_backdrop_, lv_color_hex(eff.bar_color), 0);
    lv_obj_set_style_bg_opa(cp_backdrop_, LV_OPA_80, 0);
    lv_obj_set_style_border_width(cp_backdrop_, 0, 0);
    lv_obj_set_style_radius(cp_backdrop_, 0, 0);
    lv_obj_set_style_pad_all(cp_backdrop_, 0, 0);
    lv_obj_align(cp_backdrop_, LV_ALIGN_CENTER, 0, 0);
    lv_obj_add_flag(cp_backdrop_, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(cp_backdrop_, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(
        cp_backdrop_,
        [](lv_event_t* e) {
            auto display = static_cast<LcdDisplay*>(lv_event_get_user_data(e));
            display->ToggleControlCenter();
        },
        LV_EVENT_CLICKED, this);

    // 2. Control Drawer (Bottom half screen)
    cp_drawer_ = lv_obj_create(screen);
    lv_obj_set_size(cp_drawer_, LV_HOR_RES, 205);
    StyleLcdCardSurface(cp_drawer_, eff.mode, lv_color_hex(panel_hex), lv_color_hex(border_hex), 16,
                        false);
    lv_obj_set_style_pad_all(cp_drawer_, 6, 0);
    lv_obj_set_style_pad_row(cp_drawer_, 5, 0);
    lv_obj_set_flex_flow(cp_drawer_, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(cp_drawer_, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER);
    lv_obj_set_scrollbar_mode(cp_drawer_, LV_SCROLLBAR_MODE_OFF);
    lv_obj_align(cp_drawer_, LV_ALIGN_BOTTOM_MID, 0, 0);
    lv_obj_add_flag(cp_drawer_, LV_OBJ_FLAG_HIDDEN);

    // Top Grab Handle pill
    lv_obj_t* handle = lv_obj_create(cp_drawer_);
    lv_obj_set_size(handle, 32, 4);
    lv_obj_set_style_radius(handle, 2, 0);
    lv_obj_set_style_bg_color(handle, lv_color_hex(eff.muted_color), 0);
    lv_obj_set_style_border_width(handle, 0, 0);
    lv_obj_set_style_pad_all(handle, 0, 0);

    // Top Quick Info Row: Wi-Fi, Teks, Mode
    lv_obj_t* top_row = lv_obj_create(cp_drawer_);
    lv_obj_set_size(top_row, 228, 28);
    lv_obj_set_flex_flow(top_row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(top_row, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_bg_opa(top_row, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(top_row, 0, 0);
    lv_obj_set_style_pad_all(top_row, 0, 0);

    // Wi-Fi Chip
    lv_obj_t* wifi_chip = lv_button_create(top_row);
    lv_obj_set_size(wifi_chip, 72, 26);
    lv_obj_set_style_bg_color(wifi_chip, lv_color_hex(panel2_hex), 0);
    lv_obj_set_style_radius(wifi_chip, chip_r, 0);
    lv_obj_set_style_border_color(wifi_chip, lv_color_hex(border_hex), 0);
    lv_obj_set_style_border_width(wifi_chip, card_bw, 0);
    lv_obj_set_style_pad_all(wifi_chip, 2, 0);
    cp_wifi_label_ = lv_label_create(wifi_chip);
    lv_label_set_text(cp_wifi_label_, MATERIAL_SYMBOLS_WIFI " Wi-Fi");
    lv_obj_set_style_text_color(cp_wifi_label_,
                                (eff.mode == UI_THEME_MODE_EPAPER) ? lv_color_hex(text_hex)
                                                                   : lv_color_hex(0x16A34A),
                                0);
    lv_obj_center(cp_wifi_label_);
    lv_obj_add_event_cb(
        wifi_chip,
        [](lv_event_t* e) {
            auto display = static_cast<LcdDisplay*>(lv_event_get_user_data(e));
            display->HideControlCenter();
            display->ShowWifiConfigModal();
        },
        LV_EVENT_CLICKED, this);

    // Text Size Button Chip
    cp_text_size_btn_ = lv_button_create(top_row);
    lv_obj_set_size(cp_text_size_btn_, 72, 26);
    lv_obj_set_style_bg_color(cp_text_size_btn_, lv_color_hex(panel2_hex), 0);
    lv_obj_set_style_radius(cp_text_size_btn_, chip_r, 0);
    lv_obj_set_style_border_color(cp_text_size_btn_, lv_color_hex(border_hex), 0);
    lv_obj_set_style_border_width(cp_text_size_btn_, card_bw, 0);
    lv_obj_set_style_pad_all(cp_text_size_btn_, 2, 0);
    cp_text_size_label_ = lv_label_create(cp_text_size_btn_);
    lv_label_set_text(cp_text_size_label_, MATERIAL_SYMBOLS_EDIT_SQUARE " Teks");
    lv_obj_set_style_text_color(cp_text_size_label_, lv_color_hex(text_hex), 0);
    lv_obj_center(cp_text_size_label_);
    lv_obj_add_event_cb(
        cp_text_size_btn_,
        [](lv_event_t* e) {
            auto display = static_cast<LcdDisplay*>(lv_event_get_user_data(e));
            display->HideControlCenter();
            display->ShowTextSizeOverlay();
        },
        LV_EVENT_CLICKED, this);

    // Mode Switch Button Chip
    cp_mode_btn_ = lv_button_create(top_row);
    lv_obj_set_size(cp_mode_btn_, 72, 26);
    lv_obj_set_style_bg_color(cp_mode_btn_, lv_color_hex(accent_hex), 0);
    lv_obj_set_style_radius(cp_mode_btn_, chip_r, 0);
    lv_obj_set_style_border_color(cp_mode_btn_, lv_color_hex(border_hex), 0);
    lv_obj_set_style_border_width(cp_mode_btn_, card_bw, 0);
    lv_obj_set_style_pad_all(cp_mode_btn_, 2, 0);
    cp_mode_label_ = lv_label_create(cp_mode_btn_);
    Settings chronchi_set("chronchi", true);
    int current_mode = chronchi_set.GetInt("mode", 0);
    lv_label_set_text(cp_mode_label_, current_mode == 1 ? (MATERIAL_SYMBOLS_WATCH " Watch")
                                                        : (MATERIAL_SYMBOLS_ROBOT_2 " AI"));
    lv_obj_set_style_text_color(cp_mode_label_,
                                (eff.mode == UI_THEME_MODE_NEOBRUTALISM)
                                    ? lv_color_white()
                                    : GetContrastTextColor(lv_color_hex(accent_hex)),
                                0);
    lv_obj_center(cp_mode_label_);
    lv_obj_add_event_cb(
        cp_mode_btn_,
        [](lv_event_t* e) {
            (void)e;
            Settings set("chronchi", true);
            int cur = set.GetInt("mode", 0);
            int target = (cur == 1) ? 0 : 1;
            Board::GetInstance().SwitchToMode(target);
        },
        LV_EVENT_CLICKED, this);

    // Middle Row: Volume Slider, Brightness Slider, Layout Card
    lv_obj_t* mid_row = lv_obj_create(cp_drawer_);
    lv_obj_set_size(mid_row, 228, 108);
    lv_obj_set_flex_flow(mid_row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(mid_row, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_bg_opa(mid_row, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(mid_row, 0, 0);
    lv_obj_set_style_pad_all(mid_row, 0, 0);

    // 1. Speaker Volume Card (Vertical Slider)
    lv_obj_t* vol_card = lv_obj_create(mid_row);
    lv_obj_set_size(vol_card, 52, 104);
    lv_obj_set_style_bg_color(vol_card, lv_color_hex(panel2_hex), 0);
    lv_obj_set_style_radius(vol_card, card_r, 0);
    lv_obj_set_style_border_color(vol_card, lv_color_hex(border_hex), 0);
    lv_obj_set_style_border_width(vol_card, card_bw, 0);
    lv_obj_set_style_pad_all(vol_card, 3, 0);
    lv_obj_set_flex_flow(vol_card, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(vol_card, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER);

    auto codec = Board::GetInstance().GetAudioCodec();
    int cur_vol = codec ? codec->output_volume() : 80;

    cp_vol_label_ = lv_label_create(vol_card);
    lv_label_set_text_fmt(cp_vol_label_, "%d%%", cur_vol);
    lv_obj_set_style_text_color(cp_vol_label_, lv_color_hex(text_hex), 0);

    cp_vol_slider_ = lv_slider_create(vol_card);
    lv_obj_set_size(cp_vol_slider_, 22, 54);
    lv_slider_set_range(cp_vol_slider_, 0, 100);
    lv_slider_set_value(cp_vol_slider_, cur_vol, LV_ANIM_OFF);
    lv_obj_set_style_radius(cp_vol_slider_, (eff.mode == UI_THEME_MODE_NEOBRUTALISM) ? 0 : 8, 0);
    lv_obj_set_style_bg_color(cp_vol_slider_, lv_color_hex(panel_hex), 0);
    lv_obj_set_style_bg_color(cp_vol_slider_, lv_color_hex(accent_hex), LV_PART_INDICATOR);
    lv_obj_set_style_radius(cp_vol_slider_, (eff.mode == UI_THEME_MODE_NEOBRUTALISM) ? 0 : 8,
                            LV_PART_INDICATOR);
    lv_obj_set_style_bg_opa(cp_vol_slider_, LV_OPA_TRANSP, LV_PART_KNOB);
    lv_obj_set_style_pad_all(cp_vol_slider_, 0, LV_PART_KNOB);

    cp_vol_icon_ = lv_label_create(vol_card);
    lv_label_set_text(cp_vol_icon_,
                      cur_vol > 0 ? MATERIAL_SYMBOLS_VOLUME_UP : MATERIAL_SYMBOLS_VOLUME_OFF);
    lv_obj_set_style_text_color(cp_vol_icon_, lv_color_hex(accent_hex), 0);

    lv_obj_add_event_cb(
        cp_vol_slider_,
        [](lv_event_t* e) {
            auto display = static_cast<LcdDisplay*>(lv_event_get_user_data(e));
            auto slider = static_cast<lv_obj_t*>(lv_event_get_target(e));
            int val = lv_slider_get_value(slider);
            auto c = Board::GetInstance().GetAudioCodec();
            if (c)
                c->SetOutputVolume(val);
            if (display->cp_vol_label_)
                lv_label_set_text_fmt(display->cp_vol_label_, "%d%%", val);
            if (display->cp_vol_icon_) {
                lv_label_set_text(display->cp_vol_icon_, val > 0 ? MATERIAL_SYMBOLS_VOLUME_UP
                                                                 : MATERIAL_SYMBOLS_VOLUME_OFF);
            }
        },
        LV_EVENT_VALUE_CHANGED, this);

    // 2. Brightness Card (Vertical Slider)
    lv_obj_t* br_card = lv_obj_create(mid_row);
    lv_obj_set_size(br_card, 52, 104);
    lv_obj_set_style_bg_color(br_card, lv_color_hex(panel2_hex), 0);
    lv_obj_set_style_radius(br_card, card_r, 0);
    lv_obj_set_style_border_color(br_card, lv_color_hex(border_hex), 0);
    lv_obj_set_style_border_width(br_card, card_bw, 0);
    lv_obj_set_style_pad_all(br_card, 3, 0);
    lv_obj_set_flex_flow(br_card, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(br_card, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER);

    Settings disp_set("display", true);
    int cur_br = disp_set.GetInt("brightness", 70);

    cp_bright_label_ = lv_label_create(br_card);
    lv_label_set_text_fmt(cp_bright_label_, "%d%%", cur_br);
    lv_obj_set_style_text_color(cp_bright_label_, lv_color_hex(text_hex), 0);

    cp_bright_slider_ = lv_slider_create(br_card);
    lv_obj_set_size(cp_bright_slider_, 22, 54);
    lv_slider_set_range(cp_bright_slider_, 10, 100);
    lv_slider_set_value(cp_bright_slider_, cur_br, LV_ANIM_OFF);
    lv_obj_set_style_radius(cp_bright_slider_, (eff.mode == UI_THEME_MODE_NEOBRUTALISM) ? 0 : 8,
                            0);
    lv_obj_set_style_bg_color(cp_bright_slider_, lv_color_hex(panel_hex), 0);
    lv_obj_set_style_bg_color(cp_bright_slider_, lv_color_hex(0xD97706), LV_PART_INDICATOR);
    lv_obj_set_style_radius(cp_bright_slider_, (eff.mode == UI_THEME_MODE_NEOBRUTALISM) ? 0 : 8,
                            LV_PART_INDICATOR);
    lv_obj_set_style_bg_opa(cp_bright_slider_, LV_OPA_TRANSP, LV_PART_KNOB);
    lv_obj_set_style_pad_all(cp_bright_slider_, 0, LV_PART_KNOB);

    lv_obj_t* br_icon = lv_label_create(br_card);
    lv_label_set_text(br_icon, MATERIAL_SYMBOLS_BRIGHTNESS_6);
    lv_obj_set_style_text_color(br_icon,
                                (eff.mode == UI_THEME_MODE_EPAPER) ? lv_color_hex(text_hex)
                                                                   : lv_color_hex(0xD97706),
                                0);

    lv_obj_add_event_cb(
        cp_bright_slider_,
        [](lv_event_t* e) {
            auto display = static_cast<LcdDisplay*>(lv_event_get_user_data(e));
            auto slider = static_cast<lv_obj_t*>(lv_event_get_target(e));
            int val = lv_slider_get_value(slider);
            display->SetBrightness(val);
            Settings s("display", true);
            s.SetInt("brightness", val);
            if (display->cp_bright_label_)
                lv_label_set_text_fmt(display->cp_bright_label_, "%d%%", val);
        },
        LV_EVENT_VALUE_CHANGED, this);

    // 3. Layout Card (Thema 1 / Thema 2) — Warna Icon option removed to avoid theme conflicts
    lv_obj_t* act_card = lv_obj_create(mid_row);
    lv_obj_set_size(act_card, 110, 104);
    lv_obj_set_style_bg_color(act_card, lv_color_hex(panel2_hex), 0);
    lv_obj_set_style_radius(act_card, card_r, 0);
    lv_obj_set_style_border_color(act_card, lv_color_hex(border_hex), 0);
    lv_obj_set_style_border_width(act_card, card_bw, 0);
    lv_obj_set_style_pad_all(act_card, 6, 0);
    lv_obj_set_flex_flow(act_card, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(act_card, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER);

    // Button: Icon Thema (Click toggles between Thema 1 and Thema 2)
    cp_theme_icon_btn_ = lv_button_create(act_card);
    lv_obj_set_size(cp_theme_icon_btn_, 96, 88);
    lv_obj_set_style_radius(cp_theme_icon_btn_, chip_r, 0);
    lv_obj_set_style_bg_color(cp_theme_icon_btn_, lv_color_hex(panel_hex), 0);
    lv_obj_set_style_border_color(cp_theme_icon_btn_, lv_color_hex(border_hex), 0);
    lv_obj_set_style_border_width(cp_theme_icon_btn_, card_bw, 0);
    cp_theme_icon_label_ = lv_label_create(cp_theme_icon_btn_);
    if (ui_theme_id_ == 1) {
        lv_label_set_text(cp_theme_icon_label_, MATERIAL_SYMBOLS_EDIT_SQUARE "\nKe Thema 2");
        lv_obj_set_style_text_color(cp_theme_icon_label_, lv_color_hex(text_hex), 0);
    } else {
        lv_label_set_text(cp_theme_icon_label_, MATERIAL_SYMBOLS_ROBOT_2 "\nKe Thema 1");
        lv_obj_set_style_text_color(cp_theme_icon_label_, lv_color_hex(text_hex), 0);
    }
    lv_obj_set_style_text_align(cp_theme_icon_label_, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_center(cp_theme_icon_label_);

    lv_obj_add_event_cb(
        cp_theme_icon_btn_,
        [](lv_event_t* e) {
            auto display = static_cast<LcdDisplay*>(lv_event_get_user_data(e));
            display->HideControlCenter();
            lv_async_call(
                [](void* user_data) {
                    auto disp = static_cast<LcdDisplay*>(user_data);
                    int target = (disp->GetUiThemeId() == 1) ? 2 : 1;
                    disp->SetUiThemeId(target);
                    Application::GetInstance().PlaySound(Lang::Sounds::OGG_POPUP);
                },
                display);
        },
        LV_EVENT_CLICKED, this);
}

void LcdDisplay::ToggleControlCenter() {
    DisplayLockGuard lock(this);
    if (!cp_drawer_ || !cp_backdrop_)
        return;

    HideOverlays();

    cp_visible_ = !cp_visible_;
    if (cp_visible_) {
        UpdateControlCenterValues();
        lv_obj_remove_flag(cp_backdrop_, LV_OBJ_FLAG_HIDDEN);
        lv_obj_remove_flag(cp_drawer_, LV_OBJ_FLAG_HIDDEN);
        lv_obj_move_foreground(cp_backdrop_);
        lv_obj_move_foreground(cp_drawer_);
    } else {
        lv_obj_add_flag(cp_backdrop_, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(cp_drawer_, LV_OBJ_FLAG_HIDDEN);
    }
}

void LcdDisplay::UpdateControlCenterValues() {
    auto codec = Board::GetInstance().GetAudioCodec();
    if (codec && cp_vol_slider_) {
        int v = codec->output_volume();
        lv_slider_set_value(cp_vol_slider_, v, LV_ANIM_OFF);
        if (cp_vol_label_)
            lv_label_set_text_fmt(cp_vol_label_, "%d%%", v);
        if (cp_vol_icon_) {
            lv_label_set_text(cp_vol_icon_,
                              v > 0 ? MATERIAL_SYMBOLS_VOLUME_UP : MATERIAL_SYMBOLS_VOLUME_OFF);
        }
    }
    if (cp_bright_slider_) {
        Settings s("display", true);
        int b = s.GetInt("brightness", 70);
        lv_slider_set_value(cp_bright_slider_, b, LV_ANIM_OFF);
        if (cp_bright_label_)
            lv_label_set_text_fmt(cp_bright_label_, "%d%%", b);
    }
    if (cp_mode_label_) {
        Settings cs("chronchi", true);
        int m = cs.GetInt("mode", 0);
        lv_label_set_text(cp_mode_label_, m == 1 ? (MATERIAL_SYMBOLS_WATCH " Watch")
                                                 : (MATERIAL_SYMBOLS_ROBOT_2 " AI"));
    }
    if (cp_theme_icon_label_) {
        const auto eff = GetEffectiveUiThemeColors(0x0B1220, 0x141F31, 0x2B3B52, 0x63DDF2,
                                                   header_icon_color_);
        if (ui_theme_id_ == 1) {
            lv_label_set_text(cp_theme_icon_label_, MATERIAL_SYMBOLS_EDIT_SQUARE "\nKe Thema 2");
        } else {
            lv_label_set_text(cp_theme_icon_label_, MATERIAL_SYMBOLS_ROBOT_2 "\nKe Thema 1");
        }
        lv_obj_set_style_text_color(cp_theme_icon_label_, lv_color_hex(eff.text_color), 0);
    }
}

void LcdDisplay::CreateDirectOverlays() {
    auto screen = lv_screen_active();
    if (!screen)
        return;

    const auto eff = GetEffectiveUiThemeColors(0x0B1220, 0x141F31, 0x2B3B52, 0x63DDF2,
                                               header_icon_color_);
    uint32_t panel_hex = eff.panel_color;
    uint32_t panel2_hex = eff.panel2_color;
    uint32_t border_hex = eff.border_color;
    uint32_t accent_hex = eff.accent_color;
    uint32_t text_hex = eff.text_color;
    uint32_t muted_hex = eff.muted_color;
    int card_bw = (eff.mode == UI_THEME_MODE_NEOBRUTALISM) ? 2 : 1;

    // Common overlay backdrop (tap outside to dismiss)
    overlay_backdrop_ = lv_obj_create(screen);
    lv_obj_set_size(overlay_backdrop_, LV_HOR_RES, LV_VER_RES);
    lv_obj_set_style_bg_color(overlay_backdrop_, lv_color_hex(eff.bar_color), 0);
    lv_obj_set_style_bg_opa(overlay_backdrop_, LV_OPA_80, 0);
    lv_obj_set_style_border_width(overlay_backdrop_, 0, 0);
    lv_obj_set_style_radius(overlay_backdrop_, 0, 0);
    lv_obj_set_style_pad_all(overlay_backdrop_, 0, 0);
    lv_obj_align(overlay_backdrop_, LV_ALIGN_CENTER, 0, 0);
    lv_obj_add_flag(overlay_backdrop_, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(overlay_backdrop_, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(
        overlay_backdrop_,
        [](lv_event_t* e) {
            auto display = static_cast<LcdDisplay*>(lv_event_get_user_data(e));
            display->HideOverlays();
        },
        LV_EVENT_CLICKED, this);

    auto lvgl_theme = static_cast<LvglTheme*>(current_theme_);
    auto text_font = lvgl_theme ? lvgl_theme->text_font()->font() : nullptr;
    auto icon_font = lvgl_theme ? lvgl_theme->icon_font()->font() : nullptr;

    // --- 1. Volume Overlay Card ---
    vol_overlay_card_ = lv_obj_create(screen);
    lv_obj_set_size(vol_overlay_card_, 120, 195);
    lv_obj_align(vol_overlay_card_, LV_ALIGN_TOP_MID, 0, 36);
    StyleLcdCardSurface(vol_overlay_card_, eff.mode, lv_color_hex(panel_hex),
                        lv_color_hex(border_hex), 14, true);
    lv_obj_set_style_pad_all(vol_overlay_card_, 8, 0);
    lv_obj_set_style_pad_row(vol_overlay_card_, 4, 0);
    lv_obj_set_flex_flow(vol_overlay_card_, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(vol_overlay_card_, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER);
    lv_obj_set_scrollbar_mode(vol_overlay_card_, LV_SCROLLBAR_MODE_OFF);
    lv_obj_add_flag(vol_overlay_card_, LV_OBJ_FLAG_HIDDEN);

    // Header: Icon + Value
    lv_obj_t* vol_hdr = lv_obj_create(vol_overlay_card_);
    lv_obj_set_size(vol_hdr, 104, 26);
    lv_obj_set_style_bg_opa(vol_hdr, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(vol_hdr, 0, 0);
    lv_obj_set_style_pad_all(vol_hdr, 0, 0);
    lv_obj_set_flex_flow(vol_hdr, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(vol_hdr, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(vol_hdr, 6, 0);

    vol_overlay_icon_ = lv_label_create(vol_hdr);
    lv_label_set_text(vol_overlay_icon_, MATERIAL_SYMBOLS_VOLUME_UP);
    if (icon_font)
        lv_obj_set_style_text_font(vol_overlay_icon_, icon_font, 0);
    lv_obj_set_style_text_color(vol_overlay_icon_, lv_color_hex(accent_hex), 0);

    auto codec2 = Board::GetInstance().GetAudioCodec();
    int cur_vol2 = codec2 ? codec2->output_volume() : 80;

    vol_overlay_label_ = lv_label_create(vol_hdr);
    lv_label_set_text_fmt(vol_overlay_label_, "%d%%", cur_vol2);
    if (text_font)
        lv_obj_set_style_text_font(vol_overlay_label_, text_font, 0);
    lv_obj_set_style_text_color(vol_overlay_label_, lv_color_hex(text_hex), 0);

    // Large Vertical Slider: 46px wide x 120px tall
    vol_overlay_slider_ = lv_slider_create(vol_overlay_card_);
    lv_obj_set_size(vol_overlay_slider_, 46, 120);
    lv_slider_set_range(vol_overlay_slider_, 0, 100);
    lv_slider_set_value(vol_overlay_slider_, cur_vol2, LV_ANIM_OFF);
    lv_obj_set_style_radius(vol_overlay_slider_, (eff.mode == UI_THEME_MODE_NEOBRUTALISM) ? 0 : 10,
                            0);
    lv_obj_set_style_bg_color(vol_overlay_slider_, lv_color_hex(panel2_hex), 0);
    lv_obj_set_style_bg_color(vol_overlay_slider_, lv_color_hex(accent_hex), LV_PART_INDICATOR);
    lv_obj_set_style_radius(vol_overlay_slider_, (eff.mode == UI_THEME_MODE_NEOBRUTALISM) ? 0 : 10,
                            LV_PART_INDICATOR);
    lv_obj_set_style_bg_opa(vol_overlay_slider_, LV_OPA_TRANSP, LV_PART_KNOB);
    lv_obj_set_style_pad_all(vol_overlay_slider_, 0, LV_PART_KNOB);

    lv_obj_add_event_cb(
        vol_overlay_slider_,
        [](lv_event_t* e) {
            auto display = static_cast<LcdDisplay*>(lv_event_get_user_data(e));
            auto slider = static_cast<lv_obj_t*>(lv_event_get_target(e));
            int val = lv_slider_get_value(slider);
            auto c = Board::GetInstance().GetAudioCodec();
            if (c)
                c->SetOutputVolume(val);
            if (display->vol_overlay_label_)
                lv_label_set_text_fmt(display->vol_overlay_label_, "%d%%", val);
            if (display->vol_overlay_icon_) {
                lv_label_set_text(display->vol_overlay_icon_, val > 0
                                                                  ? MATERIAL_SYMBOLS_VOLUME_UP
                                                                  : MATERIAL_SYMBOLS_VOLUME_OFF);
            }
            if (display->mute_label_) {
                lv_label_set_text(display->mute_label_, val > 0 ? MATERIAL_SYMBOLS_VOLUME_UP
                                                                : MATERIAL_SYMBOLS_VOLUME_OFF);
            }
            if (display->cp_vol_slider_) {
                lv_slider_set_value(display->cp_vol_slider_, val, LV_ANIM_OFF);
            }
            if (display->cp_vol_label_) {
                lv_label_set_text_fmt(display->cp_vol_label_, "%d%%", val);
            }
        },
        LV_EVENT_VALUE_CHANGED, this);

    // Hint label
    lv_obj_t* vol_hint = lv_label_create(vol_overlay_card_);
    lv_label_set_text(vol_hint, "▲ Geser Ke Atas/Bawah ▼");
    lv_obj_set_style_text_color(vol_hint, lv_color_hex(muted_hex), 0);

    // --- 2. Brightness Overlay Card ---
    bright_overlay_card_ = lv_obj_create(screen);
    lv_obj_set_size(bright_overlay_card_, 120, 195);
    lv_obj_align(bright_overlay_card_, LV_ALIGN_TOP_MID, 0, 36);
    StyleLcdCardSurface(bright_overlay_card_, eff.mode, lv_color_hex(panel_hex),
                        lv_color_hex(border_hex), 14, true);
    lv_obj_set_style_pad_all(bright_overlay_card_, 8, 0);
    lv_obj_set_style_pad_row(bright_overlay_card_, 4, 0);
    lv_obj_set_flex_flow(bright_overlay_card_, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(bright_overlay_card_, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER);
    lv_obj_set_scrollbar_mode(bright_overlay_card_, LV_SCROLLBAR_MODE_OFF);
    lv_obj_add_flag(bright_overlay_card_, LV_OBJ_FLAG_HIDDEN);

    // Header: Icon + Value
    lv_obj_t* br_hdr = lv_obj_create(bright_overlay_card_);
    lv_obj_set_size(br_hdr, 104, 26);
    lv_obj_set_style_bg_opa(br_hdr, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(br_hdr, 0, 0);
    lv_obj_set_style_pad_all(br_hdr, 0, 0);
    lv_obj_set_flex_flow(br_hdr, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(br_hdr, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(br_hdr, 6, 0);

    lv_obj_t* br_icon2 = lv_label_create(br_hdr);
    lv_label_set_text(br_icon2, MATERIAL_SYMBOLS_BRIGHTNESS_6);
    if (icon_font)
        lv_obj_set_style_text_font(br_icon2, icon_font, 0);
    lv_obj_set_style_text_color(br_icon2,
                                (eff.mode == UI_THEME_MODE_EPAPER) ? lv_color_hex(text_hex)
                                                                   : lv_color_hex(0xD97706),
                                0);

    Settings disp_set2("display", true);
    int cur_br2 = disp_set2.GetInt("brightness", 70);

    bright_overlay_label_ = lv_label_create(br_hdr);
    lv_label_set_text_fmt(bright_overlay_label_, "%d%%", cur_br2);
    if (text_font)
        lv_obj_set_style_text_font(bright_overlay_label_, text_font, 0);
    lv_obj_set_style_text_color(bright_overlay_label_, lv_color_hex(text_hex), 0);

    // Large Vertical Slider: 46px wide x 120px tall
    bright_overlay_slider_ = lv_slider_create(bright_overlay_card_);
    lv_obj_set_size(bright_overlay_slider_, 46, 120);
    lv_slider_set_range(bright_overlay_slider_, 10, 100);
    lv_slider_set_value(bright_overlay_slider_, cur_br2, LV_ANIM_OFF);
    lv_obj_set_style_radius(bright_overlay_slider_, (eff.mode == UI_THEME_MODE_NEOBRUTALISM) ? 0 : 10,
                            0);
    lv_obj_set_style_bg_color(bright_overlay_slider_, lv_color_hex(panel2_hex), 0);
    lv_obj_set_style_bg_color(bright_overlay_slider_, lv_color_hex(0xD97706), LV_PART_INDICATOR);
    lv_obj_set_style_radius(bright_overlay_slider_, (eff.mode == UI_THEME_MODE_NEOBRUTALISM) ? 0 : 10,
                            LV_PART_INDICATOR);
    lv_obj_set_style_bg_opa(bright_overlay_slider_, LV_OPA_TRANSP, LV_PART_KNOB);
    lv_obj_set_style_pad_all(bright_overlay_slider_, 0, LV_PART_KNOB);

    lv_obj_add_event_cb(
        bright_overlay_slider_,
        [](lv_event_t* e) {
            auto display = static_cast<LcdDisplay*>(lv_event_get_user_data(e));
            auto slider = static_cast<lv_obj_t*>(lv_event_get_target(e));
            int val = lv_slider_get_value(slider);
            display->SetBrightness(val);
            Settings s("display", true);
            s.SetInt("brightness", val);
            if (display->bright_overlay_label_)
                lv_label_set_text_fmt(display->bright_overlay_label_, "%d%%", val);
            if (display->cp_bright_slider_) {
                lv_slider_set_value(display->cp_bright_slider_, val, LV_ANIM_OFF);
            }
            if (display->cp_bright_label_) {
                lv_label_set_text_fmt(display->cp_bright_label_, "%d%%", val);
            }
        },
        LV_EVENT_VALUE_CHANGED, this);

    // Hint label
    lv_obj_t* br_hint = lv_label_create(bright_overlay_card_);
    lv_label_set_text(br_hint, "▲ Geser Ke Atas/Bawah ▼");
    lv_obj_set_style_text_color(br_hint, lv_color_hex(muted_hex), 0);

    // --- 3. Text Size Overlay Card ---
    text_size_overlay_card_ = lv_obj_create(screen);
    lv_obj_set_size(text_size_overlay_card_, 200, 115);
    lv_obj_align(text_size_overlay_card_, LV_ALIGN_CENTER, 0, -10);
    StyleLcdCardSurface(text_size_overlay_card_, eff.mode, lv_color_hex(panel_hex),
                        lv_color_hex(border_hex), 14, true);
    lv_obj_set_style_pad_all(text_size_overlay_card_, 10, 0);
    lv_obj_set_flex_flow(text_size_overlay_card_, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(text_size_overlay_card_, LV_FLEX_ALIGN_SPACE_BETWEEN,
                          LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_scrollbar_mode(text_size_overlay_card_, LV_SCROLLBAR_MODE_OFF);
    lv_obj_add_flag(text_size_overlay_card_, LV_OBJ_FLAG_HIDDEN);

    // Title: "Ukuran Teks Chat"
    lv_obj_t* ts_hdr = lv_label_create(text_size_overlay_card_);
    lv_label_set_text(ts_hdr, MATERIAL_SYMBOLS_EDIT_SQUARE " Ukuran Teks Chat");
    lv_obj_set_style_text_color(ts_hdr, lv_color_hex(accent_hex), 0);
    lv_obj_set_style_text_font(ts_hdr, &font_noto_sans_basic_14_1, 0);

    // Control Row: [-] [ Val ] [+]
    lv_obj_t* ts_row = lv_obj_create(text_size_overlay_card_);
    lv_obj_set_size(ts_row, 180, 48);
    lv_obj_set_style_bg_opa(ts_row, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(ts_row, 0, 0);
    lv_obj_set_style_pad_all(ts_row, 0, 0);
    lv_obj_set_flex_flow(ts_row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(ts_row, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER);

    // Button Minus [-]
    lv_obj_t* btn_minus = lv_button_create(ts_row);
    lv_obj_set_size(btn_minus, 44, 40);
    lv_obj_set_style_radius(btn_minus, (eff.mode == UI_THEME_MODE_NEOBRUTALISM) ? 0 : 10, 0);
    lv_obj_set_style_bg_color(btn_minus, lv_color_hex(panel2_hex), 0);
    lv_obj_set_style_border_width(btn_minus, card_bw, 0);
    lv_obj_set_style_border_color(btn_minus, lv_color_hex(border_hex), 0);
    lv_obj_t* lbl_minus = lv_label_create(btn_minus);
    lv_label_set_text(lbl_minus, "-");
    lv_obj_set_style_text_font(lbl_minus, &font_noto_sans_basic_20_4, 0);
    lv_obj_set_style_text_color(lbl_minus, lv_color_hex(0xDC2626), 0);
    lv_obj_center(lbl_minus);
    lv_obj_add_event_cb(
        btn_minus,
        [](lv_event_t* e) {
            auto display = static_cast<LcdDisplay*>(lv_event_get_user_data(e));
            if (display->GetChatFontLevel() > 0) {
                display->SetChatFontLevel(display->GetChatFontLevel() - 1);
            }
        },
        LV_EVENT_CLICKED, this);

    // Center Value Label
    text_size_val_label_ = lv_label_create(ts_row);
    lv_obj_set_width(text_size_val_label_, 84);
    lv_obj_set_style_text_align(text_size_val_label_, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_color(text_size_val_label_, lv_color_hex(text_hex), 0);
    lv_obj_set_style_text_font(text_size_val_label_, &font_noto_sans_basic_14_1, 0);
    UpdateTextSizeOverlayUI();

    // Button Plus [+]
    lv_obj_t* btn_plus = lv_button_create(ts_row);
    lv_obj_set_size(btn_plus, 44, 40);
    lv_obj_set_style_radius(btn_plus, (eff.mode == UI_THEME_MODE_NEOBRUTALISM) ? 0 : 10, 0);
    lv_obj_set_style_bg_color(btn_plus, lv_color_hex(panel2_hex), 0);
    lv_obj_set_style_border_width(btn_plus, card_bw, 0);
    lv_obj_set_style_border_color(btn_plus, lv_color_hex(border_hex), 0);
    lv_obj_t* lbl_plus = lv_label_create(btn_plus);
    lv_label_set_text(lbl_plus, "+");
    lv_obj_set_style_text_font(lbl_plus, &font_noto_sans_basic_20_4, 0);
    lv_obj_set_style_text_color(lbl_plus, lv_color_hex(0x16A34A), 0);
    lv_obj_center(lbl_plus);
    lv_obj_add_event_cb(
        btn_plus,
        [](lv_event_t* e) {
            auto display = static_cast<LcdDisplay*>(lv_event_get_user_data(e));
            if (display->GetChatFontLevel() < 3) {
                display->SetChatFontLevel(display->GetChatFontLevel() + 1);
            }
        },
        LV_EVENT_CLICKED, this);

    // Subtitle Hint
    lv_obj_t* ts_hint = lv_label_create(text_size_overlay_card_);
    lv_label_set_text(ts_hint, "Batas: 14px - 30px");
    lv_obj_set_style_text_color(ts_hint, lv_color_hex(muted_hex), 0);
    lv_obj_set_style_text_font(ts_hint, &font_noto_sans_basic_14_1, 0);
}

void LcdDisplay::ShowVolumeOverlay() {
    DisplayLockGuard lock(this);
    if (!vol_overlay_card_ || !overlay_backdrop_)
        return;

    HideOverlays();
    if (cp_visible_)
        ToggleControlCenter();

    const auto eff = GetEffectiveUiThemeColors(0x0B1220, 0x141F31, 0x2B3B52, 0x63DDF2,
                                               header_icon_color_);
    StyleLcdCardSurface(vol_overlay_card_, eff.mode, lv_color_hex(eff.panel_color),
                        lv_color_hex(eff.border_color), 14, true);
    if (vol_overlay_slider_) {
        lv_obj_set_style_bg_color(vol_overlay_slider_, lv_color_hex(eff.panel2_color), 0);
        lv_obj_set_style_bg_color(vol_overlay_slider_, lv_color_hex(eff.accent_color),
                                  LV_PART_INDICATOR);
    }
    if (vol_overlay_icon_) {
        lv_obj_set_style_text_color(vol_overlay_icon_, lv_color_hex(eff.accent_color), 0);
    }

    auto codec = Board::GetInstance().GetAudioCodec();
    int cur_vol = codec ? codec->output_volume() : 80;
    if (vol_overlay_slider_)
        lv_slider_set_value(vol_overlay_slider_, cur_vol, LV_ANIM_OFF);
    if (vol_overlay_label_)
        lv_label_set_text_fmt(vol_overlay_label_, "%d%%", cur_vol);
    if (vol_overlay_icon_) {
        lv_label_set_text(vol_overlay_icon_,
                          cur_vol > 0 ? MATERIAL_SYMBOLS_VOLUME_UP : MATERIAL_SYMBOLS_VOLUME_OFF);
    }

    lv_obj_remove_flag(overlay_backdrop_, LV_OBJ_FLAG_HIDDEN);
    lv_obj_remove_flag(vol_overlay_card_, LV_OBJ_FLAG_HIDDEN);
    lv_obj_move_foreground(overlay_backdrop_);
    lv_obj_move_foreground(vol_overlay_card_);
    overlay_visible_ = true;
}

void LcdDisplay::ShowBrightnessOverlay() {
    DisplayLockGuard lock(this);
    if (!bright_overlay_card_ || !overlay_backdrop_)
        return;

    HideOverlays();
    if (cp_visible_)
        ToggleControlCenter();

    const auto eff = GetEffectiveUiThemeColors(0x0B1220, 0x141F31, 0x2B3B52, 0x63DDF2,
                                               header_icon_color_);
    StyleLcdCardSurface(bright_overlay_card_, eff.mode, lv_color_hex(eff.panel_color),
                        lv_color_hex(eff.border_color), 14, true);
    if (bright_overlay_slider_) {
        lv_obj_set_style_bg_color(bright_overlay_slider_, lv_color_hex(eff.panel2_color), 0);
    }

    Settings disp_set("display", true);
    int cur_br = disp_set.GetInt("brightness", 70);
    if (bright_overlay_slider_)
        lv_slider_set_value(bright_overlay_slider_, cur_br, LV_ANIM_OFF);
    if (bright_overlay_label_)
        lv_label_set_text_fmt(bright_overlay_label_, "%d%%", cur_br);

    lv_obj_remove_flag(overlay_backdrop_, LV_OBJ_FLAG_HIDDEN);
    lv_obj_remove_flag(bright_overlay_card_, LV_OBJ_FLAG_HIDDEN);
    lv_obj_move_foreground(overlay_backdrop_);
    lv_obj_move_foreground(bright_overlay_card_);
    overlay_visible_ = true;
}

void LcdDisplay::ShowTextSizeOverlay() {
    DisplayLockGuard lock(this);
    if (!text_size_overlay_card_ || !overlay_backdrop_)
        return;

    HideOverlays();
    if (cp_visible_)
        ToggleControlCenter();

    const auto eff = GetEffectiveUiThemeColors(0x0B1220, 0x141F31, 0x2B3B52, 0x63DDF2,
                                               header_icon_color_);
    StyleLcdCardSurface(text_size_overlay_card_, eff.mode, lv_color_hex(eff.panel_color),
                        lv_color_hex(eff.border_color), 14, true);

    UpdateTextSizeOverlayUI();

    lv_obj_remove_flag(overlay_backdrop_, LV_OBJ_FLAG_HIDDEN);
    lv_obj_remove_flag(text_size_overlay_card_, LV_OBJ_FLAG_HIDDEN);
    lv_obj_move_foreground(overlay_backdrop_);
    lv_obj_move_foreground(text_size_overlay_card_);
    overlay_visible_ = true;
}

void LcdDisplay::SetHeaderIconColor(uint32_t color_hex) {
    DisplayLockGuard lock(this);
    if (header_icon_color_ == color_hex)
        return;
    header_icon_color_ = color_hex;
    Settings disp_set("display", true);
    disp_set.SetInt("hdr_icon_clr", (int)color_hex);
    const auto eff = GetEffectiveUiThemeColors(0x0B1220, 0x141F31, 0x2B3B52, 0x63DDF2,
                                               header_icon_color_);
    lv_color_t clr = lv_color_hex(eff.header_icon_color);
    if (rot_icon_label_)
        lv_obj_set_style_text_color(rot_icon_label_, clr, 0);
    if (br_icon_label_)
        lv_obj_set_style_text_color(br_icon_label_, clr, 0);
    if (mute_label_)
        lv_obj_set_style_text_color(mute_label_, clr, 0);
    if (network_label_)
        lv_obj_set_style_text_color(network_label_, clr, 0);
    if (battery_label_)
        lv_obj_set_style_text_color(battery_label_, clr, 0);
    if (battery_pct_label_)
        lv_obj_set_style_text_color(battery_pct_label_, clr, 0);
    UpdateStatusBar(true);
    if (on_header_icon_color_changed_) {
        on_header_icon_color_changed_(color_hex);
    }
}

void LcdDisplay::CloseRecentAppsModal() {
    if (recent_apps_modal_ != nullptr) {
        lv_obj_del_async(recent_apps_modal_);
        recent_apps_modal_ = nullptr;
    }
}

void LcdDisplay::ShowRecentAppsModal() {
    DisplayLockGuard lock(this);
    CloseRecentAppsModal();
    if (overlay_backdrop_)
        lv_obj_add_flag(overlay_backdrop_, LV_OBJ_FLAG_HIDDEN);
    if (vol_overlay_card_)
        lv_obj_add_flag(vol_overlay_card_, LV_OBJ_FLAG_HIDDEN);
    if (bright_overlay_card_)
        lv_obj_add_flag(bright_overlay_card_, LV_OBJ_FLAG_HIDDEN);
    if (text_size_overlay_card_)
        lv_obj_add_flag(text_size_overlay_card_, LV_OBJ_FLAG_HIDDEN);
    overlay_visible_ = false;
    if (IsControlCenterVisible()) {
        ToggleControlCenter();
    }

    const auto eff = GetEffectiveUiThemeColors(0x0B1220, 0x1E293B, 0x334155, 0x63DDF2,
                                               header_icon_color_);
    uint32_t panel2_hex = eff.panel2_color;
    uint32_t border_hex = eff.border_color;
    uint32_t text_hex = eff.text_color;
    uint32_t muted_hex = eff.muted_color;
    int item_r = (eff.mode == UI_THEME_MODE_NEOBRUTALISM) ? 0
                 : (eff.mode == UI_THEME_MODE_EPAPER)     ? 2
                                                          : 10;
    int item_bw = (eff.mode == UI_THEME_MODE_NEOBRUTALISM) ? 2 : 1;

    auto screen = lv_screen_active();
    recent_apps_modal_ = lv_obj_create(screen);
    lv_obj_set_pos(recent_apps_modal_, 0, 0);
    lv_obj_set_size(recent_apps_modal_, LV_HOR_RES, LV_VER_RES);
    lv_obj_clear_flag(recent_apps_modal_, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(recent_apps_modal_, lv_color_hex(eff.bar_color), 0);
    lv_obj_set_style_bg_opa(recent_apps_modal_, LV_OPA_90, 0);
    lv_obj_set_style_border_width(recent_apps_modal_, 0, 0);
    lv_obj_set_style_radius(recent_apps_modal_, 0, 0);
    lv_obj_set_style_pad_all(recent_apps_modal_, 0, 0);

    // Header Title
    lv_obj_t* title_lbl = lv_label_create(recent_apps_modal_);
    lv_label_set_text(title_lbl, "APLIKASI TERBUKA");
    lv_obj_set_pos(title_lbl, 14, 10);
    lv_obj_set_style_text_color(title_lbl, lv_color_hex(text_hex), 0);

    lv_obj_t* sub_lbl = lv_label_create(recent_apps_modal_);
    lv_label_set_text(sub_lbl, "Ketuk aplikasi untuk beralih instan");
    lv_obj_set_pos(sub_lbl, 14, 28);
    lv_obj_set_style_text_color(sub_lbl, lv_color_hex(muted_hex), 0);

    LvglTheme* lvgl_theme = static_cast<LvglTheme*>(current_theme_);
    auto icon_font = lvgl_theme ? lvgl_theme->icon_font()->font() : &BUILTIN_ICON_FONT;

    int modal_w = LV_HOR_RES;
    int modal_h = LV_VER_RES;
    int list_w = (modal_w > 240) ? 280 : (modal_w - 20);
    int list_x = (modal_w - list_w) / 2;
    int list_h = (modal_h < 260) ? (modal_h - 88) : 230;

    // Close button (X)
    lv_obj_t* close_btn = lv_button_create(recent_apps_modal_);
    lv_obj_set_pos(close_btn, modal_w - 36, 8);
    lv_obj_set_size(close_btn, 26, 26);
    lv_obj_set_style_bg_color(close_btn, lv_color_hex(panel2_hex), 0);
    lv_obj_set_style_border_color(close_btn, lv_color_hex(border_hex), 0);
    lv_obj_set_style_border_width(close_btn, item_bw, 0);
    lv_obj_set_style_radius(close_btn, (eff.mode == UI_THEME_MODE_NEOBRUTALISM) ? 0 : 8, 0);
    lv_obj_set_style_pad_all(close_btn, 0, 0);
    lv_obj_t* close_lbl = lv_label_create(close_btn);
    lv_label_set_text(close_lbl, MATERIAL_SYMBOLS_CLOSE);
    lv_obj_set_style_text_font(close_lbl, icon_font, 0);
    lv_obj_set_style_text_color(close_lbl, lv_color_hex(0xDC2626), 0);
    lv_obj_center(close_lbl);
    lv_obj_add_event_cb(
        close_btn,
        [](lv_event_t* e) {
            auto display = static_cast<LcdDisplay*>(lv_event_get_user_data(e));
            if (display)
                display->CloseRecentAppsModal();
        },
        LV_EVENT_CLICKED, this);

    // Scrollable container for App Cards
    lv_obj_t* list = lv_obj_create(recent_apps_modal_);
    lv_obj_set_pos(list, list_x, 46);
    lv_obj_set_size(list, list_w, list_h);
    lv_obj_set_style_bg_opa(list, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(list, 0, 0);
    lv_obj_set_style_pad_all(list, 0, 0);
    lv_obj_set_scrollbar_mode(list, LV_SCROLLBAR_MODE_ACTIVE);
    lv_obj_set_scroll_dir(list, LV_DIR_VER);

    struct AppCardItem {
        const char* name;
        const char* desc;
        const char* icon;
        lv_color_t color;
        int action;  // 0: close (active xz), 1: watch, 2: nova os, 3: control center
    };

    const AppCardItem items[] = {
        {"Nova Mini OS", "Beranda & Dashboard HP", MATERIAL_SYMBOLS_HOME,
         (eff.mode == UI_THEME_MODE_EPAPER) ? lv_color_hex(text_hex) : lv_color_hex(0x00E5FF), 2},
        {"Xiaozhi AI", "Asisten Suara [Sedang Aktif]", MATERIAL_SYMBOLS_ROBOT_2,
         (eff.mode == UI_THEME_MODE_EPAPER) ? lv_color_hex(text_hex) : lv_color_hex(0x10B981), 0},
        {"Radio Streaming", "Stasiun Musik Online & Live", MATERIAL_SYMBOLS_HEADPHONES,
         (eff.mode == UI_THEME_MODE_EPAPER) ? lv_color_hex(text_hex) : lv_color_hex(0xEC4899), 2},
        {"Chronchi Watch", "Smartwatch & Kalender Pintar", MATERIAL_SYMBOLS_WATCH,
         (eff.mode == UI_THEME_MODE_EPAPER) ? lv_color_hex(text_hex) : lv_color_hex(0xF59E0B), 1},
        {"Control Center", "Pengaturan Cepat, Kecerahan & Vol", MATERIAL_SYMBOLS_SETTINGS,
         (eff.mode == UI_THEME_MODE_EPAPER) ? lv_color_hex(text_hex) : lv_color_hex(0xA855F7), 3}};

    const int total_items = sizeof(items) / sizeof(items[0]);
    for (int i = 0; i < total_items; ++i) {
        lv_obj_t* card = lv_button_create(list);
        lv_obj_set_pos(card, 0, i * 44);
        lv_obj_set_size(card, list_w - 14, 38);
        StyleLcdCardSurface(card, eff.mode, lv_color_hex(eff.panel_color), lv_color_hex(border_hex),
                            item_r, false);
        lv_obj_set_style_pad_all(card, 0, 0);

        // App Icon
        lv_obj_t* icon_lbl = lv_label_create(card);
        lv_label_set_text(icon_lbl, items[i].icon);
        lv_obj_set_style_text_font(icon_lbl, icon_font, 0);
        lv_obj_set_style_text_color(icon_lbl, items[i].color, 0);
        lv_obj_set_pos(icon_lbl, 8, 9);

        // Titles
        lv_obj_t* c_title = lv_label_create(card);
        lv_label_set_text(c_title, items[i].name);
        lv_obj_set_pos(c_title, 36, 4);
        lv_obj_set_size(c_title, list_w - 70, 17);
        lv_label_set_long_mode(c_title, LV_LABEL_LONG_DOT);
        lv_obj_set_style_text_color(c_title, lv_color_hex(text_hex), 0);

        lv_obj_t* c_desc = lv_label_create(card);
        lv_label_set_text(c_desc, items[i].desc);
        lv_obj_set_pos(c_desc, 36, 20);
        lv_obj_set_size(c_desc, list_w - 70, 14);
        lv_label_set_long_mode(c_desc, LV_LABEL_LONG_DOT);
        lv_obj_set_style_text_color(c_desc, lv_color_hex(muted_hex), 0);

        // Right arrow
        lv_obj_t* arr = lv_label_create(card);
        lv_label_set_text(arr, ">");
        lv_obj_set_pos(arr, list_w - 30, 10);
        lv_obj_set_style_text_color(arr, items[i].color, 0);

        lv_obj_set_user_data(card, (void*)(intptr_t)items[i].action);
        lv_obj_add_event_cb(
            card,
            [](lv_event_t* ev) {
                auto display = static_cast<LcdDisplay*>(lv_event_get_user_data(ev));
                if (!display)
                    return;
                int act = (int)(intptr_t)lv_obj_get_user_data((lv_obj_t*)lv_event_get_target(ev));
                display->CloseRecentAppsModal();
                if (act == 0) {
                    return;
                } else if (act == 1) {
                    Board::GetInstance().SwitchToMode(1);
                } else if (act == 2) {
                    Board::GetInstance().SwitchToMode(2);
                } else if (act == 3) {
                    display->ToggleControlCenter();
                }
            },
            LV_EVENT_CLICKED, this);
    }

    // Bottom Button: KEMBALI KE BERANDA NOVA
    lv_obj_t* home_btn_bar = lv_button_create(recent_apps_modal_);
    lv_obj_set_pos(home_btn_bar, list_x, modal_h - 36);
    lv_obj_set_size(home_btn_bar, list_w, 30);
    lv_obj_set_style_bg_color(home_btn_bar, lv_color_hex(eff.accent_color), 0);
    lv_obj_set_style_border_color(home_btn_bar, lv_color_hex(border_hex), 0);
    lv_obj_set_style_border_width(home_btn_bar, item_bw, 0);
    lv_obj_set_style_radius(home_btn_bar, (eff.mode == UI_THEME_MODE_NEOBRUTALISM) ? 0 : 8, 0);
    lv_obj_set_style_pad_all(home_btn_bar, 0, 0);
    lv_obj_t* btn_lbl = lv_label_create(home_btn_bar);
    lv_label_set_text(btn_lbl, "KEMBALI KE BERANDA NOVA");
    lv_obj_set_style_text_color(btn_lbl,
                                (eff.mode == UI_THEME_MODE_NEOBRUTALISM)
                                    ? lv_color_white()
                                    : GetContrastTextColor(lv_color_hex(eff.accent_color)),
                                0);
    lv_obj_center(btn_lbl);
    lv_obj_add_event_cb(
        home_btn_bar,
        [](lv_event_t* e) {
            auto display = static_cast<LcdDisplay*>(lv_event_get_user_data(e));
            if (display) {
                display->CloseRecentAppsModal();
                Board::GetInstance().SwitchToMode(2);
            }
        },
        LV_EVENT_CLICKED, this);
}

void LcdDisplay::HideOverlays() {
    DisplayLockGuard lock(this);
    if (overlay_backdrop_)
        lv_obj_add_flag(overlay_backdrop_, LV_OBJ_FLAG_HIDDEN);
    if (vol_overlay_card_)
        lv_obj_add_flag(vol_overlay_card_, LV_OBJ_FLAG_HIDDEN);
    if (bright_overlay_card_)
        lv_obj_add_flag(bright_overlay_card_, LV_OBJ_FLAG_HIDDEN);
    if (text_size_overlay_card_)
        lv_obj_add_flag(text_size_overlay_card_, LV_OBJ_FLAG_HIDDEN);
    CloseRecentAppsModal();
    overlay_visible_ = false;
}
