#include "nova_display_internal.h"

void NovaDisplay::BuildAi() {
    lv_obj_t* root = NewRoot();
    MakeHeader(root, "XIAOZHI AI");

    if (width_ > 240) {
        // === RESPONSIVE LANDSCAPE LAYOUT (320x240) ===
        // Left Column (x=12, w=144): AI Card & Status Info
        lv_obj_t* card = MakePanel(root, 12, 40, 144, 76, C_PANEL, C_BORDER, 12);
        MakeIcon(card, ICON_AI, 10, 14, C_CYAN, 26);
        MakeLabel(card, "Xiaozhi AI", 40, 8, 96, 20, FONT_16, C_TEXT);
        MakeLabel(card, "Asisten suara AI", 40, 30, 96, 14, FONT_10, C_MUTED);

        lv_obj_t* scard = MakePanel(root, 12, 122, 144, 78, C_PANEL, C_BORDER, 10);
        MakeLabel(scard, "STATUS SISTEM", 8, 6, 128, 14, FONT_10, C_MUTED);
        MakeLabel(scard, "Panggil dan katakan Hi Jason, ingin mengubah nama panggilan silahkan ubah di xiaozhi.me.", 8, 20, 128,
                  52, FONT_10, C_AMBER);

        // Right Column (x=164, w=144): Large Action Buttons
        lv_obj_t* ai_btn = lv_btn_create(root);
        lv_obj_set_pos(ai_btn, 164, 40);
        lv_obj_set_size(ai_btn, 144, 96);
        StyleButton(ai_btn, C_PANEL, C_CYAN, 12);
        MakeIcon(ai_btn, ICON_AI, 12, 30, C_CYAN, 32);
        MakeLabel(ai_btn, "BUKA ASISTEN", 48, 26, 90, 20, FONT_14, C_CYAN);
        MakeLabel(ai_btn, "Mulai dialog LLM", 48, 48, 90, 14, FONT_10, C_TEXT);
        lv_obj_add_event_cb(ai_btn, OnLaunchAiVoice, LV_EVENT_CLICKED, this);

        lv_obj_t* wbtn =
            MakeButton(root, "ATUR WI-FI", 164, 144, 144, 44, C_PANEL, C_BORDER, C_TEXT, FONT_12);
        lv_obj_set_user_data(wbtn, (void*)(intptr_t)PAGE_WIFI);
        lv_obj_add_event_cb(wbtn, OnNavClicked, LV_EVENT_CLICKED, this);
    } else {
        // === PORTRAIT LAYOUT (240x320) ===
        MakeLabel(root, "ASISTEN SUARA", 14, 44, 212, 16, FONT_10, C_CYAN);

        lv_obj_t* card = MakePanel(root, 12, 64, 216, 76, C_PANEL, C_BORDER, 14);
        MakeIcon(card, ICON_AI, 14, 14, C_CYAN, 30);
        MakeLabel(card, "Xiaozhi", 52, 10, 145, 24, FONT_16, C_TEXT);
        MakeLabel(card, "Asisten suara AI & musik", 52, 36, 145, 24, FONT_10, C_MUTED);

        MakeLabel(root, "STATUS", 14, 146, 212, 14, FONT_10, C_MUTED);
        MakeLabel(root, "Panggil dan katakan Hi Jason, ingin mengubah nama panggilan silahkan ubah di xiaozhi.me.", 14, 160,
                  212, 36, FONT_10, C_AMBER);

        MakeButton(root, "BUKA ASISTEN SUARA", 12, 200, 216, 36, C_CYAN, C_CYAN, C_BG, FONT_12,
                   OnLaunchAiVoice, this);

        lv_obj_t* wbtn = MakeButton(root, "ATUR KONEKSI WI-FI", 12, 242, 216, 28, C_PANEL, C_BORDER,
                                    C_TEXT, FONT_10);
        lv_obj_set_user_data(wbtn, (void*)(intptr_t)PAGE_WIFI);
        lv_obj_add_event_cb(wbtn, OnNavClicked, LV_EVENT_CLICKED, this);
    }

    MakeBottomNav(root, PAGE_AI);
}

void NovaDisplay::SettingsRow(lv_obj_t* root, int y, const char* name, const char* detail,
                              IconKind icon, lv_color_t accent, Page target) {
    lv_obj_t* row = lv_btn_create(root);
    lv_obj_set_pos(row, 12, y);
    lv_obj_set_size(row, 216, 44);
    StyleButton(row, C_PANEL, C_BORDER, 10);
    lv_obj_set_style_pad_all(row, 0, LV_PART_MAIN);
    lv_obj_add_flag(row, LV_OBJ_FLAG_SCROLL_CHAIN);
    MakeIcon(row, icon, 8, 9, accent, 26);
    lv_obj_t* title = MakeLabel(row, name, 42, 6, 148, 16, FONT_12, C_TEXT);
    lv_label_set_long_mode(title, LV_LABEL_LONG_DOT);
    lv_obj_t* sub = MakeLabel(row, detail, 42, 24, 148, 14, FONT_10, C_MUTED);
    lv_label_set_long_mode(sub, LV_LABEL_LONG_DOT);
    MakeLabel(row, ">", 194, 13, 14, 18, FONT_12, C_MUTED, LV_TEXT_ALIGN_CENTER);
    lv_obj_set_user_data(row, (void*)(intptr_t)target);
    lv_obj_add_event_cb(row, OnNavClicked, LV_EVENT_CLICKED, this);
}

void NovaDisplay::BuildSettings() {
    lv_obj_t* root = NewRoot();
    MakeHeader(root, "Pengaturan");

    if (width_ > 240) {
        // === RESPONSIVE LANDSCAPE 2-COLUMN SETTINGS ===
        struct SettingItem {
            const char* name;
            const char* detail;
            IconKind icon;
            lv_color_t accent;
            Page target;
        };

        static const SettingItem kLeftItems[] = {
            {"Tampilan", "Kecerahan & tema", ICON_BRIGHTNESS, C_AMBER, PAGE_DISPLAY},
            {"Jaringan", "Wi-Fi & koneksi", ICON_WIFI, C_CYAN, PAGE_WIFI},
            {"Audio & suara", "Volume, haptik", ICON_AUDIO, C_AMBER, PAGE_AUDIO},
            {"Notif Bayar", "Overlay nominal", ICON_CHAT, C_MINT, PAGE_PAYMENT_NOTIF},
            {"Jangan Ganggu", "Jadwal bisu malam", ICON_TIMER, C_VIOLET, PAGE_DND}};

        static const SettingItem kRightItems[] = {
            {"LED RGB", "Kecerahan & mode", ICON_BRIGHTNESS, C_CYAN, PAGE_LED},
            {"Baterai & daya", "Status TP4054", ICON_BATTERY, C_MINT, PAGE_BATTERY},
            {"Penyimpanan", "MicroSD & flash", ICON_FILES, C_VIOLET, PAGE_FILES},
            {"Bahasa & zona", "Indonesia / WIB", ICON_REGION, C_CYAN, PAGE_REGION},
            {"Info sistem", "Chip ESP32-S3", ICON_CHIP, C_VIOLET, PAGE_SYSTEM}};

        lv_obj_t* list = lv_obj_create(root);
        lv_obj_set_pos(list, 0, 34);
        lv_obj_set_size(list, width_, height_ - 66);
        lv_obj_set_style_bg_opa(list, LV_OPA_TRANSP, LV_PART_MAIN);
        lv_obj_set_style_border_width(list, 0, LV_PART_MAIN);
        lv_obj_set_style_pad_all(list, 0, LV_PART_MAIN);
        lv_obj_set_style_pad_bottom(list, 12, LV_PART_MAIN);
        lv_obj_set_scrollbar_mode(list, LV_SCROLLBAR_MODE_AUTO);
        lv_obj_set_scroll_dir(list, LV_DIR_VER);

        auto make_col_row = [this, list](int x, int y, int w, int h, const SettingItem& it) {
            lv_obj_t* row = lv_btn_create(list);
            lv_obj_set_pos(row, x, y);
            lv_obj_set_size(row, w, h);
            StyleButton(row, C_PANEL, C_BORDER, 10);
            lv_obj_set_style_pad_all(row, 0, LV_PART_MAIN);
            lv_obj_add_flag(row, LV_OBJ_FLAG_SCROLL_CHAIN);
            MakeIcon(row, it.icon, 6, 8, it.accent, 24);
            lv_obj_t* title = MakeLabel(row, it.name, 35, 5, w - 49, 16, FONT_12, C_TEXT);
            lv_label_set_long_mode(title, LV_LABEL_LONG_DOT);
            lv_obj_t* sub = MakeLabel(row, it.detail, 35, 22, w - 49, 14, FONT_10, C_MUTED);
            lv_label_set_long_mode(sub, LV_LABEL_LONG_DOT);
            MakeLabel(row, ">", w - 15, 11, 12, 18, FONT_12, C_MUTED, LV_TEXT_ALIGN_CENTER);
            lv_obj_set_user_data(row, (void*)(intptr_t)it.target);
            lv_obj_add_event_cb(row, OnNavClicked, LV_EVENT_CLICKED, this);
        };

        for (int i = 0; i < 5; ++i) {
            int y = 4 + i * 44;
            make_col_row(10, y, 146, 40, kLeftItems[i]);
            make_col_row(164, y, 146, 40, kRightItems[i]);
        }
    } else {
        // === PORTRAIT GROUPED SETTINGS (240x320) ===
        lv_obj_t* list = lv_obj_create(root);
        lv_obj_set_pos(list, (width_ > 240 ? (width_ - 240) / 2 : 0), 36);
        lv_obj_set_size(list, 240, height_ - 67);
        lv_obj_set_style_bg_opa(list, LV_OPA_TRANSP, LV_PART_MAIN);
        lv_obj_set_style_border_width(list, 0, LV_PART_MAIN);
        lv_obj_set_style_pad_all(list, 0, LV_PART_MAIN);
        lv_obj_set_style_pad_bottom(list, 48, LV_PART_MAIN);
        lv_obj_set_scrollbar_mode(list, LV_SCROLLBAR_MODE_ACTIVE);
        lv_obj_set_scroll_dir(list, LV_DIR_VER);

        int y = 4;
        MakeLabel(list, "TAMPILAN & KONEKSI", 14, y, 212, 14, FONT_10, C_MUTED);
        y += 18;
        SettingsRow(list, y, "Tampilan", "Kecerahan & tema", ICON_BRIGHTNESS, C_AMBER, PAGE_DISPLAY);
        y += 50;
        SettingsRow(list, y, "Jaringan", "Wi-Fi & koneksi", ICON_WIFI, C_CYAN, PAGE_WIFI);
        y += 50;
        SettingsRow(list, y, "Audio & suara", "Volume, mute, haptik", ICON_AUDIO, C_AMBER, PAGE_AUDIO);
        y += 58;

        MakeLabel(list, "NOTIFIKASI & LAMPU", 14, y, 212, 14, FONT_10, C_MUTED);
        y += 18;
        SettingsRow(list, y, "Notif Pembayaran", "Overlay fokus nominal", ICON_CHAT, C_MINT,
                    PAGE_PAYMENT_NOTIF);
        y += 50;
        SettingsRow(list, y, "Jangan Ganggu", "Jadwal DND & bisu malam", ICON_TIMER, C_VIOLET,
                    PAGE_DND);
        y += 50;
        SettingsRow(list, y, "LED RGB", "Kecerahan & mode lampu", ICON_BRIGHTNESS, C_CYAN, PAGE_LED);
        y += 58;

        MakeLabel(list, "PERANGKAT & SISTEM", 14, y, 212, 14, FONT_10, C_MUTED);
        y += 18;
        SettingsRow(list, y, "Penyimpanan", "Flash & sistem berkas", ICON_FILES, C_VIOLET, PAGE_FILES);
        y += 50;
        SettingsRow(list, y, "Baterai & daya", "Pembacaan ADC & status", ICON_BATTERY, C_MINT,
                    PAGE_BATTERY);
        y += 50;
        SettingsRow(list, y, "Bahasa & wilayah", "Indonesia / WIB", ICON_REGION, C_CYAN, PAGE_REGION);
        y += 50;
        SettingsRow(list, y, "Informasi sistem", "Chip & memori", ICON_CHIP, C_VIOLET, PAGE_SYSTEM);
    }

    MakeBottomNav(root, PAGE_SETTINGS);
}

static void StyleThemeSwitch(lv_obj_t* sw) {
    if (!sw) return;
    lv_obj_set_style_bg_color(sw, C_PANEL_2, LV_PART_MAIN);
    lv_obj_set_style_border_color(sw, C_BORDER, LV_PART_MAIN);
    lv_obj_set_style_border_width(sw, 1, LV_PART_MAIN);
    lv_obj_set_style_bg_color(
        sw, C_CYAN, (lv_style_selector_t)((uint32_t)LV_PART_INDICATOR | (uint32_t)LV_STATE_CHECKED));
    lv_obj_set_style_bg_color(sw, C_TEXT, LV_PART_KNOB);
    lv_obj_add_flag(sw, LV_OBJ_FLAG_SCROLL_CHAIN);
}

void NovaDisplay::BuildPaymentNotif() {
    lv_obj_t* root = NewRoot();
    MakeHeader(root, "Notif Pembayaran");

    Settings prefs("nova", false);
    bool pay_focus = prefs.GetInt("pay_focus", 1) != 0;
    bool auto_close = prefs.GetInt("pay_auto_close", 1) != 0;
    bool pay_voice = prefs.GetInt("pay_voice", 1) != 0;
    bool pay_max_vol = prefs.GetInt("pay_max_vol", 1) != 0;
    int pay_speed = prefs.GetInt("pay_speed", 1);

    lv_obj_t* list = lv_obj_create(root);
    lv_obj_set_pos(list, (width_ > 240 ? (width_ - 240) / 2 : 0), 36);
    lv_obj_set_size(list, 240, height_ - 67);
    lv_obj_set_style_bg_opa(list, LV_OPA_TRANSP, LV_PART_MAIN);
    lv_obj_set_style_border_width(list, 0, LV_PART_MAIN);
    lv_obj_set_style_pad_all(list, 0, LV_PART_MAIN);
    lv_obj_set_style_pad_bottom(list, 24, LV_PART_MAIN);
    lv_obj_set_scrollbar_mode(list, LV_SCROLLBAR_MODE_AUTO);
    lv_obj_set_scroll_dir(list, LV_DIR_VER);

    lv_obj_t* c1 = MakePanel(list, 12, 6, 216, 68, C_PANEL, C_BORDER, 12);
    MakeLabel(c1, "Mode Fokus Pembayaran", 12, 8, 146, 18, FONT_12, C_TEXT);
    lv_obj_t* d1 = MakeLabel(c1, "Overlay gelap + nominal besar", 12, 28, 144, 30, FONT_10, C_MUTED);
    lv_label_set_long_mode(d1, LV_LABEL_LONG_WRAP);
    lv_obj_t* sw1 = lv_switch_create(c1);
    StyleThemeSwitch(sw1);
    lv_obj_set_size(sw1, 46, 24);
    lv_obj_set_pos(sw1, 160, 22);
    if (pay_focus) lv_obj_add_state(sw1, LV_STATE_CHECKED);
    lv_obj_add_event_cb(sw1, [](lv_event_t* e) {
        auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(e));
        auto* t = (lv_obj_t*)lv_event_get_target(e);
        bool on = lv_obj_has_state(t, LV_STATE_CHECKED);
        Settings("nova", true).SetInt("pay_focus", on ? 1 : 0);
        if (self && self->callbacks_.trigger_click) self->callbacks_.trigger_click();
    }, LV_EVENT_VALUE_CHANGED, this);

    lv_obj_t* c2 = MakePanel(list, 12, 80, 216, 56, C_PANEL, C_BORDER, 12);
    MakeLabel(c2, "Tutup Otomatis (6 dtk)", 12, 8, 146, 18, FONT_12, C_TEXT);
    MakeLabel(c2, "Mati = tutup manual", 12, 28, 144, 18, FONT_10, C_MUTED);
    lv_obj_t* sw2 = lv_switch_create(c2);
    StyleThemeSwitch(sw2);
    lv_obj_set_size(sw2, 46, 24);
    lv_obj_set_pos(sw2, 160, 16);
    if (auto_close) lv_obj_add_state(sw2, LV_STATE_CHECKED);
    lv_obj_add_event_cb(sw2, [](lv_event_t* e) {
        auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(e));
        auto* t = (lv_obj_t*)lv_event_get_target(e);
        bool on = lv_obj_has_state(t, LV_STATE_CHECKED);
        Settings("nova", true).SetInt("pay_auto_close", on ? 1 : 0);
        if (self && self->callbacks_.trigger_click) self->callbacks_.trigger_click();
    }, LV_EVENT_VALUE_CHANGED, this);

    lv_obj_t* c3 = MakePanel(list, 12, 142, 216, 56, C_PANEL, C_BORDER, 12);
    MakeLabel(c3, "Suara Sebut Nominal", 12, 8, 146, 18, FONT_12, C_TEXT);
    MakeLabel(c3, "Sebutkan jumlah uang masuk", 12, 28, 144, 18, FONT_10, C_MUTED);
    lv_obj_t* sw3 = lv_switch_create(c3);
    StyleThemeSwitch(sw3);
    lv_obj_set_size(sw3, 46, 24);
    lv_obj_set_pos(sw3, 160, 16);
    if (pay_voice) lv_obj_add_state(sw3, LV_STATE_CHECKED);
    lv_obj_add_event_cb(sw3, [](lv_event_t* e) {
        auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(e));
        auto* t = (lv_obj_t*)lv_event_get_target(e);
        bool on = lv_obj_has_state(t, LV_STATE_CHECKED);
        Settings("nova", true).SetInt("pay_voice", on ? 1 : 0);
        if (self && self->callbacks_.trigger_click) self->callbacks_.trigger_click();
    }, LV_EVENT_VALUE_CHANGED, this);

    lv_obj_t* c4 = MakePanel(list, 12, 204, 216, 56, C_PANEL, C_BORDER, 12);
    MakeLabel(c4, "Volume Suara 100%", 12, 8, 146, 18, FONT_12, C_TEXT);
    MakeLabel(c4, "Mati = ikut volume sistem", 12, 28, 144, 18, FONT_10, C_MUTED);
    lv_obj_t* sw4 = lv_switch_create(c4);
    StyleThemeSwitch(sw4);
    lv_obj_set_size(sw4, 46, 24);
    lv_obj_set_pos(sw4, 160, 16);
    if (pay_max_vol) lv_obj_add_state(sw4, LV_STATE_CHECKED);
    lv_obj_add_event_cb(sw4, [](lv_event_t* e) {
        auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(e));
        auto* t = (lv_obj_t*)lv_event_get_target(e);
        bool on = lv_obj_has_state(t, LV_STATE_CHECKED);
        Settings("nova", true).SetInt("pay_max_vol", on ? 1 : 0);
        if (self && self->callbacks_.trigger_click) self->callbacks_.trigger_click();
    }, LV_EVENT_VALUE_CHANGED, this);

    lv_obj_t* scard = MakePanel(list, 12, 266, 216, 66, C_PANEL, C_BORDER, 12);
    MakeLabel(scard, "Kecepatan Suara", 12, 8, 192, 16, FONT_12, C_CYAN);
    static const char* kSpeedLabels[] = {"0.85x", "1.0x", "1.25x", "1.5x"};
    for (int i = 0; i < 4; ++i) {
        bool sel = (pay_speed == i);
        lv_obj_t* b = MakeButton(scard, kSpeedLabels[i], 10 + i * 50, 29, 46, 28,
                                 sel ? C_CYAN : C_PANEL_2, sel ? C_CYAN : C_BORDER,
                                 sel ? C_BG : C_TEXT, FONT_10,
                                 [](lv_event_t* e) {
                                     if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
                                     auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(e));
                                     auto* t = (lv_obj_t*)lv_event_get_target(e);
                                     int idx = (int)(intptr_t)lv_obj_get_user_data(t);
                                     Settings("nova", true).SetInt("pay_speed", idx);
                                     if (self) {
                                         if (self->callbacks_.trigger_click) self->callbacks_.trigger_click();
                                         self->BuildCurrentPage();
                                     }
                                 }, this);
        lv_obj_set_user_data(b, (void*)(intptr_t)i);
    }

    MakeButton(list, "PREVIU SUARA", 12, 340, 104, 36, C_CYAN, C_CYAN,
               C_BG, FONT_10,
               [](lv_event_t* e) {
                   if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
                   auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(e));
                   if (self && self->callbacks_.on_speak_payment) {
                       self->callbacks_.on_speak_payment("PEMBAYARAN MASUK", "Rp 50.000", true);
                   }
               }, this);

    MakeButton(list, "UJI OVERLAY", 124, 340, 104, 36, C_PANEL, C_BORDER,
               C_TEXT, FONT_10,
               [](lv_event_t* e) {
                   if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
                   auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(e));
                   if (self) {
                       self->ShowNotificationBanner("QRIS DANA", "Pembayaran Masuk",
                                                    "Anda menerima pembayaran sebesar Rp 50.000");
                   }
               }, this);

    MakeBottomNav(root, PAGE_SETTINGS);
}

void NovaDisplay::BuildDnd() {
    lv_obj_t* root = NewRoot();
    MakeHeader(root, "Jangan Ganggu");

    Settings prefs("nova", false);
    bool dnd_en = prefs.GetInt("dnd_en", 0) != 0;
    bool dnd_sched = prefs.GetInt("dnd_sched", 0) != 0;
    int dnd_start = prefs.GetInt("dnd_start", 22);
    int dnd_end = prefs.GetInt("dnd_end", 6);

    lv_obj_t* list = lv_obj_create(root);
    lv_obj_set_pos(list, (width_ > 240 ? (width_ - 240) / 2 : 0), 36);
    lv_obj_set_size(list, 240, height_ - 67);
    lv_obj_set_style_bg_opa(list, LV_OPA_TRANSP, LV_PART_MAIN);
    lv_obj_set_style_border_width(list, 0, LV_PART_MAIN);
    lv_obj_set_style_pad_all(list, 0, LV_PART_MAIN);
    lv_obj_set_style_pad_bottom(list, 24, LV_PART_MAIN);
    lv_obj_set_scrollbar_mode(list, LV_SCROLLBAR_MODE_AUTO);
    lv_obj_set_scroll_dir(list, LV_DIR_VER);

    lv_obj_t* c1 = MakePanel(list, 12, 6, 216, 68, C_PANEL, C_BORDER, 12);
    MakeLabel(c1, "Aktifkan DND Sekarang", 12, 10, 144, 18, FONT_12, C_TEXT);
    lv_obj_t* d1 = MakeLabel(c1, "Bisukan notif, haptik & matikan LED", 12, 30, 144, 28, FONT_10, C_MUTED);
    lv_label_set_long_mode(d1, LV_LABEL_LONG_WRAP);
    lv_obj_t* sw1 = lv_switch_create(c1);
    StyleThemeSwitch(sw1);
    lv_obj_set_size(sw1, 46, 24);
    lv_obj_set_pos(sw1, 160, 22);
    if (dnd_en) lv_obj_add_state(sw1, LV_STATE_CHECKED);
    lv_obj_add_event_cb(sw1, [](lv_event_t* e) {
        auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(e));
        auto* t = (lv_obj_t*)lv_event_get_target(e);
        bool on = lv_obj_has_state(t, LV_STATE_CHECKED);
        Settings("nova", true).SetInt("dnd_en", on ? 1 : 0);
        if (self) {
            if (self->callbacks_.on_led_config_changed) self->callbacks_.on_led_config_changed();
            if (!on && self->callbacks_.trigger_click) self->callbacks_.trigger_click();
        }
    }, LV_EVENT_VALUE_CHANGED, this);

    lv_obj_t* c2 = MakePanel(list, 12, 82, 216, 64, C_PANEL, C_BORDER, 12);
    MakeLabel(c2, "Jadwal Jam Malam", 12, 10, 144, 18, FONT_12, C_TEXT);
    MakeLabel(c2, "Aktif otomatis sesuai jam tidur", 12, 30, 144, 20, FONT_10, C_MUTED);
    lv_obj_t* sw2 = lv_switch_create(c2);
    StyleThemeSwitch(sw2);
    lv_obj_set_size(sw2, 46, 24);
    lv_obj_set_pos(sw2, 160, 20);
    if (dnd_sched) lv_obj_add_state(sw2, LV_STATE_CHECKED);
    lv_obj_add_event_cb(sw2, [](lv_event_t* e) {
        auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(e));
        auto* t = (lv_obj_t*)lv_event_get_target(e);
        bool on = lv_obj_has_state(t, LV_STATE_CHECKED);
        Settings("nova", true).SetInt("dnd_sched", on ? 1 : 0);
        if (self) {
            if (self->callbacks_.on_led_config_changed) self->callbacks_.on_led_config_changed();
            if (self->callbacks_.trigger_click) self->callbacks_.trigger_click();
        }
    }, LV_EVENT_VALUE_CHANGED, this);

    lv_obj_t* c3 = MakePanel(list, 12, 154, 216, 86, C_PANEL, C_BORDER, 12);
    MakeLabel(c3, "Rentang Jam Malam", 12, 8, 192, 16, FONT_12, C_CYAN);
    char s_buf[24], e_buf[24];
    snprintf(s_buf, sizeof(s_buf), "Mulai: %02d:00", dnd_start % 24);
    snprintf(e_buf, sizeof(e_buf), "Selesai: %02d:00", dnd_end % 24);
    MakeButton(c3, s_buf, 12, 32, 92, 38, C_PANEL_2, C_BORDER, C_TEXT, FONT_10,
               [](lv_event_t* e) {
                   if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
                   auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(e));
                   int h = (Settings("nova", false).GetInt("dnd_start", 22) + 1) % 24;
                   Settings("nova", true).SetInt("dnd_start", h);
                   if (self) {
                       if (self->callbacks_.on_led_config_changed) self->callbacks_.on_led_config_changed();
                       self->BuildCurrentPage();
                   }
               }, this);
    MakeButton(c3, e_buf, 112, 32, 92, 38, C_PANEL_2, C_BORDER, C_TEXT, FONT_10,
               [](lv_event_t* e) {
                   if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
                   auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(e));
                   int h = (Settings("nova", false).GetInt("dnd_end", 6) + 1) % 24;
                   Settings("nova", true).SetInt("dnd_end", h);
                   if (self) {
                       if (self->callbacks_.on_led_config_changed) self->callbacks_.on_led_config_changed();
                       self->BuildCurrentPage();
                   }
               }, this);

    MakeBottomNav(root, PAGE_SETTINGS);
}

void NovaDisplay::BuildLedControl() {
    lv_obj_t* root = NewRoot();
    MakeHeader(root, "LED RGB");

    Settings prefs("nova", false);
    bool led_en = prefs.GetInt("led_en", 1) != 0;
    int led_bri = prefs.GetInt("led_bri", 75);
    int led_col = prefs.GetInt("led_color", 0);
    bool led_chg = prefs.GetInt("led_chg", 1) != 0;
    bool led_notif = prefs.GetInt("led_notif", 1) != 0;
    bool led_stdby = prefs.GetInt("led_stdby", 0) != 0;

    lv_obj_t* list = lv_obj_create(root);
    lv_obj_set_pos(list, (width_ > 240 ? (width_ - 240) / 2 : 0), 36);
    lv_obj_set_size(list, 240, height_ - 67);
    lv_obj_set_style_bg_opa(list, LV_OPA_TRANSP, LV_PART_MAIN);
    lv_obj_set_style_border_width(list, 0, LV_PART_MAIN);
    lv_obj_set_style_pad_all(list, 0, LV_PART_MAIN);
    lv_obj_set_style_pad_bottom(list, 24, LV_PART_MAIN);
    lv_obj_set_scrollbar_mode(list, LV_SCROLLBAR_MODE_AUTO);
    lv_obj_set_scroll_dir(list, LV_DIR_VER);

    auto make_toggle = [&](int y, const char* title, const char* key, bool val) {
        lv_obj_t* c = MakePanel(list, 12, y, 216, 46, C_PANEL, C_BORDER, 10);
        MakeLabel(c, title, 12, 13, 142, 18, FONT_12, C_TEXT);
        lv_obj_t* sw = lv_switch_create(c);
        StyleThemeSwitch(sw);
        lv_obj_set_size(sw, 44, 22);
        lv_obj_set_pos(sw, 162, 12);
        if (val) lv_obj_add_state(sw, LV_STATE_CHECKED);
        lv_obj_set_user_data(sw, (void*)(intptr_t)key);
        lv_obj_add_event_cb(sw, [](lv_event_t* e) {
            auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(e));
            auto* t = (lv_obj_t*)lv_event_get_target(e);
            const char* k = (const char*)lv_obj_get_user_data(t);
            if (!k) return;
            bool on = lv_obj_has_state(t, LV_STATE_CHECKED);
            Settings("nova", true).SetInt(k, on ? 1 : 0);
            if (self) {
                if (self->callbacks_.on_led_config_changed) self->callbacks_.on_led_config_changed();
                if (self->callbacks_.trigger_click) self->callbacks_.trigger_click();
            }
        }, LV_EVENT_VALUE_CHANGED, this);
    };

    make_toggle(6, "Aktifkan LED RGB", "led_en", led_en);

    lv_obj_t* bcard = MakePanel(list, 12, 58, 216, 66, C_PANEL, C_BORDER, 10);
    MakeLabel(bcard, "Kecerahan LED", 12, 8, 192, 16, FONT_12, C_CYAN);
    static const int kLevels[] = {25, 50, 75, 100};
    for (int i = 0; i < 4; ++i) {
        char lbl[8];
        snprintf(lbl, sizeof(lbl), "%d%%", kLevels[i]);
        bool sel = (led_bri == kLevels[i]);
        lv_obj_t* b = MakeButton(bcard, lbl, 10 + i * 50, 29, 46, 28,
                                 sel ? C_CYAN : C_PANEL_2, sel ? C_CYAN : C_BORDER,
                                 sel ? C_BG : C_TEXT, FONT_10,
                                 [](lv_event_t* e) {
                                     if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
                                     auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(e));
                                     auto* t = (lv_obj_t*)lv_event_get_target(e);
                                     int v = (int)(intptr_t)lv_obj_get_user_data(t);
                                     Settings("nova", true).SetInt("led_bri", v);
                                     if (self) {
                                         if (self->callbacks_.on_led_config_changed) self->callbacks_.on_led_config_changed();
                                         if (self->callbacks_.trigger_click) self->callbacks_.trigger_click();
                                         self->BuildCurrentPage();
                                     }
                                 }, this);
        lv_obj_set_user_data(b, (void*)(intptr_t)kLevels[i]);
    }

    lv_obj_t* col_card = MakePanel(list, 12, 130, 216, 68, C_PANEL, C_BORDER, 10);
    MakeLabel(col_card, "Warna LED (Standby / Notif)", 12, 8, 192, 16, FONT_12, C_CYAN);
    static const uint32_t kLedHex[] = {0x00E5FF, 0x0078FF, 0x22C55E, 0xEF4444, 0xA855F7, 0xF59E0B};
    for (int i = 0; i < 6; ++i) {
        bool sel = (led_col == i);
        lv_obj_t* sw = lv_btn_create(col_card);
        lv_obj_set_pos(sw, 11 + i * 33, 30);
        lv_obj_set_size(sw, 28, 28);
        lv_obj_set_style_radius(sw, 14, LV_PART_MAIN);
        lv_obj_set_style_bg_color(sw, lv_color_hex(kLedHex[i]), LV_PART_MAIN);
        lv_obj_set_style_bg_opa(sw, LV_OPA_COVER, LV_PART_MAIN);
        lv_obj_set_style_border_color(sw, sel ? C_TEXT : C_BORDER, LV_PART_MAIN);
        lv_obj_set_style_border_width(sw, sel ? 3 : 1, LV_PART_MAIN);
        lv_obj_set_user_data(sw, (void*)(intptr_t)i);
        lv_obj_add_event_cb(sw, [](lv_event_t* e) {
            if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
            auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(e));
            auto* t = (lv_obj_t*)lv_event_get_target(e);
            int idx = (int)(intptr_t)lv_obj_get_user_data(t);
            Settings s("nova", true);
            s.SetInt("led_color", idx);
            s.SetInt("led_stdby", 1);
            if (self) {
                if (self->callbacks_.on_led_config_changed) self->callbacks_.on_led_config_changed();
                if (self->callbacks_.trigger_click) self->callbacks_.trigger_click();
                self->BuildCurrentPage();
            }
        }, LV_EVENT_CLICKED, this);
    }

    make_toggle(204, "LED Saat Charging", "led_chg", led_chg);
    make_toggle(256, "LED Saat Notifikasi", "led_notif", led_notif);
    make_toggle(308, "LED Saat Standby", "led_stdby", led_stdby);

    MakeButton(list, "KEMBALIKAN DEFAULT", 12, 362, 216, 36, C_PANEL_2, C_BORDER, C_TEXT,
               FONT_12,
               [](lv_event_t* e) {
                   if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
                   auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(e));
                   Settings s("nova", true);
                   s.SetInt("led_en", 1);
                   s.SetInt("led_bri", 75);
                   s.SetInt("led_color", 0);
                   s.SetInt("led_chg", 1);
                   s.SetInt("led_notif", 1);
                   s.SetInt("led_stdby", 0);
                   if (self) {
                       if (self->callbacks_.on_led_config_changed) self->callbacks_.on_led_config_changed();
                       if (self->callbacks_.trigger_click) self->callbacks_.trigger_click();
                       self->BuildCurrentPage();
                   }
               }, this);

    MakeBottomNav(root, PAGE_SETTINGS);
}

void NovaDisplay::BuildDisplay() {
    lv_obj_t* root = NewRoot();
    MakeHeader(root, "Tampilan");

    const auto* cur_bg = GetCurrentSyncedBg();
    const auto* cur_tc = GetCurrentSyncedTextColor();
    int cur_weight = GetCurrentTextWeight();
    int cur_contrast = GetCurrentContrast();
    int cur_sharpness = GetCurrentSharpness();

    auto on_weight_click = [](lv_event_t* e) {
        if (lv_event_get_code(e) != LV_EVENT_CLICKED)
            return;
        auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(e));
        if (!self)
            return;
        lv_obj_t* target = (lv_obj_t*)lv_event_get_target(e);
        lv_obj_t* p_list = lv_obj_get_parent(target);
        if (p_list)
            self->display_scroll_y_ = lv_obj_get_scroll_y(p_list);
        int w = (int)(intptr_t)lv_obj_get_user_data(target);
        self->ApplyTextWeight(w, true);
        if (self->callbacks_.trigger_click)
            self->callbacks_.trigger_click();
    };

    auto on_contrast_click = [](lv_event_t* e) {
        if (lv_event_get_code(e) != LV_EVENT_CLICKED)
            return;
        auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(e));
        if (!self)
            return;
        lv_obj_t* target = (lv_obj_t*)lv_event_get_target(e);
        lv_obj_t* p_list = lv_obj_get_parent(target);
        if (p_list)
            self->display_scroll_y_ = lv_obj_get_scroll_y(p_list);
        int c = (int)(intptr_t)lv_obj_get_user_data(target);
        self->ApplyContrast(c, true);
        if (self->callbacks_.trigger_click)
            self->callbacks_.trigger_click();
    };

    auto on_sharpness_click = [](lv_event_t* e) {
        if (lv_event_get_code(e) != LV_EVENT_CLICKED)
            return;
        auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(e));
        if (!self)
            return;
        lv_obj_t* target = (lv_obj_t*)lv_event_get_target(e);
        lv_obj_t* p_list = lv_obj_get_parent(target);
        if (p_list)
            self->display_scroll_y_ = lv_obj_get_scroll_y(p_list);
        int s = (int)(intptr_t)lv_obj_get_user_data(target);
        self->ApplySharpness(s, true);
        if (self->callbacks_.trigger_click)
            self->callbacks_.trigger_click();
    };

    auto on_icon_mode_click = [](lv_event_t* e) {
        if (lv_event_get_code(e) != LV_EVENT_CLICKED)
            return;
        auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(e));
        if (!self)
            return;
        lv_obj_t* target = (lv_obj_t*)lv_event_get_target(e);
        lv_obj_t* p_list = lv_obj_get_parent(target);
        if (p_list)
            self->display_scroll_y_ = lv_obj_get_scroll_y(p_list);
        int m = (int)(intptr_t)lv_obj_get_user_data(target);
        self->SetIconColorMode((uint8_t)m);
        if (self->callbacks_.trigger_click)
            self->callbacks_.trigger_click();
        self->BuildDisplay();
    };

    bool theme_locked = (ui_theme_mode_ != UI_THEME_CUSTOM);

    auto on_theme_mode_click = [](lv_event_t* e) {
        if (lv_event_get_code(e) != LV_EVENT_CLICKED)
            return;
        auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(e));
        if (!self)
            return;
        lv_obj_t* target = (lv_obj_t*)lv_event_get_target(e);
        lv_obj_t* p_list = lv_obj_get_parent(target);
        if (p_list)
            self->display_scroll_y_ = lv_obj_get_scroll_y(p_list);
        int m = (int)(intptr_t)lv_obj_get_user_data(target);
        if (self->callbacks_.trigger_click)
            self->callbacks_.trigger_click();
        self->ApplyUiThemeMode((uint8_t)m, true);
    };

    auto lock_cust_tree = [](lv_obj_t* container, uint32_t start_idx, uint32_t end_idx) {
        auto lock_node = [](auto&& self_fn, lv_obj_t* node) -> void {
            if (!node)
                return;
            lv_obj_clear_flag(node, (lv_obj_flag_t)(LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE));
            lv_obj_add_state(node, LV_STATE_DISABLED);
            uint32_t cnt = lv_obj_get_child_cnt(node);
            for (uint32_t i = 0; i < cnt; ++i) {
                self_fn(self_fn, lv_obj_get_child(node, i));
            }
        };
        for (uint32_t i = start_idx; i < end_idx; ++i) {
            lv_obj_t* ch = lv_obj_get_child(container, i);
            if (!ch)
                continue;
            lv_obj_set_style_opa(ch, LV_OPA_40, LV_PART_MAIN);
            lock_node(lock_node, ch);
        }
    };

    auto make_level_button = [&](lv_obj_t* p, const char* label, int x, int y, int w, int h,
                                 bool active, lv_event_cb_t cb, int val) {
        lv_color_t fill = active ? C_CYAN : C_PANEL;
        lv_color_t border = active ? ((ui_theme_mode_ == UI_THEME_NEOBRUTALISM) ? C_BORDER : C_CYAN) : C_BORDER;
        bool white_active_txt = (ui_theme_mode_ == UI_THEME_NEOBRUTALISM ||
                                 ui_theme_mode_ == UI_THEME_CLEAN_LIGHT ||
                                 ui_theme_mode_ == UI_THEME_CYBERPUNK);
        lv_color_t txt_col = active ? (white_active_txt ? lv_color_white() : C_BG) : C_TEXT;
        lv_obj_t* btn = MakeButton(p, label, x, y, w, h, fill, border, txt_col, FONT_10, cb, this);
        lv_obj_set_user_data(btn, (void*)(intptr_t)val);
        lv_obj_clear_flag(btn, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
        lv_obj_add_flag(btn, LV_OBJ_FLAG_SCROLL_CHAIN);
        if (active) {
            lv_obj_set_style_border_width(btn, 2, LV_PART_MAIN);
        }
        return btn;
    };

    int box_r_land = (ui_theme_mode_ == UI_THEME_NEOBRUTALISM || ui_theme_mode_ == UI_THEME_TERMINAL) ? 0
                     : IsEpaperTheme(ui_theme_mode_)                                                  ? 2
                     : (ui_theme_mode_ == UI_THEME_CYBERPUNK)                                          ? 3
                     : (ui_theme_mode_ == UI_THEME_CLEAN_LIGHT || ui_theme_mode_ == UI_THEME_COFFEE)   ? 10
                                                                                                       : 6;
    int box_r_port = (ui_theme_mode_ == UI_THEME_NEOBRUTALISM || ui_theme_mode_ == UI_THEME_TERMINAL) ? 0
                     : IsEpaperTheme(ui_theme_mode_)                                                  ? 2
                     : (ui_theme_mode_ == UI_THEME_CYBERPUNK)                                          ? 3
                     : (ui_theme_mode_ == UI_THEME_CLEAN_LIGHT || ui_theme_mode_ == UI_THEME_COFFEE)   ? 10
                                                                                                       : 8;
    int box_bw = (ui_theme_mode_ == UI_THEME_NEOBRUTALISM) ? 2 : 1;

    if (width_ > 240) {
        // === RESPONSIVE LANDSCAPE LAYOUT (320x240) ===
        // Left Column (x=8, w=146): Brightness & Rotation Controls
        lv_obj_t* card = MakePanel(root, 8, 36, 146, 66, C_PANEL, C_BORDER, 8);
        MakeLabel(card, "KECERAHAN", 8, 6, 80, 14, FONT_10, C_MUTED);
        char val[24];
        snprintf(val, sizeof(val), "%u / 255", brightness_);
        brightness_value_label_ =
            MakeLabel(card, val, 76, 6, 60, 14, FONT_10, C_CYAN, LV_TEXT_ALIGN_RIGHT);
        MakeBrightnessSlider(card, 8, 26, 130);

        MakeButton(
            root, "REDUP", 8, 106, 45, 26, C_PANEL, C_BORDER, C_TEXT, FONT_10,
            [](lv_event_t* e) {
                if (lv_event_get_code(e) != LV_EVENT_CLICKED)
                    return;
                auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(e));
                if (self)
                    self->ApplyBrightness(55);
            },
            this);

        MakeButton(
            root, "SEDANG", 58, 106, 45, 26, C_PANEL, C_BORDER, C_TEXT, FONT_10,
            [](lv_event_t* e) {
                if (lv_event_get_code(e) != LV_EVENT_CLICKED)
                    return;
                auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(e));
                if (self)
                    self->ApplyBrightness(145);
            },
            this);

        MakeButton(
            root, "TERANG", 108, 106, 46, 26, C_PANEL, C_BORDER, C_TEXT, FONT_10,
            [](lv_event_t* e) {
                if (lv_event_get_code(e) != LV_EVENT_CLICKED)
                    return;
                auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(e));
                if (self)
                    self->ApplyBrightness(235);
            },
            this);

        MakeButton(
            root, "ROTASI LAYAR 90°", 8, 136, 146, 28, C_PANEL, C_CYAN, C_CYAN, FONT_10,
            [](lv_event_t* e) {
                (void)e;
                Board::GetInstance().RotateDisplay();
            },
            nullptr);

        MakeLabel(root, "IPS Color Engine", 8, 168, 146, 14, FONT_10, C_MUTED);

        // Right Column (x=158, w=158): Vertical Scrollview for theme mode & customizer
        lv_obj_t* right_list = lv_obj_create(root);
        lv_obj_set_pos(right_list, 158, 36);
        lv_obj_set_size(right_list, 158, height_ - 68);
        lv_obj_set_style_bg_opa(right_list, LV_OPA_TRANSP, LV_PART_MAIN);
        lv_obj_set_style_border_width(right_list, 0, LV_PART_MAIN);
        lv_obj_set_style_pad_all(right_list, 0, LV_PART_MAIN);
        lv_obj_set_style_pad_bottom(right_list, 120, LV_PART_MAIN);
        lv_obj_set_scrollbar_mode(right_list, LV_SCROLLBAR_MODE_ACTIVE);
        lv_obj_set_scroll_dir(right_list, LV_DIR_VER);

        // 0. Theme Mode Selector (12 Modes: Kustom + 3 E-Paper + 8 Presets)
        MakeLabel(right_list, "TEMA TAMPILAN (12 MODE)", 2, 2, 148, 14, FONT_10, C_MUTED);
        make_level_button(right_list, "KUSTOM", 2, 18, 72, 22, ui_theme_mode_ == UI_THEME_CUSTOM,
                          on_theme_mode_click, UI_THEME_CUSTOM);
        make_level_button(right_list, "EPAPER 1", 78, 18, 72, 22, ui_theme_mode_ == UI_THEME_EPAPER,
                          on_theme_mode_click, UI_THEME_EPAPER);
        make_level_button(right_list, "EPAPER ORG", 2, 44, 72, 22,
                          ui_theme_mode_ == UI_THEME_EPAPER_ORANGE, on_theme_mode_click,
                          UI_THEME_EPAPER_ORANGE);
        make_level_button(right_list, "EPAPER MT", 78, 44, 72, 22,
                          ui_theme_mode_ == UI_THEME_EPAPER_MATCHA, on_theme_mode_click,
                          UI_THEME_EPAPER_MATCHA);
        make_level_button(right_list, "NEOBRUTAL", 2, 70, 72, 22,
                          ui_theme_mode_ == UI_THEME_NEOBRUTALISM, on_theme_mode_click,
                          UI_THEME_NEOBRUTALISM);
        make_level_button(right_list, "GLASS", 78, 70, 72, 22, ui_theme_mode_ == UI_THEME_GLASS,
                          on_theme_mode_click, UI_THEME_GLASS);
        make_level_button(right_list, "LIGHT", 2, 96, 72, 22,
                          ui_theme_mode_ == UI_THEME_CLEAN_LIGHT, on_theme_mode_click,
                          UI_THEME_CLEAN_LIGHT);
        make_level_button(right_list, "AMOLED", 78, 96, 72, 22,
                          ui_theme_mode_ == UI_THEME_AMOLED, on_theme_mode_click,
                          UI_THEME_AMOLED);
        make_level_button(right_list, "TERMINAL", 2, 122, 72, 22,
                          ui_theme_mode_ == UI_THEME_TERMINAL, on_theme_mode_click,
                          UI_THEME_TERMINAL);
        make_level_button(right_list, "NORD", 78, 122, 72, 22,
                          ui_theme_mode_ == UI_THEME_NORD, on_theme_mode_click,
                          UI_THEME_NORD);
        make_level_button(right_list, "CYBER", 2, 148, 72, 22,
                          ui_theme_mode_ == UI_THEME_CYBERPUNK, on_theme_mode_click,
                          UI_THEME_CYBERPUNK);
        make_level_button(right_list, "COFFEE", 78, 148, 72, 22,
                          ui_theme_mode_ == UI_THEME_COFFEE, on_theme_mode_click,
                          UI_THEME_COFFEE);
        MakeLabel(right_list,
                  theme_locked ? "Kustomisasi terkunci" : "Mode kustom aktif",
                  2, 174, 148, 14, FONT_10, theme_locked ? C_RED : C_MINT);

        constexpr int kLandOff = 192;
        uint32_t land_lock_start = lv_obj_get_child_cnt(right_list);

        // 1. Theme Accent Colors
        MakeLabel(right_list, "TEMA AKSEN (10 WARNA)", 2, 2 + kLandOff, 148, 14, FONT_10, C_MUTED);
        lv_obj_t* pal_box = lv_obj_create(right_list);
        lv_obj_set_pos(pal_box, 2, 16 + kLandOff);
        lv_obj_set_size(pal_box, 148, 28);
        lv_obj_set_flex_flow(pal_box, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(pal_box, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER,
                              LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_bg_color(pal_box, C_PANEL, 0);
        lv_obj_set_style_border_color(pal_box, C_BORDER, 0);
        lv_obj_set_style_border_width(pal_box, box_bw, 0);
        lv_obj_set_style_radius(pal_box, box_r_land, 0);
        lv_obj_set_style_pad_all(pal_box, 2, 0);
        lv_obj_set_style_pad_column(pal_box, 4, 0);
        lv_obj_set_scroll_dir(pal_box, LV_DIR_HOR);
        lv_obj_set_scroll_snap_x(pal_box, LV_SCROLL_SNAP_NONE);
        lv_obj_add_flag(pal_box, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_clear_flag(pal_box, (lv_obj_flag_t)(LV_OBJ_FLAG_SCROLL_CHAIN_HOR | LV_OBJ_FLAG_SCROLL_ON_FOCUS));
        lv_obj_add_flag(pal_box, LV_OBJ_FLAG_SCROLL_CHAIN_VER);
        lv_obj_set_scrollbar_mode(pal_box, LV_SCROLLBAR_MODE_OFF);

        size_t theme_count = 0;
        const auto* themes = GetThemeSyncTable(&theme_count);
        for (size_t i = 0; i < theme_count; ++i) {
            lv_obj_t* dot = lv_btn_create(pal_box);
            lv_obj_set_size(dot, 20, 20);
            lv_obj_set_style_radius(dot, LV_RADIUS_CIRCLE, 0);
            lv_obj_set_style_bg_color(dot, lv_color_hex(themes[i].accent_color), 0);
            lv_obj_set_style_bg_opa(dot, LV_OPA_COVER, 0);
            lv_obj_set_style_shadow_width(dot, 0, 0);
            bool is_active =
                (lv_color_to_int(C_CYAN) == lv_color_to_int(lv_color_hex(themes[i].accent_color)));
            lv_obj_set_style_border_width(dot, is_active ? 2 : 1, 0);
            lv_obj_set_style_border_color(
                dot, is_active ? C_TEXT : lv_color_hex(themes[i].border_color), 0);
            lv_obj_set_style_pad_all(dot, 0, 0);
            lv_obj_clear_flag(dot, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
            lv_obj_add_flag(dot, LV_OBJ_FLAG_SCROLL_CHAIN);
            lv_obj_set_user_data(dot, (void*)(intptr_t)i);
            lv_obj_add_event_cb(
                dot,
                [](lv_event_t* e) {
                    if (lv_event_get_code(e) != LV_EVENT_CLICKED)
                        return;
                    auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(e));
                    if (!self)
                        return;
                    int idx =
                        (int)(intptr_t)lv_obj_get_user_data((lv_obj_t*)lv_event_get_target(e));
                    size_t count = 0;
                    const auto* th_table = GetThemeSyncTable(&count);
                    if (idx >= 0 && idx < (int)count) {
                        lv_obj_t* target_dot = (lv_obj_t*)lv_event_get_target(e);
                        lv_obj_t* p_box = lv_obj_get_parent(target_dot);
                        if (p_box) {
                            self->display_pal_scroll_x_ = lv_obj_get_scroll_x(p_box);
                            lv_obj_t* p_list = lv_obj_get_parent(p_box);
                            if (p_list)
                                self->display_scroll_y_ = lv_obj_get_scroll_y(p_list);
                        }
                        self->ApplyTheme(th_table[idx].theme_name, true);
                        if (self->callbacks_.trigger_click)
                            self->callbacks_.trigger_click();
                    }
                },
                LV_EVENT_CLICKED, this);
        }

        // 2. Background Colors
        MakeLabel(right_list, "WARNA LATAR (25 PILIHAN)", 2, 48 + kLandOff, 148, 14, FONT_10, C_MUTED);
        lv_obj_t* bg_box = lv_obj_create(right_list);
        lv_obj_set_pos(bg_box, 2, 62 + kLandOff);
        lv_obj_set_size(bg_box, 148, 28);
        lv_obj_set_flex_flow(bg_box, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(bg_box, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER,
                              LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_bg_color(bg_box, C_PANEL, 0);
        lv_obj_set_style_border_color(bg_box, C_BORDER, 0);
        lv_obj_set_style_border_width(bg_box, box_bw, 0);
        lv_obj_set_style_radius(bg_box, box_r_land, 0);
        lv_obj_set_style_pad_all(bg_box, 2, 0);
        lv_obj_set_style_pad_column(bg_box, 4, 0);
        lv_obj_set_scroll_dir(bg_box, LV_DIR_HOR);
        lv_obj_set_scroll_snap_x(bg_box, LV_SCROLL_SNAP_NONE);
        lv_obj_add_flag(bg_box, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_clear_flag(bg_box, (lv_obj_flag_t)(LV_OBJ_FLAG_SCROLL_CHAIN_HOR | LV_OBJ_FLAG_SCROLL_ON_FOCUS));
        lv_obj_add_flag(bg_box, LV_OBJ_FLAG_SCROLL_CHAIN_VER);
        lv_obj_set_scrollbar_mode(bg_box, LV_SCROLLBAR_MODE_OFF);

        size_t bg_count = 0;
        const auto* bgs = GetBackgroundTable(&bg_count);
        for (size_t i = 0; i < bg_count; ++i) {
            lv_obj_t* dot = lv_btn_create(bg_box);
            lv_obj_set_size(dot, 20, 20);
            lv_obj_set_style_radius(dot, LV_RADIUS_CIRCLE, 0);
            lv_obj_set_style_bg_color(dot, lv_color_hex(bgs[i].swatch_color), 0);
            lv_obj_set_style_bg_opa(dot, LV_OPA_COVER, 0);
            lv_obj_set_style_shadow_width(dot, 0, 0);
            bool is_active = (cur_bg && std::string(cur_bg->id) == bgs[i].id);
            lv_obj_set_style_border_width(dot, is_active ? 2 : 1, 0);
            lv_obj_set_style_border_color(dot,
                                          is_active ? C_TEXT : C_BORDER, 0);
            lv_obj_set_style_pad_all(dot, 0, 0);
            lv_obj_clear_flag(dot, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
            lv_obj_add_flag(dot, LV_OBJ_FLAG_SCROLL_CHAIN);
            lv_obj_set_user_data(dot, (void*)(intptr_t)i);
            lv_obj_add_event_cb(
                dot,
                [](lv_event_t* e) {
                    if (lv_event_get_code(e) != LV_EVENT_CLICKED)
                        return;
                    auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(e));
                    if (!self)
                        return;
                    int idx =
                        (int)(intptr_t)lv_obj_get_user_data((lv_obj_t*)lv_event_get_target(e));
                    size_t count = 0;
                    const auto* bg_table = GetBackgroundTable(&count);
                    if (idx >= 0 && idx < (int)count) {
                        lv_obj_t* target_dot = (lv_obj_t*)lv_event_get_target(e);
                        lv_obj_t* p_box = lv_obj_get_parent(target_dot);
                        if (p_box) {
                            self->display_bg_scroll_x_ = lv_obj_get_scroll_x(p_box);
                            lv_obj_t* p_list = lv_obj_get_parent(p_box);
                            if (p_list)
                                self->display_scroll_y_ = lv_obj_get_scroll_y(p_list);
                        }
                        self->ApplyBackground(bg_table[idx].id, true);
                        if (self->callbacks_.trigger_click)
                            self->callbacks_.trigger_click();
                    }
                },
                LV_EVENT_CLICKED, this);
        }

        MakeButton(
            right_list, "RGB Latar", 2, 94 + kLandOff, 148, 22, C_PANEL, C_CYAN, C_CYAN, FONT_10,
            [](lv_event_t* e) {
                if (lv_event_get_code(e) != LV_EVENT_CLICKED)
                    return;
                auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(e));
                if (self)
                    self->ShowRgbMixerModal(false);
            },
            this);

        // 3. Text Colors (Full Palette)
        MakeLabel(right_list, "WARNA TEKS (31 PILIHAN)", 2, 120 + kLandOff, 148, 14, FONT_10, C_MUTED);
        lv_obj_t* tc_box = lv_obj_create(right_list);
        lv_obj_set_pos(tc_box, 2, 134 + kLandOff);
        lv_obj_set_size(tc_box, 148, 28);
        lv_obj_set_flex_flow(tc_box, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(tc_box, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER,
                              LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_bg_color(tc_box, C_PANEL, 0);
        lv_obj_set_style_border_color(tc_box, C_BORDER, 0);
        lv_obj_set_style_border_width(tc_box, box_bw, 0);
        lv_obj_set_style_radius(tc_box, box_r_land, 0);
        lv_obj_set_style_pad_all(tc_box, 2, 0);
        lv_obj_set_style_pad_column(tc_box, 4, 0);
        lv_obj_set_scroll_dir(tc_box, LV_DIR_HOR);
        lv_obj_set_scroll_snap_x(tc_box, LV_SCROLL_SNAP_NONE);
        lv_obj_add_flag(tc_box, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_clear_flag(tc_box, (lv_obj_flag_t)(LV_OBJ_FLAG_SCROLL_CHAIN_HOR | LV_OBJ_FLAG_SCROLL_ON_FOCUS));
        lv_obj_add_flag(tc_box, LV_OBJ_FLAG_SCROLL_CHAIN_VER);
        lv_obj_set_scrollbar_mode(tc_box, LV_SCROLLBAR_MODE_OFF);

        size_t tc_count = 0;
        const auto* tcs = GetTextColorTable(&tc_count);
        for (size_t i = 0; i < tc_count; ++i) {
            lv_obj_t* dot = lv_btn_create(tc_box);
            lv_obj_set_size(dot, 20, 20);
            lv_obj_set_style_radius(dot, LV_RADIUS_CIRCLE, 0);
            lv_obj_set_style_bg_color(dot, lv_color_hex(tcs[i].swatch_color), 0);
            lv_obj_set_style_bg_opa(dot, LV_OPA_COVER, 0);
            lv_obj_set_style_shadow_width(dot, 0, 0);
            bool is_active = (cur_tc && std::string(cur_tc->id) == tcs[i].id);
            lv_obj_set_style_border_width(dot, is_active ? 2 : 1, 0);
            lv_obj_set_style_border_color(dot,
                                          is_active ? C_TEXT : C_BORDER, 0);
            lv_obj_set_style_pad_all(dot, 0, 0);
            lv_obj_clear_flag(dot, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
            lv_obj_add_flag(dot, LV_OBJ_FLAG_SCROLL_CHAIN);

            if (strcmp(tcs[i].id, "auto") == 0) {
                lv_obj_t* albl = lv_label_create(dot);
                lv_label_set_text(albl, "A");
                lv_obj_set_style_text_font(albl, FONT_10, 0);
                lv_obj_set_style_text_color(albl, lv_color_black(), 0);
                lv_obj_center(albl);
            }

            lv_obj_set_user_data(dot, (void*)(intptr_t)i);
            lv_obj_add_event_cb(
                dot,
                [](lv_event_t* e) {
                    if (lv_event_get_code(e) != LV_EVENT_CLICKED)
                        return;
                    auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(e));
                    if (!self)
                        return;
                    int idx =
                        (int)(intptr_t)lv_obj_get_user_data((lv_obj_t*)lv_event_get_target(e));
                    size_t count = 0;
                    const auto* tc_table = GetTextColorTable(&count);
                    if (idx >= 0 && idx < (int)count) {
                        lv_obj_t* target_dot = (lv_obj_t*)lv_event_get_target(e);
                        lv_obj_t* p_box = lv_obj_get_parent(target_dot);
                        if (p_box) {
                            self->display_tc_scroll_x_ = lv_obj_get_scroll_x(p_box);
                            lv_obj_t* p_list = lv_obj_get_parent(p_box);
                            if (p_list)
                                self->display_scroll_y_ = lv_obj_get_scroll_y(p_list);
                        }
                        self->ApplyTextColor(tc_table[idx].id, true);
                        if (self->callbacks_.trigger_click)
                            self->callbacks_.trigger_click();
                    }
                },
                LV_EVENT_CLICKED, this);
        }

        MakeButton(
            right_list, "RGB Teks", 2, 166 + kLandOff, 148, 22, C_PANEL, C_CYAN, C_CYAN, FONT_10,
            [](lv_event_t* e) {
                if (lv_event_get_code(e) != LV_EVENT_CLICKED)
                    return;
                auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(e));
                if (self)
                    self->ShowRgbMixerModal(true);
            },
            this);

        // 4. Text Weight (Ketebalan Teks)
        MakeLabel(right_list, "KETEBALAN TEKS", 2, 192 + kLandOff, 148, 14, FONT_10, C_MUTED);
        make_level_button(right_list, "NORM", 2, 206 + kLandOff, 35, 22, cur_weight == 0, on_weight_click, 0);
        make_level_button(right_list, "MDM", 39, 206 + kLandOff, 35, 22, cur_weight == 1, on_weight_click, 1);
        make_level_button(right_list, "BOLD", 76, 206 + kLandOff, 36, 22, cur_weight == 2, on_weight_click, 2);
        make_level_button(right_list, "XTRA", 114, 206 + kLandOff, 36, 22, cur_weight == 3, on_weight_click,
                          3);

        // 5. Contrast (Kontras Tampilan)
        MakeLabel(right_list, "KONTRAS TAMPILAN", 2, 232 + kLandOff, 148, 14, FONT_10, C_MUTED);
        make_level_button(right_list, "LMBT", 2, 246 + kLandOff, 35, 22, cur_contrast == 0, on_contrast_click,
                          0);
        make_level_button(right_list, "NORM", 39, 246 + kLandOff, 35, 22, cur_contrast == 1, on_contrast_click,
                          1);
        make_level_button(right_list, "TNGI", 76, 246 + kLandOff, 36, 22, cur_contrast == 2, on_contrast_click,
                          2);
        make_level_button(right_list, "EKST", 114, 246 + kLandOff, 36, 22, cur_contrast == 3,
                          on_contrast_click, 3);

        // 6. Sharpness (Ketajaman Aksen Tema)
        MakeLabel(right_list, "KETAJAMAN WARNA", 2, 272 + kLandOff, 148, 14, FONT_10, C_MUTED);
        make_level_button(right_list, "HLUS", 2, 286 + kLandOff, 35, 22, cur_sharpness == 0,
                          on_sharpness_click, 0);
        make_level_button(right_list, "STND", 39, 286 + kLandOff, 35, 22, cur_sharpness == 1,
                          on_sharpness_click, 1);
        make_level_button(right_list, "TAJM", 76, 286 + kLandOff, 36, 22, cur_sharpness == 2,
                          on_sharpness_click, 2);
        make_level_button(right_list, "EKST", 114, 286 + kLandOff, 36, 22, cur_sharpness == 3,
                          on_sharpness_click, 3);

        // 7. Icon Color Mode (Warna Ikon Aplikasi)
        MakeLabel(right_list, "WARNA IKON APLIKASI", 2, 312 + kLandOff, 148, 14, FONT_10, C_MUTED);
        make_level_button(right_list, "CMPR", 2, 326 + kLandOff, 46, 22, icon_color_mode_ == ICON_COLOR_MIXED,
                          on_icon_mode_click, ICON_COLOR_MIXED);
        make_level_button(right_list, "ACAK", 51, 326 + kLandOff, 46, 22,
                          icon_color_mode_ == ICON_COLOR_RANDOM, on_icon_mode_click,
                          ICON_COLOR_RANDOM);
        make_level_button(right_list, "TEMA", 100, 326 + kLandOff, 46, 22,
                          icon_color_mode_ == ICON_COLOR_THEME, on_icon_mode_click,
                          ICON_COLOR_THEME);

        // 8. Header Icon Color (Warna Ikon Header Status Bar)
        MakeLabel(right_list, "WARNA IKON HEADER", 2, 352 + kLandOff, 148, 14, FONT_10, C_MUTED);
        lv_obj_t* hdr_box = lv_obj_create(right_list);
        lv_obj_set_pos(hdr_box, 2, 366 + kLandOff);
        lv_obj_set_size(hdr_box, 148, 30);
        lv_obj_set_flex_flow(hdr_box, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(hdr_box, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER,
                              LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_bg_color(hdr_box, C_PANEL, 0);
        lv_obj_set_style_border_color(hdr_box, C_BORDER, 0);
        lv_obj_set_style_border_width(hdr_box, box_bw, 0);
        lv_obj_set_style_radius(hdr_box, box_r_land, 0);
        lv_obj_set_style_pad_all(hdr_box, 2, 0);
        lv_obj_set_style_pad_column(hdr_box, 4, 0);
        lv_obj_set_scroll_dir(hdr_box, LV_DIR_HOR);
        lv_obj_set_scroll_snap_x(hdr_box, LV_SCROLL_SNAP_NONE);
        lv_obj_add_flag(hdr_box, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_clear_flag(hdr_box, (lv_obj_flag_t)(LV_OBJ_FLAG_SCROLL_CHAIN_HOR | LV_OBJ_FLAG_SCROLL_ON_FOCUS));
        lv_obj_add_flag(hdr_box, LV_OBJ_FLAG_SCROLL_CHAIN_VER);
        lv_obj_set_scrollbar_mode(hdr_box, LV_SCROLLBAR_MODE_OFF);

        static const uint32_t kHdrColors[] = {0xFFFFFF, 0x38BDF8, 0x22C55E, 0x06B6D4, 0xFFE600,
                                              0xF97316, 0xEF4444, 0xA855F7, 0xEC4899, 0x94A3B8};
        for (size_t i = 0; i < sizeof(kHdrColors) / sizeof(kHdrColors[0]); ++i) {
            lv_obj_t* dot = lv_btn_create(hdr_box);
            lv_obj_set_size(dot, 20, 20);
            lv_obj_set_style_radius(dot, LV_RADIUS_CIRCLE, 0);
            lv_obj_set_style_bg_color(dot, lv_color_hex(kHdrColors[i]), 0);
            lv_obj_set_style_bg_opa(dot, LV_OPA_COVER, 0);
            lv_obj_set_style_shadow_width(dot, 0, 0);
            bool is_active = (header_icon_color_ == kHdrColors[i]);
            lv_obj_set_style_border_width(dot, is_active ? 2 : 1, 0);
            lv_obj_set_style_border_color(dot,
                                          is_active ? lv_color_white() : lv_color_hex(0x475569), 0);
            lv_obj_set_style_pad_all(dot, 0, 0);
            lv_obj_clear_flag(dot, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
            lv_obj_add_flag(dot, LV_OBJ_FLAG_SCROLL_CHAIN);

            lv_obj_set_user_data(dot, (void*)(uintptr_t)kHdrColors[i]);
            lv_obj_add_event_cb(
                dot,
                [](lv_event_t* e) {
                    if (lv_event_get_code(e) != LV_EVENT_CLICKED)
                        return;
                    auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(e));
                    if (!self)
                        return;
                    uint32_t clr = (uint32_t)(uintptr_t)lv_obj_get_user_data(
                        (lv_obj_t*)lv_event_get_target(e));
                    self->ApplyHeaderIconColor(clr, true);
                    if (self->callbacks_.trigger_click)
                        self->callbacks_.trigger_click();

                    // Update active border without page rebuild
                    lv_obj_t* p_box = lv_obj_get_parent((lv_obj_t*)lv_event_get_target(e));
                    if (p_box) {
                        uint32_t c_cnt = lv_obj_get_child_cnt(p_box);
                        for (uint32_t ci = 0; ci < c_cnt; ++ci) {
                            lv_obj_t* ch = lv_obj_get_child(p_box, ci);
                            uint32_t c_clr = (uint32_t)(uintptr_t)lv_obj_get_user_data(ch);
                            bool act = (c_clr == clr);
                            lv_obj_set_style_border_width(ch, act ? 2 : 1, 0);
                            lv_obj_set_style_border_color(
                                ch, act ? lv_color_white() : lv_color_hex(0x475569), 0);
                        }
                    }
                },
                LV_EVENT_CLICKED, this);
        }

        MakeButton(
            right_list, "Palet Ikon Header", 2, 402 + kLandOff, 148, 22, C_PANEL, C_CYAN, C_CYAN, FONT_10,
            [](lv_event_t* e) {
                if (lv_event_get_code(e) != LV_EVENT_CLICKED)
                    return;
                auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(e));
                if (self)
                    self->ShowHeaderColorModal();
            },
            this);

        if (theme_locked) {
            lock_cust_tree(right_list, land_lock_start, lv_obj_get_child_cnt(right_list));
        }

        lv_obj_add_event_cb(
            right_list,
            [](lv_event_t* e) {
                auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(e));
                if (self)
                    self->display_scroll_y_ =
                        lv_obj_get_scroll_y((lv_obj_t*)lv_event_get_target(e));
            },
            LV_EVENT_SCROLL, this);
        lv_obj_add_event_cb(
            pal_box,
            [](lv_event_t* e) {
                auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(e));
                if (self)
                    self->display_pal_scroll_x_ =
                        lv_obj_get_scroll_x((lv_obj_t*)lv_event_get_target(e));
            },
            LV_EVENT_SCROLL, this);
        lv_obj_add_event_cb(
            bg_box,
            [](lv_event_t* e) {
                auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(e));
                if (self)
                    self->display_bg_scroll_x_ =
                        lv_obj_get_scroll_x((lv_obj_t*)lv_event_get_target(e));
            },
            LV_EVENT_SCROLL, this);
        lv_obj_add_event_cb(
            tc_box,
            [](lv_event_t* e) {
                auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(e));
                if (self)
                    self->display_tc_scroll_x_ =
                        lv_obj_get_scroll_x((lv_obj_t*)lv_event_get_target(e));
            },
            LV_EVENT_SCROLL, this);
        lv_obj_add_event_cb(
            hdr_box,
            [](lv_event_t* e) {
                auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(e));
                if (self)
                    self->display_hdr_scroll_x_ =
                        lv_obj_get_scroll_x((lv_obj_t*)lv_event_get_target(e));
            },
            LV_EVENT_SCROLL, this);

        lv_obj_update_layout(root);
        if (display_scroll_y_ > 0)
            lv_obj_scroll_to_y(right_list, display_scroll_y_, LV_ANIM_OFF);
        if (display_pal_scroll_x_ > 0)
            lv_obj_scroll_to_x(pal_box, display_pal_scroll_x_, LV_ANIM_OFF);
        if (display_bg_scroll_x_ > 0)
            lv_obj_scroll_to_x(bg_box, display_bg_scroll_x_, LV_ANIM_OFF);
        if (display_tc_scroll_x_ > 0)
            lv_obj_scroll_to_x(tc_box, display_tc_scroll_x_, LV_ANIM_OFF);
        if (display_hdr_scroll_x_ > 0)
            lv_obj_scroll_to_x(hdr_box, display_hdr_scroll_x_, LV_ANIM_OFF);

    } else {
        // === PORTRAIT LAYOUT (240x320) WITH SMOOTH SCROLLING ===
        lv_obj_t* list = lv_obj_create(root);
        lv_obj_set_pos(list, 0, 36);
        lv_obj_set_size(list, 240, height_ - 67);
        lv_obj_set_style_bg_opa(list, LV_OPA_TRANSP, LV_PART_MAIN);
        lv_obj_set_style_border_width(list, 0, LV_PART_MAIN);
        lv_obj_set_style_pad_all(list, 0, LV_PART_MAIN);
        lv_obj_set_style_pad_bottom(list, 300, LV_PART_MAIN);
        lv_obj_set_scrollbar_mode(list, LV_SCROLLBAR_MODE_ACTIVE);
        lv_obj_set_scroll_dir(list, LV_DIR_VER);

        MakeLabel(list, "Kecerahan layar", 14, 6, 212, 20, FONT_14, C_TEXT);
        MakeLabel(list, "Atur intensitas backlight perangkat.", 14, 26, 212, 14, FONT_10, C_MUTED);

        lv_obj_t* card = MakePanel(list, 12, 46, 216, 66, C_PANEL, C_BORDER, 10);
        char val[24];
        snprintf(val, sizeof(val), "%u / 255", brightness_);
        brightness_value_label_ =
            MakeLabel(card, val, 12, 6, 190, 16, FONT_12, C_CYAN, LV_TEXT_ALIGN_RIGHT);
        MakeBrightnessSlider(card, 12, 28, 190);

        MakeLabel(list, "PILIHAN KECERAHAN", 14, 118, 212, 14, FONT_10, C_MUTED);

        MakeButton(
            list, "REDUP", 12, 134, 64, 30, C_PANEL, C_BORDER, C_TEXT, FONT_10,
            [](lv_event_t* e) {
                if (lv_event_get_code(e) != LV_EVENT_CLICKED)
                    return;
                auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(e));
                if (self)
                    self->ApplyBrightness(55);
            },
            this);

        MakeButton(
            list, "SEDANG", 88, 134, 64, 30, C_PANEL, C_BORDER, C_TEXT, FONT_10,
            [](lv_event_t* e) {
                if (lv_event_get_code(e) != LV_EVENT_CLICKED)
                    return;
                auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(e));
                if (self)
                    self->ApplyBrightness(145);
            },
            this);

        MakeButton(
            list, "TERANG", 164, 134, 64, 30, C_PANEL, C_BORDER, C_TEXT, FONT_10,
            [](lv_event_t* e) {
                if (lv_event_get_code(e) != LV_EVENT_CLICKED)
                    return;
                auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(e));
                if (self)
                    self->ApplyBrightness(235);
            },
            this);

        // Section 0: Theme Mode Selector (right below Brightness — 12 Modes)
        MakeLabel(list, "TEMA TAMPILAN (12 MODE)", 14, 172, 212, 14, FONT_10, C_MUTED);
        make_level_button(list, "KUSTOM", 12, 188, 104, 26, ui_theme_mode_ == UI_THEME_CUSTOM,
                          on_theme_mode_click, UI_THEME_CUSTOM);
        make_level_button(list, "EPAPER KORAN", 124, 188, 104, 26, ui_theme_mode_ == UI_THEME_EPAPER,
                          on_theme_mode_click, UI_THEME_EPAPER);
        make_level_button(list, "EPAPER ORANGE", 12, 219, 104, 26,
                          ui_theme_mode_ == UI_THEME_EPAPER_ORANGE, on_theme_mode_click,
                          UI_THEME_EPAPER_ORANGE);
        make_level_button(list, "EPAPER MATCHA", 124, 219, 104, 26,
                          ui_theme_mode_ == UI_THEME_EPAPER_MATCHA, on_theme_mode_click,
                          UI_THEME_EPAPER_MATCHA);
        make_level_button(list, "NEOBRUTAL", 12, 250, 104, 26,
                          ui_theme_mode_ == UI_THEME_NEOBRUTALISM, on_theme_mode_click,
                          UI_THEME_NEOBRUTALISM);
        make_level_button(list, "GLASS", 124, 250, 104, 26,
                          ui_theme_mode_ == UI_THEME_GLASS, on_theme_mode_click,
                          UI_THEME_GLASS);
        make_level_button(list, "CLEAN LIGHT", 12, 281, 104, 26,
                          ui_theme_mode_ == UI_THEME_CLEAN_LIGHT, on_theme_mode_click,
                          UI_THEME_CLEAN_LIGHT);
        make_level_button(list, "AMOLED", 124, 281, 104, 26,
                          ui_theme_mode_ == UI_THEME_AMOLED, on_theme_mode_click,
                          UI_THEME_AMOLED);
        make_level_button(list, "TERMINAL", 12, 312, 104, 26,
                          ui_theme_mode_ == UI_THEME_TERMINAL, on_theme_mode_click,
                          UI_THEME_TERMINAL);
        make_level_button(list, "NORD FROST", 124, 312, 104, 26,
                          ui_theme_mode_ == UI_THEME_NORD, on_theme_mode_click,
                          UI_THEME_NORD);
        make_level_button(list, "CYBERPUNK", 12, 343, 104, 26,
                          ui_theme_mode_ == UI_THEME_CYBERPUNK, on_theme_mode_click,
                          UI_THEME_CYBERPUNK);
        make_level_button(list, "WARM COFFEE", 124, 343, 104, 26,
                          ui_theme_mode_ == UI_THEME_COFFEE, on_theme_mode_click,
                          UI_THEME_COFFEE);
        MakeLabel(list,
                  theme_locked ? "Kustomisasi warna dikunci tema" : "Mode Kustom aktif: bebas atur warna",
                  14, 373, 212, 14, FONT_10, theme_locked ? C_RED : C_MINT);

        constexpr int kPortOff = 223;
        uint32_t port_lock_start = lv_obj_get_child_cnt(list);

        // Section 1: Synchronized Theme Accent Colors (10 Themes)
        MakeLabel(list, "TEMA WARNA SINKRON (AKSEN)", 14, 172 + kPortOff, 212, 14, FONT_10, C_MUTED);

        lv_obj_t* pal_box = lv_obj_create(list);
        lv_obj_set_pos(pal_box, 12, 188 + kPortOff);
        lv_obj_set_size(pal_box, 216, 34);
        lv_obj_set_flex_flow(pal_box, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(pal_box, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER,
                              LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_bg_color(pal_box, C_PANEL, 0);
        lv_obj_set_style_border_color(pal_box, C_BORDER, 0);
        lv_obj_set_style_border_width(pal_box, box_bw, 0);
        lv_obj_set_style_radius(pal_box, box_r_port, 0);
        lv_obj_set_style_pad_all(pal_box, 3, 0);
        lv_obj_set_style_pad_column(pal_box, 6, 0);
        lv_obj_set_scroll_dir(pal_box, LV_DIR_HOR);
        lv_obj_set_scroll_snap_x(pal_box, LV_SCROLL_SNAP_NONE);
        lv_obj_add_flag(pal_box, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_clear_flag(pal_box, (lv_obj_flag_t)(LV_OBJ_FLAG_SCROLL_CHAIN_HOR | LV_OBJ_FLAG_SCROLL_ON_FOCUS));
        lv_obj_add_flag(pal_box, LV_OBJ_FLAG_SCROLL_CHAIN_VER);
        lv_obj_set_scrollbar_mode(pal_box, LV_SCROLLBAR_MODE_OFF);

        size_t theme_count = 0;
        const auto* themes = GetThemeSyncTable(&theme_count);
        for (size_t i = 0; i < theme_count; ++i) {
            lv_obj_t* dot = lv_btn_create(pal_box);
            lv_obj_set_size(dot, 24, 24);
            lv_obj_set_style_radius(dot, LV_RADIUS_CIRCLE, 0);
            lv_obj_set_style_bg_color(dot, lv_color_hex(themes[i].accent_color), 0);
            lv_obj_set_style_bg_opa(dot, LV_OPA_COVER, 0);
            lv_obj_set_style_shadow_width(dot, 0, 0);
            bool is_active =
                (lv_color_to_int(C_CYAN) == lv_color_to_int(lv_color_hex(themes[i].accent_color)));
            lv_obj_set_style_border_width(dot, is_active ? 2 : 1, 0);
            lv_obj_set_style_border_color(
                dot, is_active ? C_TEXT : lv_color_hex(themes[i].border_color), 0);
            lv_obj_set_style_pad_all(dot, 0, 0);
            lv_obj_clear_flag(dot, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
            lv_obj_add_flag(dot, LV_OBJ_FLAG_SCROLL_CHAIN);

            lv_obj_set_user_data(dot, (void*)(intptr_t)i);
            lv_obj_add_event_cb(
                dot,
                [](lv_event_t* e) {
                    if (lv_event_get_code(e) != LV_EVENT_CLICKED)
                        return;
                    auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(e));
                    if (!self)
                        return;
                    int idx =
                        (int)(intptr_t)lv_obj_get_user_data((lv_obj_t*)lv_event_get_target(e));
                    size_t count = 0;
                    const auto* th_table = GetThemeSyncTable(&count);
                    if (idx >= 0 && idx < (int)count) {
                        lv_obj_t* target_dot = (lv_obj_t*)lv_event_get_target(e);
                        lv_obj_t* p_box = lv_obj_get_parent(target_dot);
                        if (p_box) {
                            self->display_pal_scroll_x_ = lv_obj_get_scroll_x(p_box);
                            lv_obj_t* p_list = lv_obj_get_parent(p_box);
                            if (p_list)
                                self->display_scroll_y_ = lv_obj_get_scroll_y(p_list);
                        }
                        self->ApplyTheme(th_table[idx].theme_name, true);
                        if (self->callbacks_.trigger_click)
                            self->callbacks_.trigger_click();
                    }
                },
                LV_EVENT_CLICKED, this);
        }

        // Section 2: Custom Background Colors (25 Choices)
        MakeLabel(list, "WARNA BACKGROUND (25 PILIHAN)", 14, 228 + kPortOff, 212, 14, FONT_10, C_MUTED);

        lv_obj_t* bg_box = lv_obj_create(list);
        lv_obj_set_pos(bg_box, 12, 244 + kPortOff);
        lv_obj_set_size(bg_box, 216, 34);
        lv_obj_set_flex_flow(bg_box, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(bg_box, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER,
                              LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_bg_color(bg_box, C_PANEL, 0);
        lv_obj_set_style_border_color(bg_box, C_BORDER, 0);
        lv_obj_set_style_border_width(bg_box, box_bw, 0);
        lv_obj_set_style_radius(bg_box, box_r_port, 0);
        lv_obj_set_style_pad_all(bg_box, 3, 0);
        lv_obj_set_style_pad_column(bg_box, 6, 0);
        lv_obj_set_scroll_dir(bg_box, LV_DIR_HOR);
        lv_obj_set_scroll_snap_x(bg_box, LV_SCROLL_SNAP_NONE);
        lv_obj_add_flag(bg_box, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_clear_flag(bg_box, (lv_obj_flag_t)(LV_OBJ_FLAG_SCROLL_CHAIN_HOR | LV_OBJ_FLAG_SCROLL_ON_FOCUS));
        lv_obj_add_flag(bg_box, LV_OBJ_FLAG_SCROLL_CHAIN_VER);
        lv_obj_set_scrollbar_mode(bg_box, LV_SCROLLBAR_MODE_OFF);

        size_t bg_count = 0;
        const auto* bgs = GetBackgroundTable(&bg_count);
        for (size_t i = 0; i < bg_count; ++i) {
            lv_obj_t* dot = lv_btn_create(bg_box);
            lv_obj_set_size(dot, 24, 24);
            lv_obj_set_style_radius(dot, LV_RADIUS_CIRCLE, 0);
            lv_obj_set_style_bg_color(dot, lv_color_hex(bgs[i].swatch_color), 0);
            lv_obj_set_style_bg_opa(dot, LV_OPA_COVER, 0);
            lv_obj_set_style_shadow_width(dot, 0, 0);
            bool is_active = (cur_bg && std::string(cur_bg->id) == bgs[i].id);
            lv_obj_set_style_border_width(dot, is_active ? 2 : 1, 0);
            lv_obj_set_style_border_color(dot,
                                          is_active ? C_TEXT : C_BORDER, 0);
            lv_obj_set_style_pad_all(dot, 0, 0);
            lv_obj_clear_flag(dot, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
            lv_obj_add_flag(dot, LV_OBJ_FLAG_SCROLL_CHAIN);

            lv_obj_set_user_data(dot, (void*)(intptr_t)i);
            lv_obj_add_event_cb(
                dot,
                [](lv_event_t* e) {
                    if (lv_event_get_code(e) != LV_EVENT_CLICKED)
                        return;
                    auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(e));
                    if (!self)
                        return;
                    int idx =
                        (int)(intptr_t)lv_obj_get_user_data((lv_obj_t*)lv_event_get_target(e));
                    size_t count = 0;
                    const auto* bg_table = GetBackgroundTable(&count);
                    if (idx >= 0 && idx < (int)count) {
                        lv_obj_t* target_dot = (lv_obj_t*)lv_event_get_target(e);
                        lv_obj_t* p_box = lv_obj_get_parent(target_dot);
                        if (p_box) {
                            self->display_bg_scroll_x_ = lv_obj_get_scroll_x(p_box);
                            lv_obj_t* p_list = lv_obj_get_parent(p_box);
                            if (p_list)
                                self->display_scroll_y_ = lv_obj_get_scroll_y(p_list);
                        }
                        self->ApplyBackground(bg_table[idx].id, true);
                        if (self->callbacks_.trigger_click)
                            self->callbacks_.trigger_click();
                    }
                },
                LV_EVENT_CLICKED, this);
        }

        // Custom RGB Mixer Button for Background
        MakeButton(
            list, "Atur RGB Latar Sendiri", 12, 284 + kPortOff, 216, 28, C_PANEL, C_CYAN, C_CYAN, FONT_10,
            [](lv_event_t* e) {
                if (lv_event_get_code(e) != LV_EVENT_CLICKED)
                    return;
                auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(e));
                if (self)
                    self->ShowRgbMixerModal(false);
            },
            this);

        if (cur_bg) {
            char bg_txt[48];
            snprintf(bg_txt, sizeof(bg_txt), "Latar: %s", cur_bg->display_name);
            MakeLabel(list, bg_txt, 14, 316 + kPortOff, 212, 14, FONT_10, C_CYAN);
        }

        // Section 3: High Contrast Text Colors (Full 31 Choices)
        MakeLabel(list, "WARNA TEKS & KONTRAS (31 PILIHAN)", 14, 334 + kPortOff, 212, 14, FONT_10, C_MUTED);

        lv_obj_t* tc_box = lv_obj_create(list);
        lv_obj_set_pos(tc_box, 12, 350 + kPortOff);
        lv_obj_set_size(tc_box, 216, 34);
        lv_obj_set_flex_flow(tc_box, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(tc_box, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER,
                              LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_bg_color(tc_box, C_PANEL, 0);
        lv_obj_set_style_border_color(tc_box, C_BORDER, 0);
        lv_obj_set_style_border_width(tc_box, box_bw, 0);
        lv_obj_set_style_radius(tc_box, box_r_port, 0);
        lv_obj_set_style_pad_all(tc_box, 3, 0);
        lv_obj_set_style_pad_column(tc_box, 6, 0);
        lv_obj_set_scroll_dir(tc_box, LV_DIR_HOR);
        lv_obj_set_scroll_snap_x(tc_box, LV_SCROLL_SNAP_NONE);
        lv_obj_add_flag(tc_box, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_clear_flag(tc_box, (lv_obj_flag_t)(LV_OBJ_FLAG_SCROLL_CHAIN_HOR | LV_OBJ_FLAG_SCROLL_ON_FOCUS));
        lv_obj_add_flag(tc_box, LV_OBJ_FLAG_SCROLL_CHAIN_VER);
        lv_obj_set_scrollbar_mode(tc_box, LV_SCROLLBAR_MODE_OFF);

        size_t tc_count = 0;
        const auto* tcs = GetTextColorTable(&tc_count);
        for (size_t i = 0; i < tc_count; ++i) {
            lv_obj_t* dot = lv_btn_create(tc_box);
            lv_obj_set_size(dot, 24, 24);
            lv_obj_set_style_radius(dot, LV_RADIUS_CIRCLE, 0);
            lv_obj_set_style_bg_color(dot, lv_color_hex(tcs[i].swatch_color), 0);
            lv_obj_set_style_bg_opa(dot, LV_OPA_COVER, 0);
            lv_obj_set_style_shadow_width(dot, 0, 0);
            bool is_active = (cur_tc && std::string(cur_tc->id) == tcs[i].id);
            lv_obj_set_style_border_width(dot, is_active ? 2 : 1, 0);
            lv_obj_set_style_border_color(dot,
                                          is_active ? C_TEXT : C_BORDER, 0);
            lv_obj_set_style_pad_all(dot, 0, 0);
            lv_obj_clear_flag(dot, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
            lv_obj_add_flag(dot, LV_OBJ_FLAG_SCROLL_CHAIN);

            if (strcmp(tcs[i].id, "auto") == 0) {
                lv_obj_t* albl = lv_label_create(dot);
                lv_label_set_text(albl, "A");
                lv_obj_set_style_text_font(albl, FONT_10, 0);
                lv_obj_set_style_text_color(albl, lv_color_black(), 0);
                lv_obj_center(albl);
            }

            lv_obj_set_user_data(dot, (void*)(intptr_t)i);
            lv_obj_add_event_cb(
                dot,
                [](lv_event_t* e) {
                    if (lv_event_get_code(e) != LV_EVENT_CLICKED)
                        return;
                    auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(e));
                    if (!self)
                        return;
                    int idx =
                        (int)(intptr_t)lv_obj_get_user_data((lv_obj_t*)lv_event_get_target(e));
                    size_t count = 0;
                    const auto* tc_table = GetTextColorTable(&count);
                    if (idx >= 0 && idx < (int)count) {
                        lv_obj_t* target_dot = (lv_obj_t*)lv_event_get_target(e);
                        lv_obj_t* p_box = lv_obj_get_parent(target_dot);
                        if (p_box) {
                            self->display_tc_scroll_x_ = lv_obj_get_scroll_x(p_box);
                            lv_obj_t* p_list = lv_obj_get_parent(p_box);
                            if (p_list)
                                self->display_scroll_y_ = lv_obj_get_scroll_y(p_list);
                        }
                        self->ApplyTextColor(tc_table[idx].id, true);
                        if (self->callbacks_.trigger_click)
                            self->callbacks_.trigger_click();
                    }
                },
                LV_EVENT_CLICKED, this);
        }

        // Custom RGB Button for Text Color
        MakeButton(
            list, "Atur RGB Teks Sendiri", 12, 388 + kPortOff, 216, 28, C_PANEL, C_CYAN, C_CYAN, FONT_10,
            [](lv_event_t* e) {
                if (lv_event_get_code(e) != LV_EVENT_CLICKED)
                    return;
                auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(e));
                if (self)
                    self->ShowRgbMixerModal(true);
            },
            this);

        if (cur_tc) {
            char tc_txt[48];
            snprintf(tc_txt, sizeof(tc_txt), "Teks: %s", cur_tc->display_name);
            MakeLabel(list, tc_txt, 14, 420 + kPortOff, 212, 14, FONT_10, C_CYAN);
        }

        // Section 4: Text Weight (Ketebalan Teks - 4 Level)
        MakeLabel(list, "KETEBALAN TEKS (FONT WEIGHT)", 14, 440 + kPortOff, 212, 14, FONT_10, C_MUTED);
        make_level_button(list, "NORMAL", 12, 456 + kPortOff, 48, 28, cur_weight == 0, on_weight_click, 0);
        make_level_button(list, "SEDANG", 68, 456 + kPortOff, 48, 28, cur_weight == 1, on_weight_click, 1);
        make_level_button(list, "TEBAL", 124, 456 + kPortOff, 48, 28, cur_weight == 2, on_weight_click, 2);
        make_level_button(list, "EKSTRA", 180, 456 + kPortOff, 48, 28, cur_weight == 3, on_weight_click, 3);

        // Section 5: Contrast (Kontras Background & Panel - 4 Level)
        MakeLabel(list, "KONTRAS LATAR & PANEL", 14, 492 + kPortOff, 212, 14, FONT_10, C_MUTED);
        make_level_button(list, "LEMBUT", 12, 508 + kPortOff, 48, 28, cur_contrast == 0, on_contrast_click, 0);
        make_level_button(list, "NORMAL", 68, 508 + kPortOff, 48, 28, cur_contrast == 1, on_contrast_click, 1);
        make_level_button(list, "TINGGI", 124, 508 + kPortOff, 48, 28, cur_contrast == 2, on_contrast_click,
                          2);
        make_level_button(list, "EKSTREM", 180, 508 + kPortOff, 48, 28, cur_contrast == 3, on_contrast_click,
                          3);

        // Section 6: Sharpness (Ketajaman & Saturasi Tema - 4 Level)
        MakeLabel(list, "KETAJAMAN WARNA TEMA", 14, 544 + kPortOff, 212, 14, FONT_10, C_MUTED);
        make_level_button(list, "HALUS", 12, 560 + kPortOff, 48, 28, cur_sharpness == 0, on_sharpness_click,
                          0);
        make_level_button(list, "STANDAR", 68, 560 + kPortOff, 48, 28, cur_sharpness == 1, on_sharpness_click,
                          1);
        make_level_button(list, "TAJAM", 124, 560 + kPortOff, 48, 28, cur_sharpness == 2, on_sharpness_click,
                          2);
        make_level_button(list, "EKSTREM", 180, 560 + kPortOff, 48, 28, cur_sharpness == 3, on_sharpness_click,
                          3);

        // Section 7: Icon Color Mode (Warna Ikon Aplikasi)
        MakeLabel(list, "WARNA IKON APLIKASI", 14, 596 + kPortOff, 212, 14, FONT_10, C_MUTED);
        make_level_button(list, "CAMPURAN", 12, 612 + kPortOff, 68, 28, icon_color_mode_ == ICON_COLOR_MIXED,
                          on_icon_mode_click, ICON_COLOR_MIXED);
        make_level_button(list, "ACAK", 84, 612 + kPortOff, 68, 28, icon_color_mode_ == ICON_COLOR_RANDOM,
                          on_icon_mode_click, ICON_COLOR_RANDOM);
        make_level_button(list, "TEMA", 156, 612 + kPortOff, 68, 28, icon_color_mode_ == ICON_COLOR_THEME,
                          on_icon_mode_click, ICON_COLOR_THEME);

        // Section 8: Header Icon Color (Warna Ikon Header Status Bar)
        MakeLabel(list, "WARNA IKON HEADER (STATUS BAR)", 14, 652 + kPortOff, 212, 14, FONT_10, C_MUTED);

        lv_obj_t* hdr_box = lv_obj_create(list);
        lv_obj_set_pos(hdr_box, 12, 668 + kPortOff);
        lv_obj_set_size(hdr_box, 216, 34);
        lv_obj_set_flex_flow(hdr_box, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(hdr_box, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER,
                              LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_bg_color(hdr_box, C_PANEL, 0);
        lv_obj_set_style_border_color(hdr_box, C_BORDER, 0);
        lv_obj_set_style_border_width(hdr_box, box_bw, 0);
        lv_obj_set_style_radius(hdr_box, box_r_port, 0);
        lv_obj_set_style_pad_all(hdr_box, 3, 0);
        lv_obj_set_style_pad_column(hdr_box, 6, 0);
        lv_obj_set_scroll_dir(hdr_box, LV_DIR_HOR);
        lv_obj_set_scroll_snap_x(hdr_box, LV_SCROLL_SNAP_NONE);
        lv_obj_add_flag(hdr_box, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_clear_flag(hdr_box, (lv_obj_flag_t)(LV_OBJ_FLAG_SCROLL_CHAIN_HOR | LV_OBJ_FLAG_SCROLL_ON_FOCUS));
        lv_obj_add_flag(hdr_box, LV_OBJ_FLAG_SCROLL_CHAIN_VER);
        lv_obj_set_scrollbar_mode(hdr_box, LV_SCROLLBAR_MODE_OFF);

        static const uint32_t kHdrColorsPort[] = {0xFFFFFF, 0x38BDF8, 0x22C55E, 0x06B6D4, 0xFFE600,
                                                  0xF97316, 0xEF4444, 0xA855F7, 0xEC4899, 0x94A3B8};
        for (size_t i = 0; i < sizeof(kHdrColorsPort) / sizeof(kHdrColorsPort[0]); ++i) {
            lv_obj_t* dot = lv_btn_create(hdr_box);
            lv_obj_set_size(dot, 24, 24);
            lv_obj_set_style_radius(dot, LV_RADIUS_CIRCLE, 0);
            lv_obj_set_style_bg_color(dot, lv_color_hex(kHdrColorsPort[i]), 0);
            lv_obj_set_style_bg_opa(dot, LV_OPA_COVER, 0);
            lv_obj_set_style_shadow_width(dot, 0, 0);
            bool is_active = (header_icon_color_ == kHdrColorsPort[i]);
            lv_obj_set_style_border_width(dot, is_active ? 2 : 1, 0);
            lv_obj_set_style_border_color(dot,
                                          is_active ? lv_color_white() : lv_color_hex(0x475569), 0);
            lv_obj_set_style_pad_all(dot, 0, 0);
            lv_obj_clear_flag(dot, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
            lv_obj_add_flag(dot, LV_OBJ_FLAG_SCROLL_CHAIN);

            lv_obj_set_user_data(dot, (void*)(uintptr_t)kHdrColorsPort[i]);
            lv_obj_add_event_cb(
                dot,
                [](lv_event_t* e) {
                    if (lv_event_get_code(e) != LV_EVENT_CLICKED)
                        return;
                    auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(e));
                    if (!self)
                        return;
                    uint32_t clr = (uint32_t)(uintptr_t)lv_obj_get_user_data(
                        (lv_obj_t*)lv_event_get_target(e));
                    self->ApplyHeaderIconColor(clr, true);
                    if (self->callbacks_.trigger_click)
                        self->callbacks_.trigger_click();

                    // Update active border highlight without page rebuild
                    lv_obj_t* p_box = lv_obj_get_parent((lv_obj_t*)lv_event_get_target(e));
                    if (p_box) {
                        uint32_t c_cnt = lv_obj_get_child_cnt(p_box);
                        for (uint32_t ci = 0; ci < c_cnt; ++ci) {
                            lv_obj_t* ch = lv_obj_get_child(p_box, ci);
                            uint32_t c_clr = (uint32_t)(uintptr_t)lv_obj_get_user_data(ch);
                            bool act = (c_clr == clr);
                            lv_obj_set_style_border_width(ch, act ? 2 : 1, 0);
                            lv_obj_set_style_border_color(
                                ch, act ? lv_color_white() : lv_color_hex(0x475569), 0);
                        }
                    }
                },
                LV_EVENT_CLICKED, this);
        }

        // Section 9: Header Color Modal Button (locked when preset) & Screen Rotation Button (always active)
        MakeButton(
            list, "Palet Ikon Header", 12, 708 + kPortOff, 216, 28, C_PANEL, C_CYAN, C_CYAN, FONT_10,
            [](lv_event_t* e) {
                if (lv_event_get_code(e) != LV_EVENT_CLICKED)
                    return;
                auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(e));
                if (self)
                    self->ShowHeaderColorModal();
            },
            this);

        if (theme_locked) {
            lock_cust_tree(list, port_lock_start, lv_obj_get_child_cnt(list));
        }

        MakeButton(
            list, "ROTASI LAYAR 90°", 12, 742 + kPortOff, 216, 32, C_PANEL, C_CYAN, C_CYAN, FONT_10,
            [](lv_event_t* e) {
                (void)e;
                Board::GetInstance().RotateDisplay();
            },
            nullptr);

        lv_obj_add_event_cb(
            list,
            [](lv_event_t* e) {
                auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(e));
                if (self)
                    self->display_scroll_y_ =
                        lv_obj_get_scroll_y((lv_obj_t*)lv_event_get_target(e));
            },
            LV_EVENT_SCROLL, this);
        lv_obj_add_event_cb(
            pal_box,
            [](lv_event_t* e) {
                auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(e));
                if (self)
                    self->display_pal_scroll_x_ =
                        lv_obj_get_scroll_x((lv_obj_t*)lv_event_get_target(e));
            },
            LV_EVENT_SCROLL, this);
        lv_obj_add_event_cb(
            bg_box,
            [](lv_event_t* e) {
                auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(e));
                if (self)
                    self->display_bg_scroll_x_ =
                        lv_obj_get_scroll_x((lv_obj_t*)lv_event_get_target(e));
            },
            LV_EVENT_SCROLL, this);
        lv_obj_add_event_cb(
            tc_box,
            [](lv_event_t* e) {
                auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(e));
                if (self)
                    self->display_tc_scroll_x_ =
                        lv_obj_get_scroll_x((lv_obj_t*)lv_event_get_target(e));
            },
            LV_EVENT_SCROLL, this);
        lv_obj_add_event_cb(
            hdr_box,
            [](lv_event_t* e) {
                auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(e));
                if (self)
                    self->display_hdr_scroll_x_ =
                        lv_obj_get_scroll_x((lv_obj_t*)lv_event_get_target(e));
            },
            LV_EVENT_SCROLL, this);

        lv_obj_update_layout(root);
        if (display_scroll_y_ > 0)
            lv_obj_scroll_to_y(list, display_scroll_y_, LV_ANIM_OFF);
        if (display_pal_scroll_x_ > 0)
            lv_obj_scroll_to_x(pal_box, display_pal_scroll_x_, LV_ANIM_OFF);
        if (display_bg_scroll_x_ > 0)
            lv_obj_scroll_to_x(bg_box, display_bg_scroll_x_, LV_ANIM_OFF);
        if (display_tc_scroll_x_ > 0)
            lv_obj_scroll_to_x(tc_box, display_tc_scroll_x_, LV_ANIM_OFF);
        if (display_hdr_scroll_x_ > 0)
            lv_obj_scroll_to_x(hdr_box, display_hdr_scroll_x_, LV_ANIM_OFF);
    }

    MakeBottomNav(root, PAGE_DISPLAY);
}
