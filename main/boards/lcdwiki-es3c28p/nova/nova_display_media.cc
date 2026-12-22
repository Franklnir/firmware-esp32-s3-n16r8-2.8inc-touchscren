#include "nova_display_internal.h"
#include "faces_bridge.h"

#include <cstdio>

namespace {

int ParseDurationSeconds(const std::string& value) {
    if (value.empty() || value == "LIVE") return 0;
    int h = 0, m = 0, s = 0;
    if (std::sscanf(value.c_str(), "%d:%d:%d", &h, &m, &s) == 3) {
        return h * 3600 + m * 60 + s;
    }
    if (std::sscanf(value.c_str(), "%d:%d", &m, &s) == 2) {
        return m * 60 + s;
    }
    return 0;
}

std::string FormatClockTime(int seconds) {
    if (seconds < 0) seconds = 0;
    char buf[24];
    if (seconds >= 3600) {
        std::snprintf(buf, sizeof(buf), "%d:%02d:%02d", seconds / 3600,
                      (seconds % 3600) / 60, seconds % 60);
    } else {
        std::snprintf(buf, sizeof(buf), "%02d:%02d", seconds / 60, seconds % 60);
    }
    return std::string(buf);
}

bool CloudWifiConnected() {
    esp_netif_ip_info_t ip_info;
    esp_netif_t* sta_netif = esp_netif_get_handle_from_ifkey("WIFI_STA_DEF");
    return sta_netif && esp_netif_get_ip_info(sta_netif, &ip_info) == ESP_OK &&
           ip_info.ip.addr != 0;
}

}  // namespace

void NovaDisplay::BuildCurrentPage() {
    switch (current_page_) {
        case PAGE_SPLASH:
            BuildSplash();
            break;
        case PAGE_HOME:
            BuildHome();
            break;
        case PAGE_APPS:
            BuildApps();
            break;
        case PAGE_QUICK:
            BuildQuick();
            break;
        case PAGE_WIFI:
            BuildWifi();
            break;
        case PAGE_AI:
            BuildAi();
            break;
        case PAGE_SETTINGS:
            BuildSettings();
            break;
        case PAGE_DISPLAY:
            BuildDisplay();
            break;
        case PAGE_AUDIO:
            BuildAudio();
            break;
        case PAGE_FILES:
            BuildFiles();
            break;
        case PAGE_BATTERY:
            BuildBattery();
            break;
        case PAGE_REGION:
            BuildRegion();
            break;
        case PAGE_SYSTEM:
            BuildSystem();
            break;
        case PAGE_PAYMENT_NOTIF:
            BuildPaymentNotif();
            break;
        case PAGE_DND:
            BuildDnd();
            break;
        case PAGE_LED:
            BuildLedControl();
            break;
        case PAGE_CHRONOS:
            BuildChronos();
            break;
        case PAGE_PINLAB:
            BuildPinLab();
            break;
        case PAGE_PLAYLIST:
            BuildRadio();
            break;
        case PAGE_CALCULATOR:
            BuildCalculator();
            break;
        case PAGE_FLAPPY:
            BuildFlappy();
            break;
        case PAGE_RADIO:
            BuildRadio();
            break;
        case PAGE_2048:
            Build2048();
            break;
        case PAGE_SNAKE:
            BuildSnake();
            break;
        case PAGE_BRICK:
            BuildBrick();
            break;
        case PAGE_MINESWEEPER:
            BuildMinesweeper();
            break;
        case PAGE_RACER:
            BuildRacer();
            break;
        case PAGE_PIANO:
            BuildPiano();
            break;
        case PAGE_SKETCH:
            BuildSketch();
            break;
        case PAGE_MONITOR:
            BuildMonitor();
            break;
        case PAGE_NAV:
            BuildNav();
            break;
        case PAGE_BT_MUSIC:
            BuildBtMusic();
            break;
        case PAGE_MUSIC_SOURCE:
            BuildMusicSource();
            break;
        case PAGE_CLOUD_MUSIC:
            BuildCloudMusic();
            break;
        case PAGE_CLOUD_PLAYER:
            BuildCloudPlayer();
            break;
        case PAGE_NOTIF:
            BuildNotif();
            break;
        case PAGE_WEATHER:
            BuildWeather();
            break;
        case PAGE_PHONE:
            BuildPhone();
            break;
        case PAGE_APP_INFO:
            BuildChronosInfo();
            break;
        case PAGE_WATCHFACES:
            BuildChronosFaces();
            break;
        case PAGE_CHESS:
            BuildChess();
            break;
        case PAGE_SIMON:
            BuildSimon();
            break;
    }
}

void NovaDisplay::UpdateLiveLabels() {
    const bool online_audio_active =
        callbacks_.is_online_playing && callbacks_.is_online_playing();

    uint8_t eff_timeout_idx = timeout_idx_;
    if (extreme_power_save_ && eff_timeout_idx > 1) {
        eff_timeout_idx = 1;  // Cap screen timeout to 10s in Extreme Power Save
    }
    uint8_t active_br = extreme_power_save_ ? std::min<uint8_t>(brightness_, 35) : brightness_;

    // Pause automatic AOD/Chronos page switch while radio/cloud audio is actively playing.
    if (!online_audio_active && eff_timeout_idx < 6) {
        static const uint32_t kTimeoutMs[6] = {5000, 10000, 20000, 30000, 45000, 60000};
        lv_display_t* disp = lv_display_get_default();
        uint32_t inactive = disp ? lv_display_get_inactive_time(disp) : 0;
        if (!screen_dimmed_ && inactive >= kTimeoutMs[eff_timeout_idx]) {
            screen_dimmed_ = true;
            aod_prev_page_ = current_page_;
            if (current_page_ != PAGE_CHRONOS) {
                chronos_screen_ = 0;
                NavigateTo(PAGE_CHRONOS);
            }
            ApplyBrightness(extreme_power_save_ ? 12 : 20, false);
        } else if (screen_dimmed_ && inactive < 1000) {
            screen_dimmed_ = false;
            ApplyBrightness(active_br, false);
            if (current_page_ == PAGE_CHRONOS) NavigateTo(aod_prev_page_);
        }
    } else if (screen_dimmed_) {
        ApplyBrightness(active_br, false);
        screen_dimmed_ = false;
    }

    time_t now_sec = time(nullptr);
    struct tm info;
    localtime_r(&now_sec, &info);

    static const char* kDaysId[] = {"Minggu", "Senin", "Selasa", "Rabu", "Kamis", "Jumat", "Sabtu"};
    static const char* kMonthsId[] = {"Jan", "Feb", "Mar", "Apr", "Mei", "Jun",
                                      "Jul", "Agu", "Sep", "Okt", "Nov", "Des"};
    static const char* kDaysEn[] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
    static const char* kMonthsEn[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun",
                                      "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};

    char time_text[24] = "--:--", date_text[48] = "WAKTU BELUM TERSINKRON";
    char time_preview[32] = "--:--:--";
    bool valid_time = (info.tm_year > (2020 - 1900));

    if (valid_time) {
        if (use_24hour_) {
            snprintf(time_text, sizeof(time_text), "%02d:%02d", info.tm_hour, info.tm_min);
            snprintf(time_preview, sizeof(time_preview), "%02d:%02d:%02d", info.tm_hour,
                     info.tm_min, info.tm_sec);
        } else {
            int h = info.tm_hour % 12;
            if (h == 0)
                h = 12;
            snprintf(time_text, sizeof(time_text), "%d:%02d %s", h, info.tm_min,
                     info.tm_hour >= 12 ? "PM" : "AM");
            snprintf(time_preview, sizeof(time_preview), "%d:%02d:%02d %s", h, info.tm_min,
                     info.tm_sec, info.tm_hour >= 12 ? "PM" : "AM");
        }

        if (language_idx_ == 0) {
            snprintf(date_text, sizeof(date_text), "%s, %02d %s %04d", kDaysId[info.tm_wday % 7],
                     info.tm_mday, kMonthsId[info.tm_mon % 12], info.tm_year + 1900);
        } else {
            snprintf(date_text, sizeof(date_text), "%s, %s %02d, %04d", kDaysEn[info.tm_wday % 7],
                     kMonthsEn[info.tm_mon % 12], info.tm_mday, info.tm_year + 1900);
        }
    }

    if (clock_label_)
        lv_label_set_text(clock_label_, time_text);
    if (date_label_)
        lv_label_set_text(date_label_, date_text);

    if (official_watchface_host_) {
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
    if (chronos_hour_lbl_ || chronos_minute_lbl_) {
        int dh = info.tm_hour;
        if (!use_24hour_) {
            dh = dh % 12;
            if (dh == 0) dh = 12;
        }
        if (chronos_hour_lbl_)
            lv_label_set_text_fmt(chronos_hour_lbl_, valid_time ? "%02d" : "--", valid_time ? dh : 0);
        if (chronos_minute_lbl_)
            lv_label_set_text_fmt(chronos_minute_lbl_, valid_time ? "%02d" : "--", valid_time ? info.tm_min : 0);
        if (chronos_ampm_lbl_) {
            lv_label_set_text(chronos_ampm_lbl_, info.tm_hour >= 12 ? "PM" : "AM");
            if (use_24hour_) lv_obj_add_flag(chronos_ampm_lbl_, LV_OBJ_FLAG_HIDDEN);
            else lv_obj_remove_flag(chronos_ampm_lbl_, LV_OBJ_FLAG_HIDDEN);
        }
        if (chronos_day_lbl_) {
            lv_label_set_text(chronos_day_lbl_,
                              valid_time ? (language_idx_ == 0 ? kDaysId[info.tm_wday % 7] : kDaysEn[info.tm_wday % 7])
                                         : "MENUNGGU WAKTU");
        }
        if (chronos_date_lbl_) {
            char short_date[24];
            if (valid_time)
                snprintf(short_date, sizeof(short_date), "%02d\n%s", info.tm_mday,
                         (language_idx_ == 0 ? kMonthsId : kMonthsEn)[info.tm_mon % 12]);
            else
                snprintf(short_date, sizeof(short_date), "--\n---");
            lv_label_set_text(chronos_date_lbl_, short_date);
        }
        UpdateChronosAnalog(info.tm_hour, info.tm_min, info.tm_sec);
    }
    if (region_time_preview_)
        lv_label_set_text(region_time_preview_, time_preview);
    if (region_date_preview_)
        lv_label_set_text(region_date_preview_, date_text);
    if (region_ntp_status_) {
        lv_label_set_text(region_ntp_status_,
                          valid_time ? "NTP: Tersinkron (Akurat)" : "NTP: Menunggu Koneksi Wi-Fi");
        lv_obj_set_style_text_color(region_ntp_status_, valid_time ? C_MINT : C_AMBER,
                                    LV_PART_MAIN);
    }

    if (timer_label_) {
        uint16_t shown = timer_remaining_seconds_;
        if (timer_running_) {
            uint32_t now = esp_timer_get_time() / 1000;
            int32_t delta = (int32_t)(timer_end_at_ - now);
            if (delta <= 0) {
                timer_running_ = false;
                timer_remaining_seconds_ = 0;
                shown = 0;
            } else {
                shown = (uint16_t)((delta + 999) / 1000);
            }
        }
        char timer_txt[16];
        snprintf(timer_txt, sizeof(timer_txt), "%02u:%02u", shown / 60, shown % 60);
        lv_label_set_text(timer_label_, timer_txt);
    }

    esp_netif_ip_info_t ip_info;
    esp_netif_t* sta_netif = esp_netif_get_handle_from_ifkey("WIFI_STA_DEF");
    bool wifi_connected =
        (sta_netif && esp_netif_get_ip_info(sta_netif, &ip_info) == ESP_OK && ip_info.ip.addr != 0);

    lv_color_t icon_clr = lv_color_hex(GetEffectiveHeaderIconColor());

    bool ble_conn = false;
    std::string bname, bmac;
    if (callbacks_.get_ble_status) {
        callbacks_.get_ble_status(ble_conn, bname, bmac);
    }

    static uint32_t status_blink_tick = 0;
    status_blink_tick++;

    if (top_bluetooth_icon_) {
        lv_label_set_text(top_bluetooth_icon_, MATERIAL_SYMBOLS_BLUETOOTH);
        if (ble_conn) {
            lv_obj_set_style_text_color(top_bluetooth_icon_, lv_color_hex(0x22C55E), LV_PART_MAIN);
            lv_obj_set_style_text_opa(top_bluetooth_icon_, LV_OPA_COVER, LV_PART_MAIN);
        } else {
            // Kedap-kedip ketika Bluetooth tidak terhubung (berganti tiap 500ms seperti ikon Wi-Fi)
            lv_obj_set_style_text_color(top_bluetooth_icon_, icon_clr, LV_PART_MAIN);
            lv_obj_set_style_text_opa(top_bluetooth_icon_,
                                      (status_blink_tick % 2 == 0) ? LV_OPA_COVER : LV_OPA_0,
                                      LV_PART_MAIN);
        }
    }

    if (bt_modal_) {
        if (ble_conn != bt_was_connected_) {
            bt_was_connected_ = ble_conn;
            UpdateBluetoothModal(ble_conn);
        }
    }

    if (top_notif_btn_ && top_notif_icon_ && top_notif_label_) {
        int n_cnt = callbacks_.get_ble_notif_count ? callbacks_.get_ble_notif_count() : 0;
        if (n_cnt > 0) {
            char n_buf[16];
            snprintf(n_buf, sizeof(n_buf), "%d", n_cnt);
            lv_label_set_text(top_notif_label_, n_buf);
            lv_obj_set_style_text_color(top_notif_icon_, icon_clr, LV_PART_MAIN);
            lv_obj_set_style_text_color(top_notif_label_, icon_clr, LV_PART_MAIN);
            lv_obj_clear_flag(top_notif_label_, LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_label_set_text(top_notif_label_, "");
            lv_obj_add_flag(top_notif_label_, LV_OBJ_FLAG_HIDDEN);
        }
        lv_obj_clear_flag(top_notif_btn_, LV_OBJ_FLAG_HIDDEN);
    }

    if (top_mute_icon_) {
        lv_label_set_text(top_mute_icon_,
                          muted_ ? MATERIAL_SYMBOLS_VOLUME_OFF : MATERIAL_SYMBOLS_VOLUME_UP);
        lv_obj_set_style_text_color(top_mute_icon_, icon_clr, LV_PART_MAIN);
    }

    if (top_wifi_icon_) {
        if (wifi_connected) {
            wifi_ap_record_t ap_info;
            if (esp_wifi_sta_get_ap_info(&ap_info) == ESP_OK) {
                int8_t rssi = ap_info.rssi;
                if (rssi >= -65) {
                    lv_label_set_text(top_wifi_icon_, MATERIAL_SYMBOLS_WIFI);
                } else if (rssi >= -78) {
                    lv_label_set_text(top_wifi_icon_, MATERIAL_SYMBOLS_WIFI_2_BAR);
                } else {
                    lv_label_set_text(top_wifi_icon_, MATERIAL_SYMBOLS_WIFI_1_BAR);
                }
            } else {
                lv_label_set_text(top_wifi_icon_, MATERIAL_SYMBOLS_WIFI);
            }
        } else {
            lv_label_set_text(top_wifi_icon_, (status_blink_tick % 2 == 0)
                                                  ? MATERIAL_SYMBOLS_REFRESH
                                                  : MATERIAL_SYMBOLS_WIFI_OFF);
        }
        lv_obj_set_style_text_color(top_wifi_icon_, icon_clr, LV_PART_MAIN);
    }

    if (battery_percent_label_ || battery_volt_label_ || top_battery_icon_ || top_battery_label_ || battery_card_icon_ || battery_state_label_) {
        int level = 100, mv = 0, raw = 0;
        bool chg = false;
        if (callbacks_.get_battery)
            callbacks_.get_battery(level, chg, mv, raw);

        lv_color_t bat_clr = IsEpaperTheme(ui_theme_mode_)
                                 ? C_TEXT
                                 : (chg ? C_MINT : (level <= 20 ? lv_color_hex(0xEF4444) : icon_clr));

        if (top_battery_icon_) {
            lv_label_set_text(top_battery_icon_, NovaGetBatterySymbol(level, chg));
            lv_obj_set_style_text_color(top_battery_icon_, bat_clr, LV_PART_MAIN);
            if (bat_style_ == BAT_STYLE_PERCENT_ONLY) {
                lv_obj_add_flag(top_battery_icon_, LV_OBJ_FLAG_HIDDEN);
            } else {
                lv_obj_clear_flag(top_battery_icon_, LV_OBJ_FLAG_HIDDEN);
            }
        }
        if (top_battery_label_) {
            char pct[16];
            snprintf(pct, sizeof(pct), "%d%%", level);
            lv_label_set_text(top_battery_label_, pct);
            lv_obj_set_style_text_color(top_battery_label_, bat_clr, LV_PART_MAIN);
            if (bat_style_ == BAT_STYLE_ICON_ONLY) {
                lv_obj_add_flag(top_battery_label_, LV_OBJ_FLAG_HIDDEN);
            } else {
                lv_obj_clear_flag(top_battery_label_, LV_OBJ_FLAG_HIDDEN);
            }
        }
        if (battery_card_icon_ && lv_obj_is_valid(battery_card_icon_)) {
            lv_label_set_text(battery_card_icon_, NovaGetBatterySymbol(level, chg));
            lv_obj_set_style_text_color(battery_card_icon_, chg ? C_CYAN : (level <= 20 ? C_RED : C_MINT), LV_PART_MAIN);
        }
        if (battery_state_label_ && lv_obj_is_valid(battery_state_label_)) {
            char state_str[48];
            snprintf(state_str, sizeof(state_str), "%s", chg ? "Sedang Mengisi Daya" : "Menggunakan Baterai");
            lv_label_set_text(battery_state_label_, state_str);
            lv_obj_set_style_text_color(battery_state_label_, chg ? C_MINT : C_MUTED, LV_PART_MAIN);
        }
        if (battery_percent_label_) {
            char pct[16];
            snprintf(pct, sizeof(pct), "%d%%", level);
            lv_label_set_text(battery_percent_label_, pct);
        }
        if (battery_volt_label_) {
            char v[48];
            float v_float = mv / 1000.0f;
            snprintf(v, sizeof(v),
                     (width_ > 240) ? "Tegangan: %d mV (%.2fV)" : "Tegangan: %d mV (%.2f V)", mv,
                     v_float);
            lv_label_set_text(battery_volt_label_, v);
        }
        if (battery_raw_label_) {
            char r[48];
            snprintf(r, sizeof(r),
                     (width_ > 240) ? "ADC Mentah: %d" : "Sensor ADC Mentah: %d (Divider 1:1)",
                     raw);
            lv_label_set_text(battery_raw_label_, r);
        }
    }

    if (wifi_status_label_) {
        auto& mgr = WifiManager::GetInstance();
        if (wifi_connected) {
            char ip_str[32] = "";
            esp_ip4addr_ntoa(&ip_info.ip, ip_str, sizeof(ip_str));
            wifi_ap_record_t ap_rec;
            std::string ssid =
                (esp_wifi_sta_get_ap_info(&ap_rec) == ESP_OK) ? (char*)ap_rec.ssid : "Wi-Fi";
            std::string details = ssid + "  |  " + ip_str;
            lv_label_set_text(wifi_status_label_, details.c_str());
            lv_obj_set_style_text_color(wifi_status_label_, C_CYAN, LV_PART_MAIN);
        } else if (mgr.IsInitialized() && mgr.IsConfigMode()) {
            std::string ap_name = mgr.GetApSsid();
            if (ap_name.empty())
                ap_name = "Xiaozhi AP";
            std::string details = ap_name + "  |  192.168.4.1";
            lv_label_set_text(wifi_status_label_, details.c_str());
            lv_obj_set_style_text_color(wifi_status_label_, C_CYAN, LV_PART_MAIN);
        } else {
            lv_label_set_text(wifi_status_label_, "Menghubungkan kembali...");
            lv_obj_set_style_text_color(wifi_status_label_, lv_color_hex(0xF59E0B), LV_PART_MAIN);
        }
    }
}

void NovaDisplay::Update() { UpdateLiveLabels(); }

void NovaDisplay::ShowFileModal(const std::string& filename, size_t size) {
    if (file_modal_) {
        lv_obj_del(file_modal_);
        file_modal_ = nullptr;
    }

    std::string ext = "";
    size_t dot_pos = filename.rfind('.');
    if (dot_pos != std::string::npos) {
        ext = filename.substr(dot_pos);
        for (auto& c : ext)
            c = tolower(c);
    }
    bool is_audio = (ext == ".wav" || ext == ".mp3" || ext == ".pcm" || ext == ".m4a");
    bool is_image = (ext == ".bmp" || ext == ".jpg" || ext == ".jpeg" || ext == ".png");
    bool is_text = (!is_audio && !is_image);

    std::string clean_title = filename;
    if (clean_title.find("music/") == 0) {
        clean_title = clean_title.substr(6);
    } else if (clean_title.find("/sdcard/music/") == 0) {
        clean_title = clean_title.substr(14);
    } else if (clean_title.find("/sdcard/") == 0) {
        clean_title = clean_title.substr(8);
    }

    if (is_audio) {
        ShowAudioPlayerModal(clean_title, filename, false, size);
        return;
    }

    lv_obj_t* root = lv_layer_top();
    file_modal_ = lv_obj_create(root);
    lv_obj_set_size(file_modal_, width_, height_);
    lv_obj_clear_flag(file_modal_, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(file_modal_, C_DARK, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(file_modal_, LV_OPA_80, LV_PART_MAIN);
    lv_obj_set_style_border_width(file_modal_, 0, LV_PART_MAIN);
    lv_obj_set_style_radius(file_modal_, 0, LV_PART_MAIN);

    // === NON-AUDIO (TEXT / IMAGE) FILE MODAL ===
    int card_w = (width_ > 240) ? 280 : 216;
    int card_h = (height_ < 260) ? 222 : 244;
    lv_obj_t* card = MakePanel(file_modal_, 0, 0, card_w, card_h, C_PANEL,
                               is_image ? C_AMBER : C_CYAN, 12);
    lv_obj_align(card, LV_ALIGN_CENTER, 0, 0);

    const char* h_icn_str = is_image ? MATERIAL_SYMBOLS_IMAGE : MATERIAL_SYMBOLS_EDIT_SQUARE;
    lv_color_t h_col = is_image ? C_AMBER : C_CYAN;

    lv_obj_t* h_icon = lv_label_create(card);
    lv_obj_set_style_text_font(h_icon, FONT_ICON, LV_PART_MAIN);
    lv_label_set_text(h_icon, h_icn_str);
    lv_obj_set_style_text_color(h_icon, h_col, LV_PART_MAIN);
    lv_obj_set_pos(h_icon, 10, 8);

    lv_obj_t* h_title = lv_label_create(card);
    lv_label_set_text(h_title, clean_title.c_str());
    lv_obj_set_style_text_font(h_title, FONT_12, LV_PART_MAIN);
    lv_obj_set_style_text_color(h_title, C_TEXT, LV_PART_MAIN);
    lv_obj_set_pos(h_title, 34, 6);
    lv_obj_set_width(h_title, card_w - 44);
    lv_label_set_long_mode(h_title, LV_LABEL_LONG_DOT);

    char sz_str[48];
    if (size >= 1024 * 1024) {
        snprintf(sz_str, sizeof(sz_str), "Ukuran: %.2f MB", (double)size / (1024.0 * 1024.0));
    } else if (size >= 1024) {
        snprintf(sz_str, sizeof(sz_str), "Ukuran: %.1f KB (%u B)", (double)size / 1024.0,
                 (unsigned)size);
    } else {
        snprintf(sz_str, sizeof(sz_str), "Ukuran: %u Bytes", (unsigned)size);
    }
    MakeLabel(card, sz_str, 34, 22, card_w - 44, 14, FONT_10, C_MUTED);

    lv_obj_t* sep = lv_obj_create(card);
    lv_obj_set_pos(sep, 8, 38);
    lv_obj_set_size(sep, card_w - 16, 1);
    lv_obj_set_style_bg_color(sep, C_BORDER, LV_PART_MAIN);
    lv_obj_set_style_border_width(sep, 0, LV_PART_MAIN);

    int box_h = card_h - 78;
    if (is_text) {
        std::string full_text_path =
            (filename.find("/sdcard/") == 0) ? filename : ("/sdcard/" + filename);
        std::string content = "";
        if (callbacks_.read_text_file) {
            content = callbacks_.read_text_file(full_text_path);
        }
        if (content.empty()) {
            content = "(Berkas teks kosong)";
        }

        lv_obj_t* text_box = lv_obj_create(card);
        lv_obj_set_pos(text_box, 8, 44);
        lv_obj_set_size(text_box, card_w - 16, box_h);
        lv_obj_set_style_bg_color(text_box, C_PANEL_2, LV_PART_MAIN);
        lv_obj_set_style_border_color(text_box, C_BORDER, LV_PART_MAIN);
        lv_obj_set_style_border_width(text_box, 1, LV_PART_MAIN);
        lv_obj_set_style_radius(text_box, 8, LV_PART_MAIN);
        lv_obj_set_style_pad_all(text_box, 6, LV_PART_MAIN);
        lv_obj_set_scrollbar_mode(text_box, LV_SCROLLBAR_MODE_AUTO);
        lv_obj_set_scroll_dir(text_box, LV_DIR_VER);

        lv_obj_t* txt_lbl = lv_label_create(text_box);
        lv_label_set_text(txt_lbl, content.c_str());
        lv_obj_set_style_text_font(txt_lbl, FONT_10, LV_PART_MAIN);
        lv_obj_set_style_text_color(txt_lbl, lv_color_hex(0xE4E4E7), LV_PART_MAIN);
        lv_obj_set_width(txt_lbl, card_w - 32);
        lv_label_set_long_mode(txt_lbl, LV_LABEL_LONG_WRAP);
    } else {
        lv_obj_t* info_box = MakePanel(card, 8, 44, card_w - 16, box_h, lv_color_hex(0x111827),
                                       lv_color_hex(0x1F2937), 8);
        MakeIcon(info_box, ICON_FILES, (card_w - 16 - 32) / 2, (box_h < 150) ? 10 : 16, C_AMBER,
                 32);

        MakeLabel(info_box, "Berkas Gambar / Biner", 6, (box_h < 150) ? 46 : 60, card_w - 28, 16,
                  FONT_12, C_AMBER);
        MakeLabel(info_box,
                  "Rekomendasi Format:\nBMP 240x320 24-bit / 16-bit\nAtau RAW RGB565 Image", 10,
                  (box_h < 150) ? 66 : 82, card_w - 36, 42, FONT_10, C_MUTED);
    }

    MakeButton(
        card, "TUTUP", 8, card_h - 32, card_w - 16, 26, C_PANEL_2, C_BORDER, C_TEXT, FONT_10,
        [](lv_event_t* e) {
            if (lv_event_get_code(e) != LV_EVENT_CLICKED)
                return;
            auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(e));
            if (self && self->file_modal_) {
                if (self->callbacks_.trigger_click)
                    self->callbacks_.trigger_click();
                lv_obj_del(self->file_modal_);
                self->file_modal_ = nullptr;
            }
        },
        this);
}

void NovaDisplay::ShowOnlinePlayerModal(const std::string& title, const std::string& video_id,
                                        const std::string& duration) {
    ShowAudioPlayerModal(title, video_id, true, 0, duration);
}

void NovaDisplay::ShowAudioPlayerModal(const std::string& title,
                                       const std::string& source_id_or_path, bool is_online,
                                       size_t file_size, const std::string& duration) {
    if (file_modal_) {
        lv_obj_del(file_modal_);
        file_modal_ = nullptr;
    }
    if (online_modal_) {
        lv_obj_del(online_modal_);
        online_modal_ = nullptr;
    }

    lv_obj_t* root = lv_layer_top();
    lv_obj_t* modal = lv_obj_create(root);
    if (is_online)
        online_modal_ = modal;
    else
        file_modal_ = modal;

    lv_obj_set_size(modal, width_, height_);
    lv_obj_clear_flag(modal, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(modal, C_DARK, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(modal, LV_OPA_80, LV_PART_MAIN);
    lv_obj_set_style_border_width(modal, 0, LV_PART_MAIN);
    lv_obj_set_style_radius(modal, 0, LV_PART_MAIN);

    int card_w = (width_ > 240) ? 280 : 216;
    int card_h = (height_ < 260) ? 222 : 264;
    lv_obj_t* card = MakePanel(modal, 0, 0, card_w, card_h, C_PANEL, C_CYAN, 14);
    lv_obj_align(card, LV_ALIGN_CENTER, 0, 0);

    // Header: Audio Headphones Icon + Badge
    lv_obj_t* h_icon = lv_label_create(card);
    lv_obj_set_style_text_font(h_icon, FONT_ICON, LV_PART_MAIN);
    lv_label_set_text(h_icon, MATERIAL_SYMBOLS_HEADPHONES);
    lv_obj_set_style_text_color(h_icon, C_CYAN, LV_PART_MAIN);
    lv_obj_set_pos(h_icon, 10, (height_ < 260 ? 5 : 8));

    MakeLabel(card, is_online ? "PEMUTAR AUDIO ONLINE" : "PEMUTAR MUSIK", 34,
              (height_ < 260 ? 4 : 6), card_w - 44, 14, FONT_10, C_CYAN);

    lv_obj_t* h_title = lv_label_create(card);
    lv_label_set_text(h_title, title.c_str());
    lv_obj_set_style_text_font(h_title, FONT_12, LV_PART_MAIN);
    lv_obj_set_style_text_color(h_title, C_TEXT, LV_PART_MAIN);
    lv_obj_set_pos(h_title, 34, (height_ < 260 ? 17 : 20));
    lv_obj_set_width(h_title, card_w - 44);
    lv_label_set_long_mode(h_title, LV_LABEL_LONG_DOT);

    char sub_str[64];
    if (is_online) {
        Settings wifi_settings("wifi", false);
        std::string s_domain = wifi_settings.GetString("server_domain");
        if (s_domain.empty()) {
            Settings sys_settings("system", false);
            s_domain = sys_settings.GetString("server_domain");
        }
        if (s_domain.empty()) {
            s_domain = "xiaozhiscig.biz.id";
        }
        if (!s_domain.empty()) {
            std::string br_str;
            if (callbacks_.get_online_bitrate) {
                br_str = callbacks_.get_online_bitrate();
            }
            if (!br_str.empty()) {
                snprintf(sub_str, sizeof(sub_str), "%s | %s Opus", s_domain.c_str(), br_str.c_str());
            } else {
                snprintf(sub_str, sizeof(sub_str), "%s | ES8311 DAC", s_domain.c_str());
            }
        } else {
            snprintf(sub_str, sizeof(sub_str), "Online Stream | ES8311 DAC");
        }
    } else {
        if (file_size >= 1024 * 1024) {
            snprintf(sub_str, sizeof(sub_str), "SD Card | %.2f MB | WAV",
                     (double)file_size / (1024.0 * 1024.0));
        } else if (file_size >= 1024) {
            snprintf(sub_str, sizeof(sub_str), "SD Card | %u KB | WAV",
                     (unsigned)(file_size / 1024));
        } else {
            snprintf(sub_str, sizeof(sub_str), "SD Card | %u B | WAV", (unsigned)file_size);
        }
    }
    MakeLabel(card, sub_str, 10, (height_ < 260 ? 31 : 38), card_w - 20, 14, FONT_10,
              C_MUTED);

    // Separator line
    lv_obj_t* sep = lv_obj_create(card);
    lv_obj_set_pos(sep, 8, (height_ < 260 ? 44 : 52));
    lv_obj_set_size(sep, card_w - 16, 1);
    lv_obj_set_style_bg_color(sep, C_BORDER, LV_PART_MAIN);
    lv_obj_set_style_border_width(sep, 0, LV_PART_MAIN);

    // Center Earphone Visualizer Box
    int anim_y = (height_ < 260) ? 48 : 58;
    int anim_h = (height_ < 260) ? 52 : 70;
    lv_obj_t* anim_box = MakePanel(card, 8, anim_y, card_w - 16, anim_h, C_PANEL_2,
                                   C_BORDER, 10);

    int hp_size = (height_ < 260) ? 32 : 40;
    int hp_x = ((card_w - 16) - hp_size) / 2;
    lv_obj_t* hp_circle = lv_obj_create(anim_box);
    lv_obj_set_pos(hp_circle, hp_x, 4);
    lv_obj_set_size(hp_circle, hp_size, hp_size);
    lv_obj_set_style_radius(hp_circle, hp_size / 2, LV_PART_MAIN);
    lv_obj_set_style_bg_color(hp_circle, lv_color_hex(0x222222), LV_PART_MAIN);
    lv_obj_set_style_border_color(hp_circle, C_CYAN, LV_PART_MAIN);
    lv_obj_set_style_border_width(hp_circle, 2, LV_PART_MAIN);
    lv_obj_clear_flag(hp_circle, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t* hp_icon = lv_label_create(hp_circle);
    lv_obj_set_style_text_font(hp_icon, FONT_ICON, LV_PART_MAIN);
    lv_label_set_text(hp_icon, MATERIAL_SYMBOLS_HEADPHONES);
    lv_obj_set_style_text_color(hp_icon, C_CYAN, LV_PART_MAIN);
    lv_obj_center(hp_icon);

    lv_obj_t* bars[6];
    int bar_x[6] = {hp_x - 44,           hp_x - 30,           hp_x - 16,
                    hp_x + hp_size + 12, hp_x + hp_size + 26, hp_x + hp_size + 40};
    for (int i = 0; i < 6; i++) {
        bars[i] = lv_obj_create(anim_box);
        lv_obj_set_pos(bars[i], bar_x[i], (height_ < 260 ? 14 : 20));
        lv_obj_set_size(bars[i], 4, 8);
        lv_obj_set_style_bg_color(bars[i], C_CYAN, LV_PART_MAIN);
        lv_obj_set_style_radius(bars[i], 2, LV_PART_MAIN);
        lv_obj_set_style_border_width(bars[i], 0, LV_PART_MAIN);
        lv_obj_clear_flag(bars[i], LV_OBJ_FLAG_SCROLLABLE);
    }

    bool is_playing = false;
    if (is_online) {
        is_playing = callbacks_.is_online_playing && callbacks_.is_online_playing();
    } else {
        is_playing = callbacks_.is_audio_playing && callbacks_.is_audio_playing();
    }

    std::string init_br;
    if (is_online && callbacks_.get_online_bitrate) {
        init_br = callbacks_.get_online_bitrate();
    }
    char init_state_buf[48];
    if (is_playing && !init_br.empty()) {
        snprintf(init_state_buf, sizeof(init_state_buf), "Memutar (ES8311 | %s)", init_br.c_str());
    } else {
        snprintf(init_state_buf, sizeof(init_state_buf), "%s",
                 is_playing ? "Sedang Memutar (ES8311)" : "Siap Diputar");
    }

    lv_obj_t* state_lbl =
        MakeLabel(anim_box, init_state_buf, 4,
                  (height_ < 260 ? 36 : 48), card_w - 24, 16, FONT_10,
                  is_playing ? C_CYAN : lv_color_hex(0x71717A));
    lv_obj_set_style_text_align(state_lbl, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN);

    struct AnimCtx {
        NovaDisplay* self;
        lv_obj_t* bars[6];
        lv_obj_t* hp_icon;
        lv_obj_t* state_lbl;
        lv_timer_t* timer;
        uint32_t phase;
        bool is_online;
    };
    auto* actx = new AnimCtx{this,     {bars[0], bars[1], bars[2], bars[3], bars[4], bars[5]},
                             hp_icon,  state_lbl,
                             nullptr,  0,
                             is_online};
    actx->timer = lv_timer_create(
        [](lv_timer_t* t) {
            auto* c = static_cast<AnimCtx*>(lv_timer_get_user_data(t));
            if (!c || !c->self)
                return;
            bool playing = false;
            if (c->is_online) {
                playing = c->self->callbacks_.is_online_playing &&
                          c->self->callbacks_.is_online_playing();
            } else {
                playing =
                    c->self->callbacks_.is_audio_playing && c->self->callbacks_.is_audio_playing();
            }
            c->phase++;
            if (playing) {
                for (int i = 0; i < 6; i++) {
                    float s = sinf((float)c->phase * 0.35f + (float)i * 1.15f);
                    float cs = cosf((float)c->phase * 0.22f - (float)i * 0.8f);
                    int h = (int)(6 + (s * 0.5f + 0.5f) * 14.0f + (cs * 0.5f + 0.5f) * 10.0f);
                    if (h < 4)
                        h = 4;
                    if (h > 26)
                        h = 26;
                    lv_obj_set_height(c->bars[i], h);
                    lv_obj_set_y(c->bars[i], 24 - (h / 2));
                }
                lv_obj_set_style_text_color(
                    c->hp_icon, ((c->phase / 4) % 2 == 0) ? C_CYAN : lv_color_hex(0xA5F3FC),
                    LV_PART_MAIN);
                std::string cur_br;
                if (c->is_online && c->self->callbacks_.get_online_bitrate) {
                    cur_br = c->self->callbacks_.get_online_bitrate();
                }
                char state_buf[48];
                if (!cur_br.empty()) {
                    snprintf(state_buf, sizeof(state_buf), "Memutar (ES8311 | %s)", cur_br.c_str());
                } else {
                    snprintf(state_buf, sizeof(state_buf), "Sedang Memutar (ES8311)");
                }
                lv_label_set_text(c->state_lbl, state_buf);
                lv_obj_set_style_text_color(c->state_lbl, C_CYAN, LV_PART_MAIN);
            } else {
                for (int i = 0; i < 6; i++) {
                    lv_obj_set_height(c->bars[i], 4);
                    lv_obj_set_y(c->bars[i], 22);
                }
                lv_obj_set_style_text_color(c->hp_icon, lv_color_hex(0x71717A), LV_PART_MAIN);
                lv_label_set_text(c->state_lbl, "Siap Diputar");
                lv_obj_set_style_text_color(c->state_lbl, lv_color_hex(0x71717A), LV_PART_MAIN);
            }
        },
        80, actx);

    lv_obj_add_event_cb(
        anim_box,
        [](lv_event_t* e) {
            auto* c = static_cast<AnimCtx*>(lv_event_get_user_data(e));
            if (c) {
                if (c->timer)
                    lv_timer_del(c->timer);
                delete c;
            }
        },
        LV_EVENT_DELETE, actx);

    // Repeat Mode Button
    bool repeat_active = callbacks_.get_repeat ? callbacks_.get_repeat() : false;
    struct PlayerCtx {
        NovaDisplay* self;
        std::string title;
        std::string source;
        bool is_online;
        size_t file_size;
        std::string duration;
    };
    auto* pctx = new PlayerCtx{this, title, source_id_or_path, is_online, file_size, duration};

    int rep_y = (height_ < 260) ? 104 : 134;
    int rep_h = (height_ < 260) ? 24 : 26;
    auto accent_txt = [](uint8_t m) {
        return (m == UI_THEME_NEOBRUTALISM || m == UI_THEME_CLEAN_LIGHT || m == UI_THEME_CYBERPUNK)
                   ? lv_color_white()
                   : C_BG;
    };
    MakeButton(
        card, repeat_active ? "Ulang: Aktif (Loop)" : "Putar: Sekali (1x)", 8, rep_y,
        card_w - 16, rep_h, repeat_active ? C_CYAN : C_PANEL_2,
        repeat_active ? C_BORDER : C_BORDER,
        repeat_active ? accent_txt(ui_theme_mode_) : C_TEXT, FONT_10,
        [](lv_event_t* e) {
            if (lv_event_get_code(e) != LV_EVENT_CLICKED)
                return;
            auto* pc = static_cast<PlayerCtx*>(lv_event_get_user_data(e));
            if (!pc || !pc->self)
                return;
            if (pc->self->callbacks_.trigger_click)
                pc->self->callbacks_.trigger_click();
            bool cur = pc->self->callbacks_.get_repeat ? pc->self->callbacks_.get_repeat() : false;
            bool nxt = !cur;
            if (pc->self->callbacks_.set_repeat)
                pc->self->callbacks_.set_repeat(nxt);

            lv_obj_t* b = static_cast<lv_obj_t*>(lv_event_get_target(e));
            lv_obj_t* l = lv_obj_get_child(b, 0);
            if (l) {
                uint8_t m = pc->self->GetUiThemeMode();
                lv_color_t on_c = (m == UI_THEME_NEOBRUTALISM || m == UI_THEME_CLEAN_LIGHT || m == UI_THEME_CYBERPUNK)
                                      ? lv_color_white()
                                      : C_BG;
                lv_label_set_text(l, nxt ? "Ulang: Aktif (Loop)" : "Putar: Sekali (1x)");
                lv_obj_set_style_text_color(l, nxt ? on_c : C_TEXT,
                                            LV_PART_MAIN);
            }
            lv_obj_set_style_bg_color(b, nxt ? C_CYAN : C_PANEL_2, LV_PART_MAIN);
            lv_obj_set_style_border_color(b, C_BORDER, LV_PART_MAIN);
        },
        pctx);

    // Play / Stop Button
    int play_y = (height_ < 260) ? 132 : 166;
    int play_h = (height_ < 260) ? 30 : 34;
    MakeButton(
        card, is_playing ? "Hentikan Musik" : "Putar Sekarang", 8, play_y, card_w - 16, play_h,
        is_playing ? C_RED : C_CYAN, C_BORDER,
        is_playing ? lv_color_white() : accent_txt(ui_theme_mode_), FONT_12,
        [](lv_event_t* e) {
            if (lv_event_get_code(e) != LV_EVENT_CLICKED)
                return;
            auto* pc = static_cast<PlayerCtx*>(lv_event_get_user_data(e));
            if (pc && pc->self) {
                if (pc->self->callbacks_.trigger_click)
                    pc->self->callbacks_.trigger_click();
                if (pc->is_online) {
                    bool play = pc->self->callbacks_.is_online_playing &&
                                pc->self->callbacks_.is_online_playing();
                    if (play) {
                        if (pc->self->callbacks_.stop_online)
                            pc->self->callbacks_.stop_online();
                    } else {
                        if (pc->self->callbacks_.play_online)
                            pc->self->callbacks_.play_online(pc->source, pc->title, pc->duration);
                    }
                } else {
                    bool play = pc->self->callbacks_.is_audio_playing &&
                                pc->self->callbacks_.is_audio_playing();
                    if (play) {
                        if (pc->self->callbacks_.stop_audio)
                            pc->self->callbacks_.stop_audio();
                    } else {
                        pc->self->StopOnlineAudioIfActive();
                        std::string p = (pc->source.find("/sdcard/") == 0)
                                            ? pc->source
                                            : ("/sdcard/" + pc->source);
                        if (pc->self->callbacks_.play_audio)
                            pc->self->callbacks_.play_audio(p);
                    }
                }
                std::string t = pc->title;
                std::string s = pc->source;
                bool o = pc->is_online;
                size_t sz = pc->file_size;
                std::string dur = pc->duration;
                pc->self->ShowAudioPlayerModal(t, s, o, sz, dur);
            }
        },
        pctx);

    int bot_y = (height_ < 260) ? 166 : 206;
    int bot_h = (height_ < 260) ? 24 : 28;
    if (is_online) {
        int half_w = (card_w - 24) / 2;
        MakeButton(
            card, "Unduh ke SD", 8, bot_y, half_w, bot_h, lv_color_hex(0x13382C), C_MINT, C_MINT,
            FONT_10,
            [](lv_event_t* e) {
                if (lv_event_get_code(e) != LV_EVENT_CLICKED)
                    return;
                auto* pc = static_cast<PlayerCtx*>(lv_event_get_user_data(e));
                if (pc && pc->self) {
                    if (pc->self->callbacks_.trigger_click)
                        pc->self->callbacks_.trigger_click();
                    if (pc->self->callbacks_.download_online) {
                        pc->self->callbacks_.download_online(pc->source, pc->title);
                    }
                    if (pc->self->online_modal_) {
                        lv_obj_del(pc->self->online_modal_);
                        pc->self->online_modal_ = nullptr;
                    }
                }
            },
            pctx);

        MakeButton(
            card, "Tutup", 8 + half_w + 8, bot_y, half_w, bot_h, lv_color_hex(0x1E1E22),
            lv_color_hex(0x2D2D32), lv_color_hex(0xA1A1AA), FONT_10,
            [](lv_event_t* e) {
                if (lv_event_get_code(e) != LV_EVENT_CLICKED)
                    return;
                auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(e));
                if (self && self->online_modal_) {
                    if (self->callbacks_.trigger_click)
                        self->callbacks_.trigger_click();
                    lv_obj_del(self->online_modal_);
                    self->online_modal_ = nullptr;
                }
            },
            this);
    } else {
        MakeButton(
            card, "Kembali ke Berkas", 8, bot_y, card_w - 16, bot_h, lv_color_hex(0x1E1E22),
            lv_color_hex(0x2D2D32), lv_color_hex(0xA1A1AA), FONT_10,
            [](lv_event_t* e) {
                if (lv_event_get_code(e) != LV_EVENT_CLICKED)
                    return;
                auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(e));
                if (self && self->file_modal_) {
                    if (self->callbacks_.trigger_click)
                        self->callbacks_.trigger_click();
                    lv_obj_del(self->file_modal_);
                    self->file_modal_ = nullptr;
                }
            },
            this);
    }

    lv_obj_add_event_cb(
        card,
        [](lv_event_t* e) {
            auto* c = static_cast<PlayerCtx*>(lv_event_get_user_data(e));
            if (c)
                delete c;
        },
        LV_EVENT_DELETE, pctx);
}

void NovaDisplay::ShowDownloadModal(const std::string& title, int progress_pct,
                                    const std::string& status_text) {
    if (progress_pct < 0)
        progress_pct = 0;
    if (progress_pct > 100)
        progress_pct = 100;

    if (!dl_modal_) {
        // Full screen dim backdrop on lv_layer_top()
        lv_obj_t* root = lv_layer_top();
        dl_modal_ = lv_obj_create(root);
        lv_obj_set_size(dl_modal_, width_, height_);
        lv_obj_clear_flag(dl_modal_, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_style_bg_color(dl_modal_, C_DARK, LV_PART_MAIN);
        lv_obj_set_style_bg_opa(dl_modal_, LV_OPA_80, LV_PART_MAIN);
        lv_obj_set_style_border_width(dl_modal_, 0, LV_PART_MAIN);
        lv_obj_set_style_radius(dl_modal_, 0, LV_PART_MAIN);

        // Center card following active theme
        int card_w = (width_ > 240) ? 280 : 216;
        int card_h = (height_ < 260) ? 214 : 236;
        dl_card_ = MakePanel(dl_modal_, 0, 0, card_w, card_h, C_PANEL,
                             (progress_pct >= 100) ? C_MINT : C_CYAN, 14);
        lv_obj_align(dl_card_, LV_ALIGN_CENTER, 0, 0);

        // Header Icon
        dl_icon_label_ = lv_label_create(dl_card_);
        lv_obj_set_style_text_font(dl_icon_label_, FONT_ICON, LV_PART_MAIN);
        lv_label_set_text(dl_icon_label_, (progress_pct >= 100) ? MATERIAL_SYMBOLS_CHECK
                                                                : MATERIAL_SYMBOLS_ARROW_DOWNWARD);
        lv_obj_set_style_text_color(dl_icon_label_, (progress_pct >= 100) ? C_MINT : C_CYAN,
                                    LV_PART_MAIN);
        lv_obj_set_pos(dl_icon_label_, 12, (height_ < 260 ? 6 : 10));

        // Header Title
        dl_hdr_label_ = lv_label_create(dl_card_);
        lv_label_set_text(dl_hdr_label_,
                          (progress_pct >= 100) ? "UNDUHAN SUKSES" : "MENGUNDUH KE FOLDER MUSIK");
        lv_obj_set_style_text_font(dl_hdr_label_, FONT_12, LV_PART_MAIN);
        lv_obj_set_style_text_color(dl_hdr_label_, (progress_pct >= 100) ? C_MINT : C_CYAN,
                                    LV_PART_MAIN);
        lv_obj_set_pos(dl_hdr_label_, 36, (height_ < 260 ? 8 : 12));

        // Separator line
        lv_obj_t* sep = lv_obj_create(dl_card_);
        lv_obj_set_pos(sep, 8, (height_ < 260 ? 28 : 36));
        lv_obj_set_size(sep, card_w - 16, 1);
        lv_obj_set_style_bg_color(sep, C_BORDER, LV_PART_MAIN);
        lv_obj_set_style_border_width(sep, 0, LV_PART_MAIN);

        // Song Title
        dl_title_label_ = lv_label_create(dl_card_);
        lv_label_set_text(dl_title_label_, title.empty() ? "YouTube Audio" : title.c_str());
        lv_obj_set_style_text_font(dl_title_label_, FONT_12, LV_PART_MAIN);
        lv_obj_set_style_text_color(dl_title_label_, C_TEXT, LV_PART_MAIN);
        lv_obj_set_pos(dl_title_label_, 10, (height_ < 260 ? 34 : 44));
        lv_obj_set_width(dl_title_label_, card_w - 20);
        lv_label_set_long_mode(dl_title_label_, LV_LABEL_LONG_DOT);

        // Target Folder Label
        dl_folder_label_ = lv_label_create(dl_card_);
        lv_label_set_text(dl_folder_label_, "Folder: /sdcard/music/");
        lv_obj_set_style_text_font(dl_folder_label_, FONT_10, LV_PART_MAIN);
        lv_obj_set_style_text_color(dl_folder_label_, C_MINT, LV_PART_MAIN);
        lv_obj_set_pos(dl_folder_label_, 10, (height_ < 260 ? 50 : 62));

        // Big Percentage Label (e.g. "45%" or "100%")
        dl_pct_label_ = lv_label_create(dl_card_);
        char pct_str[16];
        snprintf(pct_str, sizeof(pct_str), "%d%%", progress_pct);
        lv_label_set_text(dl_pct_label_, pct_str);
        lv_obj_set_style_text_font(dl_pct_label_, (height_ < 260 ? FONT_20 : FONT_24),
                                   LV_PART_MAIN);
        lv_obj_set_style_text_color(dl_pct_label_, (progress_pct >= 100) ? C_MINT : C_CYAN,
                                    LV_PART_MAIN);
        lv_obj_set_pos(dl_pct_label_, 10, (height_ < 260 ? 66 : 78));
        lv_obj_set_width(dl_pct_label_, card_w - 20);
        lv_obj_set_style_text_align(dl_pct_label_, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN);

        // Animated Progress Bar
        dl_bar_ = lv_bar_create(dl_card_);
        lv_obj_set_size(dl_bar_, card_w - 20, (height_ < 260 ? 12 : 14));
        lv_obj_set_pos(dl_bar_, 10, (height_ < 260 ? 98 : 118));
        lv_bar_set_range(dl_bar_, 0, 100);
        lv_bar_set_value(dl_bar_, progress_pct, LV_ANIM_ON);
        lv_obj_set_style_bg_color(dl_bar_, C_PANEL_2, LV_PART_MAIN);
        lv_obj_set_style_bg_color(dl_bar_, (progress_pct >= 100) ? C_MINT : C_CYAN,
                                  LV_PART_INDICATOR);
        lv_obj_set_style_radius(dl_bar_, 7, LV_PART_MAIN);
        lv_obj_set_style_radius(dl_bar_, 7, LV_PART_INDICATOR);

        // Status text label below bar
        dl_status_label_ = lv_label_create(dl_card_);
        std::string initial_status =
            status_text.empty() ? "Menyimpan ke /sdcard/music/..." : status_text;
        lv_label_set_text(dl_status_label_, initial_status.c_str());
        lv_obj_set_style_text_font(dl_status_label_, FONT_10, LV_PART_MAIN);
        lv_obj_set_style_text_color(dl_status_label_, (progress_pct >= 100) ? C_MINT : C_MUTED,
                                    LV_PART_MAIN);
        lv_obj_set_pos(dl_status_label_, 10, (height_ < 260 ? 116 : 140));
        lv_obj_set_width(dl_status_label_, card_w - 20);
        lv_obj_set_style_text_align(dl_status_label_, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN);
        lv_label_set_long_mode(dl_status_label_, LV_LABEL_LONG_DOT);

        // Close / Cancel button
        int btn_y = (height_ < 260) ? 144 : 182;
        int btn_h = (height_ < 260) ? 26 : 32;
        MakeButton(
            dl_card_, (progress_pct >= 100) ? "SELESAI" : "TUTUP", 12, btn_y, card_w - 24, btn_h,
            C_PANEL_2, C_BORDER, C_TEXT, (height_ < 260 ? FONT_10 : FONT_12),
            [](lv_event_t* e) {
                if (lv_event_get_code(e) != LV_EVENT_CLICKED)
                    return;
                auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(e));
                if (self) {
                    self->CloseDownloadModal(true);
                }
            },
            this);
    } else {
        // Modal already exists, update dynamic fields
        if (dl_bar_) {
            lv_bar_set_value(dl_bar_, progress_pct, LV_ANIM_ON);
            lv_obj_set_style_bg_color(dl_bar_, (progress_pct >= 100) ? C_MINT : C_CYAN,
                                      LV_PART_INDICATOR);
        }
        if (dl_pct_label_) {
            char pct_str[16];
            snprintf(pct_str, sizeof(pct_str), "%d%%", progress_pct);
            lv_label_set_text(dl_pct_label_, pct_str);
            lv_obj_set_style_text_color(dl_pct_label_, (progress_pct >= 100) ? C_MINT : C_CYAN,
                                        LV_PART_MAIN);
        }
        if (dl_title_label_ && !title.empty()) {
            lv_label_set_text(dl_title_label_, title.c_str());
        }
        if (dl_status_label_ && !status_text.empty()) {
            lv_label_set_text(dl_status_label_, status_text.c_str());
            lv_obj_set_style_text_color(dl_status_label_, (progress_pct >= 100) ? C_MINT : C_MUTED,
                                        LV_PART_MAIN);
        }
    }

    // Success State Transitions
    if (progress_pct >= 100) {
        if (dl_card_) {
            lv_obj_set_style_border_color(dl_card_, C_MINT, LV_PART_MAIN);
        }
        if (dl_icon_label_) {
            lv_label_set_text(dl_icon_label_, MATERIAL_SYMBOLS_CHECK);
            lv_obj_set_style_text_color(dl_icon_label_, C_MINT, LV_PART_MAIN);
        }
        if (dl_hdr_label_) {
            lv_label_set_text(dl_hdr_label_, "UNDUHAN SUKSES");
            lv_obj_set_style_text_color(dl_hdr_label_, C_MINT, LV_PART_MAIN);
        }
        if (dl_status_label_ && status_text.empty()) {
            lv_label_set_text(dl_status_label_, "100% Selesai! Disimpan di SD Card");
            lv_obj_set_style_text_color(dl_status_label_, C_MINT, LV_PART_MAIN);
        }

        // Auto close after 2.5 seconds
        if (!dl_timer_) {
            dl_timer_ = lv_timer_create(
                [](lv_timer_t* t) {
                    auto* self = static_cast<NovaDisplay*>(lv_timer_get_user_data(t));
                    if (self) {
                        self->CloseDownloadModal(true);
                    }
                },
                2500, this);
            lv_timer_set_repeat_count(dl_timer_, 1);
        }
    }
}

void NovaDisplay::CloseDownloadModal(bool success) {
    if (dl_timer_) {
        lv_timer_del(dl_timer_);
        dl_timer_ = nullptr;
    }
    if (dl_modal_) {
        lv_obj_del(dl_modal_);
        dl_modal_ = nullptr;
        dl_card_ = nullptr;
        dl_bar_ = nullptr;
        dl_pct_label_ = nullptr;
        dl_status_label_ = nullptr;
        dl_title_label_ = nullptr;
        dl_folder_label_ = nullptr;
        dl_icon_label_ = nullptr;
        dl_hdr_label_ = nullptr;
    }
}

// ============================================================================
// PEMILIH SUMBER MUSIK + PLAYLIST CLOUD
// ============================================================================

void NovaDisplay::BuildMusicSource() {
    lv_obj_t* root = NewRoot();
    MakeHeader(root, "Musik");

    bool wifi = CloudWifiConnected();
    bool ble_connected = false;
    std::string ble_name, ble_mac;
    if (callbacks_.get_ble_status) {
        callbacks_.get_ble_status(ble_connected, ble_name, ble_mac);
    }

    bool land = (width_ > height_);
    int card_w = land ? 146 : 220;
    int card_h = land ? 150 : 100;
    int left_x = land ? 10 : 10;
    int right_x = land ? 164 : 10;
    int top_y = land ? 42 : 44;
    int bottom_y = land ? 42 : 154;

    auto make_card = [&](int x, int y, int w, int h, const char* title, const char* subtitle,
                         IconKind icon, lv_color_t accent, bool ready, const char* status,
                         Page target) {
        lv_obj_t* card = lv_btn_create(root);
        lv_obj_set_pos(card, x, y);
        lv_obj_set_size(card, w, h);
        StyleButton(card, C_PANEL, ready ? C_BORDER : C_BORDER, 14);
        lv_obj_set_style_border_width(card, ready ? 1 : 1, LV_PART_MAIN);
        lv_obj_set_user_data(card, (void*)(intptr_t)target);

        int icon_size = land ? 30 : 28;
        MakeIcon(card, icon, 10, land ? 12 : 10, accent, icon_size);

        lv_obj_t* title_lbl = MakeLabel(card, title, land ? 48 : 46, land ? 8 : 7,
                                        w - (land ? 56 : 54), 20, FONT_14, C_TEXT);
        lv_label_set_long_mode(title_lbl, LV_LABEL_LONG_DOT);

        lv_obj_t* sub_lbl = MakeLabel(card, subtitle, land ? 48 : 46, land ? 29 : 28,
                                      w - (land ? 56 : 54), land ? 60 : 44, FONT_10, C_MUTED);
        lv_label_set_long_mode(sub_lbl, LV_LABEL_LONG_WRAP);

        lv_obj_t* act = MakeLabel(card, status, 12, h - (land ? 30 : 24), w - 24, 18,
                                  FONT_10, ready ? accent : C_MUTED);
        lv_obj_set_style_text_align(act, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN);

        lv_obj_add_event_cb(card, [](lv_event_t* e) {
            if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
            auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(e));
            auto* target = static_cast<lv_obj_t*>(lv_event_get_target(e));
            if (!self || !target) return;
            Page page = (Page)(intptr_t)lv_obj_get_user_data(target);
            if (page == PAGE_CLOUD_MUSIC) {
                self->cloud_playlist_attempted_ = false;
                self->cloud_playlist_waiting_ = false;
                self->cloud_refresh_on_enter_ = true;
            }
            if (self->callbacks_.trigger_click) self->callbacks_.trigger_click();
            self->NavigateTo(page);
        }, LV_EVENT_CLICKED, this);
    };

    make_card(left_x, top_y, card_w, card_h, "Chronos", "Musik dari HP lewat BLE",
              ICON_MUSIC, C_AMBER, ble_connected,
              ble_connected ? "HP TERHUBUNG  >" : "HP BELUM TERHUBUNG  >", PAGE_BT_MUSIC);

    std::string cloud_domain = Settings("wifi", false).GetString("server_domain");
    if (cloud_domain.empty()) {
        cloud_domain = Settings("system", false).GetString("server_domain");
    }
    if (cloud_domain.empty()) {
        cloud_domain = "xiaozhiscig.biz.id";
    }
    char cloud_sub[128];
    snprintf(cloud_sub, sizeof(cloud_sub), "Playlist dari server %s, silahkan akses web nya",
             cloud_domain.c_str());

    make_card(right_x, bottom_y, card_w, card_h, "Cloud Xiaozhi",
              cloud_sub, ICON_WIFI, wifi ? C_CYAN : C_MUTED, wifi,
              wifi ? "WIFI OK | CEK CLOUD  >" : "BUKA WI-FI DULU  >",
              wifi ? PAGE_CLOUD_MUSIC : PAGE_WIFI);

    MakeBottomNav(root, PAGE_MUSIC_SOURCE);
}

void NovaDisplay::BuildCloudMusic() {
    if (cloud_playlist_timer_) {
        lv_timer_del(cloud_playlist_timer_);
        cloud_playlist_timer_ = nullptr;
    }

    lv_obj_t* root = NewRoot();
    MakeHeader(root, "Musik Cloud");

    const bool land = (width_ > height_);
    const int content_x = land ? 8 : 10;
    const int content_w = land ? width_ - 16 : 220;
    const bool wifi = CloudWifiConnected();

    auto finish = [&]() { MakeBottomNav(root, PAGE_CLOUD_MUSIC); };

    auto watch_cloud_refresh = [&]() {
        if (cloud_playlist_timer_) return;
        cloud_playlist_timer_ = lv_timer_create([](lv_timer_t* t) {
            auto* self = static_cast<NovaDisplay*>(lv_timer_get_user_data(t));
            if (!self || self->GetCurrentPage() != PAGE_CLOUD_MUSIC) {
                if (self) self->cloud_playlist_timer_ = nullptr;
                lv_timer_del(t);
                return;
            }
            bool fetching = self->callbacks_.is_fetching_online_playlist &&
                            self->callbacks_.is_fetching_online_playlist();
            if (!fetching) {
                self->cloud_playlist_waiting_ = false;
                self->cloud_playlist_timer_ = nullptr;
                lv_timer_del(t);
                self->BuildCurrentPage();
            }
        }, 250, this);
    };

    if (!wifi) {
        lv_obj_t* card = MakePanel(root, content_x, 58, content_w, 108, C_PANEL, C_BORDER, 14);
        MakeIcon(card, ICON_WIFI, 10, 12, C_MUTED, 26);
        MakeLabel(card, "WI-FI BELUM TERSAMBUNG", 46, 12, content_w - 58, 20, FONT_12, C_TEXT);
        lv_obj_t* msg = MakeLabel(card, "Cloud membutuhkan Wi-Fi dan internet.", 12, 42,
                                  content_w - 24, 28, FONT_10, C_MUTED);
        lv_label_set_long_mode(msg, LV_LABEL_LONG_WRAP);
        MakeButton(card, "BUKA WI-FI", 12, 74, content_w - 24, 26, C_CYAN, C_CYAN, C_BG,
                   FONT_10, [](lv_event_t* e) {
                       if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
                       auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(e));
                       if (self) self->NavigateTo(PAGE_WIFI);
                   }, this);
        finish();
        return;
    }

    auto items = callbacks_.get_online_playlist ? callbacks_.get_online_playlist()
                                                : std::vector<OnlineSongItem>{};
    bool fetching = callbacks_.is_fetching_online_playlist &&
                    callbacks_.is_fetching_online_playlist();
    std::string error = callbacks_.get_online_playlist_error
                            ? callbacks_.get_online_playlist_error()
                            : std::string();

    // Setiap kali Cloud dipilih, ambil playlist terbaru dari server.
    if (cloud_refresh_on_enter_) {
        cloud_refresh_on_enter_ = false;
        cloud_playlist_attempted_ = true;
        cloud_playlist_waiting_ = true;
        if (callbacks_.refresh_online_playlist) {
            callbacks_.refresh_online_playlist({});
        }
        fetching = callbacks_.is_fetching_online_playlist &&
                   callbacks_.is_fetching_online_playlist();
        // Keep waiting=true even if the worker finished between start and
        // this check. The timer below will rebuild with the final result.
        items = callbacks_.get_online_playlist ? callbacks_.get_online_playlist()
                                               : std::vector<OnlineSongItem>{};
        error = callbacks_.get_online_playlist_error
                    ? callbacks_.get_online_playlist_error()
                    : std::string();
    }

    if (items.empty() && !cloud_playlist_attempted_) {
        cloud_playlist_attempted_ = true;
        cloud_playlist_waiting_ = true;
        if (callbacks_.refresh_online_playlist) {
            callbacks_.refresh_online_playlist({});
        }
        fetching = callbacks_.is_fetching_online_playlist &&
                   callbacks_.is_fetching_online_playlist();
        items = callbacks_.get_online_playlist ? callbacks_.get_online_playlist()
                                               : std::vector<OnlineSongItem>{};
    }
    cloud_items_ = items;

    if (items.empty() && (fetching || cloud_playlist_waiting_)) {
        lv_obj_t* card = MakePanel(root, content_x, 58, content_w, 108, C_PANEL, C_BORDER, 14);
        MakeIcon(card, ICON_AUDIO, 10, 12, C_CYAN, 26);
        MakeLabel(card, "MEMUAT PLAYLIST...", 46, 12, content_w - 58, 20, FONT_12, C_CYAN);
        MakeLabel(card, "Menghubungi server XiaoZhi", 12, 44, content_w - 24, 18, FONT_10,
                  C_MUTED);

        watch_cloud_refresh();
        finish();
        return;
    }

    if (items.empty()) {
        lv_obj_t* card = MakePanel(root, content_x, 58, content_w, 126, C_PANEL, C_BORDER, 14);
        MakeIcon(card, ICON_WIFI, 10, 12, C_AMBER, 26);
        MakeLabel(card, "PLAYLIST BELUM TERSEDIA", 46, 12, content_w - 58, 20, FONT_12, C_TEXT);
        std::string detail = error.empty()
                                 ? "Pastikan akun sudah terhubung dan playlist memiliki lagu."
                                 : error;
        lv_obj_t* msg = MakeLabel(card, detail.c_str(), 12, 42, content_w - 24, 36, FONT_10,
                                  C_MUTED);
        lv_label_set_long_mode(msg, LV_LABEL_LONG_WRAP);
        MakeButton(card, "COBA LAGI", 12, 92, content_w - 24, 26, C_CYAN, C_CYAN, C_BG,
                   FONT_10, [](lv_event_t* e) {
                       if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
                       auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(e));
                       if (!self) return;
                       self->cloud_playlist_attempted_ = false;
                       self->cloud_playlist_waiting_ = false;
                       self->BuildCurrentPage();
                   }, this);
        finish();
        return;
    }

    lv_obj_t* list = lv_obj_create(root);
    lv_obj_set_pos(list, 0, 36);
    lv_obj_set_size(list, width_, height_ - 36 - 30);
    lv_obj_set_style_bg_opa(list, LV_OPA_TRANSP, LV_PART_MAIN);
    lv_obj_set_style_border_width(list, 0, LV_PART_MAIN);
    lv_obj_set_style_pad_all(list, 0, LV_PART_MAIN);
    lv_obj_set_style_pad_bottom(list, 44, LV_PART_MAIN);
    lv_obj_set_scroll_dir(list, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(list, LV_SCROLLBAR_MODE_ACTIVE);

    const int row_h = land ? 42 : 48;
    const int row_w = content_w - 8;
    const int row_x = content_x + 4;
    bool playing = callbacks_.is_online_playing && callbacks_.is_online_playing();

    for (size_t i = 0; i < items.size() && i < 24; ++i) {
        const auto& item = items[i];
        bool active = playing && !item.video_id.empty() &&
                      item.video_id == cloud_active_video_;

        lv_obj_t* row = lv_btn_create(list);
        lv_obj_set_pos(row, row_x, 4 + (int)i * row_h);
        lv_obj_set_size(row, row_w, row_h - 4);
        StyleButton(row, active ? lv_color_hex(0x0C2B22) : C_PANEL,
                    active ? C_MINT : C_BORDER, 8);

        char num_buf[16];
        std::snprintf(num_buf, sizeof(num_buf), "%02d",
                      item.track_number > 0 ? item.track_number : (int)i + 1);
        lv_obj_t* num_lbl = MakeLabel(row, num_buf, 6, 4, 20, 14, FONT_10,
                                      active ? C_MINT : C_MUTED);
        lv_obj_set_style_text_align(num_lbl, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN);

        int title_y = (row_h - 4 - 18) / 2;
        lv_obj_t* title = MakeLabel(row, item.title.empty() ? "Tanpa judul" : item.title.c_str(),
                                    30, title_y, row_w - 124, 18, FONT_12, C_TEXT);
        lv_label_set_long_mode(title, LV_LABEL_LONG_SCROLL_CIRCULAR);

        MakeLabel(row, item.duration.empty() ? "LIVE" : item.duration.c_str(),
                  row_w - 92, 3, 42, 14, FONT_10, C_MUTED, LV_TEXT_ALIGN_RIGHT);
        MakeLabel(row, item.cached ? "SIAP" : "STREAM",
                  row_w - 92, 21, 42, 14, FONT_10,
                  item.cached ? C_MINT : C_MUTED, LV_TEXT_ALIGN_RIGHT);

        lv_obj_t* play_btn = lv_btn_create(row);
        lv_obj_set_pos(play_btn, row_w - 46, (row_h - 30) / 2);
        lv_obj_set_size(play_btn, 40, 26);
        StyleButton(play_btn, active ? C_RED : C_CYAN, active ? C_RED : C_CYAN, 7);
        lv_obj_t* play_lbl = lv_label_create(play_btn);
        lv_label_set_text(play_lbl, active ? "STOP" : "PLAY");
        lv_obj_set_style_text_font(play_lbl, FONT_10, LV_PART_MAIN);
        lv_obj_set_style_text_color(play_lbl, active ? lv_color_white() : C_BG, LV_PART_MAIN);
        lv_obj_center(play_lbl);
        lv_obj_set_user_data(play_btn, (void*)(intptr_t)i);
        lv_obj_add_event_cb(play_btn, [](lv_event_t* e) {
            if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
            auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(e));
            auto* target = static_cast<lv_obj_t*>(lv_event_get_target(e));
            if (!self || !target) return;
            size_t idx = (size_t)(intptr_t)lv_obj_get_user_data(target);
            if (idx >= self->cloud_items_.size()) return;
            const auto& item = self->cloud_items_[idx];
            bool playing = self->callbacks_.is_online_playing &&
                           self->callbacks_.is_online_playing();
            if (playing && !item.video_id.empty() &&
                item.video_id == self->cloud_active_video_) {
                if (self->callbacks_.stop_online) self->callbacks_.stop_online();
                self->cloud_active_video_.clear();
                self->cloud_player_index_ = -1;
                if (self->callbacks_.trigger_click) self->callbacks_.trigger_click();
                self->BuildCurrentPage();
            } else {
                self->PlayCloudTrack((int)idx, true);
            }
        }, LV_EVENT_CLICKED, this);
    }

    if (fetching || cloud_playlist_waiting_) {
        watch_cloud_refresh();
    }
    finish();
}

void NovaDisplay::PlayCloudTrack(int index, bool open_player) {
    if (index < 0 || index >= (int)cloud_items_.size()) return;
    const auto& item = cloud_items_[index];
    if (callbacks_.stop_online) callbacks_.stop_online();
    if (callbacks_.play_online) {
        callbacks_.play_online(item.video_id, item.title, item.duration);
    }
    cloud_active_video_ = item.video_id;
    cloud_player_index_ = index;
    cloud_player_title_ = item.title.empty() ? "Cloud Music" : item.title;
    cloud_player_artist_.clear();
    cloud_player_duration_ = item.duration;
    cloud_player_total_sec_ = ParseDurationSeconds(item.duration);
    cloud_player_elapsed_sec_ = 0;
    cloud_player_last_ms_ = (uint32_t)(esp_timer_get_time() / 1000);
    cloud_player_was_playing_ = false;
    if (callbacks_.trigger_click) callbacks_.trigger_click();
    if (open_player) {
        NavigateTo(PAGE_CLOUD_PLAYER);
    } else {
        BuildCurrentPage();
    }
}

void NovaDisplay::StopOnlineAudioIfActive() {
    if ((callbacks_.is_online_playing && callbacks_.is_online_playing()) ||
        !radio_active_video_.empty() || !cloud_active_video_.empty()) {
        if (callbacks_.stop_online) {
            callbacks_.stop_online();
        }
    }
    radio_active_video_.clear();
    radio_active_idx_ = -1;
    radio_refresh_waiting_ = false;
}

void NovaDisplay::StopCloudPlaybackIfLeaving(Page next) {
    const bool leaving_cloud_player =
        (current_page_ == PAGE_CLOUD_PLAYER && next != PAGE_CLOUD_PLAYER);
    const bool entering_audio_app =
        (next == PAGE_PIANO || next == PAGE_BRICK || next == PAGE_MINESWEEPER ||
         next == PAGE_RACER || next == PAGE_SNAKE || next == PAGE_2048);
    if (!leaving_cloud_player && !entering_audio_app) return;

    StopOnlineAudioIfActive();
    if (leaving_cloud_player) {
        cloud_active_video_.clear();
        cloud_player_index_ = -1;
    }
}

bool NovaDisplay::GuardCloudExit(uint8_t kind, Page target) {
    if (current_page_ != PAGE_CLOUD_PLAYER) return false;
    bool playing = callbacks_.is_online_playing && callbacks_.is_online_playing();
    if (!playing || cloud_exit_approved_) {
        cloud_exit_approved_ = false;
        return false;
    }
    cloud_exit_pending_ = kind;
    cloud_exit_target_ = target;
    ShowCloudExitConfirm();
    return true;
}

void NovaDisplay::CloseCloudExitConfirm() {
    if (cloud_exit_modal_) {
        lv_obj_del(cloud_exit_modal_);
        cloud_exit_modal_ = nullptr;
    }
    cloud_exit_pending_ = 0;
    cloud_exit_target_ = PAGE_HOME;
    cloud_exit_approved_ = false;
}

void NovaDisplay::DismissCloudPlayerToast() {
    if (cloud_player_toast_timer_) {
        lv_timer_del(cloud_player_toast_timer_);
        cloud_player_toast_timer_ = nullptr;
    }
    if (cloud_player_toast_) {
        lv_obj_del(cloud_player_toast_);
        cloud_player_toast_ = nullptr;
    }
}

void NovaDisplay::ShowCloudPlayerToast(const std::string& message) {
    DismissCloudPlayerToast();
    lv_obj_t* top = lv_layer_top();
    if (!top) return;
    int tw = (width_ > height_) ? 260 : 200;
    cloud_player_toast_ = lv_obj_create(top);
    lv_obj_set_size(cloud_player_toast_, tw, 32);
    lv_obj_align(cloud_player_toast_, LV_ALIGN_BOTTOM_MID, 0, -42);
    lv_obj_set_style_bg_color(cloud_player_toast_, C_PANEL_2, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(cloud_player_toast_, LV_OPA_90, LV_PART_MAIN);
    lv_obj_set_style_border_color(cloud_player_toast_, C_AMBER, LV_PART_MAIN);
    lv_obj_set_style_border_width(cloud_player_toast_, 1, LV_PART_MAIN);
    lv_obj_set_style_radius(cloud_player_toast_, 9, LV_PART_MAIN);
    lv_obj_set_style_pad_all(cloud_player_toast_, 4, LV_PART_MAIN);
    lv_obj_clear_flag(cloud_player_toast_, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(cloud_player_toast_, LV_OBJ_FLAG_CLICKABLE);

    lv_obj_t* lbl = lv_label_create(cloud_player_toast_);
    lv_label_set_text(lbl, message.c_str());
    lv_obj_set_style_text_font(lbl, FONT_10, LV_PART_MAIN);
    lv_obj_set_style_text_color(lbl, C_TEXT, LV_PART_MAIN);
    lv_obj_center(lbl);
    lv_obj_move_foreground(cloud_player_toast_);

    cloud_player_toast_timer_ = lv_timer_create([](lv_timer_t* t) {
        auto* self = static_cast<NovaDisplay*>(lv_timer_get_user_data(t));
        if (self) {
            self->cloud_player_toast_timer_ = nullptr;
            self->DismissCloudPlayerToast();
        }
    }, 1800, this);
    lv_timer_set_repeat_count(cloud_player_toast_timer_, 1);
}

void NovaDisplay::ShowCloudExitConfirm() {
    if (cloud_exit_modal_) {
        lv_obj_del(cloud_exit_modal_);
        cloud_exit_modal_ = nullptr;
    }

    lv_obj_t* top = lv_layer_top();
    if (!top) return;
    cloud_exit_modal_ = lv_obj_create(top);
    lv_obj_set_pos(cloud_exit_modal_, 0, 0);
    lv_obj_set_size(cloud_exit_modal_, width_, height_);
    lv_obj_set_style_bg_color(cloud_exit_modal_, C_DARK, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(cloud_exit_modal_, LV_OPA_80, LV_PART_MAIN);
    lv_obj_set_style_border_width(cloud_exit_modal_, 0, LV_PART_MAIN);
    lv_obj_set_style_radius(cloud_exit_modal_, 0, LV_PART_MAIN);
    lv_obj_add_flag(cloud_exit_modal_, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(cloud_exit_modal_, LV_OBJ_FLAG_SCROLLABLE);

    int cw = (width_ > height_) ? 260 : 216;
    int ch = 132;
    lv_obj_t* card = MakePanel(cloud_exit_modal_, 0, 0, cw, ch, C_PANEL, C_BORDER, 14);
    lv_obj_align(card, LV_ALIGN_CENTER, 0, 0);

    MakeIcon(card, ICON_MUSIC, 10, 10, C_AMBER, 24);
    MakeLabel(card, "AKHIRI LAGU?", 42, 10, cw - 54, 18, FONT_12, C_TEXT);
    lv_obj_t* msg = MakeLabel(card, "Apakah kamu yakin ingin mengakhiri lagu Cloud?",
                              12, 40, cw - 24, 34, FONT_10, C_MUTED);
    lv_label_set_long_mode(msg, LV_LABEL_LONG_WRAP);

    int btn_w = (cw - 30) / 2;
    MakeButton(card, "BATAL", 10, 92, btn_w, 28, C_PANEL_2, C_BORDER, C_TEXT, FONT_10,
               [](lv_event_t* e) {
                   if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
                   auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(e));
                   if (self) self->CloseCloudExitConfirm();
               }, this);
    MakeButton(card, "YA, AKHIRI", 20 + btn_w, 92, btn_w, 28, C_RED, C_RED, lv_color_white(),
               FONT_10, [](lv_event_t* e) {
                   if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
                   auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(e));
                   if (!self) return;
                   uint8_t kind = self->cloud_exit_pending_;
                   Page target = self->cloud_exit_target_;
                   self->CloseCloudExitConfirm();
                   self->cloud_exit_approved_ = true;
                   if (self->callbacks_.stop_online) self->callbacks_.stop_online();
                   self->cloud_active_video_.clear();
                   self->cloud_player_index_ = -1;
                   if (kind == 1) self->GoBack();
                   else if (kind == 2) self->NavigateTo(target);
                   else self->NavigateRoot(target);
               }, this);
    lv_obj_move_foreground(cloud_exit_modal_);
}

void NovaDisplay::BuildCloudPlayer() {
    if (cloud_player_timer_) {
        lv_timer_del(cloud_player_timer_);
        cloud_player_timer_ = nullptr;
    }
    cloud_player_ui_sec_ = -1;
    cloud_player_ui_total_ = -1;
    cloud_player_ui_br_.clear();
    cloud_player_ui_vol_ = -1;

    lv_obj_t* root = NewRoot();
    MakeHeader(root, "Musik Cloud");

    if (cloud_active_video_.empty()) {
        lv_obj_t* card = MakePanel(root, 10, 62, 220, 100, C_PANEL, C_BORDER, 14);
        MakeIcon(card, ICON_MUSIC, 10, 12, C_AMBER, 26);
        MakeLabel(card, "TIDAK ADA LAGU", 46, 12, 164, 20, FONT_12, C_TEXT);
        MakeLabel(card, "Pilih lagu dari daftar Cloud.", 12, 44, 196, 18, FONT_10, C_MUTED);
        MakeButton(card, "KEMBALI KE PLAYLIST", 12, 68, 196, 24, C_CYAN, C_CYAN, C_BG,
                   FONT_10, [](lv_event_t* e) {
                       if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
                       auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(e));
                       if (self) self->NavigateTo(PAGE_CLOUD_MUSIC);
                   }, this);
        MakeBottomNav(root, PAGE_CLOUD_PLAYER);
        return;
    }

    bool playing = callbacks_.is_online_playing && callbacks_.is_online_playing();
    bool land = (width_ > height_);
    int art_w = land ? width_ - 16 : 224;
    int art_h = land ? 66 : 126;
    int art_x = 8, art_y = 40;
    lv_obj_t* art = MakePanel(root, art_x, art_y, art_w, art_h, C_PANEL, C_BORDER, 16);
    lv_obj_set_style_bg_grad_color(art, lv_color_hex(0x162033), 0);
    lv_obj_set_style_bg_grad_dir(art, LV_GRAD_DIR_VER, 0);
    lv_obj_set_style_pad_all(art, 0, LV_PART_MAIN);

    // Equalizer penuh di kartu, sama seperti player Chronos.
    int bar_top = art_h - 8;
    int bar_gap = 2;
    int bar_w = (art_w - 16) / 17 - bar_gap;
    if (bar_w < 3) bar_w = 3;
    int seg_h = (art_h - 16) / 10;
    if (seg_h < 4) seg_h = 4;
    int rows = 10;
    int step = seg_h + 1;
    cloud_player_bar_rows_ = rows;
    for (int i = 0; i < 17; i++) {
        for (int j = 0; j < rows; j++) {
            uint32_t tint = i < 6 ? 0x22D3EE : i < 12 ? 0x34D399 : 0xF59E0B;
            lv_obj_t* seg = lv_obj_create(art);
            lv_obj_set_pos(seg, 8 + i * (bar_w + bar_gap), bar_top - j * step);
            lv_obj_set_size(seg, bar_w, seg_h);
            lv_obj_set_style_radius(seg, 2, 0);
            lv_obj_set_style_border_width(seg, 0, 0);
            lv_obj_set_style_bg_color(seg, lv_color_hex(tint), 0);
            lv_obj_set_style_bg_opa(seg, LV_OPA_20, 0);
            lv_obj_clear_flag(seg, LV_OBJ_FLAG_SCROLLABLE);
            cloud_player_bars_[i][j] = seg;
        }
    }

    int info_x = 8;
    int info_w = land ? width_ - 16 : 224;
    int title_y = land ? 110 : 172;
    cloud_player_title_lbl_ = MakeLabel(root, cloud_player_title_.c_str(), info_x, title_y,
                                        info_w, 20, FONT_14, C_TEXT);
    lv_label_set_long_mode(cloud_player_title_lbl_, LV_LABEL_LONG_SCROLL_CIRCULAR);

    if (cloud_player_total_sec_ <= 0 && !cloud_player_duration_.empty()) {
        cloud_player_total_sec_ = ParseDurationSeconds(cloud_player_duration_);
    }
    int time_y = title_y + 24;
    int left_w = land ? 196 : 118;
    int right_w = info_w - left_w;
    cloud_player_time_lbl_ = MakeLabel(root, "00:00 / --:--", info_x, time_y, left_w, 14,
                                       FONT_10, C_CYAN);
    cloud_player_remain_lbl_ = MakeLabel(root, "Sisa --:--", info_x + left_w, time_y, right_w, 14,
                                         FONT_10, C_MUTED, LV_TEXT_ALIGN_RIGHT);
    int bitrate_y = time_y + 15;
    cloud_player_bitrate_lbl_ = MakeLabel(root, "Opus --k / 40k", info_x, bitrate_y, info_w, 14,
                                          FONT_10, C_MUTED);

    auto ctl = [&](int x, int y, int w, int h, const char* sym, lv_color_t bg, lv_color_t fg,
                   int cmd) {
        lv_obj_t* b = lv_btn_create(root);
        lv_obj_set_pos(b, x, y);
        lv_obj_set_size(b, w, h);
        StyleButton(b, bg, C_BORDER, 12);
        lv_obj_t* l = lv_label_create(b);
        lv_obj_set_style_text_font(l, FONT_ICON, 0);
        lv_label_set_text(l, sym);
        lv_obj_set_style_text_color(l, fg, 0);
        lv_obj_center(l);
        lv_obj_set_user_data(b, (void*)(intptr_t)cmd);
        lv_obj_add_event_cb(b, [](lv_event_t* e) {
            auto* self = static_cast<NovaDisplay*>(lv_event_get_user_data(e));
            auto* target = static_cast<lv_obj_t*>(lv_event_get_target(e));
            if (!self || !target) return;
            int cmd = (int)(intptr_t)lv_obj_get_user_data(target);
            bool playing = self->callbacks_.is_online_playing &&
                           self->callbacks_.is_online_playing();
            if (cmd == 1) {
                if (playing) {
                    if (self->callbacks_.stop_online) self->callbacks_.stop_online();
                } else {
                    self->PlayCloudTrack(self->cloud_player_index_, false);
                    return;
                }
            } else if (cmd == 2 || cmd == 3) {
                int count = (int)self->cloud_items_.size();
                if (count == 0) {
                    self->ShowCloudPlayerToast("Tidak ada lagu");
                    return;
                }
                int idx = self->cloud_player_index_;
                if (idx < 0) {
                    self->ShowCloudPlayerToast("Tidak ada lagu");
                    return;
                }
                if (cmd == 2) {
                    if (idx <= 0) {
                        self->ShowCloudPlayerToast("Tidak ada lagu sebelumnya");
                        return;
                    }
                    idx--;
                } else {
                    if (idx >= count - 1) {
                        self->ShowCloudPlayerToast("Tidak ada lagu berikutnya");
                        return;
                    }
                    idx++;
                }
                self->PlayCloudTrack(idx, false);
                return;
            } else if (cmd == 4 || cmd == 5) {
                int vol = self->callbacks_.get_volume ? self->callbacks_.get_volume() : 75;
                vol = cmd == 5 ? std::min(100, vol + 5) : std::max(0, vol - 5);
                if (self->callbacks_.set_volume) self->callbacks_.set_volume(vol);
            }
            if (self->callbacks_.trigger_click) self->callbacks_.trigger_click();
            self->BuildCurrentPage();
        }, LV_EVENT_CLICKED, this);
        return l;
    };

    int ctl_y = land ? 178 : 240;
    int ctl_h = land ? 28 : 38;
    int cx = width_ / 2;
    cloud_player_play_lbl_ = ctl(cx - 20, ctl_y, 40, ctl_h,
                                 playing ? MATERIAL_SYMBOLS_PAUSE : MATERIAL_SYMBOLS_PLAY_ARROW,
                                 C_AMBER, C_BG, 1);
    ctl(cx - 66, ctl_y, 42, ctl_h, MATERIAL_SYMBOLS_SKIP_PREVIOUS, C_PANEL_2, C_TEXT, 2);
    ctl(cx + 26, ctl_y, 42, ctl_h, MATERIAL_SYMBOLS_SKIP_NEXT, C_PANEL_2, C_TEXT, 3);
    ctl(8, ctl_y, 38, ctl_h, MATERIAL_SYMBOLS_VOLUME_DOWN, C_PANEL_2, C_TEXT, 4);
    ctl(width_ - 46, ctl_y, 38, ctl_h, MATERIAL_SYMBOLS_VOLUME_UP, C_PANEL_2, C_TEXT, 5);

    cloud_player_timer_ = lv_timer_create([](lv_timer_t* t) {
        auto* self = static_cast<NovaDisplay*>(lv_timer_get_user_data(t));
        if (!self || self->GetCurrentPage() != PAGE_CLOUD_PLAYER) {
            if (self) self->cloud_player_timer_ = nullptr;
            lv_timer_del(t);
            return;
        }
        static unsigned frame = 0;
        bool playing = self->callbacks_.is_online_playing &&
                       self->callbacks_.is_online_playing();
        uint32_t now_ms = (uint32_t)(esp_timer_get_time() / 1000);
        if (playing) {
            if (!self->cloud_player_was_playing_) {
                self->cloud_player_last_ms_ = now_ms;
                self->cloud_player_was_playing_ = true;
            }
            uint32_t delta_ms = now_ms - self->cloud_player_last_ms_;
            if (delta_ms >= 1000) {
                int add = (int)(delta_ms / 1000);
                self->cloud_player_elapsed_sec_ += add;
                self->cloud_player_last_ms_ += (uint32_t)(add * 1000);
            }
            if (self->cloud_player_total_sec_ > 0 &&
                self->cloud_player_elapsed_sec_ > self->cloud_player_total_sec_) {
                self->cloud_player_elapsed_sec_ = self->cloud_player_total_sec_;
            }
        } else {
            self->cloud_player_was_playing_ = false;
        }
        if (self->cloud_player_ui_sec_ != self->cloud_player_elapsed_sec_ ||
            self->cloud_player_ui_total_ != self->cloud_player_total_sec_) {
            self->cloud_player_ui_sec_ = self->cloud_player_elapsed_sec_;
            self->cloud_player_ui_total_ = self->cloud_player_total_sec_;
            if (self->cloud_player_time_lbl_ && lv_obj_is_valid(self->cloud_player_time_lbl_)) {
                char buf[32];
                if (self->cloud_player_total_sec_ > 0) {
                    std::snprintf(buf, sizeof(buf), "%02d:%02d / %02d:%02d",
                                  self->cloud_player_elapsed_sec_ / 60,
                                  self->cloud_player_elapsed_sec_ % 60,
                                  self->cloud_player_total_sec_ / 60,
                                  self->cloud_player_total_sec_ % 60);
                } else {
                    std::snprintf(buf, sizeof(buf), "%02d:%02d / --:--",
                                  self->cloud_player_elapsed_sec_ / 60,
                                  self->cloud_player_elapsed_sec_ % 60);
                }
                lv_label_set_text(self->cloud_player_time_lbl_, buf);
            }
            if (self->cloud_player_remain_lbl_ && lv_obj_is_valid(self->cloud_player_remain_lbl_)) {
                char buf[24];
                if (self->cloud_player_total_sec_ > 0) {
                    int left = self->cloud_player_total_sec_ - self->cloud_player_elapsed_sec_;
                    if (left < 0) left = 0;
                    std::snprintf(buf, sizeof(buf), "Sisa %02d:%02d", left / 60, left % 60);
                } else {
                    std::snprintf(buf, sizeof(buf), "Sisa --:--");
                }
                lv_label_set_text(self->cloud_player_remain_lbl_, buf);
            }
        }
        if (self->cloud_player_bitrate_lbl_ && lv_obj_is_valid(self->cloud_player_bitrate_lbl_)) {
            std::string br = self->callbacks_.get_online_bitrate
                                 ? self->callbacks_.get_online_bitrate()
                                 : std::string();
            if (br.empty()) br = "--k";
            int vol = self->callbacks_.get_volume ? self->callbacks_.get_volume() : 75;
            if (br != self->cloud_player_ui_br_ || vol != self->cloud_player_ui_vol_) {
                self->cloud_player_ui_br_ = br;
                self->cloud_player_ui_vol_ = vol;
                char buf[48];
                std::snprintf(buf, sizeof(buf), "Opus %s / 40k  |  Vol %d%%",
                              br.c_str(), vol);
                lv_label_set_text(self->cloud_player_bitrate_lbl_, buf);
            }
        }
        const float phase = (frame++ % 120) * 0.05235988f;
        for (int i = 0; i < 17; ++i) {
            float wave = 0.5f + 0.5f * sinf(i * 1.41f - phase * 12);
            float beat = 0.65f + 0.35f * cosf(phase * 24 + i * 0.32f);
            int maxRows = self->cloud_player_bar_rows_;
            int height = playing ? 1 + int((maxRows - 1) * wave * beat) : 1;
            for (int j = 0; j < maxRows; ++j) {
                lv_obj_t* seg = self->cloud_player_bars_[i][j];
                if (!seg) continue;
                lv_obj_set_style_bg_opa(seg, j < height ? LV_OPA_COVER : LV_OPA_10, 0);
            }
        }
        if (self->cloud_player_play_lbl_ &&
            lv_obj_is_valid(self->cloud_player_play_lbl_)) {
            lv_label_set_text(self->cloud_player_play_lbl_,
                              playing ? MATERIAL_SYMBOLS_PAUSE : MATERIAL_SYMBOLS_PLAY_ARROW);
            lv_obj_center(self->cloud_player_play_lbl_);
        }
    }, 40, this);

    MakeBottomNav(root, PAGE_CLOUD_PLAYER);
}

// ============================================================================
// KALKULATOR SENTUH MODERN
// ============================================================================
