#include "nova_display_internal.h"
#include "faces_bridge.h"

lv_color_t C_BG = lv_color_hex(0x0B1220);
lv_color_t C_PANEL = lv_color_hex(0x141F31);
lv_color_t C_PANEL_2 = lv_color_hex(0x1A2940);
lv_color_t C_BORDER = lv_color_hex(0x2B3B52);
lv_color_t C_CYAN = lv_color_hex(0x63DDF2);  // Synchronized Accent Color
lv_color_t C_MINT = lv_color_hex(0x7DE0B5);
lv_color_t C_AMBER = lv_color_hex(0xFFC477);
lv_color_t C_VIOLET = lv_color_hex(0xB8A4FF);
lv_color_t C_RED = lv_color_hex(0xFF8195);
lv_color_t C_TEXT = lv_color_hex(0xF1F5FA);
lv_color_t C_MUTED = lv_color_hex(0x91A0B5);
lv_color_t C_DARK = lv_color_hex(0x0D1728);

static lv_color_t ContrastTextOn(lv_color_t bg) {
    uint32_t c = lv_color_to_int(bg);
    int r = (c >> 16) & 0xFF;
    int g = (c >> 8) & 0xFF;
    int b = c & 0xFF;
    int lum = (r * 299 + g * 587 + b * 114) / 1000;
    return (lum >= 145) ? lv_color_hex(0x0B1220) : lv_color_white();
}

static void StyleBarIconBtn(lv_obj_t* btn) {
    lv_obj_set_style_bg_opa(btn, LV_OPA_TRANSP, LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(btn, C_PANEL_2, LV_STATE_PRESSED);
    lv_obj_set_style_bg_opa(btn, LV_OPA_COVER, LV_STATE_PRESSED);
    lv_obj_set_style_border_width(btn, 0, LV_PART_MAIN);
    lv_obj_set_style_shadow_width(btn, 0, LV_PART_MAIN);
    lv_obj_set_style_radius(btn, 6, LV_PART_MAIN);
    lv_obj_set_style_pad_all(btn, 0, LV_PART_MAIN);
    lv_obj_set_style_outline_width(btn, 0, LV_PART_MAIN);
    lv_obj_clear_flag(btn, (lv_obj_flag_t)(LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_SCROLL_ON_FOCUS));
    lv_obj_add_flag(btn, LV_OBJ_FLAG_SCROLL_CHAIN);
}

static void ApplySurfaceTheme(uint8_t mode, lv_obj_t* obj, int w, int h, int radius,
                              bool has_border, bool interactive) {
    if (NovaDisplay::IsEpaperTheme(mode)) {
        int r = (radius > 0) ? 2 : 0;
        lv_obj_set_style_radius(obj, r, LV_PART_MAIN);
        lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, LV_STATE_DEFAULT);
        lv_obj_set_style_border_width(obj, has_border ? 1 : 0, LV_PART_MAIN);
        lv_obj_set_style_border_opa(obj, LV_OPA_COVER, LV_PART_MAIN);
        lv_obj_set_style_shadow_width(obj, 0, LV_PART_MAIN);
        return;
    }
    if (mode == NovaDisplay::UI_THEME_NEOBRUTALISM) {
        lv_obj_set_style_radius(obj, 0, LV_PART_MAIN);
        lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, LV_STATE_DEFAULT);
        bool card_sized = has_border && w >= 28 && h >= 16;
        lv_obj_set_style_border_width(obj, card_sized ? 2 : (has_border ? 1 : 0), LV_PART_MAIN);
        lv_obj_set_style_border_opa(obj, LV_OPA_COVER, LV_PART_MAIN);
        if (card_sized) {
            lv_obj_set_style_shadow_width(obj, 1, LV_PART_MAIN);
            lv_obj_set_style_shadow_spread(obj, 0, LV_PART_MAIN);
            lv_obj_set_style_shadow_ofs_x(obj, 3, LV_PART_MAIN);
            lv_obj_set_style_shadow_ofs_y(obj, 3, LV_PART_MAIN);
            lv_obj_set_style_shadow_color(obj, lv_color_black(), LV_PART_MAIN);
            lv_obj_set_style_shadow_opa(obj, LV_OPA_COVER, LV_PART_MAIN);
            if (interactive) {
                lv_obj_set_style_shadow_ofs_x(obj, 1, LV_STATE_PRESSED);
                lv_obj_set_style_shadow_ofs_y(obj, 1, LV_STATE_PRESSED);
            }
        } else {
            lv_obj_set_style_shadow_width(obj, 0, LV_PART_MAIN);
        }
        return;
    }
    if (mode == NovaDisplay::UI_THEME_GLASS) {
        int r = (radius > 0) ? (radius < 12 ? 12 : radius) : 0;
        lv_obj_set_style_radius(obj, r, LV_PART_MAIN);
        bool translucent = (w >= 20 && h >= 14);
        lv_obj_set_style_bg_opa(obj,
                                translucent ? (interactive ? LV_OPA_80 : LV_OPA_70) : LV_OPA_COVER,
                                LV_STATE_DEFAULT);
        lv_obj_set_style_border_width(obj, has_border ? 1 : 0, LV_PART_MAIN);
        lv_obj_set_style_border_opa(obj, LV_OPA_50, LV_PART_MAIN);
        lv_obj_set_style_shadow_width(obj, 0, LV_PART_MAIN);
        return;
    }
    if (mode == NovaDisplay::UI_THEME_CLEAN_LIGHT) {
        int r = (radius > 0) ? (radius < 10 ? 10 : radius) : 0;
        lv_obj_set_style_radius(obj, r, LV_PART_MAIN);
        lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, LV_STATE_DEFAULT);
        lv_obj_set_style_border_width(obj, has_border ? 1 : 0, LV_PART_MAIN);
        lv_obj_set_style_border_opa(obj, LV_OPA_70, LV_PART_MAIN);
        bool card_sized = has_border && w >= 32 && h >= 20;
        if (card_sized) {
            lv_obj_set_style_shadow_width(obj, 2, LV_PART_MAIN);
            lv_obj_set_style_shadow_spread(obj, 0, LV_PART_MAIN);
            lv_obj_set_style_shadow_ofs_x(obj, 0, LV_PART_MAIN);
            lv_obj_set_style_shadow_ofs_y(obj, 1, LV_PART_MAIN);
            lv_obj_set_style_shadow_color(obj, lv_color_hex(0x94A3B8), LV_PART_MAIN);
            lv_obj_set_style_shadow_opa(obj, LV_OPA_20, LV_PART_MAIN);
        } else {
            lv_obj_set_style_shadow_width(obj, 0, LV_PART_MAIN);
        }
        return;
    }
    if (mode == NovaDisplay::UI_THEME_AMOLED) {
        int r = (radius > 0) ? (radius > 6 ? 6 : radius) : 0;
        lv_obj_set_style_radius(obj, r, LV_PART_MAIN);
        lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, LV_STATE_DEFAULT);
        lv_obj_set_style_border_width(obj, has_border ? 1 : 0, LV_PART_MAIN);
        lv_obj_set_style_border_opa(obj, LV_OPA_COVER, LV_PART_MAIN);
        lv_obj_set_style_shadow_width(obj, 0, LV_PART_MAIN);
        return;
    }
    if (mode == NovaDisplay::UI_THEME_TERMINAL) {
        lv_obj_set_style_radius(obj, 0, LV_PART_MAIN);
        lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, LV_STATE_DEFAULT);
        lv_obj_set_style_border_width(obj, has_border ? 1 : 0, LV_PART_MAIN);
        lv_obj_set_style_border_opa(obj, LV_OPA_COVER, LV_PART_MAIN);
        lv_obj_set_style_shadow_width(obj, 0, LV_PART_MAIN);
        return;
    }
    if (mode == NovaDisplay::UI_THEME_NORD) {
        int r = (radius > 0) ? (radius < 8 ? 8 : radius) : 0;
        lv_obj_set_style_radius(obj, r, LV_PART_MAIN);
        lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, LV_STATE_DEFAULT);
        lv_obj_set_style_border_width(obj, has_border ? 1 : 0, LV_PART_MAIN);
        lv_obj_set_style_border_opa(obj, LV_OPA_70, LV_PART_MAIN);
        lv_obj_set_style_shadow_width(obj, 0, LV_PART_MAIN);
        return;
    }
    if (mode == NovaDisplay::UI_THEME_CYBERPUNK) {
        int r = (radius > 0) ? 3 : 0;
        lv_obj_set_style_radius(obj, r, LV_PART_MAIN);
        lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, LV_STATE_DEFAULT);
        lv_obj_set_style_border_width(obj, has_border ? 1 : 0, LV_PART_MAIN);
        lv_obj_set_style_border_opa(obj, LV_OPA_80, LV_PART_MAIN);
        lv_obj_set_style_shadow_width(obj, 0, LV_PART_MAIN);
        return;
    }
    if (mode == NovaDisplay::UI_THEME_COFFEE) {
        int r = (radius > 0) ? (radius < 10 ? 10 : radius) : 0;
        lv_obj_set_style_radius(obj, r, LV_PART_MAIN);
        lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, LV_STATE_DEFAULT);
        lv_obj_set_style_border_width(obj, has_border ? 1 : 0, LV_PART_MAIN);
        lv_obj_set_style_border_opa(obj, LV_OPA_80, LV_PART_MAIN);
        lv_obj_set_style_shadow_width(obj, 0, LV_PART_MAIN);
        return;
    }
    // UI_THEME_CUSTOM
    lv_obj_set_style_radius(obj, radius, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(obj, has_border ? 1 : 0, LV_PART_MAIN);
    lv_obj_set_style_border_opa(obj, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_shadow_width(obj, 0, LV_PART_MAIN);
}
NovaDisplay::NovaDisplay(const NovaCallbacks& callbacks) : callbacks_(callbacks) {
    Settings disp("display", true);
    header_icon_color_ = (uint32_t)disp.GetInt("hdr_icon_clr", 0xFFFFFF);
    int b_pct = disp.GetInt("brightness", -1);
    Settings prefs("nova", true);
    if (b_pct >= 0 && b_pct <= 100) {
        brightness_ = (uint8_t)((b_pct * 255) / 100);
    } else {
        brightness_ = (uint8_t)prefs.GetInt("bright", 210);
    }
    muted_ = prefs.GetInt("mute", 0) != 0;
    use_24hour_ = prefs.GetInt("24hour", 1) != 0;
    Settings chr_s("chronos", false);
    int nova_to = prefs.GetInt("timeout_idx", -1);
    timeout_idx_ =
        (uint8_t)((nova_to >= 0 && nova_to <= 6) ? nova_to : chr_s.GetInt("timeout_idx", 6));
    extreme_power_save_ = chr_s.GetInt("power", 0) != 0;
    chronos_face_ = prefs.GetInt("face", 0);
    chronos_accent_ = (uint32_t)prefs.GetInt("accent", 0x00E5FF);
    bat_style_ = (uint8_t)prefs.GetInt("bat_style", BAT_STYLE_ICON_PERCENT);
    if (bat_style_ > BAT_STYLE_PERCENT_ONLY)
        bat_style_ = BAT_STYLE_ICON_PERCENT;
    icon_color_mode_ = (uint8_t)prefs.GetInt("icon_mode", ICON_COLOR_MIXED);
    if (icon_color_mode_ > ICON_COLOR_THEME)
        icon_color_mode_ = ICON_COLOR_MIXED;
    ui_theme_mode_ = (uint8_t)prefs.GetInt("ui_theme", UI_THEME_CUSTOM);
    if (ui_theme_mode_ > UI_THEME_MAX)
        ui_theme_mode_ = UI_THEME_CUSTOM;

    Settings sys("system", true);
    language_idx_ = sys.GetInt("lang_idx", 0);
    timezone_idx_ = sys.GetInt("tz_idx", 0);

    contrast_level_ = GetCurrentContrastLevel();
    sharpness_level_ = GetCurrentSharpnessLevel();
    text_weight_ = GetCurrentTextWeightLevel();

    const auto* synced = GetCurrentSyncedTheme();
    if (synced) {
        ApplyTheme(synced->theme_name, false);
    }
    const auto* synced_bg = GetCurrentSyncedBg();
    if (synced_bg) {
        ApplyBackground(synced_bg->id, false);
    }
    UpdateResolvedTextColor();
    if (ui_theme_mode_ != UI_THEME_CUSTOM) {
        ApplyUiThemeMode(ui_theme_mode_, false);
    }

    if (callbacks_.get_volume) {
        saved_volume_ = callbacks_.get_volume();
        if (saved_volume_ <= 0)
            saved_volume_ = 75;
    }

    nav_icon_buf_ = (uint8_t*)heap_caps_malloc(96 * 96 * 2, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!nav_icon_buf_)
        nav_icon_buf_ = (uint8_t*)malloc(96 * 96 * 2);
    if (nav_icon_buf_) {
        memset(nav_icon_buf_, 0, 96 * 96 * 2);
        memset(&nav_icon_dsc_, 0, sizeof(nav_icon_dsc_));
        nav_icon_dsc_.header.magic = LV_IMAGE_HEADER_MAGIC;
        nav_icon_dsc_.header.cf = LV_COLOR_FORMAT_A8;
        nav_icon_dsc_.header.w = 96;
        nav_icon_dsc_.header.h = 96;
        nav_icon_dsc_.header.stride = 96;
        nav_icon_dsc_.data_size = 96 * 96;
        nav_icon_dsc_.data = nav_icon_buf_;
    }
}

void NovaDisplay::ApplyTheme(const std::string& theme_name, bool persist) {
    if (persist && ui_theme_mode_ != UI_THEME_CUSTOM)
        return;
    const auto* th = FindThemeByName(theme_name);
    if (!th)
        return;

    uint32_t eff_accent = ApplySharpnessToAccent(th->accent_color, sharpness_level_);
    C_CYAN = lv_color_hex(eff_accent);

    // If custom background was selected by user, keep it; otherwise use theme default
    Settings nova_s("nova", true);
    std::string saved_bg = nova_s.GetString("bg_id", "");
    uint32_t raw_bg = th->bg_color;
    uint32_t raw_panel = th->panel_color;
    uint32_t raw_panel2 = th->panel2_color;
    uint32_t raw_border = th->border_color;

    if (!saved_bg.empty()) {
        const auto* bg = FindBgById(saved_bg);
        if (bg) {
            raw_bg = bg->bg_color;
            raw_panel = bg->panel_color;
            raw_panel2 = bg->panel2_color;
            raw_border = bg->border_color;
        }
    }

    uint32_t eff_bg, eff_panel, eff_panel2, eff_border;
    ApplyContrastToThemeColors(raw_bg, raw_panel, raw_panel2, raw_border, contrast_level_, eff_bg,
                               eff_panel, eff_panel2, eff_border);

    C_BG = lv_color_hex(eff_bg);
    C_PANEL = lv_color_hex(eff_panel);
    C_PANEL_2 = lv_color_hex(eff_panel2);
    C_BORDER = lv_color_hex(eff_border);
    C_DARK = lv_color_hex(eff_bg);

    if (persist) {
        SyncThemeGlobal(th->theme_name);
    }

    UpdateResolvedTextColor();

    if (current_page_ != PAGE_SPLASH && width_ > 0) {
        BuildCurrentPage();
    }
}

void NovaDisplay::ApplyBackground(const std::string& bg_id, bool persist) {
    if (persist && ui_theme_mode_ != UI_THEME_CUSTOM)
        return;
    const auto* bg = FindBgById(bg_id);
    if (!bg)
        return;

    uint32_t eff_bg, eff_panel, eff_panel2, eff_border;
    ApplyContrastToThemeColors(bg->bg_color, bg->panel_color, bg->panel2_color, bg->border_color,
                               contrast_level_, eff_bg, eff_panel, eff_panel2, eff_border);

    C_BG = lv_color_hex(eff_bg);
    C_PANEL = lv_color_hex(eff_panel);
    C_PANEL_2 = lv_color_hex(eff_panel2);
    C_BORDER = lv_color_hex(eff_border);
    C_DARK = lv_color_hex(eff_bg);

    if (persist) {
        SyncBgGlobal(bg->id);
    }

    UpdateResolvedTextColor();

    if (current_page_ != PAGE_SPLASH && width_ > 0) {
        BuildCurrentPage();
    }
}

void NovaDisplay::ApplyContrast(int contrast, bool persist) {
    if (persist && ui_theme_mode_ != UI_THEME_CUSTOM)
        return;
    contrast_level_ = contrast;
    if (persist) {
        SetCurrentContrastLevel(contrast);
    }
    const auto* cur_bg = GetCurrentSyncedBg();
    if (cur_bg) {
        ApplyBackground(cur_bg->id, false);
    } else {
        ApplyTheme(GetCurrentThemeName(), false);
    }
}

int NovaDisplay::GetCurrentContrast() const { return contrast_level_; }

void NovaDisplay::ApplySharpness(int sharpness, bool persist) {
    if (persist && ui_theme_mode_ != UI_THEME_CUSTOM)
        return;
    sharpness_level_ = sharpness;
    if (persist) {
        SetCurrentSharpnessLevel(sharpness);
    }
    ApplyTheme(GetCurrentThemeName(), false);
}

int NovaDisplay::GetCurrentSharpness() const { return sharpness_level_; }

void NovaDisplay::ApplyTextWeight(int weight, bool persist) {
    if (persist && ui_theme_mode_ != UI_THEME_CUSTOM)
        return;
    text_weight_ = weight;
    if (persist) {
        SetCurrentTextWeightLevel(weight);
    }
    if (current_page_ != PAGE_SPLASH && width_ > 0) {
        BuildCurrentPage();
    }
}

int NovaDisplay::GetCurrentTextWeight() const {
    if (ui_theme_mode_ == UI_THEME_NEOBRUTALISM)
        return 1;
    if (ui_theme_mode_ != UI_THEME_CUSTOM)
        return 0;
    return text_weight_;
}

static void TextWeightDrawTaskCb(lv_event_t* e) {
    lv_draw_task_t* t = (lv_draw_task_t*)lv_event_get_param(e);
    if (!t || lv_draw_task_get_type(t) != LV_DRAW_TASK_TYPE_LABEL)
        return;
    auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(e));
    if (!self || self->GetCurrentTextWeight() <= 0)
        return;

    int weight = self->GetCurrentTextWeight();
    lv_draw_label_dsc_t* dsc = lv_draw_task_get_label_dsc(t);
    if (!dsc || !dsc->font || !dsc->text)
        return;

    // Do not apply faux bold to symbol/icon fonts
    if (dsc->font == FONT_ICON || dsc->font == &font_material_symbols_20_4 ||
        dsc->font == &font_material_symbols_30_4) {
        return;
    }

    lv_layer_t* layer = dsc->base.layer;
    if (!layer)
        layer = t->target_layer;
    if (!layer)
        return;
    lv_area_t coords = t->area;

    // Weight 1 (SEDANG / MEDIUM): duplicate shifted +1px horizontal (70% opacity)
    if (weight >= 1) {
        lv_draw_label_dsc_t dsc2 = *dsc;
        dsc2.base.obj = nullptr;
        dsc2.hint = nullptr;
        dsc2.ofs_x += 1;
        if (weight == 1)
            dsc2.opa = (dsc->opa * 7) / 10;
        lv_draw_label(layer, &dsc2, &coords);
    }
    // Weight 2 (TEBAL / BOLD): duplicate shifted +1px vertical (70% opacity for 2D boldness)
    if (weight >= 2) {
        lv_draw_label_dsc_t dsc3 = *dsc;
        dsc3.base.obj = nullptr;
        dsc3.hint = nullptr;
        dsc3.ofs_y += 1;
        if (weight == 2)
            dsc3.opa = (dsc->opa * 7) / 10;
        lv_draw_label(layer, &dsc3, &coords);
    }
    // Weight 3 (EKSTRA / HEAVY): duplicate shifted +1px diagonal (+1, +1)
    if (weight >= 3) {
        lv_draw_label_dsc_t dsc4 = *dsc;
        dsc4.base.obj = nullptr;
        dsc4.hint = nullptr;
        dsc4.ofs_x += 1;
        dsc4.ofs_y += 1;
        dsc4.opa = dsc->opa;
        lv_draw_label(layer, &dsc4, &coords);
    }
}

void NovaDisplay::ApplyTextWeightToObj(lv_obj_t* obj, lv_color_t color) {
    if (!obj)
        return;
    (void)color;
    lv_obj_add_flag(obj, LV_OBJ_FLAG_SEND_DRAW_TASK_EVENTS);
    lv_obj_add_event_cb(obj, TextWeightDrawTaskCb, LV_EVENT_DRAW_TASK_ADDED, this);
}

std::string NovaDisplay::GetCurrentBackgroundId() const {
    const auto* bg = GetCurrentSyncedBg();
    return bg ? bg->id : "midnight";
}

void NovaDisplay::UpdateResolvedTextColor() {
    if (ui_theme_mode_ != UI_THEME_CUSTOM)
        return;
    uint32_t text_hex = 0xF1F5FA;
    uint32_t muted_hex = 0x91A0B5;
    ResolveEffectiveTextColor(lv_color_to_int(C_BG), text_hex, muted_hex);
    C_TEXT = lv_color_hex(text_hex);
    C_MUTED = lv_color_hex(muted_hex);
}

uint32_t NovaDisplay::GetEffectiveHeaderIconColor() const {
    switch (ui_theme_mode_) {
        case UI_THEME_EPAPER:
            return 0x111111;
        case UI_THEME_EPAPER_ORANGE:
            return 0x1A0900;
        case UI_THEME_EPAPER_MATCHA:
            return 0x102115;
        case UI_THEME_NEOBRUTALISM:
            return 0x09090B;
        case UI_THEME_GLASS:
            return 0xE0F2FE;
        case UI_THEME_CLEAN_LIGHT:
            return 0x111827;
        case UI_THEME_AMOLED:
            return 0xFFFFFF;
        case UI_THEME_TERMINAL:
            return 0x39FF14;
        case UI_THEME_NORD:
            return 0xD8DEE9;
        case UI_THEME_CYBERPUNK:
            return 0x00F0FF;
        case UI_THEME_COFFEE:
            return 0xE6B17A;
        default:
            return header_icon_color_;
    }
}

const char* NovaDisplay::GetUiThemeName(uint8_t mode) const {
    switch (mode) {
        case UI_THEME_EPAPER:
            return "E-Paper Koran";
        case UI_THEME_EPAPER_ORANGE:
            return "E-Paper Orange";
        case UI_THEME_EPAPER_MATCHA:
            return "E-Paper Matcha";
        case UI_THEME_NEOBRUTALISM:
            return "NeoBrutalism";
        case UI_THEME_GLASS:
            return "Glassmorphism";
        case UI_THEME_CLEAN_LIGHT:
            return "Clean Light";
        case UI_THEME_AMOLED:
            return "AMOLED Stealth";
        case UI_THEME_TERMINAL:
            return "Retro Terminal";
        case UI_THEME_NORD:
            return "Nord Frost";
        case UI_THEME_CYBERPUNK:
            return "Cyberpunk Neon";
        case UI_THEME_COFFEE:
            return "Warm Coffee";
        default:
            return "Kustom";
    }
}

void NovaDisplay::ApplyUiThemeMode(uint8_t mode, bool persist) {
    if (mode > UI_THEME_MAX)
        mode = UI_THEME_CUSTOM;
    ui_theme_mode_ = mode;
    if (persist) {
        Settings prefs("nova", true);
        prefs.SetInt("ui_theme", (int)ui_theme_mode_);
    }

    if (ui_theme_mode_ == UI_THEME_EPAPER) {
        // Tema 1: E-Paper 1 — Koran Hitam-Putih (kertas newsprint + tinta hitam monokrom)
        C_BG = lv_color_hex(0xEBE6DB);
        C_PANEL = lv_color_hex(0xF5F2EA);
        C_PANEL_2 = lv_color_hex(0xDFD9CA);
        C_BORDER = lv_color_hex(0x181818);
        C_CYAN = lv_color_hex(0x111111);
        C_MINT = lv_color_hex(0x2B2B2B);
        C_AMBER = lv_color_hex(0x3D3A35);
        C_VIOLET = lv_color_hex(0x262626);
        C_RED = lv_color_hex(0x1F1F1F);
        C_TEXT = lv_color_hex(0x111111);
        C_MUTED = lv_color_hex(0x52504A);
        C_DARK = lv_color_hex(0xE0DACB);
    } else if (ui_theme_mode_ == UI_THEME_EPAPER_ORANGE) {
        // Tema 10: E-Paper 2 — Full Orange E-Ink (kertas oranye penuh + tinta gelap hangat)
        C_BG = lv_color_hex(0xF98B2B);
        C_PANEL = lv_color_hex(0xFDB366);
        C_PANEL_2 = lv_color_hex(0xEA7317);
        C_BORDER = lv_color_hex(0x220C00);
        C_CYAN = lv_color_hex(0x1A0900);
        C_MINT = lv_color_hex(0x3D1900);
        C_AMBER = lv_color_hex(0x6B2D00);
        C_VIOLET = lv_color_hex(0x4A1D00);
        C_RED = lv_color_hex(0x7C1D00);
        C_TEXT = lv_color_hex(0x1A0900);
        C_MUTED = lv_color_hex(0x5C2800);
        C_DARK = lv_color_hex(0xEE7A1A);
    } else if (ui_theme_mode_ == UI_THEME_EPAPER_MATCHA) {
        // Tema 11: E-Paper 3 — E-Ink Matcha / Sage (kertas hijau sage lembut + tinta gelap)
        C_BG = lv_color_hex(0xD6E4D2);
        C_PANEL = lv_color_hex(0xE8F1E5);
        C_PANEL_2 = lv_color_hex(0xC5D8BF);
        C_BORDER = lv_color_hex(0x14261A);
        C_CYAN = lv_color_hex(0x102115);
        C_MINT = lv_color_hex(0x1B5E3A);
        C_AMBER = lv_color_hex(0x3B523E);
        C_VIOLET = lv_color_hex(0x234231);
        C_RED = lv_color_hex(0x5C2424);
        C_TEXT = lv_color_hex(0x102115);
        C_MUTED = lv_color_hex(0x3E5947);
        C_DARK = lv_color_hex(0xC7DAC1);
    } else if (ui_theme_mode_ == UI_THEME_NEOBRUTALISM) {
        // Tema 2: NeoBrutalism (kuning krem cerah, kartu putih, outline hitam 2px)
        C_BG = lv_color_hex(0xFEF9C3);
        C_PANEL = lv_color_hex(0xFFFFFF);
        C_PANEL_2 = lv_color_hex(0xFDE047);
        C_BORDER = lv_color_hex(0x000000);
        C_CYAN = lv_color_hex(0xFF4D00);
        C_MINT = lv_color_hex(0x059669);
        C_AMBER = lv_color_hex(0xD97706);
        C_VIOLET = lv_color_hex(0x7C3AED);
        C_RED = lv_color_hex(0xDC2626);
        C_TEXT = lv_color_hex(0x09090B);
        C_MUTED = lv_color_hex(0x3F3F46);
        C_DARK = lv_color_hex(0xFACC15);
    } else if (ui_theme_mode_ == UI_THEME_GLASS) {
        // Tema 3: Glassmorphism (aurora indigo gelap, panel kaca frost, garis es)
        C_BG = lv_color_hex(0x0A1026);
        C_PANEL = lv_color_hex(0x1B2B4B);
        C_PANEL_2 = lv_color_hex(0x283E6B);
        C_BORDER = lv_color_hex(0x7DD3FC);
        C_CYAN = lv_color_hex(0x38BDF8);
        C_MINT = lv_color_hex(0x34D399);
        C_AMBER = lv_color_hex(0xFBBF24);
        C_VIOLET = lv_color_hex(0xC084FC);
        C_RED = lv_color_hex(0xFB7185);
        C_TEXT = lv_color_hex(0xF8FAFC);
        C_MUTED = lv_color_hex(0xBAE6FD);
        C_DARK = lv_color_hex(0x13203E);
    } else if (ui_theme_mode_ == UI_THEME_CLEAN_LIGHT) {
        // Tema 4: Clean Light (putih bersih ala iOS, kartu putih, aksen biru modern)
        C_BG = lv_color_hex(0xF2F4F8);
        C_PANEL = lv_color_hex(0xFFFFFF);
        C_PANEL_2 = lv_color_hex(0xE5ECF6);
        C_BORDER = lv_color_hex(0xD8E1EC);
        C_CYAN = lv_color_hex(0x007AFF);
        C_MINT = lv_color_hex(0x10B981);
        C_AMBER = lv_color_hex(0xD97706);
        C_VIOLET = lv_color_hex(0x6366F1);
        C_RED = lv_color_hex(0xEF4444);
        C_TEXT = lv_color_hex(0x111827);
        C_MUTED = lv_color_hex(0x64748B);
        C_DARK = lv_color_hex(0xF8FAFC);
    } else if (ui_theme_mode_ == UI_THEME_AMOLED) {
        // Tema 5: AMOLED Stealth (hitam pekat #000000, garis tipis presisi, cyan es)
        C_BG = lv_color_hex(0x000000);
        C_PANEL = lv_color_hex(0x0A0A0C);
        C_PANEL_2 = lv_color_hex(0x16181D);
        C_BORDER = lv_color_hex(0x262930);
        C_CYAN = lv_color_hex(0x00F0FF);
        C_MINT = lv_color_hex(0x00E676);
        C_AMBER = lv_color_hex(0xFFAB00);
        C_VIOLET = lv_color_hex(0xA78BFA);
        C_RED = lv_color_hex(0xFF3B5C);
        C_TEXT = lv_color_hex(0xFFFFFF);
        C_MUTED = lv_color_hex(0x71717A);
        C_DARK = lv_color_hex(0x000000);
    } else if (ui_theme_mode_ == UI_THEME_TERMINAL) {
        // Tema 6: Retro Terminal (CRT hitam-hijau fosfor, sudut tajam 0px)
        C_BG = lv_color_hex(0x020A04);
        C_PANEL = lv_color_hex(0x051408);
        C_PANEL_2 = lv_color_hex(0x0B2912);
        C_BORDER = lv_color_hex(0x1FA64B);
        C_CYAN = lv_color_hex(0x39FF14);
        C_MINT = lv_color_hex(0x00FF66);
        C_AMBER = lv_color_hex(0xCCFF00);
        C_VIOLET = lv_color_hex(0x4ADE80);
        C_RED = lv_color_hex(0xFF4444);
        C_TEXT = lv_color_hex(0x86FF9E);
        C_MUTED = lv_color_hex(0x3B8A4E);
        C_DARK = lv_color_hex(0x030F05);
    } else if (ui_theme_mode_ == UI_THEME_NORD) {
        // Tema 7: Nord Frost (biru-abu Skandinavia lembut & nyaman di mata)
        C_BG = lv_color_hex(0x2E3440);
        C_PANEL = lv_color_hex(0x3B4252);
        C_PANEL_2 = lv_color_hex(0x434C5E);
        C_BORDER = lv_color_hex(0x4C566A);
        C_CYAN = lv_color_hex(0x88C0D0);
        C_MINT = lv_color_hex(0xA3BE8C);
        C_AMBER = lv_color_hex(0xEBCB8B);
        C_VIOLET = lv_color_hex(0xB48EAD);
        C_RED = lv_color_hex(0xBF616A);
        C_TEXT = lv_color_hex(0xECEFF4);
        C_MUTED = lv_color_hex(0xA5B1C2);
        C_DARK = lv_color_hex(0x272C36);
    } else if (ui_theme_mode_ == UI_THEME_CYBERPUNK) {
        // Tema 8: Cyberpunk Neon (ungu gelap pekat, aksen magenta & garis cyan)
        C_BG = lv_color_hex(0x0D051A);
        C_PANEL = lv_color_hex(0x1A0B2E);
        C_PANEL_2 = lv_color_hex(0x2B124C);
        C_BORDER = lv_color_hex(0x00F0FF);
        C_CYAN = lv_color_hex(0xFF007F);
        C_MINT = lv_color_hex(0x00F5D4);
        C_AMBER = lv_color_hex(0xFFE600);
        C_VIOLET = lv_color_hex(0xC77DFF);
        C_RED = lv_color_hex(0xFF2A5F);
        C_TEXT = lv_color_hex(0xF5EEFF);
        C_MUTED = lv_color_hex(0xB39DDB);
        C_DARK = lv_color_hex(0x120624);
    } else if (ui_theme_mode_ == UI_THEME_COFFEE) {
        // Tema 9: Warm Coffee / Mocha (cokelat kopi hangat & krem keemasan)
        C_BG = lv_color_hex(0x1B120C);
        C_PANEL = lv_color_hex(0x291B12);
        C_PANEL_2 = lv_color_hex(0x3A271B);
        C_BORDER = lv_color_hex(0x5C3E2A);
        C_CYAN = lv_color_hex(0xE6B17A);
        C_MINT = lv_color_hex(0x8FBC8F);
        C_AMBER = lv_color_hex(0xF0A500);
        C_VIOLET = lv_color_hex(0xC89F9C);
        C_RED = lv_color_hex(0xD96B52);
        C_TEXT = lv_color_hex(0xF7EDE2);
        C_MUTED = lv_color_hex(0xB59B84);
        C_DARK = lv_color_hex(0x140D08);
    } else {
        // Kustom: pulihkan warna semantik default & preferensi kustom tersimpan
        C_MINT = lv_color_hex(0x7DE0B5);
        C_AMBER = lv_color_hex(0xFFC477);
        C_VIOLET = lv_color_hex(0xB8A4FF);
        C_RED = lv_color_hex(0xFF8195);
        const auto* synced = GetCurrentSyncedTheme();
        if (synced) {
            ApplyTheme(synced->theme_name, false);
        }
        const auto* synced_bg = GetCurrentSyncedBg();
        if (synced_bg) {
            ApplyBackground(synced_bg->id, false);
        }
        ui_theme_mode_ = UI_THEME_CUSTOM;
        UpdateResolvedTextColor();
    }

    if (current_page_ != PAGE_SPLASH && width_ > 0) {
        BuildCurrentPage();
    }
}

void NovaDisplay::ApplyHeaderIconColor(uint32_t color_hex, bool persist) {
    if (persist && ui_theme_mode_ != UI_THEME_CUSTOM)
        return;
    if (header_icon_color_ == color_hex && !persist)
        return;
    header_icon_color_ = color_hex;
    if (persist) {
        Settings disp("display", true);
        disp.SetInt("hdr_icon_clr", (int)color_hex);
        if (callbacks_.on_header_icon_color_changed) {
            callbacks_.on_header_icon_color_changed(color_hex);
        }
    }
    lv_color_t c = lv_color_hex(GetEffectiveHeaderIconColor());
    if (top_back_icon_)
        lv_obj_set_style_text_color(top_back_icon_, c, LV_PART_MAIN);
    if (top_rot_icon_)
        lv_obj_set_style_text_color(top_rot_icon_, c, LV_PART_MAIN);
    if (top_br_icon_)
        lv_obj_set_style_text_color(top_br_icon_, c, LV_PART_MAIN);
    if (top_bluetooth_icon_)
        lv_obj_set_style_text_color(top_bluetooth_icon_, c, LV_PART_MAIN);
    if (top_notif_icon_)
        lv_obj_set_style_text_color(top_notif_icon_, c, LV_PART_MAIN);
    if (top_notif_label_)
        lv_obj_set_style_text_color(top_notif_label_, c, LV_PART_MAIN);
    if (top_mute_icon_)
        lv_obj_set_style_text_color(top_mute_icon_, c, LV_PART_MAIN);
    if (top_wifi_icon_)
        lv_obj_set_style_text_color(top_wifi_icon_, c, LV_PART_MAIN);
    if (top_battery_icon_)
        lv_obj_set_style_text_color(top_battery_icon_, c, LV_PART_MAIN);
    if (top_battery_label_)
        lv_obj_set_style_text_color(top_battery_label_, c, LV_PART_MAIN);
    UpdateHeaderColorModalPreview();
}

void NovaDisplay::ApplyTextColor(const std::string& text_color_id, bool persist) {
    if (persist && ui_theme_mode_ != UI_THEME_CUSTOM)
        return;
    const auto* tc = FindTextColorById(text_color_id);
    if (!tc)
        return;

    if (persist) {
        SyncTextColorGlobal(tc->id);
    }

    UpdateResolvedTextColor();

    if (current_page_ != PAGE_SPLASH && width_ > 0) {
        BuildCurrentPage();
    }
}

std::string NovaDisplay::GetCurrentTextColorId() const {
    const auto* tc = GetCurrentSyncedTextColor();
    return tc ? tc->id : "auto";
}

void NovaDisplay::CycleTheme() {
    if (ui_theme_mode_ != UI_THEME_CUSTOM)
        return;
    size_t count = 0;
    const auto* table = GetThemeSyncTable(&count);
    const auto* cur = GetCurrentSyncedTheme();
    size_t cur_idx = 0;
    for (size_t i = 0; i < count; ++i) {
        if (cur && std::string(cur->theme_name) == table[i].theme_name) {
            cur_idx = i;
            break;
        }
    }
    size_t next_idx = (cur_idx + 1) % count;
    ApplyTheme(table[next_idx].theme_name, true);
}

std::string NovaDisplay::GetCurrentThemeName() const {
    const auto* cur = GetCurrentSyncedTheme();
    return cur ? cur->display_name : "Stabilo Hijau Neon";
}

bool NovaDisplay::IsNotifSoundEnabled() const {
    Settings audio_s("audio", true);
    return audio_s.GetInt("notif_snd_en", 1) != 0;
}

void NovaDisplay::SetNotifSoundEnabled(bool en) {
    Settings audio_s("audio", true);
    audio_s.SetInt("notif_snd_en", en ? 1 : 0);
}

int NovaDisplay::GetNotifSoundIndex() const {
    Settings audio_s("audio", true);
    return audio_s.GetInt("notif_snd_idx", 0);
}

void NovaDisplay::SetNotifSoundIndex(int idx) {
    if (idx < 0)
        idx = 0;
    if (idx > 5)
        idx = 5;
    Settings audio_s("audio", true);
    audio_s.SetInt("notif_snd_idx", idx);
}

void NovaDisplay::PreviewNotifSound(int idx) {
    if (idx < 0)
        idx = 0;
    if (idx > 5)
        idx = 5;
    StopOnlineAudioIfActive();
    if (callbacks_.play_sound) {
        callbacks_.play_sound(201 + idx);
    }
}

NovaDisplay::~NovaDisplay() {
    CloseDownloadModal(false);
    if (nav_icon_buf_) {
        free(nav_icon_buf_);
        nav_icon_buf_ = nullptr;
    }
}

void NovaDisplay::Init(int width, int height) {
    width_ = width;
    height_ = height;
    ESP_LOGI(TAG, "Initializing NOVA MINI OS on %dx%d display", width_, height_);

    static const char* kTimezonesEnv[] = {"WIB-7", "WITA-8", "WIT-9",
                                          "GMT0",  "JST-9",  "EST5EDT,M3.2.0,M11.1.0"};
    const char* tz = kTimezonesEnv[(timezone_idx_ >= 0 && timezone_idx_ < 6) ? timezone_idx_ : 0];
    setenv("TZ", tz, 1);
    tzset();

    if (!esp_sntp_enabled()) {
        esp_sntp_setoperatingmode(SNTP_OPMODE_POLL);
        esp_sntp_setservername(0, "id.pool.ntp.org");
        esp_sntp_setservername(1, "pool.ntp.org");
        esp_sntp_setservername(2, "time.google.com");
        esp_sntp_init();
        ntp_started_ = true;
    }

    ApplyExtremePowerSave(extreme_power_save_, false);

    current_page_ = PAGE_HOME;
    BuildCurrentPage();
}

void NovaDisplay::ClearDecoration(lv_obj_t* obj) {
    lv_obj_set_style_bg_opa(obj, LV_OPA_TRANSP, LV_PART_MAIN);
    lv_obj_set_style_border_width(obj, 0, LV_PART_MAIN);
    lv_obj_set_style_outline_width(obj, 0, LV_PART_MAIN);
    lv_obj_set_style_shadow_width(obj, 0, LV_PART_MAIN);
    lv_obj_set_style_pad_all(obj, 0, LV_PART_MAIN);
}

lv_obj_t* NovaDisplay::MakePanel(lv_obj_t* parent, int x, int y, int width, int height,
                                 lv_color_t fill, lv_color_t border, int radius) {
    lv_obj_t* obj = lv_obj_create(parent);
    lv_obj_set_pos(obj, x, y);
    lv_obj_set_size(obj, width, height);
    lv_obj_clear_flag(obj, (lv_obj_flag_t)(LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE));
    lv_obj_set_style_bg_color(obj, fill, LV_PART_MAIN);
    lv_obj_set_style_border_color(obj, border, LV_PART_MAIN);
    bool has_border = (lv_color_to_int(border) != lv_color_to_int(fill));
    ApplySurfaceTheme(ui_theme_mode_, obj, width, height, radius, has_border, false);
    lv_obj_set_style_pad_all(obj, 0, LV_PART_MAIN);
    return obj;
}

lv_obj_t* NovaDisplay::MakeLabel(lv_obj_t* parent, const char* text, int x, int y, int width,
                                 int height, const lv_font_t* font, lv_color_t color,
                                 lv_text_align_t align) {
    lv_obj_t* label = lv_label_create(parent);
    lv_label_set_text(label, text);
    lv_obj_set_pos(label, x, y);
    lv_obj_set_size(label, width, height);
    lv_obj_set_style_text_font(label, font, LV_PART_MAIN);
    lv_obj_set_style_text_color(label, color, LV_PART_MAIN);
    lv_obj_set_style_text_align(label, align, LV_PART_MAIN);
    ApplyTextWeightToObj(label, color);
    lv_obj_clear_flag(label, (lv_obj_flag_t)(LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE));
    return label;
}

lv_obj_t* NovaDisplay::MakeCenteredLabel(lv_obj_t* parent, const char* text, int x, int y,
                                         int width, int height, const lv_font_t* font,
                                         lv_color_t color) {
    return MakeLabel(parent, text, x, y, width, height, font, color, LV_TEXT_ALIGN_CENTER);
}

void NovaDisplay::StyleButton(lv_obj_t* button, lv_color_t fill, lv_color_t border, int radius) {
    lv_obj_set_style_bg_color(button, fill, LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(button, C_PANEL_2, LV_STATE_PRESSED);
    lv_obj_set_style_bg_opa(button, LV_OPA_COVER, LV_STATE_PRESSED);
    lv_obj_set_style_border_color(button, border, LV_PART_MAIN);
    lv_obj_set_style_border_color(
        button, IsEpaperTheme(ui_theme_mode_) ? C_BORDER : C_CYAN, LV_STATE_PRESSED);
    lv_obj_set_style_translate_y(button, 1, LV_STATE_PRESSED);
    int w = lv_obj_get_style_width(button, LV_PART_MAIN);
    int h = lv_obj_get_style_height(button, LV_PART_MAIN);
    ApplySurfaceTheme(ui_theme_mode_, button, w, h, radius, true, true);
    lv_obj_set_style_pad_all(button, 0, LV_PART_MAIN);
    lv_obj_set_style_outline_width(button, 0, LV_PART_MAIN);
    lv_obj_clear_flag(button,
                      (lv_obj_flag_t)(LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_SCROLL_ON_FOCUS));
    lv_obj_add_flag(button, LV_OBJ_FLAG_SCROLL_CHAIN);
}

void NovaDisplay::StyleKeyboard(lv_obj_t* kb) {
    if (!kb)
        return;
    int kb_r = (ui_theme_mode_ == UI_THEME_NEOBRUTALISM || ui_theme_mode_ == UI_THEME_TERMINAL) ? 0
               : IsEpaperTheme(ui_theme_mode_)                                                  ? 2
               : (ui_theme_mode_ == UI_THEME_CYBERPUNK)                                          ? 3
               : (ui_theme_mode_ == UI_THEME_CLEAN_LIGHT || ui_theme_mode_ == UI_THEME_COFFEE)   ? 10
                                                                                                 : 8;
    int key_r = (ui_theme_mode_ == UI_THEME_NEOBRUTALISM || ui_theme_mode_ == UI_THEME_TERMINAL) ? 0
                : IsEpaperTheme(ui_theme_mode_)                                                  ? 2
                : (ui_theme_mode_ == UI_THEME_CYBERPUNK)                                          ? 2
                : (ui_theme_mode_ == UI_THEME_CLEAN_LIGHT || ui_theme_mode_ == UI_THEME_COFFEE)   ? 6
                                                                                                  : 4;
    // Main container styling (follows active theme)
    lv_obj_set_style_bg_color(kb, C_DARK, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(kb, (ui_theme_mode_ == UI_THEME_GLASS) ? LV_OPA_90 : LV_OPA_COVER,
                            LV_PART_MAIN);
    lv_obj_set_style_border_width(kb, (ui_theme_mode_ == UI_THEME_NEOBRUTALISM) ? 2 : 1,
                                  LV_PART_MAIN);
    lv_obj_set_style_border_color(kb, C_BORDER, LV_PART_MAIN);
    lv_obj_set_style_radius(kb, kb_r, LV_PART_MAIN);
    lv_obj_set_style_pad_all(kb, 2, LV_PART_MAIN);
    lv_obj_set_style_pad_row(kb, 2, LV_PART_MAIN);
    lv_obj_set_style_pad_column(kb, 2, LV_PART_MAIN);

    // Key button items (LV_PART_ITEMS)
    lv_obj_set_style_bg_color(kb, C_PANEL, LV_PART_ITEMS);
    lv_obj_set_style_bg_opa(kb, LV_OPA_COVER, LV_PART_ITEMS);
    lv_obj_set_style_border_width(kb, 1, LV_PART_ITEMS);
    lv_obj_set_style_border_color(kb, C_BORDER, LV_PART_ITEMS);
    lv_obj_set_style_radius(kb, key_r, LV_PART_ITEMS);
    lv_obj_set_style_text_color(kb, C_TEXT, LV_PART_ITEMS);
    lv_obj_set_style_text_font(kb, FONT_12, LV_PART_ITEMS);
    lv_obj_set_style_shadow_width(kb, 0, LV_PART_ITEMS);

    // Pressed state (Active Theme Accent)
    lv_style_selector_t sel_pressed =
        (lv_style_selector_t)LV_PART_ITEMS | (lv_style_selector_t)LV_STATE_PRESSED;
    lv_obj_set_style_bg_color(kb, C_CYAN, sel_pressed);
    lv_obj_set_style_border_color(kb, C_BORDER, sel_pressed);
    lv_obj_set_style_text_color(kb, ContrastTextOn(C_CYAN), sel_pressed);
}

lv_obj_t* NovaDisplay::MakeButton(lv_obj_t* parent, const char* text, int x, int y, int width,
                                  int height, lv_color_t fill, lv_color_t border,
                                  lv_color_t text_color, const lv_font_t* font,
                                  lv_event_cb_t callback, void* user_data) {
    lv_obj_t* button = lv_btn_create(parent);
    lv_obj_set_pos(button, x, y);
    lv_obj_set_size(button, width, height);
    StyleButton(button, fill, border, 12);

    lv_obj_t* label = lv_label_create(button);
    lv_label_set_text(label, text);
    lv_obj_set_style_text_font(label, font, LV_PART_MAIN);
    lv_obj_set_style_text_color(label, text_color, LV_PART_MAIN);
    ApplyTextWeightToObj(label, text_color);
    lv_obj_center(label);
    if (callback) {
        lv_obj_add_event_cb(button, callback, LV_EVENT_CLICKED, user_data);
    }
    return button;
}

lv_obj_t* NovaDisplay::IconShape(lv_obj_t* parent, int x, int y, int width, int height,
                                 lv_color_t color, int radius, bool outline, int outline_width) {
    lv_obj_t* shape = lv_obj_create(parent);
    lv_obj_set_pos(shape, x, y);
    lv_obj_set_size(shape, width, height);
    lv_obj_clear_flag(shape, (lv_obj_flag_t)(LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE));
    lv_obj_set_style_radius(shape, radius, LV_PART_MAIN);
    lv_obj_set_style_shadow_width(shape, 0, LV_PART_MAIN);
    lv_obj_set_style_pad_all(shape, 0, LV_PART_MAIN);
    if (outline) {
        lv_obj_set_style_bg_opa(shape, LV_OPA_TRANSP, LV_PART_MAIN);
        lv_obj_set_style_border_color(shape, color, LV_PART_MAIN);
        lv_obj_set_style_border_width(shape, outline_width, LV_PART_MAIN);
    } else {
        lv_obj_set_style_bg_color(shape, color, LV_PART_MAIN);
        lv_obj_set_style_bg_opa(shape, LV_OPA_COVER, LV_PART_MAIN);
        lv_obj_set_style_border_width(shape, 0, LV_PART_MAIN);
    }
    return shape;
}

const lv_image_dsc_t* NovaGetScaledIconDsc(const lv_image_dsc_t* src, int target_px) {
    if (!src || !src->data || target_px <= 0)
        return src;
    int sw = (int)src->header.w;
    int sh = (int)src->header.h;
    if (sw <= 0 || sh <= 0)
        return src;
    if (sw <= target_px && sh <= target_px)
        return src;
    if (src->header.cf != LV_COLOR_FORMAT_RGB565A8)
        return src;
    if (src->data_size < (uint32_t)(sw * sh * 3))
        return src;

    struct ScaledIconEntry {
        const lv_image_dsc_t* src;
        int target_px;
        lv_image_dsc_t dsc;
    };
    static constexpr size_t kMaxCachedIcons = 96;
    static ScaledIconEntry cache[kMaxCachedIcons];
    static size_t cache_count = 0;

    for (size_t i = 0; i < cache_count; ++i) {
        if (cache[i].src == src && cache[i].target_px == target_px)
            return &cache[i].dsc;
    }
    if (cache_count >= kMaxCachedIcons)
        return src;

    int dw = target_px;
    int dh = target_px;
    if (sw > sh) {
        dh = std::max(1, (sh * target_px + sw / 2) / sw);
    } else if (sh > sw) {
        dw = std::max(1, (sw * target_px + sh / 2) / sh);
    }

    size_t rgb_bytes = (size_t)dw * (size_t)dh * 2;
    size_t alpha_bytes = (size_t)dw * (size_t)dh;
    size_t total_bytes = rgb_bytes + alpha_bytes;

    uint8_t* dst = (uint8_t*)heap_caps_malloc(total_bytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!dst)
        return src;

    const uint16_t* src_rgb = reinterpret_cast<const uint16_t*>(src->data);
    const uint8_t* src_a = src->data + (size_t)sw * (size_t)sh * 2;
    uint16_t* dst_rgb = reinterpret_cast<uint16_t*>(dst);
    uint8_t* dst_a = dst + rgb_bytes;

    // Area-weighted box filter downscale (alpha-premultiplied to prevent dark fringes)
    for (int dy = 0; dy < dh; ++dy) {
        int sy0 = (dy * sh) / dh;
        int sy1 = ((dy + 1) * sh + dh - 1) / dh;
        if (sy1 > sh) sy1 = sh;
        if (sy1 <= sy0) sy1 = sy0 + 1;

        for (int dx = 0; dx < dw; ++dx) {
            int sx0 = (dx * sw) / dw;
            int sx1 = ((dx + 1) * sw + dw - 1) / dw;
            if (sx1 > sw) sx1 = sw;
            if (sx1 <= sx0) sx1 = sx0 + 1;

            uint32_t sum_a = 0;
            uint32_t sum_r = 0;
            uint32_t sum_g = 0;
            uint32_t sum_b = 0;
            uint32_t count = 0;

            for (int sy = sy0; sy < sy1; ++sy) {
                int row_off = sy * sw;
                for (int sx = sx0; sx < sx1; ++sx) {
                    int idx = row_off + sx;
                    uint8_t a = src_a[idx];
                    sum_a += a;
                    if (a > 0) {
                        uint16_t px = src_rgb[idx];
                        uint32_t r = (px >> 11) & 0x1F;
                        uint32_t g = (px >> 5) & 0x3F;
                        uint32_t b = px & 0x1F;
                        sum_r += r * a;
                        sum_g += g * a;
                        sum_b += b * a;
                    }
                    count++;
                }
            }

            uint8_t out_a = (uint8_t)((sum_a + count / 2) / count);
            uint16_t out_px = 0;
            if (sum_a > 0) {
                uint32_t r = (sum_r + sum_a / 2) / sum_a;
                uint32_t g = (sum_g + sum_a / 2) / sum_a;
                uint32_t b = (sum_b + sum_a / 2) / sum_a;
                if (r > 31) r = 31;
                if (g > 63) g = 63;
                if (b > 31) b = 31;
                out_px = (uint16_t)((r << 11) | (g << 5) | b);
            }
            size_t di = (size_t)dy * (size_t)dw + (size_t)dx;
            dst_rgb[di] = out_px;
            dst_a[di] = out_a;
        }
    }

    ScaledIconEntry& entry = cache[cache_count++];
    entry.src = src;
    entry.target_px = target_px;
    std::memset(&entry.dsc, 0, sizeof(entry.dsc));
    entry.dsc.header.magic = LV_IMAGE_HEADER_MAGIC;
    entry.dsc.header.cf = LV_COLOR_FORMAT_RGB565A8;
    entry.dsc.header.w = (uint32_t)dw;
    entry.dsc.header.h = (uint32_t)dh;
    entry.dsc.header.stride = (uint32_t)(dw * 2);
    entry.dsc.data_size = (uint32_t)total_bytes;
    entry.dsc.data = dst;
    return &entry.dsc;
}

lv_obj_t* NovaDisplay::MakeIcon(lv_obj_t* parent, IconKind kind, int x, int y, lv_color_t color,
                                int size) {
    lv_obj_t* root = lv_obj_create(parent);
    lv_obj_set_pos(root, x, y);
    lv_obj_set_size(root, size, size);
    lv_obj_clear_flag(root, (lv_obj_flag_t)(LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE));
    ClearDecoration(root);

    // Chronos official icons. The container keeps its Nova position/size, so the
    // existing Nova layout is unchanged; only the icon artwork differs.
    const lv_image_dsc_t* chronos_png = nullptr;
    switch (kind) {
        case ICON_AI:
        case ICON_MIC:
            chronos_png = &chronos_img_assistant;
            break;
        case ICON_AUDIO:
            chronos_png = &chronos_img_volume;
            break;
        case ICON_MUSIC:
            chronos_png = &chronos_img_music;
            break;
        case ICON_FILES:
            chronos_png = &chronos_img_file_manager;
            break;
        case ICON_CHIP:
            chronos_png = &chronos_img_info;
            break;
        case ICON_CHRONOS:
            chronos_png = &chronos_img_watchface;
            break;
        case ICON_BRIGHTNESS:
            chronos_png = &chronos_img_brightness;
            break;
        case ICON_SETTINGS:
            chronos_png = &chronos_img_settings;
            break;
        case ICON_GAME:
            chronos_png = &chronos_img_game;
            break;
        case ICON_BATTERY:
            chronos_png = &chronos_img_status;
            break;
        case ICON_PHONE:
            chronos_png = &chronos_img_search;
            break;
        case ICON_CHAT:
            chronos_png = &chronos_img_notifications;
            break;
        case ICON_WEATHER:
            chronos_png = &chronos_img_weather_app;
            break;
        case ICON_CALENDAR:
            chronos_png = &chronos_img_calendar;
            break;
        case ICON_TIMER:
            chronos_png = &chronos_img_timer;
            break;
        case ICON_GYRO:
            chronos_png = &chronos_img_gyro;
            break;
        case ICON_INFO:
            chronos_png = &chronos_img_info;
            break;
        case ICON_WATCHFACE:
            chronos_png = &chronos_img_watchface;
            break;
        case ICON_NAV_ARROW:
        case ICON_NAV:
            chronos_png = &chronos_img_arrow;
            break;
        default:
            break;
    }
    if (chronos_png && !IsEpaperTheme(ui_theme_mode_)) {
        const lv_image_dsc_t* cached = NovaGetScaledIconDsc(chronos_png, size);
        lv_obj_t* img = lv_image_create(root);
        lv_image_set_src(img, cached);
        if (cached == chronos_png &&
            ((int)chronos_png->header.w != size || (int)chronos_png->header.h != size)) {
            lv_obj_set_size(img, size, size);
            lv_image_set_inner_align(img, LV_IMAGE_ALIGN_CONTAIN);
            lv_image_set_antialias(img, false);
        } else {
            lv_image_set_scale(img, LV_SCALE_NONE);
        }
        lv_obj_center(img);
        return root;
    }

    // Squircle icon badge for fallback Material Symbols so extra apps match the
    // dimensional, polished look of official Chronos PNG icons with zero extra RAM.
    lv_color_t glyph_color = color;
    if (size >= 22) {
        int badge_rad = (ui_theme_mode_ == UI_THEME_NEOBRUTALISM) ? 0
                        : IsEpaperTheme(ui_theme_mode_)           ? 2
                        : (size >= 28)                            ? 9
                                                                  : 7;
        lv_obj_set_style_radius(root, badge_rad, LV_PART_MAIN);
        lv_obj_set_style_bg_opa(root, LV_OPA_COVER, LV_PART_MAIN);
        if (IsEpaperTheme(ui_theme_mode_)) {
            lv_obj_set_style_bg_color(root, C_PANEL, LV_PART_MAIN);
            lv_obj_set_style_border_color(root, C_BORDER, LV_PART_MAIN);
            lv_obj_set_style_border_width(root, 1, LV_PART_MAIN);
            lv_obj_set_style_border_opa(root, LV_OPA_COVER, LV_PART_MAIN);
            glyph_color = C_TEXT;
        } else {
            lv_obj_set_style_bg_color(root, color, LV_PART_MAIN);
            lv_obj_set_style_bg_grad_color(root, lv_color_darken(color, LV_OPA_30), LV_PART_MAIN);
            lv_obj_set_style_bg_grad_dir(root, LV_GRAD_DIR_VER, LV_PART_MAIN);
            lv_obj_set_style_border_width(root, 1, LV_PART_MAIN);
            if (ui_theme_mode_ == UI_THEME_NEOBRUTALISM) {
                lv_obj_set_style_border_color(root, C_BORDER, LV_PART_MAIN);
                lv_obj_set_style_border_opa(root, LV_OPA_COVER, LV_PART_MAIN);
            } else {
                lv_obj_set_style_border_color(root, lv_color_lighten(color, LV_OPA_20),
                                              LV_PART_MAIN);
                lv_obj_set_style_border_opa(root, LV_OPA_40, LV_PART_MAIN);
            }
            glyph_color = ContrastTextOn(color);
        }
    }

    lv_obj_t* lbl = lv_label_create(root);
    lv_obj_set_style_text_font(lbl, FONT_ICON, LV_PART_MAIN);
    lv_obj_set_style_text_color(lbl, glyph_color, LV_PART_MAIN);
    lv_obj_center(lbl);

    const char* sym = MATERIAL_SYMBOLS_SETTINGS;
    switch (kind) {
        case ICON_AI:
            sym = MATERIAL_SYMBOLS_ROBOT_2;
            break;
        case ICON_WIFI:
            sym = MATERIAL_SYMBOLS_WIFI;
            break;
        case ICON_AUDIO:
            sym = MATERIAL_SYMBOLS_VOLUME_UP;
            break;
        case ICON_FILES:
            sym = MATERIAL_SYMBOLS_SD_CARD;
            break;
        case ICON_CHIP:
            sym = MATERIAL_SYMBOLS_MEMORY;
            break;
        case ICON_CHRONOS:
            sym = MATERIAL_SYMBOLS_SCHEDULE;
            break;
        case ICON_BRIGHTNESS:
            sym = MATERIAL_SYMBOLS_BRIGHTNESS_6;
            break;
        case ICON_SETTINGS:
            sym = MATERIAL_SYMBOLS_SETTINGS;
            break;
        case ICON_HOME:
            sym = MATERIAL_SYMBOLS_HOME;
            break;
        case ICON_APPS:
            sym = MATERIAL_SYMBOLS_PLAY_ARROW;
            break;
        case ICON_MIC:
            sym = MATERIAL_SYMBOLS_MIC;
            break;
        case ICON_BATTERY:
            sym = MATERIAL_SYMBOLS_BATTERY_ANDROID_FRAME_FULL;
            break;
        case ICON_REGION:
            sym = MATERIAL_SYMBOLS_LANGUAGE;
            break;
        case ICON_CALC:
            sym = MATERIAL_SYMBOLS_CALCULATE;
            break;
        case ICON_GAME:
            sym = MATERIAL_SYMBOLS_SPORTS_ESPORTS;
            break;
        case ICON_RADIO:
            sym = MATERIAL_SYMBOLS_HEADPHONES;
            break;
        case ICON_PIANO:
            sym = MATERIAL_SYMBOLS_MUSIC_NOTE;
            break;
        case ICON_DRAW:
            sym = MATERIAL_SYMBOLS_EDIT_SQUARE;
            break;
        case ICON_DASHBOARD:
            sym = MATERIAL_SYMBOLS_DEVICE_THERMOSTAT;
            break;
        case ICON_NAV:
            sym = MATERIAL_SYMBOLS_NAVIGATION;
            break;
        case ICON_CHAT:
            sym = MATERIAL_SYMBOLS_CHAT_BUBBLE;
            break;
        case ICON_WEATHER:
            sym = MATERIAL_SYMBOLS_DEVICE_THERMOSTAT;
            break;
        case ICON_PHONE:
            sym = MATERIAL_SYMBOLS_PHONE;
            break;
        case ICON_CALENDAR:
        case ICON_TIMER:
            sym = MATERIAL_SYMBOLS_SCHEDULE;
            break;
        case ICON_GYRO:
            sym = MATERIAL_SYMBOLS_SETTINGS;
            break;
        case ICON_NAV_ARROW:
            sym = MATERIAL_SYMBOLS_NAVIGATION;
            break;
        case ICON_MUSIC:
            sym = MATERIAL_SYMBOLS_MUSIC_NOTE;
            break;
        case ICON_INFO:
        case ICON_WATCHFACE:
            sym = MATERIAL_SYMBOLS_SETTINGS;
            break;
    }
    lv_label_set_text(lbl, sym);
    return root;
}

void OnNavClicked(lv_event_t* event) {
    if (lv_event_get_code(event) != LV_EVENT_CLICKED)
        return;
    lv_indev_t* indev = lv_indev_active();
    if (indev && lv_indev_get_scroll_obj(indev) != nullptr)
        return;
    lv_obj_t* btn = (lv_obj_t*)lv_event_get_current_target(event);
    if (!btn)
        btn = (lv_obj_t*)lv_event_get_target(event);
    if (btn && (lv_obj_is_scrolling(btn) ||
                (lv_obj_get_parent(btn) && lv_obj_is_scrolling(lv_obj_get_parent(btn)))))
        return;
    auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(event));
    if (!self)
        return;
    auto target = static_cast<NovaDisplay::Page>((intptr_t)lv_obj_get_user_data(btn));
    self->NavigateTo(target);
}

static void OnBackClicked(lv_event_t* event) {
    if (lv_event_get_code(event) != LV_EVENT_CLICKED)
        return;
    auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(event));
    if (self)
        self->GoBack();
}

static void OnHomeClicked(lv_event_t* event) {
    if (lv_event_get_code(event) != LV_EVENT_CLICKED)
        return;
    auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(event));
    if (self)
        self->NavigateRoot(NovaDisplay::PAGE_HOME);
}

static void OnRecentAppsClicked(lv_event_t* event) {
    if (lv_event_get_code(event) != LV_EVENT_CLICKED)
        return;
    auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(event));
    if (self)
        self->ShowRecentAppsModal();
}

void NovaDisplay::MakeHeader(lv_obj_t* root, const char* title, bool show_back) {
    lv_obj_t* bar = lv_obj_create(root);
    lv_obj_set_pos(bar, 0, 0);
    lv_obj_set_size(bar, width_, 36);
    lv_obj_add_flag(bar, LV_OBJ_FLAG_FLOATING);
    lv_obj_clear_flag(bar, (lv_obj_flag_t)(LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE));
    lv_obj_set_style_bg_color(bar, C_DARK, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(bar, (ui_theme_mode_ == UI_THEME_GLASS) ? LV_OPA_80 : LV_OPA_COVER,
                            LV_PART_MAIN);
    lv_obj_set_style_border_side(bar, LV_BORDER_SIDE_BOTTOM, LV_PART_MAIN);
    lv_obj_set_style_border_color(bar, C_BORDER, LV_PART_MAIN);
    lv_obj_set_style_border_width(bar, (ui_theme_mode_ == UI_THEME_NEOBRUTALISM) ? 2 : 1,
                                  LV_PART_MAIN);
    lv_obj_set_style_border_opa(bar, (ui_theme_mode_ == UI_THEME_GLASS) ? LV_OPA_50 : LV_OPA_COVER,
                                LV_PART_MAIN);
    lv_obj_set_style_radius(bar, 0, LV_PART_MAIN);
    lv_obj_set_style_pad_all(bar, 0, LV_PART_MAIN);

    // Make neutral header area tappable or swipeable downward to open Quick Drawer
    lv_obj_add_flag(bar, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(
        bar,
        [](lv_event_t* e) {
            auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(e));
            if (!self) return;
            lv_event_code_t code = lv_event_get_code(e);
            if (code == LV_EVENT_CLICKED) {
                self->ShowQuickDrawer();
            } else if (code == LV_EVENT_GESTURE) {
                if (lv_indev_get_gesture_dir(lv_indev_active()) == LV_DIR_BOTTOM) {
                    self->ShowQuickDrawer();
                }
            }
        },
        LV_EVENT_ALL, this);

    lv_color_t icon_clr = lv_color_hex(GetEffectiveHeaderIconColor());

    int title_x = 8;
    int title_w = 110;

    if (show_back) {
        lv_obj_t* back_btn = lv_btn_create(bar);
        lv_obj_set_pos(back_btn, 4, 7);
        lv_obj_set_size(back_btn, 22, 22);
        StyleButton(back_btn, C_PANEL, C_BORDER, 6);
        lv_obj_set_style_shadow_width(back_btn, 0, LV_PART_MAIN);
        lv_obj_set_style_pad_all(back_btn, 0, LV_PART_MAIN);
        lv_obj_set_ext_click_area(back_btn, 8);
        top_back_icon_ = lv_label_create(back_btn);
        lv_obj_clear_flag(top_back_icon_, LV_OBJ_FLAG_CLICKABLE);
        lv_label_set_text(top_back_icon_, MATERIAL_SYMBOLS_ARROW_BACK);
        lv_obj_set_style_text_font(top_back_icon_, FONT_ICON, LV_PART_MAIN);
        lv_obj_set_style_text_color(top_back_icon_, icon_clr, LV_PART_MAIN);
        lv_obj_center(top_back_icon_);
        lv_obj_add_event_cb(back_btn, OnBackClicked, LV_EVENT_CLICKED, this);

        // Screen Rotation Button on subpages too (pos x = 4 + 22 + 4 = 30)
        lv_obj_t* rot_btn = lv_btn_create(bar);
        lv_obj_set_pos(rot_btn, 30, 7);
        lv_obj_set_size(rot_btn, 22, 22);
        StyleBarIconBtn(rot_btn);
        lv_obj_set_ext_click_area(rot_btn, 8);
        top_rot_icon_ = lv_label_create(rot_btn);
        lv_obj_clear_flag(top_rot_icon_, LV_OBJ_FLAG_CLICKABLE);
        lv_label_set_text(top_rot_icon_, MATERIAL_SYMBOLS_REFRESH);
        lv_obj_set_style_text_font(top_rot_icon_, FONT_ICON, LV_PART_MAIN);
        lv_obj_set_style_text_color(top_rot_icon_, icon_clr, LV_PART_MAIN);
        lv_obj_center(top_rot_icon_);
        lv_obj_add_event_cb(
            rot_btn,
            [](lv_event_t* e) {
                (void)e;
                Board::GetInstance().RotateDisplay();
            },
            LV_EVENT_CLICKED, nullptr);

        title_x = 60;
        title_w = 74;
    } else {
        // Screen Rotation Button (Rotates display by 90 degrees)
        lv_obj_t* rot_btn = lv_btn_create(bar);
        lv_obj_set_pos(rot_btn, 4, 7);
        lv_obj_set_size(rot_btn, 22, 22);
        StyleBarIconBtn(rot_btn);
        lv_obj_set_ext_click_area(rot_btn, 8);
        top_rot_icon_ = lv_label_create(rot_btn);
        lv_obj_clear_flag(top_rot_icon_, LV_OBJ_FLAG_CLICKABLE);
        lv_label_set_text(top_rot_icon_, MATERIAL_SYMBOLS_REFRESH);
        lv_obj_set_style_text_font(top_rot_icon_, FONT_ICON, LV_PART_MAIN);
        lv_obj_set_style_text_color(top_rot_icon_, icon_clr, LV_PART_MAIN);
        lv_obj_center(top_rot_icon_);
        lv_obj_add_event_cb(
            rot_btn,
            [](lv_event_t* e) {
                (void)e;
                Board::GetInstance().RotateDisplay();
            },
            LV_EVENT_CLICKED, nullptr);

        // XiaoZhi Quick Brightness Button (pos x = 30, size 22x22, ext_click 8)
        lv_obj_t* br_btn = lv_btn_create(bar);
        lv_obj_set_pos(br_btn, 30, 7);
        lv_obj_set_size(br_btn, 22, 22);
        StyleBarIconBtn(br_btn);
        lv_obj_set_ext_click_area(br_btn, 8);
        top_br_icon_ = lv_label_create(br_btn);
        lv_obj_clear_flag(top_br_icon_, LV_OBJ_FLAG_CLICKABLE);
        lv_label_set_text(top_br_icon_, MATERIAL_SYMBOLS_BRIGHTNESS_6);
        lv_obj_set_style_text_font(top_br_icon_, FONT_ICON, LV_PART_MAIN);
        lv_obj_set_style_text_color(top_br_icon_, icon_clr, LV_PART_MAIN);
        lv_obj_center(top_br_icon_);
        lv_obj_add_event_cb(
            br_btn,
            [](lv_event_t* e) {
                if (lv_event_get_code(e) != LV_EVENT_CLICKED)
                    return;
                auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(e));
                if (self)
                    self->NavigateTo(PAGE_DISPLAY);
            },
            LV_EVENT_CLICKED, this);
        lv_obj_add_event_cb(
            br_btn,
            [](lv_event_t* e) {
                if (lv_event_get_code(e) == LV_EVENT_LONG_PRESSED) {
                    auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(e));
                    if (self && self->GetUiThemeMode() == UI_THEME_CUSTOM)
                        self->ShowHeaderColorModal();
                }
            },
            LV_EVENT_LONG_PRESSED, this);

        title_x = 60;
        title_w = 52;
    }

    // Dynamic right status bar layout based on bat_style_
    int bat_w = 48;
    if (bat_style_ == BAT_STYLE_ICON_ONLY) {
        bat_w = 22;
    } else if (bat_style_ == BAT_STYLE_PERCENT_ONLY) {
        bat_w = 34;
    }
    const int gap = 2;
    int bat_x = width_ - 4 - bat_w;
    int wifi_w = 22;
    int wifi_x = bat_x - gap - wifi_w;
    int vol_w = 22;
    int vol_x = wifi_x - gap - vol_w;
    int bt_w = 22;
    int bt_x = vol_x - gap - bt_w;

    if (current_page_ == PAGE_HOME) {
        // Homescreen: omits title text so status bar icons have clean, luxurious spacing without
        // overlap
        int notif_w = 22;
        int notif_x = bt_x - gap - notif_w;

        int notif_cnt = callbacks_.get_ble_notif_count ? callbacks_.get_ble_notif_count() : 0;
        top_notif_btn_ = lv_btn_create(bar);
        lv_obj_set_pos(top_notif_btn_, notif_x, 7);
        lv_obj_set_size(top_notif_btn_, notif_w, 22);
        StyleBarIconBtn(top_notif_btn_);

        top_notif_icon_ = lv_label_create(top_notif_btn_);
        lv_obj_clear_flag(top_notif_icon_, LV_OBJ_FLAG_CLICKABLE);
        lv_label_set_text(top_notif_icon_, MATERIAL_SYMBOLS_MAIL);
        lv_obj_set_style_text_font(top_notif_icon_, FONT_ICON, LV_PART_MAIN);
        lv_obj_set_style_text_color(top_notif_icon_, icon_clr, LV_PART_MAIN);
        lv_obj_center(top_notif_icon_);

        top_notif_label_ = lv_label_create(top_notif_btn_);
        lv_obj_clear_flag(top_notif_label_, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_style_text_font(top_notif_label_, FONT_10, LV_PART_MAIN);
        lv_obj_set_style_text_color(top_notif_label_, icon_clr, LV_PART_MAIN);
        lv_obj_set_pos(top_notif_label_, 14, 2);

        if (notif_cnt > 0) {
            char n_txt[16];
            snprintf(n_txt, sizeof(n_txt), "%d", notif_cnt);
            lv_label_set_text(top_notif_label_, n_txt);
            lv_obj_clear_flag(top_notif_label_, LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_label_set_text(top_notif_label_, "");
            lv_obj_add_flag(top_notif_label_, LV_OBJ_FLAG_HIDDEN);
        }

        lv_obj_add_event_cb(
            top_notif_btn_,
            [](lv_event_t* e) {
                if (lv_event_get_code(e) != LV_EVENT_CLICKED)
                    return;
                auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(e));
                if (self)
                    self->NavigateTo(PAGE_NOTIF);
            },
            LV_EVENT_CLICKED, this);
    } else {
        // Subpages: Show page title with ample room
        title_w = bt_x - title_x - 2;
        if (title_w < 30)
            title_w = 30;
        lv_obj_t* title_lbl =
            MakeLabel(bar, title, title_x, 8, title_w, 20, FONT_14, C_TEXT, LV_TEXT_ALIGN_LEFT);
        lv_label_set_long_mode(title_lbl, LV_LABEL_LONG_DOT);
    }

    // Right Status Bar Icons: Bluetooth -> Volume -> Wi-Fi -> Battery
    // 1. Bluetooth BLE (Tap -> info dialog)
    bool ble_connected = false;
    std::string ble_name, ble_mac;
    if (callbacks_.get_ble_status) {
        callbacks_.get_ble_status(ble_connected, ble_name, ble_mac);
    }
    lv_obj_t* bt_btn = lv_btn_create(bar);
    lv_obj_set_pos(bt_btn, bt_x, 7);
    lv_obj_set_size(bt_btn, bt_w, 22);
    StyleBarIconBtn(bt_btn);
    top_bluetooth_icon_ = lv_label_create(bt_btn);
    lv_obj_clear_flag(top_bluetooth_icon_, LV_OBJ_FLAG_CLICKABLE);
    lv_label_set_text(top_bluetooth_icon_, MATERIAL_SYMBOLS_BLUETOOTH);
    lv_obj_set_style_text_font(top_bluetooth_icon_, FONT_ICON, LV_PART_MAIN);
    lv_obj_set_style_text_color(top_bluetooth_icon_,
                                ble_connected ? lv_color_hex(0x22C55E) : icon_clr, LV_PART_MAIN);
    lv_obj_set_style_text_opa(top_bluetooth_icon_, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_center(top_bluetooth_icon_);
    lv_obj_add_event_cb(
        bt_btn,
        [](lv_event_t* e) {
            if (lv_event_get_code(e) != LV_EVENT_CLICKED)
                return;
            auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(e));
            if (self)
                self->ShowBluetoothModal();
        },
        LV_EVENT_CLICKED, this);

    // 2. Volume / Speaker (Tap -> PAGE_AUDIO)
    lv_obj_t* vol_btn = lv_btn_create(bar);
    lv_obj_set_pos(vol_btn, vol_x, 7);
    lv_obj_set_size(vol_btn, vol_w, 22);
    StyleBarIconBtn(vol_btn);
    top_mute_icon_ = lv_label_create(vol_btn);
    lv_obj_clear_flag(top_mute_icon_, LV_OBJ_FLAG_CLICKABLE);
    lv_label_set_text(top_mute_icon_,
                      muted_ ? MATERIAL_SYMBOLS_VOLUME_OFF : MATERIAL_SYMBOLS_VOLUME_UP);
    lv_obj_set_style_text_font(top_mute_icon_, FONT_ICON, LV_PART_MAIN);
    lv_obj_set_style_text_color(top_mute_icon_, icon_clr, LV_PART_MAIN);
    lv_obj_center(top_mute_icon_);
    lv_obj_set_user_data(vol_btn, (void*)(intptr_t)PAGE_AUDIO);
    lv_obj_add_event_cb(vol_btn, OnNavClicked, LV_EVENT_CLICKED, this);

    // 3. Wi-Fi (Tap -> PAGE_WIFI, reconnecting indicator if disconnected)
    esp_netif_ip_info_t ip_info;
    esp_netif_t* sta_netif = esp_netif_get_handle_from_ifkey("WIFI_STA_DEF");
    bool wifi_connected =
        (sta_netif && esp_netif_get_ip_info(sta_netif, &ip_info) == ESP_OK && ip_info.ip.addr != 0);

    lv_obj_t* wifi_btn = lv_btn_create(bar);
    lv_obj_set_pos(wifi_btn, wifi_x, 7);
    lv_obj_set_size(wifi_btn, wifi_w, 22);
    StyleBarIconBtn(wifi_btn);
    top_wifi_icon_ = lv_label_create(wifi_btn);
    lv_obj_clear_flag(top_wifi_icon_, LV_OBJ_FLAG_CLICKABLE);
    lv_label_set_text(top_wifi_icon_,
                      wifi_connected ? MATERIAL_SYMBOLS_WIFI : MATERIAL_SYMBOLS_REFRESH);
    lv_obj_set_style_text_font(top_wifi_icon_, FONT_ICON, LV_PART_MAIN);
    lv_obj_set_style_text_color(top_wifi_icon_, icon_clr, LV_PART_MAIN);
    lv_obj_center(top_wifi_icon_);
    lv_obj_set_user_data(wifi_btn, (void*)(intptr_t)PAGE_WIFI);
    lv_obj_add_event_cb(wifi_btn, OnNavClicked, LV_EVENT_CLICKED, this);

    // 4. Battery (Tap -> PAGE_BATTERY)
    int bat_lvl = 100, bat_mv = 0, bat_raw = 0;
    bool bat_chg = false;
    if (callbacks_.get_battery)
        callbacks_.get_battery(bat_lvl, bat_chg, bat_mv, bat_raw);

    lv_obj_t* bat_btn = lv_btn_create(bar);
    lv_obj_set_pos(bat_btn, bat_x, 7);
    lv_obj_set_size(bat_btn, bat_w, 22);
    StyleBarIconBtn(bat_btn);

    top_battery_icon_ = lv_label_create(bat_btn);
    lv_obj_clear_flag(top_battery_icon_, LV_OBJ_FLAG_CLICKABLE);
    lv_label_set_text(top_battery_icon_, NovaGetBatterySymbol(bat_lvl, bat_chg));
    lv_obj_set_style_text_font(top_battery_icon_, FONT_ICON, LV_PART_MAIN);
    lv_color_t bat_clr = IsEpaperTheme(ui_theme_mode_)
                             ? C_TEXT
                             : (bat_chg ? C_MINT : (bat_lvl <= 20 ? lv_color_hex(0xEF4444) : icon_clr));
    lv_obj_set_style_text_color(top_battery_icon_, bat_clr, LV_PART_MAIN);

    top_battery_label_ = lv_label_create(bat_btn);
    lv_obj_clear_flag(top_battery_label_, LV_OBJ_FLAG_CLICKABLE);
    char b_txt[12];
    snprintf(b_txt, sizeof(b_txt), "%d%%", bat_lvl);
    lv_label_set_text(top_battery_label_, b_txt);
    lv_obj_set_style_text_font(top_battery_label_, FONT_12, LV_PART_MAIN);
    lv_obj_set_style_text_color(top_battery_label_, bat_clr, LV_PART_MAIN);

    if (bat_style_ == BAT_STYLE_ICON_ONLY) {
        lv_obj_center(top_battery_icon_);
        lv_obj_add_flag(top_battery_label_, LV_OBJ_FLAG_HIDDEN);
    } else if (bat_style_ == BAT_STYLE_PERCENT_ONLY) {
        lv_obj_add_flag(top_battery_icon_, LV_OBJ_FLAG_HIDDEN);
        lv_obj_center(top_battery_label_);
    } else {  // BAT_STYLE_ICON_PERCENT
        lv_obj_align(top_battery_icon_, LV_ALIGN_LEFT_MID, 1, 0);
        lv_obj_align(top_battery_label_, LV_ALIGN_LEFT_MID, 20, 0);
    }

    lv_obj_set_user_data(bat_btn, (void*)(intptr_t)PAGE_BATTERY);
    lv_obj_add_event_cb(bat_btn, OnNavClicked, LV_EVENT_CLICKED, this);
}

void NovaDisplay::MakeBottomNav(lv_obj_t* root, Page active) {
    lv_obj_t* bar = lv_obj_create(root);
    lv_obj_set_pos(bar, 0, height_ - 30);
    lv_obj_set_size(bar, width_, 30);
    lv_obj_add_flag(bar, LV_OBJ_FLAG_FLOATING);
    lv_obj_clear_flag(bar, (lv_obj_flag_t)(LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE));
    lv_obj_set_style_bg_color(bar, C_DARK, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(bar, (ui_theme_mode_ == UI_THEME_GLASS) ? LV_OPA_80 : LV_OPA_COVER,
                            LV_PART_MAIN);
    lv_obj_set_style_border_color(bar, C_BORDER, LV_PART_MAIN);
    lv_obj_set_style_border_side(bar, LV_BORDER_SIDE_TOP, LV_PART_MAIN);
    lv_obj_set_style_border_width(bar, (ui_theme_mode_ == UI_THEME_NEOBRUTALISM) ? 2 : 1,
                                  LV_PART_MAIN);
    lv_obj_set_style_border_opa(bar, (ui_theme_mode_ == UI_THEME_GLASS) ? LV_OPA_50 : LV_OPA_COVER,
                                LV_PART_MAIN);
    lv_obj_set_style_radius(bar, 0, LV_PART_MAIN);
    lv_obj_set_style_pad_all(bar, 0, LV_PART_MAIN);
    lv_obj_set_style_pad_left(bar, 6, LV_PART_MAIN);
    lv_obj_set_style_pad_right(bar, 6, LV_PART_MAIN);
    lv_obj_set_style_pad_column(bar, 6, LV_PART_MAIN);
    lv_obj_set_flex_flow(bar, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(bar, LV_FLEX_ALIGN_SPACE_EVENLY, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER);

    lv_color_t nav_idle =
        (IsEpaperTheme(ui_theme_mode_) || ui_theme_mode_ == UI_THEME_NEOBRUTALISM) ? C_TEXT
                                                                                  : C_MUTED;
    lv_color_t nav_active = (ui_theme_mode_ == UI_THEME_NEOBRUTALISM) ? C_CYAN
                            : IsEpaperTheme(ui_theme_mode_)           ? C_TEXT
                                                                      : C_CYAN;

    // 1. Smartphone Back Button (◀)
    lv_obj_t* back_btn = lv_btn_create(bar);
    lv_obj_set_height(back_btn, 26);
    lv_obj_set_flex_grow(back_btn, 1);
    StyleBarIconBtn(back_btn);
    lv_obj_t* back_lbl = lv_label_create(back_btn);
    lv_label_set_text(back_lbl, MATERIAL_SYMBOLS_ARROW_BACK);
    lv_obj_set_style_text_font(back_lbl, FONT_ICON, LV_PART_MAIN);
    lv_obj_set_style_text_color(back_lbl, nav_idle, LV_PART_MAIN);
    lv_obj_center(back_lbl);
    lv_obj_add_event_cb(back_btn, OnBackClicked, LV_EVENT_CLICKED, this);

    // 2. Smartphone Home Button (●)
    lv_obj_t* home_btn = lv_btn_create(bar);
    lv_obj_set_height(home_btn, 26);
    lv_obj_set_flex_grow(home_btn, 1);
    StyleBarIconBtn(home_btn);
    lv_obj_t* home_lbl = lv_label_create(home_btn);
    lv_label_set_text(home_lbl, MATERIAL_SYMBOLS_HOME);
    lv_obj_set_style_text_font(home_lbl, FONT_ICON, LV_PART_MAIN);
    lv_obj_set_style_text_color(home_lbl, (active == PAGE_HOME) ? nav_active : C_TEXT,
                                LV_PART_MAIN);
    lv_obj_center(home_lbl);
    lv_obj_add_event_cb(home_btn, OnHomeClicked, LV_EVENT_CLICKED, this);

    // 3. Smartphone Recent Apps Switcher Button (▢)
    lv_obj_t* recent_btn = lv_btn_create(bar);
    lv_obj_set_height(recent_btn, 26);
    lv_obj_set_flex_grow(recent_btn, 1);
    StyleBarIconBtn(recent_btn);
    lv_obj_t* sq_shape = IconShape(
        recent_btn, 0, 0, 14, 14, nav_idle,
        (ui_theme_mode_ == UI_THEME_NEOBRUTALISM || ui_theme_mode_ == UI_THEME_TERMINAL) ? 0 : 3,
        true, 2);
    lv_obj_center(sq_shape);
    lv_obj_add_event_cb(recent_btn, OnRecentAppsClicked, LV_EVENT_CLICKED, this);
}

void NovaDisplay::CloseRecentAppsModal() {
    if (recent_apps_modal_) {
        lv_obj_del(recent_apps_modal_);
        recent_apps_modal_ = nullptr;
    }
}

void NovaDisplay::CloseAllModals() {
    DismissOtpHighlight();
    DismissNotificationBanner();
    CloseCloudExitConfirm();
    DismissCloudPlayerToast();
    if (wifi_modal_) {
        lv_obj_del(wifi_modal_);
        wifi_modal_ = nullptr;
        wifi_password_input_ = nullptr;
        wifi_ssid_input_ = nullptr;
        wifi_keyboard_ = nullptr;
        wifi_modal_open_ = false;
    }
    CloseBluetoothModal();
    if (file_modal_) {
        lv_obj_del(file_modal_);
        file_modal_ = nullptr;
    }
    if (online_modal_) {
        lv_obj_del(online_modal_);
        online_modal_ = nullptr;
    }
    if (dl_modal_) {
        lv_obj_del(dl_modal_);
        dl_modal_ = nullptr;
    }
    if (recent_apps_modal_) {
        lv_obj_del(recent_apps_modal_);
        recent_apps_modal_ = nullptr;
    }
    CloseRgbMixerModal();
    CloseGamesModal();
    CloseHeaderColorModal();
}

void NovaDisplay::ShowRecentAppsModal() {
    CloseRecentAppsModal();

    recent_apps_modal_ = lv_obj_create(lv_scr_act());
    lv_obj_set_pos(recent_apps_modal_, 0, 0);
    lv_obj_set_size(recent_apps_modal_, width_, height_);
    lv_obj_clear_flag(recent_apps_modal_, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(recent_apps_modal_, C_DARK, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(recent_apps_modal_, LV_OPA_80, LV_PART_MAIN);
    lv_obj_set_style_border_width(recent_apps_modal_, 0, LV_PART_MAIN);
    lv_obj_set_style_radius(recent_apps_modal_, 0, LV_PART_MAIN);
    lv_obj_set_style_pad_all(recent_apps_modal_, 0, LV_PART_MAIN);

    // Centered Floating Modal Card
    int card_h = (height_ < 260) ? (height_ - 16) : 252;
    int card_w = (width_ > 240) ? 280 : 226;
    lv_obj_t* card = lv_obj_create(recent_apps_modal_);
    lv_obj_set_size(card, card_w, card_h);
    lv_obj_align(card, LV_ALIGN_CENTER, 0, 0);
    lv_obj_set_style_bg_color(card, C_PANEL, LV_PART_MAIN);
    lv_obj_set_style_border_color(card, C_BORDER, LV_PART_MAIN);
    ApplySurfaceTheme(ui_theme_mode_, card, card_w, card_h, 14, true, false);
    lv_obj_set_style_pad_all(card, 6, LV_PART_MAIN);
    lv_obj_clear_flag(card, LV_OBJ_FLAG_SCROLLABLE);

    // Header Drawer
    MakeLabel(card, "APLIKASI TERBUKA", 8, 4, 150, 18, FONT_14, C_TEXT);
    MakeLabel(card, "Ketuk aplikasi untuk beralih instan", 8, 22, 170, 14, FONT_10, C_MUTED);

    // Close button (X)
    lv_obj_t* close_btn = lv_btn_create(card);
    lv_obj_set_pos(close_btn, card_w - 36, 2);
    lv_obj_set_size(close_btn, 26, 26);
    StyleButton(close_btn, C_PANEL_2, C_BORDER, 8);
    lv_obj_t* close_lbl = lv_label_create(close_btn);
    lv_label_set_text(close_lbl, MATERIAL_SYMBOLS_CLOSE);
    lv_obj_set_style_text_font(close_lbl, FONT_ICON, LV_PART_MAIN);
    lv_obj_set_style_text_color(close_lbl, C_RED, LV_PART_MAIN);
    lv_obj_center(close_lbl);
    lv_obj_add_event_cb(
        close_btn,
        [](lv_event_t* e) {
            if (lv_event_get_code(e) != LV_EVENT_CLICKED)
                return;
            auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(e));
            if (self)
                self->CloseRecentAppsModal();
        },
        LV_EVENT_CLICKED, this);

    // Scrollable container for App Cards
    lv_obj_t* list = lv_obj_create(card);
    lv_obj_set_pos(list, 4, 38);
    lv_obj_set_size(list, card_w - 18, card_h - 86);
    lv_obj_set_style_bg_opa(list, LV_OPA_TRANSP, LV_PART_MAIN);
    lv_obj_set_style_border_width(list, 0, LV_PART_MAIN);
    lv_obj_set_style_pad_all(list, 0, LV_PART_MAIN);
    lv_obj_set_scrollbar_mode(list, LV_SCROLLBAR_MODE_ACTIVE);
    lv_obj_set_scroll_dir(list, LV_DIR_VER);

    struct AppCardItem {
        const char* name;
        const char* desc;
        const char* icon;
        lv_color_t color;
        int action_mode;  // -1 = navigate to page, >= 0 switch mode
        Page page;
    };

    const AppCardItem items[] = {
        {"Radio Streaming", "Stasiun Live Musik & Berita", MATERIAL_SYMBOLS_HEADPHONES,
         GetAppIconColor(1, ICON_RADIO), -1, PAGE_RADIO},
        {"Xiaozhi AI", "Percakapan Suara & Musik LLM", MATERIAL_SYMBOLS_ROBOT_2,
         GetAppIconColor(0, ICON_AI), 0, PAGE_AI},
        {"Navigasi Maps", "Petunjuk Arah & Jarak Belokan", MATERIAL_SYMBOLS_NAVIGATION,
         GetAppIconColor(2, ICON_NAV), -1, PAGE_NAV},
        {"Beranda OS", "Dashboard Utama & Widget", MATERIAL_SYMBOLS_HOME,
         GetAppIconColor(2, ICON_HOME), -1, PAGE_HOME},
        {"Chronos Pomodoro", "Timer Fokus 25 Menit", MATERIAL_SYMBOLS_SCHEDULE,
         GetAppIconColor(11, ICON_CHRONOS), -1, PAGE_CHRONOS},
        {"Wi-Fi & Jaringan", "Pemindai SSID & Status IP", MATERIAL_SYMBOLS_WIFI,
         GetAppIconColor(8, ICON_WIFI), -1, PAGE_WIFI},
        {"Tampilan & Layar", "Pengaturan Kecerahan Backlight", MATERIAL_SYMBOLS_BRIGHTNESS_6,
         GetAppIconColor(12, ICON_BRIGHTNESS), -1, PAGE_DISPLAY},
        {"Audio & Suara", "Driver ES8311 & Amplifier", MATERIAL_SYMBOLS_VOLUME_UP,
         GetAppIconColor(9, ICON_AUDIO), -1, PAGE_AUDIO},
        {"Baterai & Daya", "Pemantau ADC & Voltase TP4054",
         MATERIAL_SYMBOLS_BATTERY_ANDROID_FRAME_FULL, GetAppIconColor(13, ICON_BATTERY), -1,
         PAGE_BATTERY},
        {"File Hub", "16MB Flash Storage & Partisi", MATERIAL_SYMBOLS_SD_CARD,
         GetAppIconColor(10, ICON_FILES), -1, PAGE_FILES},
        {"Pengaturan Sistem", "Preferensi & Informasi Chip", MATERIAL_SYMBOLS_SETTINGS,
         GetAppIconColor(14, ICON_SETTINGS), -1, PAGE_SETTINGS},
        {"Pin Lab", "Hardware GPIO Reference Map", MATERIAL_SYMBOLS_MEMORY,
         GetAppIconColor(17, ICON_CHIP), -1, PAGE_PINLAB},
        {"Kalkulator Sentuh", "Operasi Aritmatika & Desimal", MATERIAL_SYMBOLS_CALCULATE,
         GetAppIconColor(15, ICON_CALC), -1, PAGE_CALCULATOR},
        {"Game Arcade", "Koleksi Game Retro", MATERIAL_SYMBOLS_SPORTS_ESPORTS,
         GetAppIconColor(16, ICON_GAME), -1, PAGE_APPS}};

    const int total_items = sizeof(items) / sizeof(items[0]);
    for (int i = 0; i < total_items; ++i) {
        lv_obj_t* app_card = lv_btn_create(list);
        lv_obj_set_pos(app_card, 0, i * 44);
        lv_obj_set_size(app_card, card_w - 26, 38);
        StyleButton(app_card, C_PANEL_2, C_BORDER, 10);

        // App Icon
        lv_obj_t* icon_lbl = lv_label_create(app_card);
        lv_label_set_text(icon_lbl, items[i].icon);
        lv_obj_set_style_text_font(icon_lbl, FONT_ICON, LV_PART_MAIN);
        lv_obj_set_style_text_color(icon_lbl, items[i].color, LV_PART_MAIN);
        lv_obj_set_pos(icon_lbl, 8, 9);

        // Titles
        lv_obj_t* title_lbl =
            MakeLabel(app_card, items[i].name, 36, 4, card_w - 92, 17, FONT_14, C_TEXT);
        lv_label_set_long_mode(title_lbl, LV_LABEL_LONG_SCROLL_CIRCULAR);
        lv_obj_t* desc_lbl =
            MakeLabel(app_card, items[i].desc, 36, 20, card_w - 92, 14, FONT_10, C_MUTED);
        lv_label_set_long_mode(desc_lbl, LV_LABEL_LONG_SCROLL_CIRCULAR);

        // Right arrow
        MakeLabel(app_card, ">", card_w - 48, 10, 16, 18, FONT_12, items[i].color,
                  LV_TEXT_ALIGN_CENTER);

        // Callback data
        lv_obj_set_user_data(app_card, (void*)(intptr_t)i);
        lv_obj_add_event_cb(
            app_card,
            [](lv_event_t* ev) {
                if (lv_event_get_code(ev) != LV_EVENT_CLICKED)
                    return;
                auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(ev));
                if (!self)
                    return;
                int idx =
                    (int)(intptr_t)lv_obj_get_user_data((lv_obj_t*)lv_event_get_current_target(ev));
                self->CloseRecentAppsModal();

                if (idx == 0) {
                    self->NavigateTo(PAGE_RADIO);
                } else if (idx == 1) {
                    if (self->GetCallbacks().switch_mode)
                        self->GetCallbacks().switch_mode(0);
                } else if (idx == 2) {
                    if (self->GetCallbacks().switch_mode)
                        self->GetCallbacks().switch_mode(1);
                } else if (idx == 13) {
                    self->ShowGamesModal();
                } else {
                    Page pages[] = {PAGE_RADIO,      PAGE_AI,    PAGE_HOME,     PAGE_HOME,
                                    PAGE_CHRONOS,    PAGE_WIFI,  PAGE_DISPLAY,  PAGE_AUDIO,
                                    PAGE_BATTERY,    PAGE_FILES, PAGE_SETTINGS, PAGE_PINLAB,
                                    PAGE_CALCULATOR, PAGE_APPS};
                    if (idx < (int)(sizeof(pages) / sizeof(pages[0]))) {
                        if (pages[idx] == PAGE_HOME)
                            self->NavigateRoot(PAGE_HOME);
                        else
                            self->NavigateTo(pages[idx]);
                    }
                }
            },
            LV_EVENT_CLICKED, this);
    }

    // Bottom close / back button
    MakeButton(
        card, "KEMBALI KE BERANDA", 4, card_h - 42, card_w - 20, 30, C_PANEL_2, C_CYAN, C_TEXT,
        FONT_12,
        [](lv_event_t* e) {
            if (lv_event_get_code(e) != LV_EVENT_CLICKED)
                return;
            auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(e));
            if (self) {
                self->CloseRecentAppsModal();
                self->NavigateRoot(PAGE_HOME);
            }
        },
        this);
}

lv_obj_t* NovaDisplay::NewRoot() {
    lv_display_t* disp = lv_display_get_default();
    if (disp) {
        width_ = lv_display_get_horizontal_resolution(disp);
        height_ = lv_display_get_vertical_resolution(disp);
    }

    if (flappy_timer_) {
        lv_timer_del(flappy_timer_);
        flappy_timer_ = nullptr;
    }
    if (snake_timer_) {
        lv_timer_del(snake_timer_);
        snake_timer_ = nullptr;
    }
    if (brick_timer_) {
        lv_timer_del(brick_timer_);
        brick_timer_ = nullptr;
    }
    if (mine_timer_) {
        lv_timer_del(mine_timer_);
        mine_timer_ = nullptr;
    }
    if (racer_timer_) {
        lv_timer_del(racer_timer_);
        racer_timer_ = nullptr;
    }
    if (monitor_timer_) {
        lv_timer_del(monitor_timer_);
        monitor_timer_ = nullptr;
    }
    if (sketch_buf_) {
        free(sketch_buf_);
        sketch_buf_ = nullptr;
        sketch_canvas_ = nullptr;
    }
    if (cloud_playlist_timer_) {
        lv_timer_del(cloud_playlist_timer_);
        cloud_playlist_timer_ = nullptr;
    }
    if (radio_playlist_timer_) {
        lv_timer_del(radio_playlist_timer_);
        radio_playlist_timer_ = nullptr;
    }
    if (cloud_player_timer_) {
        lv_timer_del(cloud_player_timer_);
        cloud_player_timer_ = nullptr;
    }
    CloseAllModals();

    top_back_icon_ = nullptr;
    top_rot_icon_ = nullptr;
    top_br_icon_ = nullptr;
    top_wifi_icon_ = nullptr;
    top_bluetooth_icon_ = nullptr;
    top_notif_btn_ = nullptr;
    top_notif_icon_ = nullptr;
    top_notif_label_ = nullptr;
    top_mute_icon_ = nullptr;
    top_battery_icon_ = nullptr;
    top_battery_label_ = nullptr;

    piano_status_lbl_ = nullptr;
    for (int i = 0; i < 5; ++i)
        piano_inst_btns_[i] = nullptr;
    for (int i = 0; i < 8; ++i)
        piano_white_keys_[i] = nullptr;
    for (int i = 0; i < 5; ++i)
        piano_black_keys_[i] = nullptr;
    sketch_tool_lbl_ = sketch_size_btn_ = nullptr;
    mon_cpu_lbl_ = mon_sram_bar_ = mon_sram_lbl_ = mon_psram_bar_ = mon_psram_lbl_ = nullptr;
    mon_temp_lbl_ = mon_wifi_lbl_ = mon_uptime_lbl_ = nullptr;
    flappy_score_lbl_ = flappy_best_lbl_ = flappy_card_ = nullptr;

    lv_anim_delete_all();

    lv_obj_t* root = lv_scr_act();
    lv_obj_clean(root);
    lv_obj_clear_flag(root, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(root, C_BG, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(root, LV_OPA_COVER, LV_PART_MAIN);
    if (ui_theme_mode_ == UI_THEME_GLASS) {
        lv_obj_set_style_bg_grad_color(root, lv_color_hex(0x21124B), LV_PART_MAIN);
        lv_obj_set_style_bg_grad_dir(root, LV_GRAD_DIR_VER, LV_PART_MAIN);
        // Subtle ambient aurora orbs behind translucent frosted glass panels
        lv_obj_t* orb1 = lv_obj_create(root);
        lv_obj_set_pos(orb1, width_ - 95, 22);
        lv_obj_set_size(orb1, 130, 130);
        lv_obj_clear_flag(orb1, (lv_obj_flag_t)(LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE));
        lv_obj_set_style_bg_color(orb1, lv_color_hex(0x0EA5E9), LV_PART_MAIN);
        lv_obj_set_style_bg_opa(orb1, LV_OPA_30, LV_PART_MAIN);
        lv_obj_set_style_radius(orb1, LV_RADIUS_CIRCLE, LV_PART_MAIN);
        lv_obj_set_style_border_width(orb1, 0, LV_PART_MAIN);

        lv_obj_t* orb2 = lv_obj_create(root);
        lv_obj_set_pos(orb2, -30, height_ - 135);
        lv_obj_set_size(orb2, 140, 140);
        lv_obj_clear_flag(orb2, (lv_obj_flag_t)(LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE));
        lv_obj_set_style_bg_color(orb2, lv_color_hex(0xA855F7), LV_PART_MAIN);
        lv_obj_set_style_bg_opa(orb2, LV_OPA_30, LV_PART_MAIN);
        lv_obj_set_style_radius(orb2, LV_RADIUS_CIRCLE, LV_PART_MAIN);
        lv_obj_set_style_border_width(orb2, 0, LV_PART_MAIN);
    } else if (ui_theme_mode_ == UI_THEME_CYBERPUNK) {
        lv_obj_set_style_bg_grad_color(root, lv_color_hex(0x1B0836), LV_PART_MAIN);
        lv_obj_set_style_bg_grad_dir(root, LV_GRAD_DIR_VER, LV_PART_MAIN);
    } else {
        lv_obj_set_style_bg_grad_dir(root, LV_GRAD_DIR_NONE, LV_PART_MAIN);
    }
    lv_obj_set_style_border_width(root, 0, LV_PART_MAIN);
    lv_obj_set_style_pad_all(root, 0, LV_PART_MAIN);

    clock_label_ = date_label_ = timer_label_ = nullptr;
    brightness_value_label_ = battery_raw_label_ = battery_percent_label_ = nullptr;
    battery_volt_label_ = battery_state_label_ = battery_card_icon_ = wifi_status_label_ = nullptr;
    audio_volume_label_ = audio_volume_slider_ = audio_eq_badge_lbl_ = nullptr;
    audio_haptic_badge_lbl_ = audio_haptic_val_lbl_ = audio_haptic_slider_ = nullptr;
    for (int i = 0; i < 6; ++i)
        audio_eq_mode_btns_[i] = nullptr;
    for (int i = 0; i < 5; ++i) {
        audio_eq_sliders_[i] = nullptr;
        audio_eq_val_lbls_[i] = nullptr;
        audio_haptic_style_btns_[i] = nullptr;
    }

    // Page-specific labels/objects must never be touched after the old tree is
    // cleaned. UpdateLiveLabels() runs every second and would otherwise write
    // into freed LVGL objects.
    chronos_hour_lbl_ = nullptr;
    chronos_minute_lbl_ = nullptr;
    chronos_ampm_lbl_ = nullptr;
    chronos_day_lbl_ = nullptr;
    chronos_date_lbl_ = nullptr;
    chronos_weather_lbl_ = nullptr;
    if (official_watchface_host_) {
        UnmountOfficialWatchface(chronos_face_);
        official_watchface_host_ = nullptr;
    }
    analog_hour_line_ = nullptr;
    analog_min_line_ = nullptr;
    analog_sec_line_ = nullptr;
    region_time_preview_ = nullptr;
    region_date_preview_ = nullptr;
    region_ntp_status_ = nullptr;
    music_title_lbl_ = nullptr;
    music_artist_lbl_ = nullptr;
    music_play_lbl_ = nullptr;
    cloud_player_title_lbl_ = nullptr;
    cloud_player_artist_lbl_ = nullptr;
    cloud_player_play_lbl_ = nullptr;
    cloud_player_time_lbl_ = nullptr;
    cloud_player_remain_lbl_ = nullptr;
    cloud_player_bitrate_lbl_ = nullptr;
    for (int i = 0; i < 17; ++i) {
        for (int j = 0; j < 12; ++j)
            cloud_player_bars_[i][j] = nullptr;
    }
    nav_text_lbl_ = nullptr;
    nav_dist_lbl_ = nullptr;
    nav_dir_lbl_ = nullptr;
    nav_icon_img_ = nullptr;
    nav_remain_lbl_ = nullptr;
    nav_dur_lbl_ = nullptr;
    nav_eta_lbl_ = nullptr;
    return root;
}

void NovaDisplay::NavigateTo(Page next) {
    if (next == current_page_)
        return;
    if (GuardCloudExit(2, next))
        return;
    StopCloudPlaybackIfLeaving(next);
    if (next == PAGE_DISPLAY && current_page_ != PAGE_DISPLAY) {
        display_scroll_y_ = 0;
        display_pal_scroll_x_ = 0;
        display_bg_scroll_x_ = 0;
        display_tc_scroll_x_ = 0;
        display_hdr_scroll_x_ = 0;
    }
    if (next == PAGE_AUDIO && current_page_ != PAGE_AUDIO) {
        audio_scroll_y_ = 0;
    }
    if (current_page_ != PAGE_SPLASH) {
        if (history_depth_ < HISTORY_CAPACITY) {
            page_history_[history_depth_++] = current_page_;
        } else {
            memmove(page_history_, page_history_ + 1,
                    (HISTORY_CAPACITY - 1) * sizeof(page_history_[0]));
            page_history_[HISTORY_CAPACITY - 1] = current_page_;
        }
    }
    current_page_ = next;
    if (callbacks_.on_streaming_page_changed) {
        bool is_stream =
            (next == PAGE_RADIO || next == PAGE_CLOUD_MUSIC || next == PAGE_CLOUD_PLAYER);
        callbacks_.on_streaming_page_changed(is_stream);
    }
    BuildCurrentPage();
}

void NovaDisplay::GoBack() {
    Page next = (history_depth_ > 0) ? page_history_[history_depth_ - 1] : PAGE_HOME;
    if (GuardCloudExit(1, next))
        return;
    if (history_depth_ > 0)
        --history_depth_;
    StopCloudPlaybackIfLeaving(next);
    current_page_ = next;
    if (callbacks_.on_streaming_page_changed) {
        bool is_stream =
            (next == PAGE_RADIO || next == PAGE_CLOUD_MUSIC || next == PAGE_CLOUD_PLAYER);
        callbacks_.on_streaming_page_changed(is_stream);
    }
    BuildCurrentPage();
}

void NovaDisplay::NavigateRoot(Page target) {
    if (GuardCloudExit(3, target))
        return;
    StopCloudPlaybackIfLeaving(target);
    history_depth_ = 0;
    current_page_ = target;
    if (callbacks_.on_streaming_page_changed) {
        bool is_stream =
            (target == PAGE_RADIO || target == PAGE_CLOUD_MUSIC || target == PAGE_CLOUD_PLAYER);
        callbacks_.on_streaming_page_changed(is_stream);
    }
    BuildCurrentPage();
}

void NovaDisplay::BuildSplash() {
    lv_obj_t* root = NewRoot();
    MakeCenteredLabel(root, "NOVA MINI OS", 16, 104, 208, 40, FONT_28, C_TEXT);
    MakeCenteredLabel(root, "PERSONAL DEVICE INTERFACE", 12, 151, 216, 20, FONT_12, C_MUTED);
    lv_obj_t* track = MakePanel(root, 48, 215, 144, 5, C_PANEL_2, C_PANEL_2, 3);
    IconShape(track, 0, 0, 90, 5, C_CYAN, 3, false);
    MakeCenteredLabel(root, "Starting up", 16, 235, 208, 20, FONT_14, C_CYAN);
}
