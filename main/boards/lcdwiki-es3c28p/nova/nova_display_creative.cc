#include "nova_display_internal.h"

void NovaDisplay::PlayPianoNote(int note_idx) {
    if (note_idx < 0 || note_idx >= 13) return;
    int fx_id = 100 + piano_instrument_ * 20 + note_idx;
    if (callbacks_.play_sound) callbacks_.play_sound(fx_id);
    static const char* kNoteNames[13] = {
        "C4", "D4", "E4", "F4", "G4", "A4", "B4", "C5",
        "C#4", "D#4", "F#4", "G#4", "A#4"};
    if (piano_status_lbl_) lv_label_set_text(piano_status_lbl_, kNoteNames[note_idx]);
}

void NovaDisplay::SetPianoInstrument(int mode) {
    if (mode < 0 || mode > 4) mode = 0;
    piano_instrument_ = mode;
    static const char* kInstNames[5] = {"Grand", "Bell", "Organ", "Harp", "E-Piano"};
    for (int i = 0; i < 5; ++i) {
        if (!piano_inst_btns_[i]) continue;
        bool on = (i == mode);
        lv_obj_set_style_bg_color(piano_inst_btns_[i], on ? C_CYAN : C_PANEL, LV_PART_MAIN);
        lv_obj_set_style_border_color(piano_inst_btns_[i], on ? C_CYAN : C_BORDER, LV_PART_MAIN);
        lv_obj_t* lbl = lv_obj_get_child(piano_inst_btns_[i], 0);
        if (lbl) lv_obj_set_style_text_color(lbl, on ? C_DARK : C_MUTED, LV_PART_MAIN);
    }
    if (piano_status_lbl_) lv_label_set_text(piano_status_lbl_, kInstNames[mode]);
    if (callbacks_.trigger_click) callbacks_.trigger_click();
}

void NovaDisplay::BuildPiano() {
    if (piano_demo_timer_) {
        lv_timer_del(piano_demo_timer_);
        piano_demo_timer_ = nullptr;
    }

    lv_obj_t* root = NewRoot();
    lv_obj_set_style_bg_color(root, C_BG, LV_PART_MAIN);
    MakeHeader(root, "PIANO", true);
    lv_obj_clear_flag(root, (lv_obj_flag_t)(LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_SCROLL_CHAIN_HOR |
                                            LV_OBJ_FLAG_SCROLL_CHAIN_VER));

    bool land = (width_ > height_);
    int voice_y = land ? 40 : 42;
    int voice_h = land ? 24 : 26;
    int voice_w = land ? 56 : 42;
    int voice_gap = land ? 4 : 2;
    int voice_x = land ? 6 : 6;
    static const char* kVoiceNames[5] = {"Grand", "Bell", "Organ", "Harp", "E-Piano"};
    for (int i = 0; i < 5; ++i) {
        lv_obj_t* b = lv_btn_create(root);
        lv_obj_set_pos(b, voice_x + i * (voice_w + voice_gap), voice_y);
        lv_obj_set_size(b, voice_w, voice_h);
        StyleButton(b, i == piano_instrument_ ? C_CYAN : C_PANEL,
                    i == piano_instrument_ ? C_CYAN : C_BORDER, 7);
        lv_obj_t* l = lv_label_create(b);
        lv_label_set_text(l, kVoiceNames[i]);
        lv_obj_set_style_text_font(l, FONT_10, 0);
        lv_obj_set_style_text_color(l, i == piano_instrument_ ? C_DARK : C_MUTED, 0);
        lv_obj_center(l);
        piano_inst_btns_[i] = b;
        lv_obj_set_user_data(b, (void*)(intptr_t)i);
        lv_obj_add_event_cb(b, [](lv_event_t* e) {
            auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(e));
            auto* target = (lv_obj_t*)lv_event_get_target(e);
            if (!self || !target) return;
            int mode = (int)(intptr_t)lv_obj_get_user_data(target);
            self->SetPianoInstrument(mode);
            self->piano_demo_step_ = 0;
            if (self->piano_demo_timer_) {
                lv_timer_set_period(self->piano_demo_timer_, 360);
                lv_timer_reset(self->piano_demo_timer_);
                lv_timer_resume(self->piano_demo_timer_);
            }
        }, LV_EVENT_CLICKED, this);
    }

    piano_status_lbl_ = MakeLabel(root, kVoiceNames[piano_instrument_], 8, land ? 68 : 72,
                                  width_ - 16, 16, FONT_10, C_CYAN,
                                  LV_TEXT_ALIGN_CENTER);

    int keys_y = land ? 88 : 96;
    int keys_h = land ? 116 : 182;
    int keys_x = 4;
    int keys_w = width_ - 8;
    lv_obj_t* bed = lv_obj_create(root);
    lv_obj_set_pos(bed, keys_x, keys_y);
    lv_obj_set_size(bed, keys_w, keys_h);
    lv_obj_set_style_bg_color(bed, lv_color_hex(0x080B12), 0);
    lv_obj_set_style_border_color(bed, C_BORDER, 0);
    lv_obj_set_style_border_width(bed, 1, 0);
    lv_obj_set_style_radius(bed, 8, 0);
    lv_obj_set_style_pad_all(bed, 0, 0);
    lv_obj_clear_flag(bed, LV_OBJ_FLAG_SCROLLABLE);

    // White keys: C D E F G A B (notes 0,2,4,5,7,9,11)
    static const int kWhiteNotes[7] = {0, 2, 4, 5, 7, 9, 11};
    static const char* kWhiteLabels[7] = {"C", "D", "E", "F", "G", "A", "B"};
    int wk_w = keys_w / 7;
    for (int i = 0; i < 7; ++i) {
        lv_obj_t* k = lv_btn_create(bed);
        lv_obj_set_pos(k, i * wk_w, 0);
        lv_obj_set_size(k, wk_w - 1, keys_h);
        lv_obj_set_style_bg_color(k, lv_color_hex(0xF3F4EE), 0);
        lv_obj_set_style_bg_color(k, C_CYAN, LV_STATE_PRESSED);
        lv_obj_set_style_bg_color(k, C_AMBER, LV_STATE_USER_1);
        lv_obj_set_style_border_color(k, lv_color_hex(0x64748B), 0);
        lv_obj_set_style_border_width(k, 1, 0);
        lv_obj_set_style_radius(k, 4, 0);
        lv_obj_clear_flag(k, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_t* lbl = lv_label_create(k);
        lv_label_set_text(lbl, kWhiteLabels[i]);
        lv_obj_set_style_text_font(lbl, FONT_10, 0);
        lv_obj_set_style_text_color(lbl, lv_color_hex(0x1E293B), 0);
        lv_obj_align(lbl, LV_ALIGN_BOTTOM_MID, 0, -5);
        piano_white_keys_[i] = k;
        lv_obj_set_user_data(k, (void*)(intptr_t)kWhiteNotes[i]);
        lv_obj_add_event_cb(k, [](lv_event_t* e) {
            auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(e));
            auto* target = (lv_obj_t*)lv_event_get_target(e);
            if (!self || !target) return;
            self->piano_demo_step_ = -1;
            if (self->piano_demo_timer_) lv_timer_pause(self->piano_demo_timer_);
            self->PlayPianoNote((int)(intptr_t)lv_obj_get_user_data(target));
        }, LV_EVENT_PRESSED, this);
    }

    // Black keys: C# D# F# G# A# (notes 1,3,6,8,10)
    static const int kBlackNotes[5] = {1, 3, 6, 8, 10};
    static const int kBlackAfterWhite[5] = {0, 1, 3, 4, 5};
    static const char* kBlackLabels[5] = {"C#", "D#", "F#", "G#", "A#"};
    int bk_w = land ? 24 : 20;
    int bk_h = keys_h * 3 / 5;
    for (int i = 0; i < 5; ++i) {
        int x = (kBlackAfterWhite[i] + 1) * wk_w - bk_w / 2;
        lv_obj_t* k = lv_btn_create(bed);
        lv_obj_set_pos(k, x, 0);
        lv_obj_set_size(k, bk_w, bk_h);
        lv_obj_set_style_bg_color(k, lv_color_hex(0x111827), 0);
        lv_obj_set_style_bg_color(k, C_CYAN, LV_STATE_PRESSED);
        lv_obj_set_style_bg_color(k, C_AMBER, LV_STATE_USER_1);
        lv_obj_set_style_border_color(k, lv_color_hex(0x334155), 0);
        lv_obj_set_style_border_width(k, 1, 0);
        lv_obj_set_style_radius(k, 3, 0);
        lv_obj_clear_flag(k, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_t* lbl = lv_label_create(k);
        lv_label_set_text(lbl, kBlackLabels[i]);
        lv_obj_set_style_text_font(lbl, FONT_10, 0);
        lv_obj_set_style_text_color(lbl, C_MUTED, 0);
        lv_obj_align(lbl, LV_ALIGN_BOTTOM_MID, 0, -4);
        piano_black_keys_[i] = k;
        lv_obj_set_user_data(k, (void*)(intptr_t)kBlackNotes[i]);
        lv_obj_add_event_cb(k, [](lv_event_t* e) {
            auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(e));
            auto* target = (lv_obj_t*)lv_event_get_target(e);
            if (!self || !target) return;
            self->piano_demo_step_ = -1;
            if (self->piano_demo_timer_) lv_timer_pause(self->piano_demo_timer_);
            self->PlayPianoNote((int)(intptr_t)lv_obj_get_user_data(target));
        }, LV_EVENT_PRESSED, this);
    }

    piano_demo_timer_ = lv_timer_create([](lv_timer_t* t) {
        auto* self = static_cast<NovaDisplay*>(lv_timer_get_user_data(t));
        if (!self || self->GetCurrentPage() != PAGE_PIANO || self->piano_demo_step_ < 0) {
            if (self) self->piano_demo_timer_ = nullptr;
            lv_timer_del(t);
            return;
        }
        static const int kPhrase[] = {0, 4, 7, 4, 2, 5, 9, 5, 0, 4, 7, 11, 9, 7, 4, 0};
        static const int kLen[] = {330, 330, 330, 500, 330, 330, 330, 500,
                                   330, 330, 330, 500, 330, 330, 500, 700};
        int step = self->piano_demo_step_;
        int note = kPhrase[step % 16];
        for (int i = 0; i < 7; ++i)
            if (self->piano_white_keys_[i]) lv_obj_remove_state(self->piano_white_keys_[i], LV_STATE_USER_1);
        for (int i = 0; i < 5; ++i)
            if (self->piano_black_keys_[i]) lv_obj_remove_state(self->piano_black_keys_[i], LV_STATE_USER_1);
        lv_obj_t* key = nullptr;
        if (note == 0) key = self->piano_white_keys_[0];
        else if (note == 2) key = self->piano_white_keys_[1];
        else if (note == 4) key = self->piano_white_keys_[2];
        else if (note == 5) key = self->piano_white_keys_[3];
        else if (note == 7) key = self->piano_white_keys_[4];
        else if (note == 9) key = self->piano_white_keys_[5];
        else if (note == 11) key = self->piano_white_keys_[6];
        else if (note == 1) key = self->piano_black_keys_[0];
        else if (note == 3) key = self->piano_black_keys_[1];
        else if (note == 6) key = self->piano_black_keys_[2];
        else if (note == 8) key = self->piano_black_keys_[3];
        else if (note == 10) key = self->piano_black_keys_[4];
        if (key) lv_obj_add_state(key, LV_STATE_USER_1);
        self->PlayPianoNote(note);
        self->piano_demo_step_ = (step + 1) % 16;
        lv_timer_set_period(t, kLen[step % 16]);
    }, 360, this);
    lv_timer_pause(piano_demo_timer_);

    MakeBottomNav(root, PAGE_PIANO);
}

// ============================================================================
// TOUCH SKETCHPAD (PAPAN GAMBAR)
// ============================================================================

void NovaDisplay::ClearSketchpad() {
    if (sketch_canvas_ && sketch_buf_) {
        lv_canvas_fill_bg(sketch_canvas_, lv_color_hex(0x0F172A), LV_OPA_COVER);
        if (callbacks_.trigger_click)
            callbacks_.trigger_click();
    }
}

void NovaDisplay::SetSketchColor(lv_color_t color) {
    sketch_color_ = color;
    sketch_eraser_ = false;
    if (sketch_tool_lbl_) {
        lv_label_set_text(sketch_tool_lbl_, "Kuas");
        lv_obj_set_style_text_color(sketch_tool_lbl_, sketch_color_, LV_PART_MAIN);
    }
}

void NovaDisplay::SetSketchBrushSize(int sz) {
    sketch_brush_size_ = sz;
    if (sketch_size_btn_) {
        lv_obj_t* lbl = lv_obj_get_child(sketch_size_btn_, 0);
        if (lbl)
            lv_label_set_text_fmt(lbl, "%dpx", sz);
    }
}

void NovaDisplay::ToggleSketchEraser() {
    sketch_eraser_ = !sketch_eraser_;
    if (sketch_tool_lbl_) {
        if (sketch_eraser_) {
            lv_label_set_text(sketch_tool_lbl_, "Hapus");
            lv_obj_set_style_text_color(sketch_tool_lbl_, C_AMBER, LV_PART_MAIN);
        } else {
            lv_label_set_text(sketch_tool_lbl_, "Kuas");
            lv_obj_set_style_text_color(sketch_tool_lbl_, sketch_color_, LV_PART_MAIN);
        }
    }
    if (callbacks_.trigger_click)
        callbacks_.trigger_click();
}

static void SketchCanvasDrawLine(lv_obj_t* canvas, int buf_w, int buf_h, int x0, int y0, int x1,
                                 int y1, lv_color_t color, int sz) {
    if (!canvas)
        return;
    int dx = abs(x1 - x0);
    int dy = abs(y1 - y0);
    int sx = (x0 < x1) ? 1 : -1;
    int sy = (y0 < y1) ? 1 : -1;
    int err = dx - dy;
    int r = sz / 2;

    while (true) {
        for (int oy = -r; oy <= r; ++oy) {
            for (int ox = -r; ox <= r; ++ox) {
                int px = x0 + ox;
                int py = y0 + oy;
                if (px >= 0 && px < buf_w && py >= 0 && py < buf_h) {
                    lv_canvas_set_px(canvas, px, py, color, LV_OPA_COVER);
                }
            }
        }
        if (x0 == x1 && y0 == y1)
            break;
        int e2 = 2 * err;
        if (e2 > -dy) {
            err -= dy;
            x0 += sx;
        }
        if (e2 < dx) {
            err += dx;
            y0 += sy;
        }
    }
}

void NovaDisplay::BuildSketch() {
    lv_obj_t* root = NewRoot();
    MakeHeader(root, "Papan Gambar", true);

    bool is_land = (width_ > 240);
    int bar_y = is_land ? 34 : 36;
    int bar_h = is_land ? 24 : 28;

    // Palette Colors: White, Red, Yellow, Green, Cyan, Violet
    static const lv_color_t kPalette[6] = {lv_color_hex(0xFFFFFF), lv_color_hex(0xEF4444),
                                           lv_color_hex(0xFACC15), lv_color_hex(0x22C55E),
                                           lv_color_hex(0x06B6D4), lv_color_hex(0xA855F7)};
    int swatch_sz = is_land ? 18 : 20;
    int swatch_gap = is_land ? 4 : 5;
    int start_x = is_land ? 8 : 6;

    for (int i = 0; i < 6; ++i) {
        lv_obj_t* sw = lv_btn_create(root);
        lv_obj_set_pos(sw, start_x + i * (swatch_sz + swatch_gap), bar_y + (bar_h - swatch_sz) / 2);
        lv_obj_set_size(sw, swatch_sz, swatch_sz);
        lv_obj_set_style_bg_color(sw, kPalette[i], LV_PART_MAIN);
        lv_obj_set_style_radius(sw, swatch_sz / 2, LV_PART_MAIN);
        lv_obj_set_style_border_color(sw, lv_color_hex(0x475569), LV_PART_MAIN);
        lv_obj_set_style_border_width(sw, 1, LV_PART_MAIN);

        lv_obj_set_user_data(sw, (void*)(intptr_t)i);
        lv_obj_add_event_cb(
            sw,
            [](lv_event_t* e) {
                auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(e));
                if (!self)
                    return;
                int idx = (int)(intptr_t)lv_obj_get_user_data((lv_obj_t*)lv_event_get_target(e));
                static const lv_color_t kP[6] = {lv_color_hex(0xFFFFFF), lv_color_hex(0xEF4444),
                                                 lv_color_hex(0xFACC15), lv_color_hex(0x22C55E),
                                                 lv_color_hex(0x06B6D4), lv_color_hex(0xA855F7)};
                self->SetSketchColor(kP[idx % 6]);
                if (self->callbacks_.trigger_click)
                    self->callbacks_.trigger_click();
            },
            LV_EVENT_CLICKED, this);
    }

    int right_x = start_x + 6 * (swatch_sz + swatch_gap) + 4;

    // Size Toggle Button
    sketch_size_btn_ = lv_btn_create(root);
    lv_obj_set_pos(sketch_size_btn_, right_x, bar_y + (bar_h - 22) / 2);
    lv_obj_set_size(sketch_size_btn_, 32, 22);
    StyleButton(sketch_size_btn_, C_PANEL, C_BORDER, 4);
    lv_obj_t* sz_lbl = MakeCenteredLabel(sketch_size_btn_, "2px", 0, 0, 32, 22, FONT_10, C_TEXT);
    lv_obj_center(sz_lbl);
    lv_obj_add_event_cb(
        sketch_size_btn_,
        [](lv_event_t* e) {
            auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(e));
            if (!self)
                return;
            int next_sz =
                (self->sketch_brush_size_ == 2) ? 4 : ((self->sketch_brush_size_ == 4) ? 6 : 2);
            self->SetSketchBrushSize(next_sz);
            if (self->callbacks_.trigger_click)
                self->callbacks_.trigger_click();
        },
        LV_EVENT_CLICKED, this);

    // Eraser Button
    lv_obj_t* eraser_btn = lv_btn_create(root);
    lv_obj_set_pos(eraser_btn, right_x + 36, bar_y + (bar_h - 22) / 2);
    lv_obj_set_size(eraser_btn, is_land ? 32 : 36, 22);
    StyleButton(eraser_btn, C_PANEL, C_BORDER, 4);
    lv_obj_t* er_lbl =
        MakeCenteredLabel(eraser_btn, "Hps", 0, 0, is_land ? 32 : 36, 22, FONT_10, C_AMBER);
    lv_obj_center(er_lbl);
    lv_obj_add_event_cb(
        eraser_btn,
        [](lv_event_t* e) {
            auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(e));
            if (!self)
                return;
            self->ToggleSketchEraser();
        },
        LV_EVENT_CLICKED, this);

    // Clear Canvas Button
    lv_obj_t* clear_btn = lv_btn_create(root);
    lv_obj_set_pos(clear_btn, right_x + (is_land ? 72 : 76), bar_y + (bar_h - 22) / 2);
    lv_obj_set_size(clear_btn, is_land ? 32 : 34, 22);
    StyleButton(clear_btn, C_PANEL, C_BORDER, 4);
    lv_obj_t* cl_lbl =
        MakeCenteredLabel(clear_btn, "Clr", 0, 0, is_land ? 32 : 34, 22, FONT_10, C_RED);
    lv_obj_center(cl_lbl);
    lv_obj_add_event_cb(
        clear_btn,
        [](lv_event_t* e) {
            auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(e));
            if (!self)
                return;
            self->ClearSketchpad();
        },
        LV_EVENT_CLICKED, this);

    // Canvas Dimensions: leave header and bottom nav safe
    int canvas_x = 4;
    int canvas_y = is_land ? 62 : 68;
    sketch_buf_w_ = is_land ? 312 : 232;
    sketch_buf_h_ = is_land ? 144 : 216;

    if (sketch_buf_) {
        free(sketch_buf_);
        sketch_buf_ = nullptr;
    }
    size_t bytes = (size_t)sketch_buf_w_ * sketch_buf_h_ * sizeof(uint16_t) + 64;
    sketch_buf_ = (lv_color_t*)heap_caps_malloc(bytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!sketch_buf_) {
        sketch_buf_ = (lv_color_t*)malloc(bytes);
    }

    sketch_canvas_ = lv_canvas_create(root);
    lv_obj_set_pos(sketch_canvas_, canvas_x, canvas_y);
    lv_obj_set_size(sketch_canvas_, sketch_buf_w_, sketch_buf_h_);
    if (sketch_buf_) {
        lv_canvas_set_buffer(sketch_canvas_, sketch_buf_, sketch_buf_w_, sketch_buf_h_,
                             LV_COLOR_FORMAT_RGB565);
        lv_canvas_fill_bg(sketch_canvas_, lv_color_hex(0x0F172A), LV_OPA_COVER);
    }
    lv_obj_set_style_border_color(sketch_canvas_, C_BORDER, LV_PART_MAIN);
    lv_obj_set_style_border_width(sketch_canvas_, 1, LV_PART_MAIN);
    lv_obj_set_style_radius(sketch_canvas_, 6, LV_PART_MAIN);
    lv_obj_add_flag(sketch_canvas_, LV_OBJ_FLAG_CLICKABLE);

    sketch_prev_pt_ = {-1, -1};

    // Canvas touch handler for drawing
    auto touch_cb = [](lv_event_t* e) {
        auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(e));
        if (!self || !self->sketch_canvas_ || !self->sketch_buf_)
            return;
        lv_event_code_t code = lv_event_get_code(e);

        lv_indev_t* indev = lv_indev_active();
        if (!indev)
            return;
        lv_point_t pt;
        lv_indev_get_point(indev, &pt);

        lv_area_t a;
        lv_obj_get_coords(self->sketch_canvas_, &a);
        int cx = pt.x - a.x1;
        int cy = pt.y - a.y1;
        cx = std::max(0, std::min(cx, self->sketch_buf_w_ - 1));
        cy = std::max(0, std::min(cy, self->sketch_buf_h_ - 1));

        lv_color_t draw_col = self->sketch_eraser_ ? lv_color_hex(0x0F172A) : self->sketch_color_;
        int sz = self->sketch_brush_size_;

        if (code == LV_EVENT_PRESSED) {
            self->sketch_prev_pt_ = {cx, cy};
            SketchCanvasDrawLine(self->sketch_canvas_, self->sketch_buf_w_, self->sketch_buf_h_, cx,
                                 cy, cx, cy, draw_col, sz);
        } else if (code == LV_EVENT_PRESSING) {
            if (self->sketch_prev_pt_.x >= 0) {
                SketchCanvasDrawLine(self->sketch_canvas_, self->sketch_buf_w_, self->sketch_buf_h_,
                                     self->sketch_prev_pt_.x, self->sketch_prev_pt_.y, cx, cy,
                                     draw_col, sz);
            }
            self->sketch_prev_pt_ = {cx, cy};
        } else if (code == LV_EVENT_RELEASED) {
            self->sketch_prev_pt_ = {-1, -1};
        }
    };

    lv_obj_add_event_cb(sketch_canvas_, touch_cb, LV_EVENT_PRESSED, this);
    lv_obj_add_event_cb(sketch_canvas_, touch_cb, LV_EVENT_PRESSING, this);
    lv_obj_add_event_cb(sketch_canvas_, touch_cb, LV_EVENT_RELEASED, this);

    MakeBottomNav(root, PAGE_APPS);
}

// ============================================================================
// RESOURCE & TASK MONITOR (ESP32-S3 DASHBOARD)
// ============================================================================

static lv_obj_t* s_mon_bat_lbl_ = nullptr;

void NovaDisplay::MonitorTick() {
    if (GetCurrentPage() != PAGE_MONITOR) {
        if (monitor_timer_) {
            lv_timer_del(monitor_timer_);
            monitor_timer_ = nullptr;
        }
        return;
    }
    // 1. Uptime
    int64_t uptime_sec = esp_timer_get_time() / 1000000ULL;
    int up_h = (int)(uptime_sec / 3600);
    int up_m = (int)((uptime_sec % 3600) / 60);
    int up_s = (int)(uptime_sec % 60);
    if (mon_uptime_lbl_) {
        lv_label_set_text_fmt(mon_uptime_lbl_, "Uptime: %02d:%02d:%02d", up_h, up_m, up_s);
    }

    // 1b. Live Battery Health
    if (s_mon_bat_lbl_ && lv_obj_is_valid(s_mon_bat_lbl_)) {
        int blvl = 0, bmv = 0, braw = 0;
        bool bchg = false;
        if (callbacks_.get_battery && callbacks_.get_battery(blvl, bchg, bmv, braw)) {
            lv_label_set_text_fmt(s_mon_bat_lbl_, "Baterai: %d%% (%.2fV) %s",
                                  blvl, bmv / 1000.0f, bchg ? "[CHG]" : "");
            lv_obj_set_style_text_color(s_mon_bat_lbl_,
                                        bchg ? C_MINT : (blvl <= 20 ? C_RED : C_CYAN),
                                        LV_PART_MAIN);
        } else {
            lv_label_set_text(s_mon_bat_lbl_, "Baterai: --%");
        }
    }

    // 2. Chip Temperature
    if (mon_temp_lbl_) {
        float t = callbacks_.get_temperature ? callbacks_.get_temperature() : 0.0f;
        lv_label_set_text_fmt(mon_temp_lbl_, "%.1f C", t);
        if (t < 50.0f) {
            lv_obj_set_style_text_color(mon_temp_lbl_, C_MINT, LV_PART_MAIN);
        } else if (t < 65.0f) {
            lv_obj_set_style_text_color(mon_temp_lbl_, C_AMBER, LV_PART_MAIN);
        } else {
            lv_obj_set_style_text_color(mon_temp_lbl_, C_RED, LV_PART_MAIN);
        }
    }

    // 3. Internal SRAM
    size_t free_sram = esp_get_free_internal_heap_size();
    int total_sram_kb = 384;
    int free_sram_kb = (int)(free_sram / 1024);
    int used_sram_kb = std::max(0, total_sram_kb - free_sram_kb);
    int sram_pct = std::max(0, std::min(100, (used_sram_kb * 100) / total_sram_kb));
    if (mon_sram_bar_) {
        lv_bar_set_value(mon_sram_bar_, sram_pct, LV_ANIM_OFF);
    }
    if (mon_sram_lbl_) {
        lv_label_set_text_fmt(mon_sram_lbl_, "%d KB Sisa / %d%% Terpakai", free_sram_kb, sram_pct);
    }

    // 4. PSRAM (8 MB)
    size_t free_psram = heap_caps_get_free_size(MALLOC_CAP_SPIRAM);
    float free_psram_mb = (float)free_psram / (1024.0f * 1024.0f);
    int psram_pct = (int)((1.0f - (free_psram_mb / 8.0f)) * 100.0f);
    psram_pct = std::max(0, std::min(100, psram_pct));
    if (mon_psram_bar_) {
        lv_bar_set_value(mon_psram_bar_, psram_pct, LV_ANIM_OFF);
    }
    if (mon_psram_lbl_) {
        lv_label_set_text_fmt(mon_psram_lbl_, "%.2f MB Sisa / 8 MB (%d%%)", free_psram_mb,
                              psram_pct);
    }

    // 5. Wi-Fi & IP
    if (mon_wifi_lbl_) {
        wifi_ap_record_t ap;
        if (esp_wifi_sta_get_ap_info(&ap) == ESP_OK) {
            esp_netif_ip_info_t ip_info;
            esp_netif_t* sta_netif = esp_netif_get_handle_from_ifkey("WIFI_STA_DEF");
            char s_ip[24] = "0.0.0.0";
            if (sta_netif && esp_netif_get_ip_info(sta_netif, &ip_info) == ESP_OK &&
                ip_info.ip.addr != 0) {
                esp_ip4addr_ntoa(&ip_info.ip, s_ip, sizeof(s_ip));
            }
            lv_label_set_text_fmt(mon_wifi_lbl_, "%s (%d dBm)  |  IP: %s", (char*)ap.ssid, ap.rssi,
                                  s_ip);
        } else {
            lv_label_set_text(mon_wifi_lbl_, "Wi-Fi: Terputus / Mode Hotspot");
        }
    }
}

void NovaDisplay::BuildMonitor() {
    lv_obj_t* root = NewRoot();
    MakeHeader(root, "Monitor Sistem", true);

    bool is_land = (width_ > 240);

    if (is_land) {
        // Landscape: 2 Column Layout
        // Left Column: CPU & SRAM
        lv_obj_t* col1 = MakePanel(root, 8, 36, 148, 168, C_PANEL, C_BORDER, 8);
        MakeLabel(col1, "ESP32-S3 SoC", 8, 6, 132, 16, FONT_12, C_CYAN);
        mon_cpu_lbl_ = MakeLabel(col1, "Dual-Core LX7 @ 240MHz", 8, 24, 132, 14, FONT_10, C_MUTED);

        MakeLabel(col1, "Suhu Chip:", 8, 44, 70, 14, FONT_10, C_MUTED);
        mon_temp_lbl_ = MakeLabel(col1, "-- C", 80, 44, 60, 14, FONT_12, C_MINT);

        mon_uptime_lbl_ = MakeLabel(col1, "Uptime: 00:00:00", 8, 60, 132, 14, FONT_10, C_MUTED);
        s_mon_bat_lbl_ = MakeLabel(col1, "Baterai: --%", 8, 76, 132, 14, FONT_10, C_CYAN);

        MakeLabel(col1, "Internal SRAM (384KB)", 8, 96, 132, 14, FONT_10, C_TEXT);
        mon_sram_bar_ = lv_bar_create(col1);
        lv_obj_set_pos(mon_sram_bar_, 8, 114);
        lv_obj_set_size(mon_sram_bar_, 132, 8);
        lv_obj_set_style_bg_color(mon_sram_bar_, C_PANEL_2, LV_PART_MAIN);
        lv_obj_set_style_bg_color(mon_sram_bar_, C_CYAN, LV_PART_INDICATOR);
        lv_obj_set_style_radius(mon_sram_bar_, 4, LV_PART_MAIN);
        lv_obj_set_style_radius(mon_sram_bar_, 4, LV_PART_INDICATOR);

        mon_sram_lbl_ = MakeLabel(col1, "-- KB Sisa", 8, 126, 132, 14, FONT_10, C_MUTED);

        // Right Column: PSRAM & Network
        lv_obj_t* col2 = MakePanel(root, 164, 36, 148, 168, C_PANEL, C_BORDER, 8);
        MakeLabel(col2, "Memori PSRAM (8 MB)", 8, 6, 132, 16, FONT_12, C_VIOLET);
        mon_psram_bar_ = lv_bar_create(col2);
        lv_obj_set_pos(mon_psram_bar_, 8, 28);
        lv_obj_set_size(mon_psram_bar_, 132, 8);
        lv_obj_set_style_bg_color(mon_psram_bar_, C_PANEL_2, LV_PART_MAIN);
        lv_obj_set_style_bg_color(mon_psram_bar_, C_VIOLET, LV_PART_INDICATOR);
        lv_obj_set_style_radius(mon_psram_bar_, 4, LV_PART_MAIN);
        lv_obj_set_style_radius(mon_psram_bar_, 4, LV_PART_INDICATOR);

        mon_psram_lbl_ = MakeLabel(col2, "-- MB Sisa", 8, 40, 132, 14, FONT_10, C_MUTED);

        MakeLabel(col2, "Jaringan Wi-Fi", 8, 66, 132, 16, FONT_12, C_AMBER);
        mon_wifi_lbl_ = MakeLabel(col2, "Memeriksa sinyal...", 8, 88, 132, 32, FONT_10, C_MUTED);
        lv_label_set_long_mode(mon_wifi_lbl_, LV_LABEL_LONG_WRAP);

        lv_obj_t* rf_btn = lv_btn_create(col2);
        lv_obj_set_pos(rf_btn, 8, 128);
        lv_obj_set_size(rf_btn, 132, 26);
        StyleButton(rf_btn, C_PANEL_2, C_BORDER, 6);
        lv_obj_t* rfl = MakeCenteredLabel(rf_btn, "Segarkan", 0, 0, 132, 26, FONT_10, C_TEXT);
        lv_obj_center(rfl);
        lv_obj_add_event_cb(
            rf_btn,
            [](lv_event_t* e) {
                auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(e));
                if (self)
                    self->MonitorTick();
            },
            LV_EVENT_CLICKED, this);
    } else {
        // Portrait: Stacked Cards (width 224, centered x=8, Y=36..286)
        // Card 1: SoC, Temp & Battery
        lv_obj_t* c1 = MakePanel(root, 8, 36, 224, 62, C_PANEL, C_BORDER, 8);
        MakeLabel(c1, "ESP32-S3 SoC (240MHz)", 8, 4, 146, 16, FONT_12, C_CYAN);
        mon_uptime_lbl_ = MakeLabel(c1, "Uptime: 00:00:00", 8, 22, 146, 14, FONT_10, C_MUTED);
        s_mon_bat_lbl_ = MakeLabel(c1, "Baterai: --%", 8, 38, 146, 14, FONT_10, C_CYAN);

        MakeLabel(c1, "Suhu", 164, 4, 52, 14, FONT_10, C_MUTED);
        mon_temp_lbl_ = MakeCenteredLabel(c1, "-- C", 154, 22, 62, 18, FONT_14, C_MINT);

        // Card 2: SRAM (384KB)
        lv_obj_t* c2 = MakePanel(root, 8, 100, 224, 54, C_PANEL, C_BORDER, 8);
        MakeLabel(c2, "Internal SRAM (384 KB)", 8, 4, 208, 14, FONT_10, C_TEXT);
        mon_sram_bar_ = lv_bar_create(c2);
        lv_obj_set_pos(mon_sram_bar_, 8, 22);
        lv_obj_set_size(mon_sram_bar_, 208, 8);
        lv_obj_set_style_bg_color(mon_sram_bar_, C_PANEL_2, LV_PART_MAIN);
        lv_obj_set_style_bg_color(mon_sram_bar_, C_CYAN, LV_PART_INDICATOR);
        lv_obj_set_style_radius(mon_sram_bar_, 4, LV_PART_MAIN);
        lv_obj_set_style_radius(mon_sram_bar_, 4, LV_PART_INDICATOR);
        mon_sram_lbl_ = MakeLabel(c2, "-- KB Sisa", 8, 34, 208, 14, FONT_10, C_MUTED);

        // Card 3: PSRAM (8 MB)
        lv_obj_t* c3 = MakePanel(root, 8, 158, 224, 54, C_PANEL, C_BORDER, 8);
        MakeLabel(c3, "Memori Eksternal PSRAM (8 MB)", 8, 4, 208, 14, FONT_10, C_VIOLET);
        mon_psram_bar_ = lv_bar_create(c3);
        lv_obj_set_pos(mon_psram_bar_, 8, 22);
        lv_obj_set_size(mon_psram_bar_, 208, 8);
        lv_obj_set_style_bg_color(mon_psram_bar_, C_PANEL_2, LV_PART_MAIN);
        lv_obj_set_style_bg_color(mon_psram_bar_, C_VIOLET, LV_PART_INDICATOR);
        lv_obj_set_style_radius(mon_psram_bar_, 4, LV_PART_MAIN);
        lv_obj_set_style_radius(mon_psram_bar_, 4, LV_PART_INDICATOR);
        mon_psram_lbl_ = MakeLabel(c3, "-- MB Sisa", 8, 34, 208, 14, FONT_10, C_MUTED);

        // Card 4: Wi-Fi STA
        lv_obj_t* c4 = MakePanel(root, 8, 216, 224, 66, C_PANEL, C_BORDER, 8);
        MakeLabel(c4, "Status Jaringan Wi-Fi", 8, 4, 208, 14, FONT_10, C_AMBER);
        mon_wifi_lbl_ = MakeLabel(c4, "Memeriksa koneksi...", 8, 22, 208, 38, FONT_10, C_MUTED);
        lv_label_set_long_mode(mon_wifi_lbl_, LV_LABEL_LONG_WRAP);
    }

    MonitorTick();

    if (monitor_timer_) {
        lv_timer_del(monitor_timer_);
        monitor_timer_ = nullptr;
    }
    monitor_timer_ = lv_timer_create([](lv_timer_t* t) {
        auto* self = static_cast<NovaDisplay*>(lv_timer_get_user_data(t));
        if (self) self->MonitorTick();
    }, 2000, this);

    MakeBottomNav(root, PAGE_APPS);
}





// ============================================================================
// CHRONOS INTEGRATION & NATIVE NOVA OS BLUETOOTH FEATURES
// ============================================================================
