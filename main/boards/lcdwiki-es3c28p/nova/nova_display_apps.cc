#include "nova_display_internal.h"

static void OnCalcBtnClicked(lv_event_t* event) {
    if (lv_event_get_code(event) != LV_EVENT_CLICKED)
        return;
    auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(event));
    if (!self)
        return;
    lv_obj_t* target = (lv_obj_t*)lv_event_get_current_target(event);
    const char* key = (const char*)lv_obj_get_user_data(target);
    if (key)
        self->OnCalcKey(key);
}

static std::string FormatCalcNumber(double val) {
    if (std::isnan(val) || std::isinf(val))
        return "Error";
    if (std::abs(val) < 1e-12)
        return "0";

    double int_part;
    double frac_part = std::modf(val, &int_part);
    // Use std::to_string to prevent newlib-nano "%lld" bug which prints "ld" (looks like "id")
    if (std::abs(frac_part) < 1e-9 && std::abs(val) < 2e9) {
        return std::to_string((long)std::round(val));
    }

    char buf[32];
    snprintf(buf, sizeof(buf), "%.6f", val);
    std::string s(buf);
    if (s.find('.') != std::string::npos) {
        while (!s.empty() && s.back() == '0')
            s.pop_back();
        if (!s.empty() && s.back() == '.')
            s.pop_back();
    }
    return s.empty() ? "0" : s;
}

void NovaDisplay::OnCalcKey(const std::string& key) {
    if (callbacks_.trigger_click)
        callbacks_.trigger_click();

    if (key == "C") {
        calc_expr_ = "";
        calc_val_ = "0";
        calc_accum_ = 0.0;
        calc_pending_op_ = "";
        calc_reset_next_ = false;
        calc_has_result_ = false;
    } else if (key == "DEL") {
        if (!calc_has_result_ && !calc_reset_next_ && calc_val_.length() > 1) {
            calc_val_.pop_back();
            if (calc_val_ == "-")
                calc_val_ = "0";
        } else {
            calc_val_ = "0";
        }
    } else if (key == "+/-") {
        if (calc_val_ != "Error" && calc_val_ != "0") {
            if (calc_has_result_) {
                double v = -atof(calc_val_.c_str());
                calc_val_ = FormatCalcNumber(v);
                calc_accum_ = v;
                calc_expr_ = calc_val_;
            } else {
                if (calc_val_[0] == '-')
                    calc_val_.erase(0, 1);
                else
                    calc_val_ = "-" + calc_val_;
            }
        }
    } else if (key == "%") {
        if (calc_val_ != "Error") {
            double cur = atof(calc_val_.c_str());
            if (!calc_pending_op_.empty() && (calc_pending_op_ == "+" || calc_pending_op_ == "-")) {
                double pct = calc_accum_ * (cur / 100.0);
                calc_val_ = FormatCalcNumber(pct);
            } else {
                calc_val_ = FormatCalcNumber(cur / 100.0);
            }
        }
    } else if (key == ".") {
        if (calc_has_result_) {
            calc_expr_ = "";
            calc_val_ = "0.";
            calc_accum_ = 0.0;
            calc_pending_op_ = "";
            calc_reset_next_ = false;
            calc_has_result_ = false;
        } else if (calc_reset_next_) {
            calc_val_ = "0.";
            calc_reset_next_ = false;
        } else if (calc_val_.find('.') == std::string::npos) {
            calc_val_ += ".";
        }
    } else if (key >= "0" && key <= "9") {
        if (calc_has_result_) {
            calc_expr_ = "";
            calc_val_ = key;
            calc_accum_ = 0.0;
            calc_pending_op_ = "";
            calc_reset_next_ = false;
            calc_has_result_ = false;
        } else if (calc_reset_next_ || calc_val_ == "0" || calc_val_ == "Error") {
            calc_val_ = key;
            calc_reset_next_ = false;
        } else if (calc_val_.length() < 12) {
            calc_val_ += key;
        }
    } else if (key == "+" || key == "-" || key == "x" || key == "X" || key == "*" || key == "×" ||
               key == "/" || key == "÷") {
        if (calc_val_ == "Error") {
            calc_val_ = "0";
            calc_expr_ = "";
            calc_has_result_ = false;
        }

        double current = atof(calc_val_.c_str());

        // If an operator was already pending and user entered another number before hitting
        // operator again
        if (!calc_pending_op_.empty() && !calc_reset_next_) {
            bool div_zero = false;
            if (calc_pending_op_ == "+") {
                calc_accum_ += current;
            } else if (calc_pending_op_ == "-") {
                calc_accum_ -= current;
            } else if (calc_pending_op_ == "x" || calc_pending_op_ == "X" ||
                       calc_pending_op_ == "×" || calc_pending_op_ == "*") {
                calc_accum_ *= current;
            } else if (calc_pending_op_ == "/" || calc_pending_op_ == "÷") {
                if (std::abs(current) < 1e-12)
                    div_zero = true;
                else
                    calc_accum_ /= current;
            }

            if (div_zero) {
                calc_expr_ = "";
                calc_val_ = "Error";
                calc_pending_op_ = "";
                calc_reset_next_ = true;
                calc_has_result_ = true;
                if (calc_expr_lbl_)
                    lv_label_set_text(calc_expr_lbl_, calc_expr_.c_str());
                if (calc_val_lbl_)
                    lv_label_set_text(calc_val_lbl_, calc_val_.c_str());
                return;
            }
            calc_val_ = FormatCalcNumber(calc_accum_);
        } else {
            calc_accum_ = current;
        }

        calc_pending_op_ = key;
        calc_expr_ = FormatCalcNumber(calc_accum_) + " " + key;
        calc_reset_next_ = true;
        calc_has_result_ = false;
    } else if (key == "=") {
        if (!calc_pending_op_.empty() && calc_val_ != "Error") {
            double current = atof(calc_val_.c_str());
            bool div_zero = false;
            if (calc_pending_op_ == "+") {
                calc_accum_ += current;
            } else if (calc_pending_op_ == "-") {
                calc_accum_ -= current;
            } else if (calc_pending_op_ == "x" || calc_pending_op_ == "X" ||
                       calc_pending_op_ == "×" || calc_pending_op_ == "*") {
                calc_accum_ *= current;
            } else if (calc_pending_op_ == "/" || calc_pending_op_ == "÷") {
                if (std::abs(current) < 1e-12)
                    div_zero = true;
                else
                    calc_accum_ /= current;
            }

            if (div_zero) {
                calc_expr_ += " " + calc_val_ + " =";
                calc_val_ = "Error";
            } else {
                calc_expr_ += " " + calc_val_ + " =";
                calc_val_ = FormatCalcNumber(calc_accum_);
            }
            calc_pending_op_ = "";
            calc_reset_next_ = true;
            calc_has_result_ = true;
        }
    }

    if (calc_expr_lbl_)
        lv_label_set_text(calc_expr_lbl_, calc_expr_.c_str());
    if (calc_val_lbl_)
        lv_label_set_text(calc_val_lbl_, calc_val_.c_str());
}

void NovaDisplay::BuildCalculator() {
    lv_obj_t* root = NewRoot();
    MakeHeader(root, "KALKULATOR");

    bool is_land = (width_ > 240);

    // Keypad layout (5 rows x 4 cols)
    static const struct {
        const char* key;
        int col;
        int row;
        int span;
        lv_color_t fill;
        lv_color_t text_color;
    } kButtons[] = {{"C", 0, 0, 1, lv_color_hex(0x3B1D28), lv_color_hex(0xFF5A70)},
                    {"+/-", 1, 0, 1, C_PANEL_2, C_TEXT},
                    {"%", 2, 0, 1, C_PANEL_2, C_TEXT},
                    {"/", 3, 0, 1, C_PANEL_2, C_AMBER},

                    {"7", 0, 1, 1, C_PANEL, C_TEXT},
                    {"8", 1, 1, 1, C_PANEL, C_TEXT},
                    {"9", 2, 1, 1, C_PANEL, C_TEXT},
                    {"x", 3, 1, 1, C_PANEL_2, C_AMBER},

                    {"4", 0, 2, 1, C_PANEL, C_TEXT},
                    {"5", 1, 2, 1, C_PANEL, C_TEXT},
                    {"6", 2, 2, 1, C_PANEL, C_TEXT},
                    {"-", 3, 2, 1, C_PANEL_2, C_AMBER},

                    {"1", 0, 3, 1, C_PANEL, C_TEXT},
                    {"2", 1, 3, 1, C_PANEL, C_TEXT},
                    {"3", 2, 3, 1, C_PANEL, C_TEXT},
                    {"+", 3, 3, 1, C_PANEL_2, C_AMBER},

                    {"0", 0, 4, 2, C_PANEL, C_TEXT},
                    {".", 2, 4, 1, C_PANEL, C_TEXT},
                    {"=", 3, 4, 1, C_CYAN, C_BG}};

    if (is_land) {
        // === LANDSCAPE LAYOUT (320x240) ===
        // Display Card on left (w=122, h=164)
        lv_obj_t* disp_card = MakePanel(root, 8, 38, 122, 164, C_PANEL, C_BORDER, 10);
        calc_expr_lbl_ = MakeLabel(disp_card, calc_expr_.c_str(), 6, 8, 110, 18, FONT_10, C_MUTED,
                                   LV_TEXT_ALIGN_RIGHT);
        calc_val_lbl_ = MakeLabel(disp_card, calc_val_.c_str(), 6, 36, 110, 40, FONT_24, C_CYAN,
                                  LV_TEXT_ALIGN_RIGHT);
        MakeLabel(disp_card, "KALKULATOR", 6, 136, 110, 16, FONT_10, C_MUTED, LV_TEXT_ALIGN_CENTER);

        // Keypad on right (x=136..310, y=38..198)
        const int start_x = 136;
        const int start_y = 38;
        const int btn_w = 38;
        const int btn_h = 28;
        const int gap_x = 5;
        const int gap_y = 5;

        for (const auto& b : kButtons) {
            int x = start_x + b.col * (btn_w + gap_x);
            int y = start_y + b.row * (btn_h + gap_y);
            int w = (b.span == 2) ? (btn_w * 2 + gap_x) : btn_w;

            lv_obj_t* btn = lv_btn_create(root);
            lv_obj_set_pos(btn, x, y);
            lv_obj_set_size(btn, w, btn_h);
            StyleButton(btn, b.fill, C_BORDER, 6);

            lv_obj_t* lbl = lv_label_create(btn);
            lv_obj_clear_flag(lbl, LV_OBJ_FLAG_CLICKABLE);
            lv_label_set_text(lbl, b.key);
            lv_obj_set_style_text_font(lbl, FONT_14, LV_PART_MAIN);
            lv_obj_set_style_text_color(lbl, b.text_color, LV_PART_MAIN);
            lv_obj_center(lbl);

            lv_obj_set_user_data(btn, (void*)b.key);
            lv_obj_add_event_cb(btn, OnCalcBtnClicked, LV_EVENT_CLICKED, this);
        }
    } else {
        // === PORTRAIT LAYOUT (240x320) ===
        lv_obj_t* disp_card = MakePanel(root, 10, 40, 220, 64, C_PANEL, C_BORDER, 12);
        calc_expr_lbl_ = MakeLabel(disp_card, calc_expr_.c_str(), 8, 6, 204, 18, FONT_12, C_MUTED,
                                   LV_TEXT_ALIGN_RIGHT);
        calc_val_lbl_ = MakeLabel(disp_card, calc_val_.c_str(), 8, 24, 204, 34, FONT_28, C_CYAN,
                                  LV_TEXT_ALIGN_RIGHT);

        const int start_x = 10;
        const int start_y = 110;
        const int btn_w = 48;
        const int btn_h = 32;
        const int gap_x = 9;
        const int gap_y = 4;

        for (const auto& b : kButtons) {
            int x = start_x + b.col * (btn_w + gap_x);
            int y = start_y + b.row * (btn_h + gap_y);
            int w = (b.span == 2) ? (btn_w * 2 + gap_x) : btn_w;

            lv_obj_t* btn = lv_btn_create(root);
            lv_obj_set_pos(btn, x, y);
            lv_obj_set_size(btn, w, btn_h);
            StyleButton(btn, b.fill, C_BORDER, 8);

            lv_obj_t* lbl = lv_label_create(btn);
            lv_obj_clear_flag(lbl, LV_OBJ_FLAG_CLICKABLE);
            lv_label_set_text(lbl, b.key);

            const lv_font_t* font = FONT_14;
            if (strcmp(b.key, "+") == 0 || strcmp(b.key, "-") == 0 || strcmp(b.key, "x") == 0 ||
                strcmp(b.key, "/") == 0 || strcmp(b.key, "=") == 0 || strcmp(b.key, ".") == 0 ||
                (b.key[0] >= '0' && b.key[0] <= '9')) {
                font = FONT_20;
            }
            lv_obj_set_style_text_font(lbl, font, LV_PART_MAIN);
            lv_obj_set_style_text_color(lbl, b.text_color, LV_PART_MAIN);
            lv_obj_center(lbl);

            lv_obj_set_user_data(btn, (void*)b.key);
            lv_obj_add_event_cb(btn, OnCalcBtnClicked, LV_EVENT_CLICKED, this);
        }
    }

    MakeBottomNav(root, PAGE_APPS);
}

// ============================================================================
// GAME FLAPPY BIRD TOUCH RETRO
// ============================================================================

static bool IsRadioStationId(const std::string& id) {
    return id.rfind("radio_live_", 0) == 0 || id.rfind("http://", 0) == 0 ||
           id.rfind("https://", 0) == 0;
}

static void OnRadioStationClick(lv_event_t* e) {
    if (lv_event_get_code(e) != LV_EVENT_CLICKED)
        return;
    lv_indev_t* indev = lv_indev_active();
    if (indev && lv_indev_get_scroll_obj(indev) != nullptr)
        return;
    auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(e));
    if (!self)
        return;
    lv_obj_t* target = (lv_obj_t*)lv_event_get_current_target(e);
    if (target && lv_obj_is_scrolling(target))
        return;
    int idx = (int)(intptr_t)lv_obj_get_user_data(target);
    self->OnRadioStationSelect(idx);
}

void NovaDisplay::OnRadioStationSelect(int idx) {
    if (idx < 0 || idx >= (int)radio_items_.size())
        return;
    const auto& st = radio_items_[idx];
    bool playing = callbacks_.is_online_playing && callbacks_.is_online_playing();
    bool connecting = radio_refresh_waiting_ && (lv_tick_get() - radio_last_refresh_ms_) < 5000;
    bool same_station = (playing || connecting) && radio_active_video_ == st.video_id;
    if (same_station) {
        if (callbacks_.stop_online)
            callbacks_.stop_online();
        radio_active_video_.clear();
        radio_active_idx_ = -1;
        radio_refresh_waiting_ = false;
    } else {
        if (callbacks_.stop_online)
            callbacks_.stop_online();
        radio_active_video_ = st.video_id;
        radio_active_idx_ = idx;
        radio_last_refresh_ms_ = lv_tick_get();
        radio_refresh_waiting_ = true;
        if (callbacks_.play_online)
            callbacks_.play_online(st.video_id, st.title, "LIVE");
    }
    BuildCurrentPage();
}

void NovaDisplay::BuildRadio() {
    if (radio_playlist_timer_) {
        lv_timer_del(radio_playlist_timer_);
        radio_playlist_timer_ = nullptr;
    }

    lv_obj_t* root = NewRoot();
    MakeHeader(root, "RADIO STREAMING");

    struct DirectRadioPreset {
        const char* title;
        const char* subtitle;
        const char* url;
    };
    static const DirectRadioPreset kDirectRadios[] = {
        {"Prambors FM", "102.2 FM - Hits Pop", "https://stream.rcs.revma.com/h77wwp48kxcwv"},
        {"Delta FM", "Hits Santai - AAC Live", "https://stream.rcs.revma.com/k02rmq48kxcwv"},
        {"I-Radio Jakarta", "89.6 FM - Musik Indo", "http://stream.radiojar.com/4ywdgup3bnzuv"},
        {"Hard Rock FM", "87.6 FM - Rock & Pop", "https://stream.radiojar.com/7csmg90fuqruv"},
        {"Ardan FM Bdg", "105.9 FM - Anak Muda", "https://stream.rcs.revma.com/ugpyzu9n5k3vv"},
        {"Elshinta Jakarta", "90.0 FM - Berita 64k", "https://stream-ssl.arenastreaming.com:8000/jakarta"},
        {"RRI Pro 1 Jkt", "91.2 FM - MP3 32k", "https://stream-node1.rri.co.id/streaming/25/9025/rrijakartapro1.mp3"},
        {"RRI Pro 2 Jkt", "105.0 FM - Kreatif", "https://stream-node1.rri.co.id/streaming/25/9025/rrijakartapro2.mp3"},
        {"RRI Pro 3 Nas", "KBRN - Berita Nasional", "https://stream-node0.rri.co.id/streaming/14/9014/kbrn.mp3"},
        {"RRI Pro 1 Smg", "Semarang - AAC+ Live", "https://stream-node0.rri.co.id/streaming/16/9016/rrisemarangpro1.mp3"},
        {"Radio Rodja", "756 AM - Kajian Islami", "https://radioislamindonesia.com/rodja.mp3?_=2"},
        {"Rama FM Bdg", "104.7 FM - Sunda & Pop", "https://i.klikhost.com/8330/;"},
        {"Mettaswara Koplo", "Dangdut Koplo - 64k", "https://mettaswara.com:8700/koplo"},
        {"SomaFM Groove", "Ambient Chill - AAC 32k", "http://ice1.somafm.com/groovesalad-32-aac"},
        {"SomaFM Secret", "Lounge Jazz - AAC 32k", "http://ice1.somafm.com/secretagent-32-aac"},
    };

    radio_items_.clear();
    for (size_t i = 0; i < sizeof(kDirectRadios) / sizeof(kDirectRadios[0]); ++i) {
        OnlineSongItem item;
        item.track_number = (int)i + 1;
        item.video_id = kDirectRadios[i].url;
        item.title = kDirectRadios[i].title;
        item.artist = kDirectRadios[i].subtitle;
        item.duration = "LIVE";
        radio_items_.push_back(std::move(item));
    }

    if (callbacks_.get_online_playlist) {
        auto all = callbacks_.get_online_playlist();
        for (auto& item : all) {
            if (IsRadioStationId(item.video_id)) {
                bool dup = false;
                for (const auto& existing : radio_items_) {
                    if (existing.video_id == item.video_id) {
                        dup = true;
                        break;
                    }
                }
                if (!dup) {
                    if (item.artist.empty()) {
                        item.artist = "Server Live";
                    }
                    radio_items_.push_back(std::move(item));
                }
            }
        }
    }

    bool playing = callbacks_.is_online_playing && callbacks_.is_online_playing();
    if (playing) {
        radio_refresh_waiting_ = false;
    } else if (radio_refresh_waiting_ && (lv_tick_get() - radio_last_refresh_ms_) > 5000) {
        radio_refresh_waiting_ = false;
        radio_active_video_.clear();
        radio_active_idx_ = -1;
    } else if (!radio_refresh_waiting_) {
        radio_active_video_.clear();
        radio_active_idx_ = -1;
    }

    bool any_active = !radio_active_video_.empty() && (playing || radio_refresh_waiting_);
    const bool land = width_ > 240;
    const int count = (int)radio_items_.size();

    lv_obj_t* list = lv_obj_create(root);
    lv_obj_set_pos(list, 0, 36);
    lv_obj_set_size(list, width_, height_ - 66);
    lv_obj_set_style_bg_opa(list, LV_OPA_TRANSP, LV_PART_MAIN);
    lv_obj_set_style_border_width(list, 0, LV_PART_MAIN);
    lv_obj_set_style_pad_all(list, 0, LV_PART_MAIN);
    lv_obj_set_style_pad_bottom(list, 60, LV_PART_MAIN);
    lv_obj_set_scrollbar_mode(list, LV_SCROLLBAR_MODE_AUTO);
    lv_obj_set_scroll_dir(list, LV_DIR_VER);

    if (!land) {
        MakeLabel(list, "STASIUN RADIO LANGSUNG (15)", 14, 4, width_ - 28, 16, FONT_12, C_MUTED);
    }

    const int card_w = land ? (width_ - 24) / 2 : width_ - 20;
    const int card_h = land ? 38 : 44;
    const int row_h = land ? 42 : 50;

    for (int i = 0; i < count; ++i) {
        const auto& st = radio_items_[i];
        bool active = any_active && radio_active_video_ == st.video_id;
        int x = land ? 8 + (i % 2) * (card_w + 8) : 10;
        int y = land ? (i / 2) * row_h : 24 + i * row_h;

        lv_obj_t* card = lv_btn_create(list);
        lv_obj_set_pos(card, x, y);
        lv_obj_set_size(card, card_w, card_h);
        StyleButton(card, active ? lv_color_hex(0x0C2B22) : C_PANEL,
                    active ? C_MINT : C_BORDER, 10);
        lv_obj_add_flag(card, LV_OBJ_FLAG_SCROLL_CHAIN);

        int icon_x = land ? 4 : 8;
        int icon_y = land ? 7 : 10;
        int icon_sz = land ? 22 : 24;
        MakeIcon(card, ICON_RADIO, icon_x, icon_y, active ? C_MINT : C_CYAN, icon_sz);

        int text_x = land ? 28 : 38;
        int text_w = land ? card_w - 74 : 120;
        lv_obj_t* name_lbl = MakeLabel(card, st.title.empty() ? "Radio" : st.title.c_str(),
                                       text_x, land ? 4 : 5, text_w, land ? 15 : 18,
                                       land ? FONT_10 : FONT_12, C_TEXT);
        lv_label_set_long_mode(name_lbl, (active || !any_active) ? LV_LABEL_LONG_SCROLL_CIRCULAR : LV_LABEL_LONG_DOT);
        const char* sub_txt = st.artist.empty() ? "Radio Live" : st.artist.c_str();
        lv_obj_t* sub_lbl = MakeLabel(card, sub_txt, text_x, land ? 19 : 22, text_w,
                                      land ? 13 : 15, FONT_10, active ? C_MINT : C_MUTED);
        lv_label_set_long_mode(sub_lbl, (active || !any_active) ? LV_LABEL_LONG_SCROLL_CIRCULAR : LV_LABEL_LONG_DOT);

        lv_obj_t* act_btn = lv_btn_create(card);
        lv_obj_set_pos(act_btn, land ? card_w - 46 : card_w - 60, land ? 6 : 8);
        lv_obj_set_size(act_btn, land ? 42 : 52, land ? 24 : 28);
        StyleButton(act_btn, active ? lv_color_hex(0xEF4444) : C_CYAN,
                    active ? lv_color_hex(0xEF4444) : C_CYAN, 7);
        lv_obj_add_flag(act_btn, LV_OBJ_FLAG_SCROLL_CHAIN);
        lv_obj_t* act_lbl = lv_label_create(act_btn);
        lv_label_set_text(act_lbl, active ? "STOP" : "PUTAR");
        lv_obj_set_style_text_font(act_lbl, FONT_10, LV_PART_MAIN);
        lv_obj_set_style_text_color(act_lbl, C_BG, LV_PART_MAIN);
        lv_obj_center(act_lbl);

        lv_obj_set_user_data(card, (void*)(intptr_t)i);
        lv_obj_add_event_cb(card, OnRadioStationClick, LV_EVENT_CLICKED, this);
        lv_obj_set_user_data(act_btn, (void*)(intptr_t)i);
        lv_obj_add_event_cb(act_btn, OnRadioStationClick, LV_EVENT_CLICKED, this);
    }

    int stop_y = land ? ((count + 1) / 2) * row_h + 4 : 24 + count * row_h + 4;
    int stop_x = land ? 8 : 10;
    int stop_w = width_ - (land ? 16 : 20);
    lv_obj_t* stop_btn = lv_btn_create(list);
    lv_obj_set_pos(stop_btn, stop_x, stop_y);
    lv_obj_set_size(stop_btn, stop_w, 34);
    StyleButton(stop_btn, any_active ? lv_color_hex(0x3B1219) : C_PANEL,
                any_active ? C_RED : C_BORDER, 8);
    lv_obj_t* stop_lbl = lv_label_create(stop_btn);
    lv_label_set_text(stop_lbl, any_active ? "HENTIKAN RADIO" : "STATUS: STANDBY");
    lv_obj_set_style_text_font(stop_lbl, FONT_10, LV_PART_MAIN);
    lv_obj_set_style_text_color(stop_lbl, any_active ? C_RED : C_MUTED, LV_PART_MAIN);
    lv_obj_center(stop_lbl);
    lv_obj_add_event_cb(stop_btn, [](lv_event_t* e) {
        if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
        auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(e));
        if (!self) return;
        if (self->callbacks_.stop_online) self->callbacks_.stop_online();
        self->radio_active_video_.clear();
        self->radio_active_idx_ = -1;
        self->radio_refresh_waiting_ = false;
        self->BuildCurrentPage();
    }, LV_EVENT_CLICKED, this);

    if (any_active) {
        radio_playlist_timer_ = lv_timer_create([](lv_timer_t* t) {
            auto* self = static_cast<NovaDisplay*>(lv_timer_get_user_data(t));
            if (!self || self->GetCurrentPage() != PAGE_RADIO) {
                if (self) self->radio_playlist_timer_ = nullptr;
                lv_timer_del(t);
                return;
            }
            bool now_playing = self->callbacks_.is_online_playing &&
                               self->callbacks_.is_online_playing();
            if (now_playing) {
                self->radio_refresh_waiting_ = false;
                return;
            }
            if (!self->radio_refresh_waiting_ ||
                (lv_tick_get() - self->radio_last_refresh_ms_) > 5000) {
                self->radio_refresh_waiting_ = false;
                self->radio_active_video_.clear();
                self->radio_active_idx_ = -1;
                self->radio_playlist_timer_ = nullptr;
                lv_timer_del(t);
                self->BuildCurrentPage();
            }
        }, 450, this);
    }
    MakeBottomNav(root, PAGE_APPS);
}

// ============================================================================
// --- GAME 2048 IMPLEMENTATION ---
// ============================================================================
