#pragma once

#include "../lcd_display.h"
#include "application.h"
#include "assets/lang_config.h"
#include "audio_codec.h"
#include "../gif/lvgl_gif.h"
#include "../lvgl_theme.h"
#include "settings.h"
#include "../theme_sync.h"
#include "youtube_audio_poller.h"

#include <esp_err.h>
#include <esp_heap_caps.h>
#include <esp_log.h>
#include <esp_lvgl_port.h>
#include <esp_netif.h>
#include <esp_psram.h>
#include <esp_sntp.h>
#include <esp_wifi.h>
#include <material_symbols.h>
#include <noto_emoji.h>
#include <src/misc/cache/lv_cache.h>
#include <ssid_manager.h>
#include <wifi_manager.h>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>

#include "board.h"

#define TAG "LcdDisplay"

LV_FONT_DECLARE(BUILTIN_TEXT_FONT);
LV_FONT_DECLARE(BUILTIN_ICON_FONT);
LV_FONT_DECLARE(font_material_symbols_30_4);
LV_FONT_DECLARE(font_noto_emoji_30_4);
LV_FONT_DECLARE(font_noto_sans_basic_14_1);
LV_FONT_DECLARE(font_noto_sans_basic_16_4);
LV_FONT_DECLARE(font_noto_sans_basic_20_4);
LV_FONT_DECLARE(lv_font_montserrat_24);
LV_FONT_DECLARE(lv_font_montserrat_14);

#if CONFIG_IDF_TARGET_ESP32P4
inline constexpr uint32_t kMaxDisplayMessages = 40;
#else
inline constexpr uint32_t kMaxDisplayMessages = 20;
#endif

inline lv_color_t GetContrastTextColor(lv_color_t background) {
    uint32_t rgb = lv_color_to_int(background);
    uint8_t red = (rgb >> 16) & 0xFF;
    uint8_t green = (rgb >> 8) & 0xFF;
    uint8_t blue = rgb & 0xFF;
    int luminance = static_cast<int>(0.299f * red + 0.587f * green + 0.114f * blue);
    return (luminance > 140) ? lv_color_black() : lv_color_white();
}

inline void StyleLcdCardSurface(lv_obj_t* obj, uint8_t mode, lv_color_t fill, lv_color_t border,
                                int custom_radius, bool is_bubble_or_card = true) {
    if (!obj)
        return;
    lv_obj_set_style_bg_color(obj, fill, 0);
    lv_obj_set_style_border_color(obj, border, 0);
    if (mode == UI_THEME_MODE_NEOBRUTALISM) {
        lv_obj_set_style_radius(obj, 0, 0);
        lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, 0);
        lv_obj_set_style_border_width(obj, 2, 0);
        lv_obj_set_style_border_opa(obj, LV_OPA_COVER, 0);
        if (is_bubble_or_card) {
            lv_obj_set_style_shadow_width(obj, 1, 0);
            lv_obj_set_style_shadow_spread(obj, 0, 0);
            lv_obj_set_style_shadow_ofs_x(obj, 3, 0);
            lv_obj_set_style_shadow_ofs_y(obj, 3, 0);
            lv_obj_set_style_shadow_color(obj, lv_color_black(), 0);
            lv_obj_set_style_shadow_opa(obj, LV_OPA_COVER, 0);
        }
    } else if (IsEpaperThemeMode(mode)) {
        lv_obj_set_style_radius(obj, custom_radius > 0 ? 2 : 0, 0);
        lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, 0);
        lv_obj_set_style_border_width(obj, 1, 0);
        lv_obj_set_style_border_opa(obj, LV_OPA_COVER, 0);
        lv_obj_set_style_shadow_width(obj, 0, 0);
    } else if (mode == UI_THEME_MODE_TERMINAL) {
        lv_obj_set_style_radius(obj, 0, 0);
        lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, 0);
        lv_obj_set_style_border_width(obj, 1, 0);
        lv_obj_set_style_border_opa(obj, LV_OPA_COVER, 0);
        lv_obj_set_style_shadow_width(obj, 0, 0);
    } else if (mode == UI_THEME_MODE_CYBERPUNK) {
        lv_obj_set_style_radius(obj, custom_radius > 0 ? 3 : 0, 0);
        lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, 0);
        lv_obj_set_style_border_width(obj, 1, 0);
        lv_obj_set_style_border_opa(obj, LV_OPA_80, 0);
        lv_obj_set_style_shadow_width(obj, 0, 0);
    } else if (mode == UI_THEME_MODE_GLASS) {
        lv_obj_set_style_radius(obj, std::max(custom_radius, 12), 0);
        lv_obj_set_style_bg_opa(obj, LV_OPA_80, 0);
        lv_obj_set_style_border_width(obj, 1, 0);
        lv_obj_set_style_border_opa(obj, LV_OPA_50, 0);
        lv_obj_set_style_shadow_width(obj, 0, 0);
    } else if (mode == UI_THEME_MODE_CLEAN_LIGHT || mode == UI_THEME_MODE_COFFEE) {
        lv_obj_set_style_radius(obj, std::max(custom_radius, 10), 0);
        lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, 0);
        lv_obj_set_style_border_width(obj, 1, 0);
        lv_obj_set_style_border_opa(obj, LV_OPA_80, 0);
        lv_obj_set_style_shadow_width(obj, 0, 0);
    } else if (mode == UI_THEME_MODE_AMOLED) {
        lv_obj_set_style_radius(obj, std::min(custom_radius, 6), 0);
        lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, 0);
        lv_obj_set_style_border_width(obj, 1, 0);
        lv_obj_set_style_border_opa(obj, LV_OPA_COVER, 0);
        lv_obj_set_style_shadow_width(obj, 0, 0);
    } else if (mode == UI_THEME_MODE_NORD) {
        lv_obj_set_style_radius(obj, std::max(custom_radius, 8), 0);
        lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, 0);
        lv_obj_set_style_border_width(obj, 1, 0);
        lv_obj_set_style_border_opa(obj, LV_OPA_70, 0);
        lv_obj_set_style_shadow_width(obj, 0, 0);
    } else {
        lv_obj_set_style_radius(obj, custom_radius, 0);
        lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, 0);
        lv_obj_set_style_border_width(obj, 1, 0);
        lv_obj_set_style_border_opa(obj, LV_OPA_COVER, 0);
        lv_obj_set_style_shadow_width(obj, 0, 0);
    }
}

inline void ApplyLcdGlassBackdrop(lv_obj_t* screen, uint8_t mode, lv_color_t bg_col, int w, int h,
                                  bool add_orbs = false) {
    if (!screen)
        return;
    lv_obj_set_style_bg_color(screen, bg_col, 0);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, 0);
    if (mode == UI_THEME_MODE_GLASS) {
        lv_obj_set_style_bg_grad_color(screen, lv_color_hex(0x21124B), 0);
        lv_obj_set_style_bg_grad_dir(screen, LV_GRAD_DIR_VER, 0);
        if (add_orbs) {
            lv_obj_t* orb1 = lv_obj_create(screen);
            lv_obj_set_pos(orb1, w - 95, 22);
            lv_obj_set_size(orb1, 130, 130);
            lv_obj_clear_flag(orb1,
                              (lv_obj_flag_t)(LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE));
            lv_obj_set_style_bg_color(orb1, lv_color_hex(0x0EA5E9), 0);
            lv_obj_set_style_bg_opa(orb1, LV_OPA_30, 0);
            lv_obj_set_style_radius(orb1, LV_RADIUS_CIRCLE, 0);
            lv_obj_set_style_border_width(orb1, 0, 0);

            lv_obj_t* orb2 = lv_obj_create(screen);
            lv_obj_set_pos(orb2, -30, h - 135);
            lv_obj_set_size(orb2, 140, 140);
            lv_obj_clear_flag(orb2,
                              (lv_obj_flag_t)(LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE));
            lv_obj_set_style_bg_color(orb2, lv_color_hex(0xA855F7), 0);
            lv_obj_set_style_bg_opa(orb2, LV_OPA_30, 0);
            lv_obj_set_style_radius(orb2, LV_RADIUS_CIRCLE, 0);
            lv_obj_set_style_border_width(orb2, 0, 0);
        }
    } else if (mode == UI_THEME_MODE_CYBERPUNK) {
        lv_obj_set_style_bg_grad_color(screen, lv_color_hex(0x1B0836), 0);
        lv_obj_set_style_bg_grad_dir(screen, LV_GRAD_DIR_VER, 0);
    } else {
        lv_obj_set_style_bg_grad_dir(screen, LV_GRAD_DIR_NONE, 0);
    }
}

