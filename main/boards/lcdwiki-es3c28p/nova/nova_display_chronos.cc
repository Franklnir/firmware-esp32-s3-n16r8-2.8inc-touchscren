#include <cmath>
#include "nova_display_internal.h"

static bool CheckAndExtractOtp(const std::string& app, const std::string& title,
                               const std::string& message, std::string& out_service,
                               std::string& out_otp_code) {
    if (message.empty() && title.empty())
        return false;

    std::string combined = app + " " + title + " " + message;
    std::string lower = combined;
    for (char& c : lower) {
        c = (char)tolower((unsigned char)c);
    }

    bool has_otp_kw = false;
    static const char* const kKeywords[] = {
        "otp",        "token",        "kode verifikasi",   "verification code", "verifikasi",
        "kode masuk", "login code",   "kode konfirmasi",   "security code",     "kode keamanan",
        "passcode",   "kode rahasia", "one time password", "autentikasi"};
    for (const char* kw : kKeywords) {
        if (lower.find(kw) != std::string::npos) {
            has_otp_kw = true;
            break;
        }
    }
    if (!has_otp_kw)
        return false;

    // Service identification
    static const struct {
        const char* key;
        const char* name;
    } kServices[] = {{"bca", "BCA BANK"},
                     {"mandiri", "BANK MANDIRI"},
                     {"bri", "BANK BRI"},
                     {"bni", "BANK BNI"},
                     {"bsi", "BANK BSI"},
                     {"cimb", "CIMB NIAGA"},
                     {"permata", "PERMATA BANK"},
                     {"jenius", "JENIUS"},
                     {"jago", "BANK JAGO"},
                     {"dana", "DANA"},
                     {"ovo", "OVO"},
                     {"gopay", "GOPAY"},
                     {"gojek", "GOJEK"},
                     {"grab", "GRAB"},
                     {"shopee", "SHOPEE"},
                     {"tokopedia", "TOKOPEDIA"},
                     {"blibli", "BLIBLI"},
                     {"lazada", "LAZADA"},
                     {"google", "GOOGLE"},
                     {"whatsapp", "WHATSAPP"},
                     {"telegram", "TELEGRAM"},
                     {"tiktok", "TIKTOK"},
                     {"facebook", "FACEBOOK"},
                     {"instagram", "INSTAGRAM"},
                     {"microsoft", "MICROSOFT"},
                     {"apple", "APPLE ID"}};

    out_service.clear();
    for (const auto& s : kServices) {
        if (lower.find(s.key) != std::string::npos) {
            out_service = s.name;
            break;
        }
    }
    if (out_service.empty()) {
        if (!title.empty() && title.length() <= 20) {
            out_service = title;
        } else if (!app.empty()) {
            out_service = app;
        } else {
            out_service = "SMS BANKING";
        }
    }

    // 1. Check Google format: G-123456
    size_t g_pos = message.find("G-");
    if (g_pos != std::string::npos && g_pos + 8 <= message.length()) {
        bool all_num = true;
        for (int i = 0; i < 6; ++i) {
            if (!isdigit((unsigned char)message[g_pos + 2 + i])) {
                all_num = false;
                break;
            }
        }
        if (all_num) {
            out_otp_code = message.substr(g_pos, 8);
            return true;
        }
    }

    // 2. Scan after prefixes
    static const char* const kPrefixes[] = {
        "otp:",  "otp :",  "otp adalah", "otp anda", "kode:",   "kode :", "kode anda",
        "code:", "code :", "code is",    "token:",   "token :", "adalah", "is"};
    for (const char* pfx : kPrefixes) {
        size_t idx = lower.find(pfx);
        if (idx != std::string::npos) {
            size_t s = idx + strlen(pfx);
            while (s < message.length() &&
                   (message[s] == ' ' || message[s] == ':' || message[s] == '=')) {
                s++;
            }
            std::string cand;
            while (s < message.length() &&
                   (isdigit((unsigned char)message[s]) || message[s] == '-')) {
                cand += message[s++];
            }
            int digits = 0;
            for (char c : cand)
                if (isdigit((unsigned char)c))
                    digits++;
            if (digits >= 4 && digits <= 8) {
                out_otp_code = cand;
                return true;
            }
        }
    }

    // 3. Scan standalone candidates
    for (size_t i = 0; i < message.length();) {
        if (isdigit((unsigned char)message[i])) {
            size_t start = i;
            while (i < message.length() &&
                   (isdigit((unsigned char)message[i]) || message[i] == '-')) {
                i++;
            }
            std::string cand = message.substr(start, i - start);
            int digits = 0;
            for (char c : cand)
                if (isdigit((unsigned char)c))
                    digits++;

            if (digits >= 4 && digits <= 8) {
                bool is_currency = false;
                if (start >= 2) {
                    size_t pre_start = (start >= 5) ? start - 5 : 0;
                    std::string pre = message.substr(pre_start, start - pre_start);
                    for (char& c : pre)
                        c = (char)tolower((unsigned char)c);
                    if (pre.find("rp") != std::string::npos ||
                        pre.find("idr") != std::string::npos) {
                        is_currency = true;
                    }
                }
                if (digits == 4 &&
                    (cand == "2024" || cand == "2025" || cand == "2026" || cand == "2027")) {
                    is_currency = true;
                }
                if (!is_currency) {
                    out_otp_code = cand;
                    return true;
                }
            }
        } else {
            i++;
        }
    }

    return false;
}

static bool CheckAndExtractPayment(const std::string& app, const std::string& title,
                                   const std::string& message, std::string& out_kind,
                                   std::string& out_amount) {
    auto to_lower = [](std::string s) {
        for (char& c : s)
            c = (char)tolower((unsigned char)c);
        return s;
    };
    std::string combined = title + " " + message;
    std::string low = to_lower(app + " " + combined);

    bool is_transfer = (low.find("transfer") != std::string::npos);
    bool is_topup =
        (low.find("top up") != std::string::npos || low.find("topup") != std::string::npos);
    bool is_qris = (low.find("qris") != std::string::npos);
    bool is_pay =
        (low.find("pembayaran") != std::string::npos ||
         low.find("uang masuk") != std::string::npos ||
         low.find("dana masuk") != std::string::npos ||
         low.find("saldo masuk") != std::string::npos ||
         low.find("menerima") != std::string::npos || low.find("diterima") != std::string::npos ||
         low.find("dibayar") != std::string::npos ||
         low.find("masuk sebesar") != std::string::npos || is_transfer || is_topup || is_qris);
    if (!is_pay)
        return false;

    // Ignore outgoing transfers/payments unless explicit incoming marker is present
    bool explicit_incoming =
        (low.find("uang masuk") != std::string::npos ||
         low.find("dana masuk") != std::string::npos ||
         low.find("saldo masuk") != std::string::npos ||
         low.find("transfer masuk") != std::string::npos ||
         low.find("pembayaran masuk") != std::string::npos ||
         low.find("pembayaran diterima") != std::string::npos ||
         low.find("menerima") != std::string::npos || low.find("diterima") != std::string::npos ||
         low.find("dibayar") != std::string::npos ||
         low.find("masuk sebesar") != std::string::npos);
    bool is_outgoing = (low.find("transfer ke ") != std::string::npos ||
                        low.find("kirim ke ") != std::string::npos ||
                        low.find("berhasil dikirim") != std::string::npos ||
                        low.find("keluar") != std::string::npos ||
                        low.find("pembayaran ke ") != std::string::npos ||
                        low.find("bayar ke ") != std::string::npos ||
                        low.find("berhasil dibayar ke ") != std::string::npos ||
                        low.find("anda membayar") != std::string::npos ||
                        low.find("anda mentransfer") != std::string::npos);
    if (is_outgoing && !explicit_incoming)
        return false;

    // Extract "Rp 50.000" / "Rp50.000,00" / "Rp. 50.000" / "IDR 100.000"
    // Search all word-boundary occurrences so words like "perpanjangan" or "android"
    // do not abort parsing before the real currency amount.
    std::string comb_low = to_lower(combined);
    auto extract_for_prefix = [&](const char* prefix) -> std::string {
        size_t prefix_len = strlen(prefix);
        size_t search_from = 0;
        while ((search_from = comb_low.find(prefix, search_from)) != std::string::npos) {
            bool left_ok = (search_from == 0) || !isalnum((unsigned char)comb_low[search_from - 1]);
            size_t i = search_from + prefix_len;
            search_from = i;
            if (!left_ok)
                continue;

            // Optional single dot (e.g. "Rp.") and whitespace before first digit
            while (i < combined.size() && combined[i] == ' ')
                i++;
            if (i < combined.size() && combined[i] == '.')
                i++;
            while (i < combined.size() && combined[i] == ' ')
                i++;
            if (i >= combined.size() || !isdigit((unsigned char)combined[i]))
                continue;

            std::string cand;
            while (i < combined.size()) {
                char ch = combined[i];
                if (isdigit((unsigned char)ch) || ch == '.' || ch == ',') {
                    cand.push_back(ch);
                    i++;
                } else {
                    break;
                }
            }
            while (!cand.empty() && (cand.back() == '.' || cand.back() == ',')) {
                cand.pop_back();
            }
            if (!cand.empty()) {
                return cand;
            }
        }
        return {};
    };

    std::string digits = extract_for_prefix("rp");
    if (digits.empty()) {
        digits = extract_for_prefix("idr");
    }
    if (digits.empty())
        return false;

    out_amount = "Rp " + digits;
    if (is_transfer && low.find("masuk") != std::string::npos)
        out_kind = "TRANSFER MASUK";
    else if (is_qris)
        out_kind = "PEMBAYARAN QRIS";
    else if (is_topup)
        out_kind = "TOP UP MASUK";
    else if (is_transfer)
        out_kind = "TRANSFER MASUK";
    else
        out_kind = "PEMBAYARAN MASUK";
    return true;
}

void NovaDisplay::DismissPaymentOverlay() {
    if (payment_timer_) {
        lv_timer_del(payment_timer_);
        payment_timer_ = nullptr;
    }
    if (payment_overlay_) {
        lv_obj_del(payment_overlay_);
        payment_overlay_ = nullptr;
    }
}

void NovaDisplay::MaybeSpeakPayment(const std::string& app, const std::string& title,
                                    const std::string& message) {
    if (!Settings("chronos", true).GetInt("alert", 1))
        return;
    if (Settings("nova", false).GetInt("pay_voice", 1) == 0 || !callbacks_.on_speak_payment)
        return;
    std::string otp_service, otp_code;
    if (CheckAndExtractOtp(app, title, message, otp_service, otp_code))
        return;
    std::string pay_kind, pay_amount;
    if (CheckAndExtractPayment(app, title, message, pay_kind, pay_amount)) {
        callbacks_.on_speak_payment(pay_kind, pay_amount, false);
    }
}

void NovaDisplay::ShowNotificationBanner(const std::string& app, const std::string& title,
                                         const std::string& message) {
    if (!Settings("chronos", true).GetInt("alert", 1))
        return;
    // 1. Check if this is an OTP / SMS Banking token
    std::string otp_service, otp_code;
    if (CheckAndExtractOtp(app, title, message, otp_service, otp_code)) {
        ESP_LOGI(TAG, "Smart OTP Notification detected: service='%s', code='%s'",
                 otp_service.c_str(), otp_code.c_str());
        ShowOtpHighlight(otp_service, otp_code, message);
        return;
    }
    // 2. Check if notification contains incoming payment amount
    std::string pay_kind, pay_amount;
    bool is_payment = CheckAndExtractPayment(app, title, message, pay_kind, pay_amount);
    if (is_payment && Settings("nova", false).GetInt("pay_focus", 1) != 0) {
        lvgl_port_lock(0);
        lv_display_trigger_activity(nullptr);
        ApplyBrightness(extreme_power_save_ ? std::min<uint8_t>(brightness_, 35) : brightness_,
                        false);
        lv_obj_t* top = lv_layer_top();
        if (top) {
            DismissPaymentOverlay();
            payment_overlay_ = lv_obj_create(top);
            lv_obj_set_pos(payment_overlay_, 0, 0);
            lv_obj_set_size(payment_overlay_, width_, height_);
            lv_obj_set_style_bg_color(payment_overlay_, lv_color_hex(0x000000), 0);
            lv_obj_set_style_bg_opa(payment_overlay_, LV_OPA_80, 0);
            lv_obj_set_style_border_width(payment_overlay_, 0, 0);
            lv_obj_set_style_radius(payment_overlay_, 0, 0);
            lv_obj_set_style_pad_all(payment_overlay_, 0, 0);
            lv_obj_clear_flag(payment_overlay_, LV_OBJ_FLAG_SCROLLABLE);
            lv_obj_add_flag(payment_overlay_, LV_OBJ_FLAG_CLICKABLE);
            lv_obj_add_event_cb(
                payment_overlay_,
                [](lv_event_t* e) {
                    if (lv_event_get_code(e) != LV_EVENT_CLICKED)
                        return;
                    auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(e));
                    if (self)
                        self->DismissPaymentOverlay();
                },
                LV_EVENT_CLICKED, this);

            int cw = (width_ > 240) ? 260 : 216;
            int ch = 186;
            lv_obj_t* card = lv_obj_create(payment_overlay_);
            lv_obj_set_size(card, cw, ch);
            lv_obj_center(card);
            lv_obj_set_style_bg_color(card, C_PANEL, 0);
            lv_obj_set_style_bg_opa(card, LV_OPA_COVER, 0);
            lv_obj_set_style_border_color(card, lv_color_hex(0x10B981), 0);
            lv_obj_set_style_border_width(card, 2, 0);
            lv_obj_set_style_radius(card, 16, 0);
            lv_obj_set_style_pad_all(card, 0, 0);
            lv_obj_clear_flag(card, LV_OBJ_FLAG_SCROLLABLE);

            lv_obj_t* badge = lv_label_create(card);
            lv_label_set_text(badge, pay_kind.c_str());
            lv_obj_set_pos(badge, 12, 16);
            lv_obj_set_width(badge, cw - 24);
            lv_obj_set_style_text_align(badge, LV_TEXT_ALIGN_CENTER, 0);
            lv_obj_set_style_text_font(badge, FONT_12, 0);
            lv_obj_set_style_text_color(badge, lv_color_hex(0x10B981), 0);

            lv_obj_t* sub_txt = lv_label_create(card);
            lv_label_set_text(sub_txt, "Sebesar");
            lv_obj_set_pos(sub_txt, 12, 36);
            lv_obj_set_width(sub_txt, cw - 24);
            lv_obj_set_style_text_align(sub_txt, LV_TEXT_ALIGN_CENTER, 0);
            lv_obj_set_style_text_font(sub_txt, FONT_10, 0);
            lv_obj_set_style_text_color(sub_txt, C_MUTED, 0);

            lv_obj_t* amt_lbl = lv_label_create(card);
            lv_label_set_text(amt_lbl, pay_amount.c_str());
            lv_obj_set_pos(amt_lbl, 10, 56);
            lv_obj_set_width(amt_lbl, cw - 20);
            lv_obj_set_style_text_align(amt_lbl, LV_TEXT_ALIGN_CENTER, 0);
            lv_obj_set_style_text_font(amt_lbl, &lv_font_montserrat_24, 0);
            lv_obj_set_style_text_color(amt_lbl, C_TEXT, 0);
            lv_label_set_long_mode(amt_lbl, LV_LABEL_LONG_DOT);

            std::string src_str = app.empty() ? "Notifikasi" : app;
            if (!title.empty())
                src_str += " | " + title;
            lv_obj_t* src_lbl = lv_label_create(card);
            lv_label_set_text(src_lbl, src_str.c_str());
            lv_obj_set_pos(src_lbl, 12, 96);
            lv_obj_set_size(src_lbl, cw - 24, 32);
            lv_obj_set_style_text_align(src_lbl, LV_TEXT_ALIGN_CENTER, 0);
            lv_obj_set_style_text_font(src_lbl, FONT_10, 0);
            lv_obj_set_style_text_color(src_lbl, C_MUTED, 0);
            lv_label_set_long_mode(src_lbl, LV_LABEL_LONG_WRAP);

            lv_obj_t* close_btn = MakeButton(
                card, "TUTUP", 24, 138, cw - 48, 34, C_MINT, C_MINT, C_BG, FONT_12,
                [](lv_event_t* e) {
                    if (lv_event_get_code(e) != LV_EVENT_CLICKED)
                        return;
                    auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(e));
                    if (self)
                        self->DismissPaymentOverlay();
                },
                this);
            (void)close_btn;

            if (Settings("nova", false).GetInt("pay_auto_close", 1) != 0) {
                payment_timer_ = lv_timer_create(
                    [](lv_timer_t* t) {
                        auto* self = static_cast<NovaDisplay*>(lv_timer_get_user_data(t));
                        if (self) {
                            self->payment_timer_ = nullptr;
                            if (self->payment_overlay_) {
                                lv_obj_del(self->payment_overlay_);
                                self->payment_overlay_ = nullptr;
                            }
                        }
                        lv_timer_del(t);
                    },
                    6000, this);
                lv_timer_set_repeat_count(payment_timer_, 1);
            }
        }
        lvgl_port_unlock();
        if (Settings("nova", false).GetInt("pay_voice", 1) != 0 && callbacks_.on_speak_payment) {
            callbacks_.on_speak_payment(pay_kind, pay_amount, false);
        }
        return;
    }
    if (is_payment && Settings("nova", false).GetInt("pay_voice", 1) != 0 &&
        callbacks_.on_speak_payment) {
        callbacks_.on_speak_payment(pay_kind, pay_amount, false);
    }
    lvgl_port_lock(0);
    lv_obj_t* top = lv_layer_top();
    if (!top) {
        lvgl_port_unlock();
        return;
    }

    if (notif_banner_) {
        lv_obj_del(notif_banner_);
        notif_banner_ = nullptr;
    }
    if (notif_banner_timer_) {
        lv_timer_del(notif_banner_timer_);
        notif_banner_timer_ = nullptr;
    }

    int banner_w = width_ - 16;
    int banner_h = 60;

    notif_banner_ = lv_obj_create(top);
    lv_obj_set_pos(notif_banner_, 8, 4);
    lv_obj_set_size(notif_banner_, banner_w, banner_h);
    lv_obj_set_style_radius(notif_banner_, (ui_theme_mode_ == UI_THEME_NEOBRUTALISM) ? 6 : 10, 0);
    lv_obj_set_style_bg_color(notif_banner_, C_PANEL, 0);
    lv_obj_set_style_bg_opa(notif_banner_,
                            (ui_theme_mode_ == UI_THEME_GLASS) ? LV_OPA_90 : LV_OPA_COVER, 0);

    uint32_t border_color = 0x38BDF8;
    if (app.find("WhatsApp") != std::string::npos || app.find("WA") != std::string::npos)
        border_color = 0x10B981;
    else if (app.find("Telegram") != std::string::npos)
        border_color = 0x0284C7;
    else if (app.find("Instagram") != std::string::npos)
        border_color = 0xEC4899;
    else if (app.find("YouTube") != std::string::npos)
        border_color = 0xEF4444;

    lv_obj_set_style_border_color(
        notif_banner_,
        (IsEpaperTheme(ui_theme_mode_) || ui_theme_mode_ == UI_THEME_NEOBRUTALISM)
            ? C_BORDER
            : lv_color_hex(border_color),
        0);
    lv_obj_set_style_border_width(notif_banner_, 2, 0);
    lv_obj_set_style_pad_all(notif_banner_, 4, 0);
    lv_obj_set_style_pad_left(notif_banner_, 10, 0);
    lv_obj_set_style_pad_right(notif_banner_, 10, 0);
    lv_obj_clear_flag(notif_banner_, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t* bicon = lv_image_create(notif_banner_);
    int bid = callbacks_.get_ble_notif_icon ? callbacks_.get_ble_notif_icon(0) : -1;
    const lv_image_dsc_t* bic = ChronosAppIcon(app, bid);
    lv_image_set_src(bicon, bic);
    int biw = bic->header.w ? (int)bic->header.w : 32;
    lv_image_set_scale(bicon, (256 * 28) / biw);
    lv_obj_set_size(bicon, 28, 28);
    lv_obj_set_pos(bicon, 0, 16);

    lv_obj_t* title_lbl = lv_label_create(notif_banner_);
    std::string h_str = app.empty() ? "NOTIFIKASI" : app;
    if (!title.empty())
        h_str += " - " + title;
    lv_label_set_text(title_lbl, h_str.c_str());
    lv_obj_set_style_text_font(title_lbl, FONT_12, 0);
    lv_obj_set_style_text_color(
        title_lbl, (IsEpaperTheme(ui_theme_mode_)) ? C_TEXT : lv_color_hex(border_color), 0);
    lv_obj_set_pos(title_lbl, 36, 5);
    lv_obj_set_width(title_lbl, banner_w - 62);
    lv_obj_set_height(title_lbl, 18);
    lv_label_set_long_mode(title_lbl, LV_LABEL_LONG_DOT);

    lv_obj_t* msg_lbl = lv_label_create(notif_banner_);
    lv_label_set_text(msg_lbl, message.empty() ? "(Pesan baru)" : message.c_str());
    lv_obj_set_style_text_font(msg_lbl, FONT_14, 0);
    lv_obj_set_style_text_color(msg_lbl, C_TEXT, 0);
    lv_obj_set_pos(msg_lbl, 36, 31);
    lv_obj_set_width(msg_lbl, banner_w - 62);
    lv_obj_set_height(msg_lbl, 20);
    lv_label_set_long_mode(msg_lbl, LV_LABEL_LONG_SCROLL_CIRCULAR);

    notif_dragging_ = false;
    notif_swiped_ = false;

    lv_obj_move_foreground(notif_banner_);
    lv_obj_add_flag(notif_banner_, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(
        notif_banner_,
        [](lv_event_t* e) {
            auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(e));
            if (!self || !self->notif_banner_)
                return;
            lv_event_code_t code = lv_event_get_code(e);
            lv_indev_t* indev = lv_indev_active();
            lv_point_t pt = {0, 0};
            if (indev)
                lv_indev_get_point(indev, &pt);

            if (code == LV_EVENT_PRESSED) {
                self->notif_drag_start_x_ = pt.x;
                self->notif_drag_start_y_ = pt.y;
                self->notif_dragging_ = true;
                self->notif_swiped_ = false;
            } else if (code == LV_EVENT_PRESSING && self->notif_dragging_) {
                int32_t dx = pt.x - self->notif_drag_start_x_;
                int32_t dy = pt.y - self->notif_drag_start_y_;
                if (abs((int)dx) > 6 || dy < -6) {
                    self->notif_swiped_ = true;
                }
                if (self->notif_swiped_) {
                    int32_t new_y = (dy < 0) ? (4 + dy) : 4;
                    lv_obj_set_pos(self->notif_banner_, 8 + dx, new_y);
                    int32_t dist = std::max(abs((int)dx), dy < 0 ? (int)(-dy * 2) : 0);
                    int32_t opa = 230 - std::min<int32_t>(170, dist * 2);
                    lv_obj_set_style_bg_opa(self->notif_banner_, (lv_opa_t)opa, 0);
                }
            } else if (code == LV_EVENT_RELEASED || code == LV_EVENT_PRESS_LOST) {
                if (self->notif_dragging_) {
                    self->notif_dragging_ = false;
                    int32_t dx = pt.x - self->notif_drag_start_x_;
                    int32_t dy = pt.y - self->notif_drag_start_y_;
                    if (abs((int)dx) > 36 || dy < -20) {
                        self->DismissNotificationBanner();
                        return;
                    }
                    // Snap back to resting position if swipe was too short
                    if (self->notif_banner_ && lv_obj_is_valid(self->notif_banner_)) {
                        lv_obj_set_pos(self->notif_banner_, 8, 4);
                        lv_obj_set_style_bg_opa(
                            self->notif_banner_,
                            (self->ui_theme_mode_ == UI_THEME_GLASS) ? LV_OPA_90 : LV_OPA_COVER, 0);
                    }
                }
            } else if (code == LV_EVENT_CLICKED) {
                if (!self->notif_swiped_) {
                    self->DismissNotificationBanner();
                    self->NavigateTo(PAGE_NOTIF);
                }
                self->notif_swiped_ = false;
            }
        },
        LV_EVENT_ALL, this);

    notif_banner_timer_ = lv_timer_create(
        [](lv_timer_t* t) {
            auto* self = static_cast<NovaDisplay*>(lv_timer_get_user_data(t));
            if (self) {
                self->notif_banner_timer_ = nullptr;
                self->DismissNotificationBanner();
            }
        },
        6000, this);
    lv_timer_set_repeat_count(notif_banner_timer_, 1);

    lvgl_port_unlock();
}

void NovaDisplay::DismissNotificationBanner() {
    lvgl_port_lock(0);
    if (notif_banner_timer_) {
        lv_timer_del(notif_banner_timer_);
        notif_banner_timer_ = nullptr;
    }
    if (notif_banner_) {
        lv_obj_del(notif_banner_);
        notif_banner_ = nullptr;
    }
    lvgl_port_unlock();
}

void NovaDisplay::DismissBleStatusOverlay() {
    lvgl_port_lock(0);
    if (ble_overlay_timer_) {
        lv_timer_del(ble_overlay_timer_);
        ble_overlay_timer_ = nullptr;
    }
    if (ble_overlay_) {
        lv_obj_del(ble_overlay_);
        ble_overlay_ = nullptr;
    }
    lvgl_port_unlock();
}

void NovaDisplay::ShowBleStatusOverlay(bool paused) {
    lvgl_port_lock(0);
    lv_obj_t* top = lv_layer_top();
    if (!top) {
        lvgl_port_unlock();
        return;
    }
    if (ble_overlay_timer_) {
        lv_timer_del(ble_overlay_timer_);
        ble_overlay_timer_ = nullptr;
    }
    if (ble_overlay_) {
        lv_obj_del(ble_overlay_);
        ble_overlay_ = nullptr;
    }

    int w = width_ - 16;
    int h = 68;
    ble_overlay_ = lv_obj_create(top);
    lv_obj_set_pos(ble_overlay_, 8, 26);
    lv_obj_set_size(ble_overlay_, w, h);
    lv_obj_set_style_radius(ble_overlay_, (ui_theme_mode_ == UI_THEME_NEOBRUTALISM) ? 6 : 12, 0);
    lv_obj_set_style_bg_color(ble_overlay_, C_PANEL, 0);
    lv_obj_set_style_bg_opa(ble_overlay_, LV_OPA_COVER, 0);
    lv_color_t accent = paused ? lv_color_hex(0xF59E0B) : lv_color_hex(0x22C55E);
    lv_obj_set_style_border_color(
        ble_overlay_,
        (IsEpaperTheme(ui_theme_mode_) || ui_theme_mode_ == UI_THEME_NEOBRUTALISM) ? C_BORDER
                                                                                   : accent,
        0);
    lv_obj_set_style_border_width(ble_overlay_, 2, 0);
    lv_obj_set_style_pad_all(ble_overlay_, 8, 0);
    lv_obj_clear_flag(ble_overlay_, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t* ic = lv_label_create(ble_overlay_);
    lv_obj_clear_flag(ic, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_text_font(ic, FONT_ICON, 0);
    lv_label_set_text(ic, MATERIAL_SYMBOLS_BLUETOOTH);
    lv_obj_set_style_text_color(ic, (IsEpaperTheme(ui_theme_mode_)) ? C_TEXT : accent, 0);
    lv_obj_set_pos(ic, 2, 14);

    lv_obj_t* ttl = lv_label_create(ble_overlay_);
    lv_obj_clear_flag(ttl, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_text_font(ttl, FONT_12, 0);
    lv_obj_set_style_text_color(ttl, (IsEpaperTheme(ui_theme_mode_)) ? C_TEXT : accent, 0);
    lv_label_set_text(ttl, paused ? "BLUETOOTH DIJEDA" : "BLUETOOTH AKTIF");
    lv_obj_set_pos(ttl, 30, 0);
    lv_obj_set_size(ttl, w - 50, 16);
    lv_label_set_long_mode(ttl, LV_LABEL_LONG_DOT);

    lv_obj_t* msg = lv_label_create(ble_overlay_);
    lv_obj_clear_flag(msg, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_text_font(msg, FONT_10, 0);
    lv_obj_set_style_text_color(msg, C_TEXT, 0);
    lv_obj_set_style_text_line_space(msg, 2, 0);
    lv_label_set_text(
        msg, paused ? "BLE dimatikan sementara saat di Cloud/Radio agar lancar & tidak crash."
                    : "Chronos aktif kembali & otomatis menyambung ke HP.");
    lv_obj_set_pos(msg, 30, 19);
    lv_obj_set_size(msg, w - 50, 32);
    lv_label_set_long_mode(msg, LV_LABEL_LONG_WRAP);

    lv_obj_move_foreground(ble_overlay_);
    lv_obj_add_flag(ble_overlay_, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(
        ble_overlay_,
        [](lv_event_t* e) {
            if (lv_event_get_code(e) != LV_EVENT_CLICKED)
                return;
            auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(e));
            if (self)
                self->DismissBleStatusOverlay();
        },
        LV_EVENT_CLICKED, this);

    ble_overlay_timer_ = lv_timer_create(
        [](lv_timer_t* t) {
            auto* self = static_cast<NovaDisplay*>(lv_timer_get_user_data(t));
            if (self) {
                self->ble_overlay_timer_ = nullptr;
                self->DismissBleStatusOverlay();
            }
        },
        3800, this);
    lv_timer_set_repeat_count(ble_overlay_timer_, 1);
    lvgl_port_unlock();
}

void NovaDisplay::DismissOtpHighlight() {
    lvgl_port_lock(0);
    if (otp_timer_) {
        lv_timer_del(otp_timer_);
        otp_timer_ = nullptr;
    }
    if (otp_modal_) {
        lv_obj_del(otp_modal_);
        otp_modal_ = nullptr;
        otp_countdown_label_ = nullptr;
    }
    lvgl_port_unlock();
}

void NovaDisplay::ShowOtpHighlight(const std::string& service, const std::string& otp_code,
                                   const std::string& full_message) {
    lvgl_port_lock(0);
    if (notif_banner_) {
        if (notif_banner_timer_) {
            lv_timer_del(notif_banner_timer_);
            notif_banner_timer_ = nullptr;
        }
        lv_obj_del(notif_banner_);
        notif_banner_ = nullptr;
    }
    if (otp_timer_) {
        lv_timer_del(otp_timer_);
        otp_timer_ = nullptr;
    }
    if (otp_modal_) {
        lv_obj_del(otp_modal_);
        otp_modal_ = nullptr;
        otp_countdown_label_ = nullptr;
    }

    lv_obj_t* top = lv_layer_top();
    if (!top) {
        lvgl_port_unlock();
        return;
    }

    bool is_land = (width_ > 240);
    int modal_w = is_land ? 296 : 228;
    int modal_h = is_land ? 190 : 250;
    int modal_x = (width_ - modal_w) / 2;
    int modal_y = (height_ - modal_h) / 2;

    otp_modal_ = lv_obj_create(top);
    lv_obj_set_pos(otp_modal_, modal_x, modal_y);
    lv_obj_set_size(otp_modal_, modal_w, modal_h);
    lv_obj_set_style_radius(otp_modal_, 12, 0);
    lv_obj_set_style_bg_color(otp_modal_, C_PANEL, 0);
    lv_obj_set_style_bg_opa(otp_modal_, LV_OPA_COVER, 0);
    lv_obj_set_style_border_color(otp_modal_, C_AMBER, 0);
    lv_obj_set_style_border_width(otp_modal_, 2, 0);
    lv_obj_set_style_pad_all(otp_modal_, 8, 0);
    lv_obj_clear_flag(otp_modal_, LV_OBJ_FLAG_SCROLLABLE);

    // 1. Header: Lock Icon + Title + Close Button
    lv_obj_t* key_icon = lv_label_create(otp_modal_);
    lv_label_set_text(key_icon, MATERIAL_SYMBOLS_LOCK);
    lv_obj_set_style_text_font(key_icon, FONT_ICON, 0);
    lv_obj_set_style_text_color(key_icon, C_AMBER, 0);
    lv_obj_set_pos(key_icon, 4, 4);

    lv_obj_t* title_lbl = lv_label_create(otp_modal_);
    lv_label_set_text(title_lbl, "KODE OTP / TOKEN BANK");
    lv_obj_set_style_text_font(title_lbl, FONT_12, 0);
    lv_obj_set_style_text_color(title_lbl, C_AMBER, 0);
    lv_obj_set_pos(title_lbl, 26, 6);

    // Close button [X]
    lv_obj_t* close_btn = lv_btn_create(otp_modal_);
    lv_obj_set_pos(close_btn, modal_w - 40, 2);
    lv_obj_set_size(close_btn, 24, 24);
    StyleButton(close_btn, C_PANEL_2, C_BORDER, 6);
    lv_obj_set_style_pad_all(close_btn, 0, 0);
    lv_obj_t* x_lbl = lv_label_create(close_btn);
    lv_label_set_text(x_lbl, MATERIAL_SYMBOLS_CLOSE);
    lv_obj_set_style_text_font(x_lbl, FONT_ICON, 0);
    lv_obj_set_style_text_color(x_lbl, C_MUTED, 0);
    lv_obj_center(x_lbl);
    lv_obj_add_event_cb(
        close_btn,
        [](lv_event_t* e) {
            if (lv_event_get_code(e) != LV_EVENT_CLICKED)
                return;
            auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(e));
            if (self)
                self->DismissOtpHighlight();
        },
        LV_EVENT_CLICKED, this);

    // 2. Service Badge Pill
    lv_obj_t* s_badge = lv_obj_create(otp_modal_);
    lv_obj_set_pos(s_badge, 6, 28);
    lv_obj_set_size(s_badge, modal_w - 28, 22);
    lv_obj_set_style_radius(s_badge, 6, 0);
    lv_obj_set_style_bg_color(s_badge, C_PANEL_2, 0);
    lv_obj_set_style_border_color(s_badge, C_BORDER, 0);
    lv_obj_set_style_border_width(s_badge, 1, 0);
    lv_obj_set_style_pad_all(s_badge, 2, 0);
    lv_obj_clear_flag(s_badge, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t* s_lbl = lv_label_create(s_badge);
    std::string s_text = "LAYANAN: " + service;
    lv_label_set_text(s_lbl, s_text.c_str());
    lv_obj_set_style_text_font(s_lbl, FONT_10, 0);
    lv_obj_set_style_text_color(s_lbl, C_CYAN, 0);
    lv_obj_center(s_lbl);

    // 3. Central Huge OTP Box (Hero Element!)
    int box_y = 54;
    int box_h = is_land ? 58 : 68;
    lv_obj_t* otp_box = lv_obj_create(otp_modal_);
    lv_obj_set_pos(otp_box, 6, box_y);
    lv_obj_set_size(otp_box, modal_w - 28, box_h);
    lv_obj_set_style_radius(otp_box, 10, 0);
    lv_obj_set_style_bg_color(otp_box, C_BG, 0);
    lv_obj_set_style_border_color(otp_box, C_CYAN, 0);
    lv_obj_set_style_border_width(otp_box, 2, 0);
    lv_obj_set_style_pad_all(otp_box, 4, 0);
    lv_obj_clear_flag(otp_box, LV_OBJ_FLAG_SCROLLABLE);

    std::string spaced_code = "";
    for (size_t i = 0; i < otp_code.length(); ++i) {
        spaced_code += otp_code[i];
        if (i + 1 < otp_code.length() && otp_code[i] != '-' && otp_code[i + 1] != '-') {
            spaced_code += " ";
        }
    }

    lv_obj_t* code_lbl = lv_label_create(otp_box);
    lv_label_set_text(code_lbl, spaced_code.c_str());
    lv_obj_set_style_text_font(code_lbl, FONT_36, 0);
    lv_obj_set_style_text_color(code_lbl, C_TEXT, 0);
    lv_obj_center(code_lbl);

    // 4. Message context preview (1 line)
    int msg_y = box_y + box_h + 4;
    lv_obj_t* msg_lbl = lv_label_create(otp_modal_);
    lv_label_set_text(msg_lbl,
                      full_message.empty() ? "(Rahasiakan kode OTP Anda)" : full_message.c_str());
    lv_obj_set_style_text_font(msg_lbl, FONT_10, 0);
    lv_obj_set_style_text_color(msg_lbl, C_MUTED, 0);
    lv_obj_set_pos(msg_lbl, 8, msg_y);
    lv_obj_set_width(msg_lbl, modal_w - 32);
    lv_label_set_long_mode(msg_lbl, LV_LABEL_LONG_DOT);

    // 5. Countdown & Action footer (30 seconds)
    int foot_y = modal_h - 28;
    otp_countdown_label_ = lv_label_create(otp_modal_);
    otp_remaining_sec_ = 30;
    char cd_buf[96];
    snprintf(cd_buf, sizeof(cd_buf), "Menutup otomatis dalam %d dtk (Ketuk utk tutup)",
             otp_remaining_sec_);
    lv_label_set_text(otp_countdown_label_, cd_buf);
    lv_obj_set_style_text_font(otp_countdown_label_, FONT_10, 0);
    lv_obj_set_style_text_color(otp_countdown_label_, C_AMBER, 0);
    lv_obj_set_pos(otp_countdown_label_, 8, foot_y);
    lv_obj_set_width(otp_countdown_label_, modal_w - 32);
    lv_obj_set_style_text_align(otp_countdown_label_, LV_TEXT_ALIGN_CENTER, 0);

    // Clicking anywhere on modal closes it
    lv_obj_add_flag(otp_modal_, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(
        otp_modal_,
        [](lv_event_t* e) {
            if (lv_event_get_code(e) != LV_EVENT_CLICKED)
                return;
            auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(e));
            if (self)
                self->DismissOtpHighlight();
        },
        LV_EVENT_CLICKED, this);

    // Timer: runs every 1000ms for 30 seconds
    otp_timer_ = lv_timer_create(
        [](lv_timer_t* t) {
            auto* self = static_cast<NovaDisplay*>(lv_timer_get_user_data(t));
            if (!self)
                return;
            self->otp_remaining_sec_--;
            if (self->otp_remaining_sec_ <= 0) {
                self->DismissOtpHighlight();
            } else if (self->otp_countdown_label_) {
                char buf[96];
                snprintf(buf, sizeof(buf), "Menutup otomatis dalam %d dtk (Ketuk utk tutup)",
                         self->otp_remaining_sec_);
                lv_label_set_text(self->otp_countdown_label_, buf);
            }
        },
        1000, this);
    lv_timer_set_repeat_count(otp_timer_, 31);

    lv_obj_move_foreground(otp_modal_);
    lvgl_port_unlock();
}

void NovaDisplay::ShowBtMusicModal() { NavigateTo(PAGE_BT_MUSIC); }

void NovaDisplay::ShowNavModal() { NavigateTo(PAGE_NAV); }

void NovaDisplay::ShowNotifCenterModal() { NavigateTo(PAGE_NOTIF); }

void NovaDisplay::ShowWeatherModal() { NavigateTo(PAGE_WEATHER); }

void NovaDisplay::ShowPhoneModal() { NavigateTo(PAGE_PHONE); }

// ---- NAVIGATION 48x48 ICON DRAWING HELPERS ----
static inline void nav_put_pixel(uint8_t* buf, int x, int y, uint16_t color) {
    if (x < 0 || x >= 48 || y < 0 || y >= 48)
        return;
    int idx = (y * 48 + x) * 2;
    buf[idx] = color & 0xFF;
    buf[idx + 1] = (color >> 8) & 0xFF;
}

static void nav_draw_filled_circle(uint8_t* buf, int cx, int cy, int r, uint16_t color) {
    for (int dy = -r; dy <= r; dy++) {
        for (int dx = -r; dx <= r; dx++) {
            if (dx * dx + dy * dy <= r * r) {
                nav_put_pixel(buf, cx + dx, cy + dy, color);
            }
        }
    }
}

static void nav_draw_arrow_up(uint8_t* buf, uint16_t color) {
    for (int y = 24; y <= 42; y++)
        for (int x = 21; x <= 26; x++)
            nav_put_pixel(buf, x, y, color);
    nav_draw_filled_circle(buf, 24, 42, 3, color);
    for (int i = 0; i < 16; i++) {
        int half = 2 + (i * 8) / 16;
        for (int x = 24 - half; x <= 24 + half; x++)
            nav_put_pixel(buf, x, 6 + i, color);
    }
}

static void nav_draw_arrow_left(uint8_t* buf, uint16_t color) {
    for (int y = 21; y <= 26; y++)
        for (int x = 12; x <= 34; x++)
            nav_put_pixel(buf, x, y, color);
    nav_draw_filled_circle(buf, 34, 24, 3, color);
    for (int i = 0; i < 16; i++) {
        int half = 2 + (i * 8) / 16;
        for (int y = 24 - half; y <= 24 + half; y++)
            nav_put_pixel(buf, 6 + i, y, color);
    }
}

static void nav_draw_arrow_right(uint8_t* buf, uint16_t color) {
    for (int y = 21; y <= 26; y++)
        for (int x = 13; x <= 35; x++)
            nav_put_pixel(buf, x, y, color);
    nav_draw_filled_circle(buf, 13, 24, 3, color);
    for (int i = 0; i < 16; i++) {
        int half = 2 + (i * 8) / 16;
        for (int y = 24 - half; y <= 24 + half; y++)
            nav_put_pixel(buf, 41 - i, y, color);
    }
}

static void nav_draw_arrow_slight_left(uint8_t* buf, uint16_t color) {
    for (int i = 0; i < 20; i++) {
        int x = 32 - i;
        int y = 34 - i;
        for (int d = -2; d <= 2; d++) {
            nav_put_pixel(buf, x + d, y, color);
            nav_put_pixel(buf, x, y + d, color);
        }
    }
    nav_draw_filled_circle(buf, 32, 34, 3, color);
    for (int i = 0; i < 12; i++) {
        int half = 2 + (i * 5) / 12;
        int cx = 12 - i / 2, cy = 14 - i / 2;
        for (int d = -half; d <= half; d++)
            nav_put_pixel(buf, cx + d, cy, color);
    }
}

static void nav_draw_arrow_slight_right(uint8_t* buf, uint16_t color) {
    for (int i = 0; i < 20; i++) {
        int x = 15 + i;
        int y = 34 - i;
        for (int d = -2; d <= 2; d++) {
            nav_put_pixel(buf, x + d, y, color);
            nav_put_pixel(buf, x, y + d, color);
        }
    }
    nav_draw_filled_circle(buf, 15, 34, 3, color);
    for (int i = 0; i < 12; i++) {
        int half = 2 + (i * 5) / 12;
        int cx = 35 + i / 2, cy = 14 - i / 2;
        for (int d = -half; d <= half; d++)
            nav_put_pixel(buf, cx + d, cy, color);
    }
}

static void nav_draw_arrow_uturn(uint8_t* buf, uint16_t color) {
    for (int y = 20; y <= 40; y++)
        for (int x = 27; x <= 32; x++)
            nav_put_pixel(buf, x, y, color);
    nav_draw_filled_circle(buf, 29, 40, 2, color);
    for (int a = 0; a <= 180; a += 3) {
        float rad = a * 3.14159f / 180.0f;
        for (int t = -2; t <= 2; t++) {
            int x = 20 + (int)((9 + t) * cosf(rad));
            int y = 20 - (int)((9 + t) * sinf(rad));
            nav_put_pixel(buf, x, y, color);
        }
    }
    for (int y = 20; y <= 32; y++)
        for (int x = 9; x <= 14; x++)
            nav_put_pixel(buf, x, y, color);
    for (int i = 0; i < 12; i++) {
        int half = 1 + (i * 7) / 12;
        for (int x = 11 - half; x <= 11 + half; x++)
            nav_put_pixel(buf, x, 32 + i, color);
    }
}

static void nav_draw_roundabout(uint8_t* buf, uint16_t color) {
    int r = 14;
    for (int a = 0; a < 360; a += 2) {
        float rad = a * 3.14159f / 180.0f;
        for (int t = -1; t <= 1; t++) {
            int x = 24 + (int)((r + t) * cosf(rad));
            int y = 24 + (int)((r + t) * sinf(rad));
            nav_put_pixel(buf, x, y, color);
        }
    }
    for (int y = 21; y <= 26; y++)
        for (int x = 30; x <= 42; x++)
            nav_put_pixel(buf, x, y, color);
    for (int i = 0; i < 8; i++) {
        int half = 1 + (i * 3) / 8;
        for (int y = 24 - half; y <= 24 + half; y++)
            nav_put_pixel(buf, 42 - i, y, color);
    }
}

static void nav_draw_arrive(uint8_t* buf, uint16_t color, uint16_t cutout) {
    nav_draw_filled_circle(buf, 24, 14, 9, color);
    nav_draw_filled_circle(buf, 24, 14, 4, cutout);
    for (int i = 0; i < 16; i++) {
        int half = 9 - (i * 6) / 16;
        for (int x = 24 - half; x <= 24 + half; x++)
            nav_put_pixel(buf, x, 23 + i, color);
    }
    nav_put_pixel(buf, 24, 39, color);
    nav_put_pixel(buf, 24, 40, color);
}

static void nav_draw_car(uint8_t* buf, uint16_t color, uint16_t cutout) {
    for (int y = 24; y <= 36; y++)
        for (int x = 10; x <= 37; x++)
            nav_put_pixel(buf, x, y, color);
    for (int y = 16; y <= 24; y++)
        for (int x = 15; x <= 32; x++)
            nav_put_pixel(buf, x, y, color);
    for (int y = 17; y <= 23; y++)
        for (int x = 16; x <= 22; x++)
            nav_put_pixel(buf, x, y, cutout);
    for (int y = 17; y <= 23; y++)
        for (int x = 25; x <= 31; x++)
            nav_put_pixel(buf, x, y, cutout);
    nav_draw_filled_circle(buf, 15, 37, 4, color);
    nav_draw_filled_circle(buf, 32, 37, 4, color);
    nav_put_pixel(buf, 10, 28, 0xFFE0);
    nav_put_pixel(buf, 10, 29, 0xFFE0);
    nav_put_pixel(buf, 37, 28, 0xFFE0);
    nav_put_pixel(buf, 37, 29, 0xFFE0);
}

void NovaDisplay::RenderNavIcon(const std::string& maneuver, const std::string& directions,
                                bool has_icon, const uint8_t* icon_data) {
    if (!nav_icon_buf_)
        return;

    uint32_t bg_rgb = lv_color_to_int(C_PANEL_2);
    uint16_t bg_color = (uint16_t)((((bg_rgb >> 16) & 0xF8) << 8) | (((bg_rgb >> 8) & 0xFC) << 3) |
                                   ((bg_rgb & 0xF8) >> 3));
    uint32_t fg_rgb = lv_color_to_int(C_CYAN);
    uint16_t fg_color = (uint16_t)((((fg_rgb >> 16) & 0xF8) << 8) | (((fg_rgb >> 8) & 0xFC) << 3) |
                                   ((fg_rgb & 0xF8) >> 3));

    if (has_icon && icon_data) {
        for (int y = 0; y < 48; y++) {
            for (int x = 0; x < 48; x++) {
                int byte_idx = (y * 48 + x) / 8;
                int bit_pos = 7 - (x % 8);
                bool on = (icon_data[byte_idx] >> bit_pos) & 0x01;
                uint16_t color = on ? fg_color : bg_color;
                int offset = (y * 48 + x) * 2;
                nav_icon_buf_[offset] = color & 0xFF;
                nav_icon_buf_[offset + 1] = (color >> 8) & 0xFF;
            }
        }
        return;
    }

    for (int i = 0; i < 48 * 48; i++) {
        nav_icon_buf_[i * 2] = bg_color & 0xFF;
        nav_icon_buf_[i * 2 + 1] = (bg_color >> 8) & 0xFF;
    }

    std::string m = maneuver;
    if (m.empty() && !directions.empty()) {
        std::string d = directions;
        for (auto& c : d)
            c = (char)tolower((unsigned char)c);
        if (d.find("slight left") != std::string::npos ||
            d.find("serong kiri") != std::string::npos ||
            d.find("agak ke kiri") != std::string::npos) {
            m = "SLIGHT_LEFT";
        } else if (d.find("slight right") != std::string::npos ||
                   d.find("serong kanan") != std::string::npos ||
                   d.find("agak ke kanan") != std::string::npos) {
            m = "SLIGHT_RIGHT";
        } else if (d.find("putar balik") != std::string::npos ||
                   d.find("u-turn") != std::string::npos) {
            m = "UTURN";
        } else if (d.find("kiri") != std::string::npos || d.find("left") != std::string::npos) {
            m = "LEFT";
        } else if (d.find("kanan") != std::string::npos || d.find("right") != std::string::npos) {
            m = "RIGHT";
        } else if (d.find("bundaran") != std::string::npos ||
                   d.find("roundabout") != std::string::npos) {
            m = "ROUNDABOUT";
        } else if (d.find("sampai") != std::string::npos || d.find("arrive") != std::string::npos ||
                   d.find("tujuan") != std::string::npos || d.find("tiba") != std::string::npos) {
            m = "ARRIVE";
        } else if (d.find("lurus") != std::string::npos ||
                   d.find("straight") != std::string::npos || d.find("maju") != std::string::npos) {
            m = "STRAIGHT";
        }
    }

    if (m == "LEFT")
        nav_draw_arrow_left(nav_icon_buf_, fg_color);
    else if (m == "RIGHT")
        nav_draw_arrow_right(nav_icon_buf_, fg_color);
    else if (m == "SLIGHT_LEFT")
        nav_draw_arrow_slight_left(nav_icon_buf_, fg_color);
    else if (m == "SLIGHT_RIGHT")
        nav_draw_arrow_slight_right(nav_icon_buf_, fg_color);
    else if (m == "UTURN")
        nav_draw_arrow_uturn(nav_icon_buf_, fg_color);
    else if (m == "ROUNDABOUT")
        nav_draw_roundabout(nav_icon_buf_, fg_color);
    else if (m == "ARRIVE")
        nav_draw_arrive(nav_icon_buf_, fg_color, bg_color);
    else if (m == "STRAIGHT")
        nav_draw_arrow_up(nav_icon_buf_, fg_color);
    else
        nav_draw_car(nav_icon_buf_, fg_color, bg_color);
}

void NovaDisplay::BuildNav() {
    nav_text_lbl_ = nullptr;
    nav_dist_lbl_ = nullptr;
    nav_dir_lbl_ = nullptr;
    nav_icon_img_ = nullptr;
    nav_remain_lbl_ = nullptr;
    nav_dur_lbl_ = nullptr;
    nav_eta_lbl_ = nullptr;

    lv_obj_t* root = NewRoot();
    lv_obj_set_style_bg_color(root, C_BG, LV_PART_MAIN);
    MakeHeader(root, "Navigasi", true);

    std::string dist = "", dir = "", title = "", dur = "", eta = "", spd = "";
    bool active = false;
    if (callbacks_.get_ble_nav)
        callbacks_.get_ble_nav(dist, dir, title, dur, eta, spd, active);

    bool connected = false;
    std::string ble_name, ble_mac;
    if (callbacks_.get_ble_status)
        callbacks_.get_ble_status(connected, ble_name, ble_mac);

    std::string action = active ? "RUTE AKTIF" : "STATUS NAVIGASI";
    std::string shownTitle = active ? title : (connected ? "Siap" : "Offline");
    std::string shownStreet =
        active ? dir : (connected ? "Mulai navigasi di HP" : "Sambungkan HP lewat Chronos");
    if (!dist.empty())
        nav_last_dist_ = dist;
    if (!dur.empty())
        nav_last_dur_ = dur;
    if (!eta.empty())
        nav_last_eta_ = eta;
    std::string shownDist = dist.empty() ? nav_last_dist_ : dist;
    std::string shownDur = dur.empty() ? nav_last_dur_ : dur;
    std::string shownEta = eta.empty() ? nav_last_eta_ : eta;
    if (shownDist.empty() && !title.empty()) {
        std::string lower = title;
        for (char& ch : lower)
            ch = (char)tolower((unsigned char)ch);
        if (lower.find("km") != std::string::npos || lower.find(" m") != std::string::npos ||
            (!lower.empty() && (lower.back() == 'm' || lower.back() == 'M'))) {
            shownDist = title;
        }
    }
    auto extractDur = [](const std::string& src) -> std::string {
        if (src.empty())
            return "";
        std::string lower = src;
        for (char& ch : lower)
            ch = (char)tolower((unsigned char)ch);
        const char* keys[] = {"menit", "mnt", "min", "jam", "hr"};
        for (const char* k : keys) {
            size_t p = lower.find(k);
            if (p != std::string::npos) {
                size_t start = p;
                while (start > 0 &&
                       (isdigit((unsigned char)lower[start - 1]) || lower[start - 1] == ' ' ||
                        lower[start - 1] == '.' || lower[start - 1] == ','))
                    start--;
                while (start < p && lower[start] == ' ')
                    start++;
                if (start < p) {
                    return src.substr(start, p + strlen(k) - start);
                }
            }
        }
        return "";
    };
    if (shownDur.empty())
        shownDur = extractDur(dir);
    if (shownDur.empty())
        shownDur = extractDur(eta);

    std::string maneuver = last_nav_maneuver_;
    bool has_icon = last_nav_has_icon_;
    const uint8_t* icon_data = last_nav_has_icon_ ? last_nav_icon_data_ : nullptr;
    if (callbacks_.get_ble_nav_extra)
        callbacks_.get_ble_nav_extra(maneuver, has_icon, icon_data);
    bool show_route_bmp = (has_icon && icon_data) || active;
    if (show_route_bmp && nav_icon_buf_) {
        if (has_icon && icon_data) {
            uint8_t* alpha = nav_icon_buf_;
            for (int y = 0; y < 48; y++) {
                for (int x = 0; x < 48; x++) {
                    int bi = (y * 48 + x) / 8;
                    int bp = 7 - (x % 8);
                    uint8_t a = ((icon_data[bi] >> bp) & 1) ? 0xFF : 0x00;
                    alpha[(y * 2) * 96 + x * 2] = a;
                    alpha[(y * 2) * 96 + x * 2 + 1] = a;
                    alpha[(y * 2 + 1) * 96 + x * 2] = a;
                    alpha[(y * 2 + 1) * 96 + x * 2 + 1] = a;
                }
            }
        } else {
            // Render fallback 48x48 route arrow and convert to 96x96 transparent A8 mask (reverse
            // order, 0 stack)
            RenderNavIcon(maneuver, dir, false, nullptr);
            uint16_t* src_px = (uint16_t*)nav_icon_buf_;
            uint8_t* alpha = nav_icon_buf_;
            uint16_t src_bg = src_px[0];
            for (int y = 47; y >= 0; y--) {
                for (int x = 47; x >= 0; x--) {
                    uint8_t a = (src_px[y * 48 + x] != src_bg) ? 0xFF : 0x00;
                    alpha[(y * 2) * 96 + x * 2] = a;
                    alpha[(y * 2) * 96 + x * 2 + 1] = a;
                    alpha[(y * 2 + 1) * 96 + x * 2] = a;
                    alpha[(y * 2 + 1) * 96 + x * 2 + 1] = a;
                }
            }
        }
    }

    bool land = (width_ > height_);
    int card_y = land ? 51 : 48;
    lv_obj_t* card = MakePanel(root, land ? 8 : 12, card_y, land ? 304 : 216, land ? 104 : 186,
                               C_PANEL, C_BORDER, 16);
    lv_obj_set_style_pad_all(card, 0, LV_PART_MAIN);

    nav_text_lbl_ =
        MakeLabel(card, action.c_str(), land ? 112 : 8, land ? 8 : 10, land ? 184 : 200, 16,
                  FONT_12, C_MINT, land ? LV_TEXT_ALIGN_LEFT : LV_TEXT_ALIGN_CENTER);

    int icon_sz = 96;
    nav_icon_img_ = lv_image_create(card);
    const lv_image_dsc_t* img_src =
        (show_route_bmp && nav_icon_buf_) ? &nav_icon_dsc_ : &chronos_img_chronos_logo;
    lv_image_set_src(nav_icon_img_, img_src);
    int iw = img_src->header.w ? (int)img_src->header.w : 48;
    lv_image_set_scale(nav_icon_img_, (256 * icon_sz) / iw);
    if (img_src == &nav_icon_dsc_ || IsEpaperTheme(ui_theme_mode_) ||
        ui_theme_mode_ == UI_THEME_NEOBRUTALISM) {
        lv_obj_set_style_image_recolor(nav_icon_img_, C_TEXT, 0);
        lv_obj_set_style_image_recolor_opa(nav_icon_img_, LV_OPA_COVER, 0);
    } else {
        lv_obj_set_style_image_recolor_opa(nav_icon_img_, LV_OPA_0, 0);
    }
    lv_obj_set_size(nav_icon_img_, icon_sz, icon_sz);
    if (land)
        lv_obj_set_pos(nav_icon_img_, 8, 4);
    else
        lv_obj_align(nav_icon_img_, LV_ALIGN_TOP_MID, 0, 28);

    nav_dist_lbl_ = MakeLabel(card, shownTitle.c_str(), land ? 112 : 8, land ? 32 : 126,
                              land ? 184 : 200, land ? 32 : 30, land ? FONT_20 : FONT_24, C_TEXT,
                              land ? LV_TEXT_ALIGN_LEFT : LV_TEXT_ALIGN_CENTER);
    lv_label_set_long_mode(nav_dist_lbl_, LV_LABEL_LONG_DOT);

    nav_dir_lbl_ = MakeLabel(card, shownStreet.c_str(), land ? 112 : 8, land ? 68 : 160,
                             land ? 184 : 200, land ? 26 : 18, FONT_12, C_MUTED,
                             land ? LV_TEXT_ALIGN_LEFT : LV_TEXT_ALIGN_CENTER);
    lv_label_set_long_mode(nav_dir_lbl_, LV_LABEL_LONG_SCROLL_CIRCULAR);

    lv_obj_t* trip = MakePanel(root, land ? 8 : 12, land ? 161 : 240, land ? 304 : 216,
                               land ? 36 : 40, C_PANEL_2, C_BORDER, 10);
    lv_obj_set_style_pad_all(trip, 0, LV_PART_MAIN);
    int col = land ? 101 : 72;
    lv_obj_t** values[] = {&nav_remain_lbl_, &nav_dur_lbl_, &nav_eta_lbl_};
    const char* titles[] = {"SISA RUTE", "DURASI", "TIBA"};
    const char* initv[] = {shownDist.c_str(), shownDur.c_str(), shownEta.c_str()};
    for (int i = 0; i < 3; i++) {
        if (i) {
            lv_obj_t* sep = lv_obj_create(trip);
            lv_obj_set_pos(sep, i * col, 5);
            lv_obj_set_size(sep, 1, land ? 26 : 30);
            lv_obj_set_style_bg_color(sep, C_BORDER, 0);
            lv_obj_set_style_bg_opa(sep, LV_OPA_COVER, 0);
            lv_obj_set_style_border_width(sep, 0, 0);
        }
        MakeLabel(trip, titles[i], i * col + 2, 2, col - 4, 12, FONT_10, C_MUTED,
                  LV_TEXT_ALIGN_CENTER);
        *values[i] = MakeLabel(trip, initv[i][0] ? initv[i] : "-", i * col + 2, land ? 15 : 17,
                               col - 4, 18, FONT_12, C_TEXT, LV_TEXT_ALIGN_CENTER);
        lv_label_set_long_mode(*values[i], LV_LABEL_LONG_SCROLL_CIRCULAR);
    }

    MakeBottomNav(root, PAGE_APPS);
}

void NovaDisplay::BuildBtMusic() {
    if (music_timer_) {
        lv_timer_del(music_timer_);
        music_timer_ = nullptr;
    }

    lv_obj_t* root = NewRoot();
    lv_obj_set_style_bg_color(root, C_BG, LV_PART_MAIN);
    MakeHeader(root, "Musik HP");

    std::string title = "--", artist = "--";
    bool playing = false;
    if (callbacks_.get_ble_music)
        callbacks_.get_ble_music(title, artist, playing);
    bool connected = false;
    std::string ble_name, ble_mac;
    if (callbacks_.get_ble_status)
        callbacks_.get_ble_status(connected, ble_name, ble_mac);

    if (!connected || title.empty() || title == "--") {
        title = connected ? "Tidak ada musik" : "HP tidak terhubung";
        artist = connected ? "Putar musik di HP" : "Sambungkan lewat Chronos";
        playing = false;
    }
    music_playing_ = playing;

    bool land = (width_ > height_);
    bool is_epaper = (IsEpaperTheme(ui_theme_mode_));
    lv_color_t active_accent = is_epaper ? C_BORDER : (playing ? C_CYAN : C_AMBER);

    int art_w = land ? width_ - 16 : 224;
    int art_h = land ? 84 : 126;
    int art_x = 8, art_y = 38;
    lv_obj_t* art = MakePanel(root, art_x, art_y, art_w, art_h, C_PANEL, active_accent, 14);
    music_art_ = art;
    if (!is_epaper) {
        lv_obj_set_style_bg_grad_color(art, lv_color_darken(C_PANEL, 28), 0);
        lv_obj_set_style_bg_grad_dir(art, LV_GRAD_DIR_VER, 0);
    }
    lv_obj_set_style_pad_all(art, 0, LV_PART_MAIN);

    // Status pill inside top-left of art card
    lv_obj_t* status_pill = lv_obj_create(art);
    lv_obj_set_pos(status_pill, 8, 6);
    lv_obj_set_size(status_pill, 78, 18);
    lv_obj_set_style_radius(status_pill, 9, 0);
    lv_obj_set_style_bg_color(status_pill, C_PANEL_2, 0);
    lv_obj_set_style_bg_opa(status_pill, LV_OPA_90, 0);
    lv_obj_set_style_border_color(status_pill, active_accent, 0);
    lv_obj_set_style_border_width(status_pill, 1, 0);
    lv_obj_set_style_pad_all(status_pill, 0, 0);
    lv_obj_clear_flag(status_pill, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t* status_lbl = lv_label_create(status_pill);
    lv_label_set_text(status_lbl, !connected ? "OFFLINE" : (playing ? "MEMUTAR" : "JEDA"));
    lv_obj_set_style_text_font(status_lbl, FONT_10, 0);
    lv_obj_set_style_text_color(status_lbl, is_epaper ? C_TEXT : active_accent, 0);
    lv_obj_center(status_lbl);

    // Equalizer bars inside art card (lightweight 80ms update)
    int bar_top = art_h - 8;
    int bar_gap = 2;
    int bar_w = (art_w - 16) / 17 - bar_gap;
    if (bar_w < 3)
        bar_w = 3;
    int rows = land ? 7 : 9;
    int seg_h = (art_h - 32) / rows - 1;
    if (seg_h < 3)
        seg_h = 3;
    int step = seg_h + 1;
    music_bar_rows_ = rows;
    for (int i = 0; i < 17; i++) {
        for (int j = 0; j < 10; j++) {
            music_bars_[i][j] = nullptr;
        }
        for (int j = 0; j < rows; j++) {
            lv_color_t tint = is_epaper ? C_TEXT : (i < 6 ? C_CYAN : (i < 12 ? C_MINT : C_AMBER));
            lv_obj_t* seg = lv_obj_create(art);
            lv_obj_set_pos(seg, 8 + i * (bar_w + bar_gap), bar_top - j * step);
            lv_obj_set_size(seg, bar_w, seg_h);
            lv_obj_set_style_radius(seg, 2, 0);
            lv_obj_set_style_border_width(seg, 0, 0);
            lv_obj_set_style_bg_color(seg, tint, 0);
            lv_obj_set_style_bg_opa(seg, LV_OPA_20, 0);
            lv_obj_clear_flag(seg, LV_OBJ_FLAG_SCROLLABLE);
            music_bars_[i][j] = seg;
        }
    }

    int info_x = 10;
    int info_w = width_ - 20;
    int title_y = land ? 126 : 172;
    music_title_lbl_ = MakeLabel(root, title.c_str(), info_x, title_y, info_w, 22,
                                 land ? FONT_14 : FONT_16, C_TEXT, LV_TEXT_ALIGN_CENTER);
    lv_label_set_long_mode(music_title_lbl_, LV_LABEL_LONG_DOT);
    music_artist_lbl_ = MakeLabel(root, artist.c_str(), info_x, title_y + (land ? 19 : 24), info_w,
                                  16, FONT_12, C_MUTED, LV_TEXT_ALIGN_CENTER);
    lv_label_set_long_mode(music_artist_lbl_, LV_LABEL_LONG_DOT);

    auto ctl = [&](int x, int y, int w, int h, int rad, const char* sym, lv_color_t bg,
                   lv_color_t border, lv_color_t fg, int cmd) {
        lv_obj_t* b = lv_btn_create(root);
        lv_obj_set_pos(b, x, y);
        lv_obj_set_size(b, w, h);
        StyleButton(b, bg, border, rad);
        lv_obj_t* l = lv_label_create(b);
        lv_obj_set_style_text_font(l, FONT_ICON, 0);
        lv_label_set_text(l, sym);
        lv_obj_set_style_text_color(l, fg, 0);
        lv_obj_center(l);
        lv_obj_set_user_data(b, (void*)(intptr_t)cmd);
        lv_obj_add_event_cb(
            b,
            [](lv_event_t* e) {
                auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(e));
                auto* target = (lv_obj_t*)lv_event_get_current_target(e);
                int cmd = (int)(intptr_t)lv_obj_get_user_data(target);
                if (!self)
                    return;
                if (cmd == 1) {
                    self->music_playing_ = !self->music_playing_;
                    if (self->music_play_lbl_) {
                        lv_label_set_text(self->music_play_lbl_, self->music_playing_
                                                                     ? MATERIAL_SYMBOLS_PAUSE
                                                                     : MATERIAL_SYMBOLS_PLAY_ARROW);
                        lv_obj_center(self->music_play_lbl_);
                    }
                    if (self->music_art_ && lv_obj_is_valid(self->music_art_) &&
                        !NovaDisplay::IsEpaperTheme(self->ui_theme_mode_)) {
                        lv_color_t acc = self->music_playing_ ? C_CYAN : C_AMBER;
                        lv_obj_set_style_border_color(self->music_art_, acc, 0);
                        lv_obj_set_style_bg_color(target, acc, 0);
                        lv_obj_set_style_border_color(target, acc, 0);
                    }
                }
                if (self->callbacks_.ble_music_control)
                    self->callbacks_.ble_music_control(cmd);
                if (self->callbacks_.trigger_click)
                    self->callbacks_.trigger_click();
            },
            LV_EVENT_CLICKED, this);
        return l;
    };

    int cx = width_ / 2;
    int ctl_y = land ? 166 : 226;
    int play_w = land ? 56 : 54;
    int play_h = land ? 38 : 46;
    int side_w = land ? 46 : 44;
    int side_h = land ? 36 : 42;
    int vol_w = land ? 40 : 34;
    int side_y = ctl_y + (play_h - side_h) / 2;

    lv_color_t play_bg = is_epaper ? C_TEXT : active_accent;
    lv_color_t play_fg = is_epaper ? C_BG : C_BG;
    music_play_lbl_ = ctl(cx - play_w / 2, ctl_y, play_w, play_h, 14,
                          music_playing_ ? MATERIAL_SYMBOLS_PAUSE : MATERIAL_SYMBOLS_PLAY_ARROW,
                          play_bg, play_bg, play_fg, 1);
    ctl(cx - play_w / 2 - 6 - side_w, side_y, side_w, side_h, 12, MATERIAL_SYMBOLS_SKIP_PREVIOUS,
        C_PANEL_2, C_BORDER, C_TEXT, 2);
    ctl(cx + play_w / 2 + 6, side_y, side_w, side_h, 12, MATERIAL_SYMBOLS_SKIP_NEXT, C_PANEL_2,
        C_BORDER, C_TEXT, 3);
    ctl(6, side_y, vol_w, side_h, 10, MATERIAL_SYMBOLS_VOLUME_DOWN, C_PANEL_2, C_BORDER, C_MUTED,
        5);
    ctl(width_ - 6 - vol_w, side_y, vol_w, side_h, 10, MATERIAL_SYMBOLS_VOLUME_UP, C_PANEL_2,
        C_BORDER, C_MUTED, 4);

    music_timer_ = lv_timer_create(
        [](lv_timer_t* t) {
            auto* self = static_cast<NovaDisplay*>(lv_timer_get_user_data(t));
            if (!self || self->GetCurrentPage() != PAGE_BT_MUSIC) {
                if (self)
                    self->music_timer_ = nullptr;
                lv_timer_del(t);
                return;
            }
            static unsigned frame = 0;
            frame++;
            // Live BLE track refresh every ~1.2s (15 ticks @ 80ms)
            if ((frame % 15) == 0 && self->callbacks_.get_ble_music) {
                std::string t_str, a_str;
                bool is_play = false;
                if (self->callbacks_.get_ble_music(t_str, a_str, is_play) && !t_str.empty() &&
                    t_str != "--") {
                    if (self->music_title_lbl_ && lv_obj_is_valid(self->music_title_lbl_)) {
                        lv_label_set_text(self->music_title_lbl_, t_str.c_str());
                    }
                    if (self->music_artist_lbl_ && lv_obj_is_valid(self->music_artist_lbl_)) {
                        lv_label_set_text(self->music_artist_lbl_,
                                          a_str.empty() ? "HP Musik" : a_str.c_str());
                    }
                    if (is_play != self->music_playing_) {
                        self->music_playing_ = is_play;
                        if (self->music_play_lbl_ && lv_obj_is_valid(self->music_play_lbl_)) {
                            lv_label_set_text(
                                self->music_play_lbl_,
                                is_play ? MATERIAL_SYMBOLS_PAUSE : MATERIAL_SYMBOLS_PLAY_ARROW);
                            lv_obj_center(self->music_play_lbl_);
                        }
                    }
                }
            }
            const float phase = (frame % 120) * 0.08f;
            int maxRows = self->music_bar_rows_;
            for (int i = 0; i < 17; ++i) {
                float wave = 0.5f + 0.5f * sinf(i * 1.41f - phase * 6.0f);
                float beat = 0.65f + 0.35f * cosf(phase * 11.0f + i * 0.32f);
                int height = self->music_playing_ ? 1 + int((maxRows - 1) * wave * beat) : 1;
                for (int j = 0; j < maxRows; ++j) {
                    lv_obj_t* seg = self->music_bars_[i][j];
                    if (!seg)
                        continue;
                    lv_obj_set_style_bg_opa(seg, j < height ? LV_OPA_COVER : LV_OPA_10, 0);
                }
            }
        },
        80, this);

    MakeBottomNav(root, PAGE_BT_MUSIC);
}

void NovaDisplay::BuildNotif() {
    static int s_notif_filter = 0;  // 0: Semua, 1: Bayar/QRIS, 2: Chat, 3: Lainnya
    lv_obj_t* root = NewRoot();
    MakeHeader(root, "Notifikasi HP");

    int notif_count = callbacks_.get_ble_notif_count ? callbacks_.get_ble_notif_count() : 0;
    bool is_land = (width_ > 240);
    bool is_epaper = (IsEpaperTheme(ui_theme_mode_));
    int content_w = is_land ? 304 : 224;
    int content_x = (width_ - content_w) / 2;

    if (notif_count == 0) {
        int card_y = 38;
        int card_h = is_land ? 164 : 236;
        lv_obj_t* card = MakePanel(root, content_x, card_y, content_w, card_h, C_PANEL, C_CYAN, 12);
        MakeIcon(card, ICON_CHAT, is_land ? 20 : (content_w / 2 - 24), is_land ? 30 : 40, C_CYAN,
                 48);

        int text_x = is_land ? 80 : 10;
        int text_w = is_land ? (content_w - 90) : (content_w - 20);

        MakeCenteredLabel(card, "Tidak Ada Notifikasi", text_x, is_land ? 36 : 100, text_w, 24,
                          FONT_16, C_TEXT);
        MakeCenteredLabel(
            card,
            "Notifikasi baru dari HP (WhatsApp, QRIS, SMS, dll)\nakan langsung tampil di sini.",
            text_x, is_land ? 66 : 130, text_w, 48, FONT_10, C_MUTED);
    } else {
        auto classify_notif = [](const std::string& app, const std::string& title,
                                 const std::string& msg) -> int {
            std::string pay_k, pay_a;
            if (CheckAndExtractPayment(app, title, msg, pay_k, pay_a))
                return 1;  // Bayar/QRIS
            std::string low = app + " " + title;
            for (char& c : low)
                c = (char)tolower((unsigned char)c);
            if (low.find("qris") != std::string::npos || low.find("dana") != std::string::npos ||
                low.find("gopay") != std::string::npos || low.find("ovo") != std::string::npos ||
                low.find("bca") != std::string::npos || low.find("bri") != std::string::npos ||
                low.find("mandiri") != std::string::npos || low.find("jago") != std::string::npos ||
                low.find("shopeepay") != std::string::npos ||
                low.find("transfer") != std::string::npos) {
                return 1;
            }
            if (low.find("whatsapp") != std::string::npos ||
                low.find("telegram") != std::string::npos || low.find("sms") != std::string::npos ||
                low.find("pesan") != std::string::npos ||
                low.find("message") != std::string::npos ||
                low.find("messenger") != std::string::npos ||
                low.find("instagram") != std::string::npos) {
                return 2;  // Chat
            }
            return 3;  // Lainnya
        };

        // Top filter chips (4 tabs)
        static const char* kFilterNames[4] = {"Semua", "QRIS", "Chat", "Lain"};
        int chip_gap = 4;
        int chip_w = (content_w - chip_gap * 3) / 4;
        for (int f = 0; f < 4; ++f) {
            bool active = (s_notif_filter == f);
            lv_color_t chip_accent = (f == 1) ? C_MINT : C_CYAN;
            lv_obj_t* chip = lv_btn_create(root);
            lv_obj_set_pos(chip, content_x + f * (chip_w + chip_gap), 36);
            lv_obj_set_size(chip, chip_w, 22);
            StyleButton(chip, active ? (is_epaper ? C_TEXT : chip_accent) : C_PANEL_2,
                        active ? chip_accent : C_BORDER, 8);
            lv_obj_t* cl = lv_label_create(chip);
            lv_label_set_text(cl, kFilterNames[f]);
            lv_obj_set_style_text_font(cl, FONT_10, 0);
            lv_obj_set_style_text_color(cl, active ? C_BG : C_TEXT, 0);
            lv_obj_center(cl);
            lv_obj_set_user_data(chip, (void*)(intptr_t)f);
            lv_obj_add_event_cb(
                chip,
                [](lv_event_t* e) {
                    if (lv_event_get_code(e) != LV_EVENT_CLICKED)
                        return;
                    auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(e));
                    int next_f = (int)(intptr_t)lv_obj_get_user_data(
                        (lv_obj_t*)lv_event_get_current_target(e));
                    s_notif_filter = next_f;
                    if (self) {
                        if (self->callbacks_.trigger_click)
                            self->callbacks_.trigger_click();
                        self->BuildNotif();
                    }
                },
                LV_EVENT_CLICKED, this);
        }

        int list_y = 62;
        int list_h = height_ - 93;
        lv_obj_t* list = lv_obj_create(root);
        lv_obj_set_pos(list, content_x, list_y);
        lv_obj_set_size(list, content_w, list_h);
        lv_obj_set_style_bg_opa(list, LV_OPA_TRANSP, LV_PART_MAIN);
        lv_obj_set_style_border_width(list, 0, LV_PART_MAIN);
        lv_obj_set_style_pad_all(list, 0, LV_PART_MAIN);
        lv_obj_set_style_pad_bottom(list, 48, LV_PART_MAIN);
        lv_obj_set_scrollbar_mode(list, LV_SCROLLBAR_MODE_AUTO);
        lv_obj_set_scroll_dir(list, LV_DIR_VER);

        // Count matching notifications (cap at 10 newest)
        int matched = 0;
        int max_scan = std::min(notif_count, 20);
        for (int i = 0; i < max_scan && matched < 10; ++i) {
            std::string app, title, msg, time;
            if (!callbacks_.get_ble_notif_at ||
                !callbacks_.get_ble_notif_at(i, app, title, msg, time))
                continue;
            if (s_notif_filter == 0 || classify_notif(app, title, msg) == s_notif_filter)
                matched++;
        }

        lv_obj_t* hbar = lv_obj_create(list);
        lv_obj_set_pos(hbar, 0, 0);
        lv_obj_set_size(hbar, content_w, 26);
        lv_obj_set_style_bg_color(hbar, C_PANEL_2, 0);
        lv_obj_set_style_border_color(hbar, C_BORDER, 0);
        lv_obj_set_style_border_width(hbar, 1, 0);
        lv_obj_set_style_radius(hbar, 8, 0);
        lv_obj_set_style_pad_all(hbar, 2, 0);
        lv_obj_clear_flag(hbar, LV_OBJ_FLAG_SCROLLABLE);

        char cnt_str[40];
        if (s_notif_filter == 0) {
            snprintf(cnt_str, sizeof(cnt_str), "%d Notifikasi Terbaru", matched);
        } else {
            snprintf(cnt_str, sizeof(cnt_str), "%d %s (dari %d)", matched,
                     kFilterNames[s_notif_filter], notif_count);
        }
        MakeLabel(hbar, cnt_str, 8, 4, content_w - 72, 16, FONT_10, C_CYAN);
        MakeButton(
            hbar, "HAPUS", content_w - 60, 2, 54, 20, C_PANEL, C_RED, C_RED, FONT_10,
            [](lv_event_t* e) {
                auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(e));
                if (self && self->callbacks_.clear_ble_notifs) {
                    self->callbacks_.clear_ble_notifs();
                    self->BuildNotif();
                }
            },
            this);

        struct NotifClickCtx {
            NovaDisplay* self;
            int idx;
        };
        int cur_y = 32;
        int rendered = 0;
        for (int i = 0; i < max_scan && rendered < 10; ++i) {
            std::string app, title, msg, time;
            if (!callbacks_.get_ble_notif_at ||
                !callbacks_.get_ble_notif_at(i, app, title, msg, time))
                continue;

            int cat = classify_notif(app, title, msg);
            if (s_notif_filter != 0 && cat != s_notif_filter)
                continue;
            rendered++;

            uint32_t border_color = 0x38BDF8;
            const char* cat_tag = nullptr;
            if (cat == 1) {
                border_color = 0x10B981;
                cat_tag = "QRIS/BAYAR";
            } else if (app.find("WhatsApp") != std::string::npos ||
                       app.find("WA") != std::string::npos) {
                border_color = 0x10B981;
            } else if (app.find("Telegram") != std::string::npos) {
                border_color = 0x0284C7;
            } else if (app.find("Instagram") != std::string::npos) {
                border_color = 0xEC4899;
            } else if (app.find("Facebook") != std::string::npos) {
                border_color = 0x3B82F6;
            }

            int ncard_h = 84;
            lv_color_t accent_col = is_epaper ? C_BORDER : lv_color_hex(border_color);
            lv_obj_t* ncard =
                MakePanel(list, 0, cur_y, content_w, ncard_h, C_PANEL, accent_col, 10);
            lv_obj_clear_flag(ncard, LV_OBJ_FLAG_SCROLLABLE);
            lv_obj_add_flag(ncard, LV_OBJ_FLAG_CLICKABLE);
            lv_obj_add_flag(ncard, LV_OBJ_FLAG_SCROLL_CHAIN);
            lv_obj_set_style_bg_opa(ncard, LV_OPA_COVER, LV_STATE_PRESSED);
            lv_obj_set_style_bg_color(ncard, C_PANEL_2, LV_STATE_PRESSED);

            lv_obj_t* nicon = lv_image_create(ncard);
            int nid = callbacks_.get_ble_notif_icon ? callbacks_.get_ble_notif_icon(i) : -1;
            const lv_image_dsc_t* nic = ChronosAppIcon(app, nid);
            lv_image_set_src(nicon, nic);
            int niw = nic->header.w ? (int)nic->header.w : 32;
            lv_image_set_scale(nicon, (256 * 20) / niw);
            lv_obj_set_size(nicon, 20, 20);
            lv_obj_set_pos(nicon, 8, 8);

            std::string a_str = app.empty() ? "Aplikasi" : app;
            lv_obj_t* a_lbl = MakeLabel(ncard, a_str.c_str(), 34, 8, content_w - 102, 16, FONT_12,
                                        is_epaper ? C_TEXT : lv_color_hex(border_color));
            lv_label_set_long_mode(a_lbl, LV_LABEL_LONG_DOT);
            if (!time.empty()) {
                MakeLabel(ncard, time.c_str(), content_w - 58, 8, 50, 16, FONT_10, C_MUTED,
                          LV_TEXT_ALIGN_RIGHT);
            }

            lv_obj_t* s_lbl = MakeLabel(ncard, title.empty() ? "(Tanpa Subjek)" : title.c_str(), 10,
                                        27, content_w - 20, 18, FONT_12, C_TEXT);
            lv_label_set_long_mode(s_lbl, LV_LABEL_LONG_DOT);
            lv_obj_t* b_lbl = MakeLabel(ncard, msg.empty() ? "(Pesan kosong)" : msg.c_str(), 10, 46,
                                        content_w - 76, 18, FONT_10, C_MUTED);
            lv_label_set_long_mode(b_lbl, LV_LABEL_LONG_DOT);
            if (cat_tag) {
                MakeLabel(ncard, cat_tag, 10, 64, 86, 14, FONT_10, is_epaper ? C_TEXT : C_MINT);
            }
            MakeLabel(ncard, "Detail >", content_w - 54, 64, 46, 14, FONT_10, C_CYAN,
                      LV_TEXT_ALIGN_RIGHT);

            auto* ctx = new NotifClickCtx{this, i};
            lv_obj_add_event_cb(
                ncard,
                [](lv_event_t* e) {
                    auto* c = static_cast<NotifClickCtx*>(lv_event_get_user_data(e));
                    if (c && c->self)
                        c->self->ShowNotificationDetail(c->idx);
                },
                LV_EVENT_CLICKED, ctx);
            lv_obj_add_event_cb(
                ncard,
                [](lv_event_t* e) {
                    auto* c = static_cast<NotifClickCtx*>(lv_event_get_user_data(e));
                    delete c;
                },
                LV_EVENT_DELETE, ctx);

            cur_y += ncard_h + 7;
        }

        if (rendered == 0) {
            lv_obj_t* empty_card = MakePanel(list, 0, cur_y, content_w, 64, C_PANEL, C_BORDER, 10);
            MakeCenteredLabel(empty_card, "Belum ada notifikasi di kategori ini", 8, 22,
                              content_w - 16, 20, FONT_10, C_MUTED);
        }
    }

    MakeBottomNav(root, PAGE_NOTIF);
}

void NovaDisplay::BuildWeather() {
    lv_obj_t* root = NewRoot();
    MakeHeader(root, "Cuaca HP");

    float temp = 0;
    std::string cond = "--";
    int hum = 0;
    std::string loc = "Lokasi HP";
    int high = 0, low = 0;
    bool has_w = false;
    if (callbacks_.get_ble_weather_full) {
        has_w = callbacks_.get_ble_weather_full(temp, cond, hum, loc, high, low);
    } else if (callbacks_.get_ble_weather) {
        has_w = callbacks_.get_ble_weather(temp, cond, hum);
    }

    bool is_land = (width_ > 240);
    int content_w = is_land ? 304 : 224;
    int content_x = (width_ - content_w) / 2;

    int card_y = 38;
    int card_h = is_land ? 164 : 236;
    lv_obj_t* card = MakePanel(root, content_x, card_y, content_w, card_h, C_PANEL, C_AMBER, 12);

    // Weather Icon
    MakeIcon(card, ICON_WEATHER, is_land ? 16 : (content_w / 2 - 24), is_land ? 16 : 14, C_AMBER,
             is_land ? 36 : 42);

    char temp_str[32];
    if (has_w) {
        snprintf(temp_str, sizeof(temp_str),
                 "%.0f\xC2\xB0"
                 "C",
                 temp);
    } else {
        snprintf(temp_str, sizeof(temp_str),
                 "--\xC2\xB0"
                 "C");
    }

    int text_x = is_land ? 60 : 0;
    int text_w = is_land ? (content_w - 70) : content_w;

    // Location / City Name
    std::string loc_str = loc.empty() ? "Smartphone Lokasi" : loc;
    lv_obj_t* loc_lbl = MakeCenteredLabel(card, loc_str.c_str(), text_x, is_land ? 12 : 58, text_w,
                                          20, FONT_14, C_CYAN);
    lv_label_set_long_mode(loc_lbl, LV_LABEL_LONG_SCROLL_CIRCULAR);

    // Big Temperature
    MakeCenteredLabel(card, temp_str, text_x, is_land ? 34 : 78, text_w, 36, FONT_36, C_AMBER);

    // Condition
    std::string c_str = cond.empty() ? "Menghubungkan ke HP..." : cond;
    lv_obj_t* cond_lbl = MakeCenteredLabel(card, c_str.c_str(), text_x, is_land ? 72 : 118, text_w,
                                           20, FONT_14, C_TEXT);
    lv_label_set_long_mode(cond_lbl, LV_LABEL_LONG_SCROLL_CIRCULAR);

    // Temperature Range & Humidity Cards
    char stat_str[64];
    if (high > 0 || low > 0) {
        snprintf(stat_str, sizeof(stat_str), "Min %d\xC2\xB0 | Max %d\xC2\xB0  |  Kelembapan %d%%",
                 low, high, hum);
    } else {
        snprintf(stat_str, sizeof(stat_str), "Kelembapan Udara: %d%%", hum);
    }
    MakeCenteredLabel(card, stat_str, 0, is_land ? 98 : 146, content_w, 18, FONT_12, C_CYAN);

    // Refresh Button
    MakeButton(
        card, "Sinkronkan Cuaca HP", (content_w - 180) / 2, is_land ? 124 : 180, 180, 32,
        lv_color_hex(0x13382C), C_MINT, C_MINT, FONT_10,
        [](lv_event_t* e) {
            auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(e));
            if (self && self->callbacks_.ble_sync_request) {
                self->callbacks_.ble_sync_request();
            }
            if (self && self->callbacks_.trigger_click)
                self->callbacks_.trigger_click();
            if (self)
                self->BuildWeather();
        },
        this);

    MakeBottomNav(root, PAGE_WEATHER);
}

void NovaDisplay::BuildPhone() {
    lv_obj_t* root = NewRoot();
    MakeHeader(root, "Kontrol HP");

    int bat = 0;
    bool chg = false;
    std::string net;
    bool has_p = false;
    if (callbacks_.get_ble_phone) {
        has_p = callbacks_.get_ble_phone(bat, chg, net);
    }

    bool is_land = (width_ > 240);
    int content_w = is_land ? 304 : 224;
    int content_x = (width_ - content_w) / 2;

    // 1. Phone Status Card (Battery & Network)
    lv_obj_t* scard =
        MakePanel(root, content_x, 38, content_w, is_land ? 62 : 72, C_PANEL, C_MINT, 12);
    MakeIcon(scard, ICON_PHONE, 10, is_land ? 10 : 14, C_MINT, 28);

    char bat_txt[64];
    if (has_p) {
        snprintf(bat_txt, sizeof(bat_txt), "Baterai HP: %d%% %s", bat, chg ? "(Mengisi Daya)" : "");
    } else {
        snprintf(bat_txt, sizeof(bat_txt), "Baterai HP: Tersambung via BLE");
    }
    MakeLabel(scard, bat_txt, 46, 10, content_w - 56, 18, FONT_14, C_TEXT);

    std::string net_txt = "Jaringan: " + (net.empty() ? "Aktif (Chronos Connected)" : net);
    MakeLabel(scard, net_txt.c_str(), 46, 32, content_w - 56, 16, FONT_12, C_CYAN);

    // 2. Actions Card (Dering HP, Remote Kamera, Sinkronisasi)
    int act_y = is_land ? 104 : 116;
    int act_h = is_land ? 100 : 166;
    lv_obj_t* acard =
        MakePanel(root, content_x, act_y, content_w, act_h, C_PANEL, lv_color_hex(0xEF4444), 12);

    static bool is_ringing = false;

    if (is_land) {
        // Landscape 2-column layout:
        int btn_w = (content_w - 24) / 2;

        // Col 1, Row 1: Bunyikan HP
        MakeButton(
            acard, is_ringing ? "BUNYIKAN LAGI" : "BUNYIKAN HP", 8, 10, btn_w, 36,
            lv_color_hex(0x13382C), C_MINT, C_MINT, FONT_10,
            [](lv_event_t* e) {
                auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(e));
                is_ringing = true;
                if (self && self->callbacks_.ble_find_phone)
                    self->callbacks_.ble_find_phone(true);
                if (self && self->callbacks_.trigger_click)
                    self->callbacks_.trigger_click();
                if (self)
                    self->BuildPhone();
            },
            this);

        // Col 2, Row 1: Hentikan Dering
        MakeButton(
            acard, "HENTIKAN DERING", 16 + btn_w, 10, btn_w, 36, lv_color_hex(0x3B1219),
            lv_color_hex(0xEF4444), lv_color_hex(0xEF4444), FONT_10,
            [](lv_event_t* e) {
                auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(e));
                is_ringing = false;
                if (self && self->callbacks_.ble_find_phone)
                    self->callbacks_.ble_find_phone(false);
                if (self && self->callbacks_.trigger_click)
                    self->callbacks_.trigger_click();
                if (self)
                    self->BuildPhone();
            },
            this);

        // Col 1, Row 2: Shutter Kamera
        MakeButton(
            acard, "Jepret Foto HP", 8, 52, btn_w, 36, lv_color_hex(0x1E1B4B),
            lv_color_hex(0x818CF8), lv_color_hex(0x818CF8), FONT_10,
            [](lv_event_t* e) {
                auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(e));
                if (self && self->callbacks_.ble_capture_photo)
                    self->callbacks_.ble_capture_photo();
                if (self && self->callbacks_.trigger_click)
                    self->callbacks_.trigger_click();
            },
            this);

        // Col 2, Row 2: Sinkronisasi
        MakeButton(
            acard, "Sinkron HP", 16 + btn_w, 52, btn_w, 36, lv_color_hex(0x164E63), C_CYAN, C_CYAN,
            FONT_10,
            [](lv_event_t* e) {
                auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(e));
                if (self && self->callbacks_.ble_sync_request)
                    self->callbacks_.ble_sync_request();
                if (self && self->callbacks_.trigger_click)
                    self->callbacks_.trigger_click();
                if (self)
                    self->BuildPhone();
            },
            this);
    } else {
        // Portrait vertical layout:
        int btn_w = content_w - 20;

        // Button 1: BUNYIKAN HP
        MakeButton(
            acard, is_ringing ? "BUNYIKAN LAGI HP" : "BUNYIKAN / DERINGKAN HP", 10, 10, btn_w, 34,
            lv_color_hex(0x13382C), C_MINT, C_MINT, FONT_12,
            [](lv_event_t* e) {
                auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(e));
                is_ringing = true;
                if (self && self->callbacks_.ble_find_phone)
                    self->callbacks_.ble_find_phone(true);
                if (self && self->callbacks_.trigger_click)
                    self->callbacks_.trigger_click();
                if (self)
                    self->BuildPhone();
            },
            this);

        // Button 2: HENTIKAN DERING
        MakeButton(
            acard, "HENTIKAN DERING", 10, 48, btn_w, 32, lv_color_hex(0x3B1219),
            lv_color_hex(0xEF4444), lv_color_hex(0xEF4444), FONT_12,
            [](lv_event_t* e) {
                auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(e));
                is_ringing = false;
                if (self && self->callbacks_.ble_find_phone)
                    self->callbacks_.ble_find_phone(false);
                if (self && self->callbacks_.trigger_click)
                    self->callbacks_.trigger_click();
                if (self)
                    self->BuildPhone();
            },
            this);

        // Button 3: SHUTTER KAMERA HP
        MakeButton(
            acard, "Ambil Foto HP", 10, 84, btn_w, 32, lv_color_hex(0x1E1B4B),
            lv_color_hex(0x818CF8), lv_color_hex(0x818CF8), FONT_10,
            [](lv_event_t* e) {
                auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(e));
                if (self && self->callbacks_.ble_capture_photo)
                    self->callbacks_.ble_capture_photo();
                if (self && self->callbacks_.trigger_click)
                    self->callbacks_.trigger_click();
            },
            this);

        // Button 4: SINKRONISASI HP
        MakeButton(
            acard, "Sinkronkan Data HP", 10, 120, btn_w, 32, lv_color_hex(0x164E63), C_CYAN, C_CYAN,
            FONT_10,
            [](lv_event_t* e) {
                auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(e));
                if (self && self->callbacks_.ble_sync_request)
                    self->callbacks_.ble_sync_request();
                if (self && self->callbacks_.trigger_click)
                    self->callbacks_.trigger_click();
                if (self)
                    self->BuildPhone();
            },
            this);
    }

    MakeBottomNav(root, PAGE_PHONE);
}

void NovaDisplay::UpdateNavWidgets(const std::string& dist, const std::string& dir,
                                   const std::string& title, const std::string& dur,
                                   const std::string& eta, bool active, bool has_icon,
                                   const uint8_t* icon_data) {
    std::string shownTitle = active ? title : "Siap";
    std::string shownStreet = active ? dir : "Mulai navigasi di HP";
    if (shownTitle.empty())
        shownTitle = "Chronos";
    if (shownStreet.empty())
        shownStreet = "Sambungkan HP lewat Chronos";
    if (nav_text_lbl_)
        lv_label_set_text(nav_text_lbl_, active ? "RUTE AKTIF" : "STATUS NAVIGASI");
    if (nav_dist_lbl_)
        lv_label_set_text(nav_dist_lbl_, shownTitle.c_str());
    if (nav_dir_lbl_)
        lv_label_set_text(nav_dir_lbl_, shownStreet.c_str());
    if (!dist.empty())
        nav_last_dist_ = dist;
    if (!dur.empty())
        nav_last_dur_ = dur;
    if (!eta.empty())
        nav_last_eta_ = eta;
    std::string d = dist.empty() ? nav_last_dist_ : dist;
    std::string eta_display = eta.empty() ? nav_last_eta_ : eta;
    if (d.empty() && !title.empty()) {
        std::string lower = title;
        for (char& ch : lower)
            ch = (char)tolower((unsigned char)ch);
        if (lower.find("km") != std::string::npos || lower.find(" m") != std::string::npos ||
            (!lower.empty() && (lower.back() == 'm' || lower.back() == 'M')))
            d = title;
    }
    std::string du = dur.empty() ? nav_last_dur_ : dur;
    auto extractDur = [](const std::string& src) -> std::string {
        if (src.empty())
            return "";
        std::string lower = src;
        for (char& ch : lower)
            ch = (char)tolower((unsigned char)ch);
        const char* keys[] = {"menit", "mnt", "min", "jam", "hr"};
        for (const char* k : keys) {
            size_t p = lower.find(k);
            if (p != std::string::npos) {
                size_t start = p;
                while (start > 0 &&
                       (isdigit((unsigned char)lower[start - 1]) || lower[start - 1] == ' ' ||
                        lower[start - 1] == '.' || lower[start - 1] == ','))
                    start--;
                while (start < p && lower[start] == ' ')
                    start++;
                if (start < p) {
                    return src.substr(start, p + strlen(k) - start);
                }
            }
        }
        return "";
    };
    if (du.empty())
        du = extractDur(dir);
    if (du.empty())
        du = extractDur(eta);
    if (nav_remain_lbl_)
        lv_label_set_text(nav_remain_lbl_, d.empty() ? "-" : d.c_str());
    if (nav_dur_lbl_)
        lv_label_set_text(nav_dur_lbl_, du.empty() ? "-" : du.c_str());
    if (nav_eta_lbl_)
        lv_label_set_text(nav_eta_lbl_, eta_display.empty() ? "-" : eta_display.c_str());

    if (!nav_icon_img_)
        return;
    const uint8_t* ic =
        (has_icon && icon_data) ? icon_data : (last_nav_has_icon_ ? last_nav_icon_data_ : nullptr);
    if ((ic || active) && nav_icon_buf_) {
        if (ic) {
            uint8_t* alpha = nav_icon_buf_;
            for (int y = 0; y < 48; y++) {
                for (int x = 0; x < 48; x++) {
                    int bi = (y * 48 + x) / 8;
                    int bp = 7 - (x % 8);
                    uint8_t a = ((ic[bi] >> bp) & 1) ? 0xFF : 0x00;
                    alpha[(y * 2) * 96 + x * 2] = a;
                    alpha[(y * 2) * 96 + x * 2 + 1] = a;
                    alpha[(y * 2 + 1) * 96 + x * 2] = a;
                    alpha[(y * 2 + 1) * 96 + x * 2 + 1] = a;
                }
            }
        } else {
            RenderNavIcon(last_nav_maneuver_, dir, false, nullptr);
            uint16_t* src_px = (uint16_t*)nav_icon_buf_;
            uint8_t* alpha = nav_icon_buf_;
            uint16_t src_bg = src_px[0];
            for (int y = 47; y >= 0; y--) {
                for (int x = 47; x >= 0; x--) {
                    uint8_t a = (src_px[y * 48 + x] != src_bg) ? 0xFF : 0x00;
                    alpha[(y * 2) * 96 + x * 2] = a;
                    alpha[(y * 2) * 96 + x * 2 + 1] = a;
                    alpha[(y * 2 + 1) * 96 + x * 2] = a;
                    alpha[(y * 2 + 1) * 96 + x * 2 + 1] = a;
                }
            }
        }
        lv_obj_set_style_image_recolor(nav_icon_img_, C_TEXT, 0);
        lv_obj_set_style_image_recolor_opa(nav_icon_img_, LV_OPA_COVER, 0);
        lv_image_set_src(nav_icon_img_, &nav_icon_dsc_);
        lv_image_set_scale(nav_icon_img_, 256);
    } else {
        lv_image_set_src(nav_icon_img_, &chronos_img_chronos_logo);
        lv_image_set_scale(nav_icon_img_, 512);
        if (IsEpaperTheme(ui_theme_mode_) || ui_theme_mode_ == UI_THEME_NEOBRUTALISM) {
            lv_obj_set_style_image_recolor(nav_icon_img_, C_TEXT, 0);
            lv_obj_set_style_image_recolor_opa(nav_icon_img_, LV_OPA_COVER, 0);
        } else {
            lv_obj_set_style_image_recolor_opa(nav_icon_img_, LV_OPA_0, 0);
        }
    }
    lv_obj_invalidate(nav_icon_img_);
}

void NovaDisplay::UpdateNavData(const std::string& dist, const std::string& dir,
                                const std::string& title, const std::string& dur,
                                const std::string& eta, const std::string& spd, bool active,
                                const std::string& maneuver, bool has_icon,
                                const uint8_t* icon_data) {
    lvgl_port_lock(0);
    last_nav_maneuver_ = maneuver;
    last_nav_has_icon_ = has_icon;
    if (has_icon && icon_data) {
        memcpy(last_nav_icon_data_, icon_data, 288);
    }
    if (current_page_ == PAGE_NAV) {
        // Official Chronos updates navText/navDistance/navDirection and the 48x48
        // route bitmap in place (navChanged / navIcChanged); no full screen rebuild.
        if (!nav_text_lbl_ || !lv_obj_is_valid(nav_text_lbl_) || !nav_dist_lbl_ ||
            !lv_obj_is_valid(nav_dist_lbl_) || !nav_dir_lbl_ || !lv_obj_is_valid(nav_dir_lbl_) ||
            !nav_remain_lbl_ || !lv_obj_is_valid(nav_remain_lbl_) || !nav_dur_lbl_ ||
            !lv_obj_is_valid(nav_dur_lbl_) || !nav_eta_lbl_ || !lv_obj_is_valid(nav_eta_lbl_) ||
            !nav_icon_img_ || !lv_obj_is_valid(nav_icon_img_)) {
            BuildNav();
        } else {
            UpdateNavWidgets(dist, dir, title, dur, eta, active, has_icon, icon_data);
        }
    }
    lvgl_port_unlock();
}

void NovaDisplay::UpdateBtMusicData(const std::string& title, const std::string& artist,
                                    bool playing) {
    lvgl_port_lock(0);
    music_playing_ = playing;
    if (current_page_ != PAGE_BT_MUSIC) {
        lvgl_port_unlock();
        return;
    }
    bool connected = false;
    std::string n, m;
    if (callbacks_.get_ble_status)
        callbacks_.get_ble_status(connected, n, m);
    if (music_title_lbl_ && lv_obj_is_valid(music_title_lbl_)) {
        if (title.empty() || title == "--") {
            lv_label_set_text(music_title_lbl_,
                              connected ? "Tidak ada musik" : "HP tidak terhubung");
            if (music_artist_lbl_ && lv_obj_is_valid(music_artist_lbl_))
                lv_label_set_text(music_artist_lbl_,
                                  connected ? "Putar musik di HP" : "Sambungkan lewat Chronos");
        } else {
            lv_label_set_text(music_title_lbl_, title.c_str());
            if (music_artist_lbl_ && lv_obj_is_valid(music_artist_lbl_))
                lv_label_set_text(music_artist_lbl_, artist.c_str());
        }
    }
    if (music_play_lbl_ && lv_obj_is_valid(music_play_lbl_)) {
        lv_label_set_text(music_play_lbl_,
                          playing ? MATERIAL_SYMBOLS_PAUSE : MATERIAL_SYMBOLS_PLAY_ARROW);
        lv_obj_center(music_play_lbl_);
    }
    lvgl_port_unlock();
}

void NovaDisplay::ShowIncomingCallAlert(const std::string& caller, bool active) {
    lvgl_port_lock(0);
    lv_obj_t* top = lv_layer_top();
    if (!top) {
        lvgl_port_unlock();
        return;
    }

    if (call_alert_modal_) {
        lv_obj_del(call_alert_modal_);
        call_alert_modal_ = nullptr;
    }

    if (!active) {
        lvgl_port_unlock();
        return;
    }

    int modal_w = width_ - 20;
    int modal_h = (height_ < 260) ? 96 : 110;
    call_alert_modal_ = lv_obj_create(top);
    lv_obj_set_pos(call_alert_modal_, 10, (height_ < 260) ? 10 : 20);
    lv_obj_set_size(call_alert_modal_, modal_w, modal_h);
    lv_obj_set_style_radius(call_alert_modal_, 14, 0);
    lv_obj_set_style_bg_color(call_alert_modal_, lv_color_hex(0x064E3B), 0);
    lv_obj_set_style_bg_opa(call_alert_modal_, LV_OPA_90, 0);
    lv_obj_set_style_border_color(call_alert_modal_, lv_color_hex(0x10B981), 0);
    lv_obj_set_style_border_width(call_alert_modal_, 3, 0);
    lv_obj_set_style_pad_all(call_alert_modal_, 8, 0);
    lv_obj_clear_flag(call_alert_modal_, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_move_foreground(call_alert_modal_);

    MakeIcon(call_alert_modal_, ICON_PHONE, 10, 10, lv_color_hex(0x10B981), 32);

    lv_obj_t* title = MakeLabel(call_alert_modal_, "Panggilan Masuk", 50, 8, modal_w - 60, 20,
                                FONT_14, lv_color_hex(0x10B981));
    lv_label_set_long_mode(title, LV_LABEL_LONG_DOT);

    std::string cname = caller.empty() ? "Panggilan Suara" : caller;
    lv_obj_t* clbl =
        MakeLabel(call_alert_modal_, cname.c_str(), 50, 32, modal_w - 60, 24, FONT_16, C_TEXT);
    lv_label_set_long_mode(clbl, LV_LABEL_LONG_SCROLL_CIRCULAR);

    MakeButton(
        call_alert_modal_, "TUTUP PERINGATAN", modal_w - 140, modal_h - 38, 130, 28,
        lv_color_hex(0x047857), lv_color_hex(0x10B981), C_TEXT, FONT_10,
        [](lv_event_t* e) {
            auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(e));
            if (self)
                self->ShowIncomingCallAlert("", false);
        },
        this);

    lvgl_port_unlock();
}

void NovaDisplay::ShowFindWatchAlert(bool active) {
    lvgl_port_lock(0);
    lv_obj_t* top = lv_layer_top();
    if (!top) {
        lvgl_port_unlock();
        return;
    }

    if (find_watch_modal_) {
        lv_obj_del(find_watch_modal_);
        find_watch_modal_ = nullptr;
    }

    if (!active) {
        lvgl_port_unlock();
        return;
    }

    bool is_land = (width_ > 240);
    int modal_w = is_land ? 280 : 220;
    int modal_h = is_land ? 160 : 176;

    find_watch_modal_ = lv_obj_create(top);
    lv_obj_set_size(find_watch_modal_, width_, height_);
    lv_obj_set_pos(find_watch_modal_, 0, 0);
    lv_obj_clear_flag(find_watch_modal_, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(find_watch_modal_, C_DARK, 0);
    lv_obj_set_style_bg_opa(find_watch_modal_, LV_OPA_80, 0);
    lv_obj_set_style_border_width(find_watch_modal_, 0, 0);

    lv_obj_t* card = MakePanel(find_watch_modal_, 0, 0, modal_w, modal_h, lv_color_hex(0x270707),
                               lv_color_hex(0xEF4444), 16);
    lv_obj_align(card, LV_ALIGN_CENTER, 0, 0);
    lv_obj_set_style_border_width(card, 2, 0);
    lv_obj_clear_flag(card, LV_OBJ_FLAG_SCROLLABLE);

    // Bell icon
    lv_obj_t* icon = lv_label_create(card);
    lv_obj_set_style_text_font(icon, FONT_ICON, 0);
    lv_label_set_text(icon, MATERIAL_SYMBOLS_NOTIFICATIONS);
    lv_obj_set_style_text_color(icon, lv_color_hex(0xEF4444), 0);
    lv_obj_align(icon, LV_ALIGN_TOP_MID, 0, 8);

    // Single-line non-overlapping Title
    MakeCenteredLabel(card, "PENCARIAN SMARTPHONE", 0, 32, modal_w - 20, 20, FONT_12,
                      lv_color_hex(0xEF4444));

    // Subtitle 1
    MakeCenteredLabel(card, "Perangkat ini sedang dicari dari HP", 0, 56, modal_w - 20, 16, FONT_10,
                      lv_color_white());

    // Subtitle 2
    MakeCenteredLabel(card, "Tekan tombol untuk mematikan alarm", 0, 74, modal_w - 20, 16, FONT_10,
                      C_MUTED);

    // Clear distinct button
    int btn_w = modal_w - 36;
    MakeButton(
        card, "SAYA DI SINI (HENTIKAN)", 18, modal_h - 48, btn_w, 36, lv_color_hex(0xDC2626),
        lv_color_hex(0xF87171), lv_color_white(), FONT_12,
        [](lv_event_t* e) {
            auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(e));
            if (self) {
                self->ShowFindWatchAlert(false);
            }
        },
        this);

    lvgl_port_unlock();
}

void NovaDisplay::UpdateWeatherFull(float temp, const std::string& cond, int hum,
                                    const std::string& loc, int high, int low) {
    lvgl_port_lock(0);
    chronos_temp_ = temp;
    chronos_cond_ = cond;
    chronos_hum_ = hum;
    chronos_loc_ = loc;
    chronos_high_ = high;
    chronos_low_ = low;
    if (chronos_weather_lbl_ && lv_obj_is_valid(chronos_weather_lbl_)) {
        char buf[32];
        snprintf(buf, sizeof(buf), "%.0f C", temp);
        lv_label_set_text(chronos_weather_lbl_, buf);
    }
    if (current_page_ == PAGE_WEATHER) {
        BuildWeather();
    }
    lvgl_port_unlock();
}

void NovaDisplay::UpdatePhoneStatus(int bat, bool chg, const std::string& net) {
    lvgl_port_lock(0);
    if (current_page_ == PAGE_PHONE) {
        BuildPhone();
    }
    lvgl_port_unlock();
}

void NovaDisplay::UpdateNotif() {
    lvgl_port_lock(0);
    if (top_notif_btn_ && top_notif_icon_ && top_notif_label_) {
        int n_cnt = callbacks_.get_ble_notif_count ? callbacks_.get_ble_notif_count() : 0;
        if (n_cnt > 0) {
            char n_buf[16];
            snprintf(n_buf, sizeof(n_buf), "%d", n_cnt);
            lv_label_set_text(top_notif_label_, n_buf);
            lv_obj_set_style_text_color(top_notif_icon_, lv_color_hex(0xEF4444), LV_PART_MAIN);
            lv_obj_clear_flag(top_notif_label_, LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_label_set_text(top_notif_label_, "");
            lv_obj_set_style_text_color(top_notif_icon_,
                                        lv_color_hex(GetEffectiveHeaderIconColor()), LV_PART_MAIN);
            lv_obj_add_flag(top_notif_label_, LV_OBJ_FLAG_HIDDEN);
        }
        lv_obj_clear_flag(top_notif_btn_, LV_OBJ_FLAG_HIDDEN);
    }
    if (current_page_ == PAGE_NOTIF) {
        BuildNotif();
    }
    lvgl_port_unlock();
}

void NovaDisplay::DismissNotificationDetail() {
    lvgl_port_lock(0);
    if (notif_detail_modal_) {
        lv_obj_del(notif_detail_modal_);
        notif_detail_modal_ = nullptr;
    }
    lvgl_port_unlock();
}

void NovaDisplay::ShowNotificationDetail(int notif_idx) {
    if (!callbacks_.get_ble_notif_at)
        return;

    std::string app, title, msg, time;
    if (!callbacks_.get_ble_notif_at(notif_idx, app, title, msg, time)) {
        return;
    }

    lvgl_port_lock(0);
    DismissNotificationDetail();

    lv_obj_t* top = lv_layer_top();
    if (!top) {
        lvgl_port_unlock();
        return;
    }

    notif_detail_modal_ = lv_obj_create(top);
    lv_obj_set_size(notif_detail_modal_, width_, height_);
    lv_obj_set_pos(notif_detail_modal_, 0, 0);
    lv_obj_clear_flag(notif_detail_modal_, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(notif_detail_modal_, C_DARK, 0);
    lv_obj_set_style_bg_opa(notif_detail_modal_, LV_OPA_80, 0);
    lv_obj_set_style_border_width(notif_detail_modal_, 0, 0);

    bool is_land = (width_ > 240);
    int card_w = is_land ? 296 : 226;
    int card_h = is_land ? 224 : 290;

    uint32_t border_color = lv_color_to_int(C_CYAN);
    if (app.find("WhatsApp") != std::string::npos || app.find("WA") != std::string::npos)
        border_color = 0x10B981;
    else if (app.find("Telegram") != std::string::npos)
        border_color = 0x0284C7;
    else if (app.find("Instagram") != std::string::npos)
        border_color = 0xEC4899;
    else if (app.find("YouTube") != std::string::npos)
        border_color = 0xEF4444;

    lv_obj_t* card = MakePanel(notif_detail_modal_, 0, 0, card_w, card_h, C_PANEL,
                               lv_color_hex(border_color), 12);
    lv_obj_align(card, LV_ALIGN_CENTER, 0, 0);
    lv_obj_clear_flag(card, LV_OBJ_FLAG_SCROLLABLE);

    // Header: App name + time + Close button (official Chronos app icon)
    lv_obj_t* dicon = lv_image_create(card);
    int did = callbacks_.get_ble_notif_icon ? callbacks_.get_ble_notif_icon(notif_idx) : -1;
    const lv_image_dsc_t* dic = ChronosAppIcon(app, did);
    lv_image_set_src(dicon, dic);
    int diw = dic->header.w ? (int)dic->header.w : 32;
    lv_image_set_scale(dicon, (256 * 20) / diw);
    lv_obj_set_size(dicon, 20, 20);
    lv_obj_set_pos(dicon, 10, 10);
    MakeLabel(card, app.empty() ? "Notifikasi" : app.c_str(), 32, 10, card_w - 90, 18, FONT_12,
              lv_color_hex(border_color));
    if (!time.empty()) {
        MakeLabel(card, time.c_str(), card_w - 74, 10, 40, 16, FONT_10, C_MUTED);
    }

    lv_obj_t* close_btn = lv_btn_create(card);
    lv_obj_set_size(close_btn, 24, 22);
    lv_obj_set_pos(close_btn, card_w - 30, 8);
    StyleButton(close_btn, C_PANEL_2, C_BORDER, 4);
    lv_obj_t* close_lbl = lv_label_create(close_btn);
    lv_obj_set_style_text_font(close_lbl, FONT_ICON, 0);
    lv_label_set_text(close_lbl, MATERIAL_SYMBOLS_CLOSE);
    lv_obj_set_style_text_color(close_lbl, lv_color_hex(0xEF4444), 0);
    lv_obj_center(close_lbl);
    lv_obj_add_event_cb(
        close_btn,
        [](lv_event_t* e) {
            auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(e));
            if (self)
                self->DismissNotificationDetail();
        },
        LV_EVENT_CLICKED, this);

    // Divider line
    lv_obj_t* div = lv_obj_create(card);
    lv_obj_set_pos(div, 8, 34);
    lv_obj_set_size(div, card_w - 16, 1);
    lv_obj_set_style_bg_color(div, C_BORDER, 0);
    lv_obj_set_style_border_width(div, 0, 0);

    // Sender / Title
    std::string sender_str = title.empty() ? "(Tanpa Subjek / Pengirim)" : title;
    MakeLabel(card, "PENGIRIM / JUDUL:", 10, 40, card_w - 20, 14, FONT_10, C_MUTED);
    lv_obj_t* t_lbl = MakeLabel(card, sender_str.c_str(), 10, 54, card_w - 20, 20, FONT_14, C_TEXT);
    lv_label_set_long_mode(t_lbl, LV_LABEL_LONG_SCROLL_CIRCULAR);

    // Scrollable Message Body Container
    int body_y = 80;
    int body_h = card_h - body_y - 44;
    lv_obj_t* body_box = lv_obj_create(card);
    lv_obj_set_pos(body_box, 8, body_y);
    lv_obj_set_size(body_box, card_w - 16, body_h);
    lv_obj_set_style_bg_color(body_box, C_PANEL_2, 0);
    lv_obj_set_style_border_color(body_box, C_BORDER, 0);
    lv_obj_set_style_border_width(body_box, 1, 0);
    lv_obj_set_style_radius(body_box, 8, 0);
    lv_obj_set_style_pad_all(body_box, 6, 0);
    lv_obj_set_scrollbar_mode(body_box, LV_SCROLLBAR_MODE_AUTO);
    lv_obj_set_scroll_dir(body_box, LV_DIR_VER);

    lv_obj_t* msg_lbl = lv_label_create(body_box);
    lv_obj_set_width(msg_lbl, card_w - 32);
    lv_obj_set_style_text_font(msg_lbl, FONT_12, 0);
    lv_obj_set_style_text_color(msg_lbl, C_TEXT, 0);
    lv_label_set_long_mode(msg_lbl, LV_LABEL_LONG_WRAP);
    lv_label_set_text(msg_lbl, msg.empty() ? "(Pesan kosong)" : msg.c_str());

    // Bottom action: Close button
    MakeButton(
        card, "TUTUP DETAIL", 10, card_h - 38, card_w - 20, 30, C_PANEL_2, C_CYAN, C_TEXT, FONT_12,
        [](lv_event_t* e) {
            auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(e));
            if (self)
                self->DismissNotificationDetail();
        },
        this);

    lvgl_port_unlock();
}
