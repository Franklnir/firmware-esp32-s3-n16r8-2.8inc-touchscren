#include <esp_lvgl_port.h>
#include "application.h"
#include "button.h"
#include "chronchi/chronchi_alert.h"
#include "chronchi/chronchi_display.h"
#include "codecs/es8311_audio_codec.h"
#include "config.h"
#include "display/lcd_display.h"
#include "led/circular_strip.h"
#include "mcp_server.h"
#include "nova/pay_voice_assets.h"
#include "nova_display.h"
#include "settings.h"
#include "system_info.h"
#include "wifi_board.h"
#include <wifi_manager.h>
#include "youtube_audio_poller.h"
#if CONFIG_BT_ENABLED
#include "chronchi/chronchi_ble.h"
#endif
#include <esp_mac.h>
#include <esp_netif.h>
#include <esp_sntp.h>
#include <esp_wifi.h>

#include <driver/gpio.h>
#include <driver/i2c_master.h>
#include <driver/spi_common.h>
#include <driver/temperature_sensor.h>
#if CONFIG_IDF_TARGET_ESP32S3 && CONFIG_USJ_ENABLE_USB_SERIAL_JTAG
#include <driver/usb_serial_jtag.h>
#endif
#include <esp_adc/adc_cali.h>
#include <esp_adc/adc_cali_scheme.h>
#include <esp_adc/adc_oneshot.h>
#include <esp_attr.h>
#include <esp_heap_caps.h>
#include <esp_system.h>
#include <esp_lcd_ili9341.h>
#include <esp_lcd_panel_io.h>
#include <esp_lcd_panel_ops.h>
#include <esp_lcd_panel_vendor.h>
#include <esp_log.h>
#include <esp_timer.h>
#include <cJSON.h>
#include <freertos/FreeRTOS.h>
#include <freertos/idf_additions.h>
#include <freertos/task.h>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <ctime>
#include <functional>
#include <mutex>

#include <driver/sdmmc_host.h>
#include <esp_vfs_fat.h>
#include <dirent.h>
#include <sdmmc_cmd.h>
#include <sys/stat.h>

#define TAG "LCDWikiES3C28P"

// Preserved across software esp_restart() so in-place mode switches between
// XiaoZhi and Nova OS / Chronchi skip the power-on welcome screen.
RTC_NOINIT_ATTR static uint32_t s_skip_boot_welcome_magic;
constexpr uint32_t kSkipBootWelcomeMagic = 0x5A17BEEF;

class SdCardManager {
public:
    SdCardManager() = default;
    ~SdCardManager() { Unmount(); }

    bool Mount(bool format_if_unformatted = true) {
        if (mounted_)
            return true;

        ESP_LOGI("SdCard",
                 "Initializing MicroSD Card on SDIO 4-bit (CLK:%d, CMD:%d, D0:%d, D1:%d, D2:%d, "
                 "D3:%d)...",
                 SDMMC_PIN_CLK, SDMMC_PIN_CMD, SDMMC_PIN_D0, SDMMC_PIN_D1, SDMMC_PIN_D2,
                 SDMMC_PIN_D3);

        // Aktifkan internal pull-up resistor pada jalur bus SDMMC untuk integritas sinyal ESP32-S3
        gpio_pullup_en(SDMMC_PIN_CMD);
        gpio_pullup_en(SDMMC_PIN_D0);
        gpio_pullup_en(SDMMC_PIN_D1);
        gpio_pullup_en(SDMMC_PIN_D2);
        gpio_pullup_en(SDMMC_PIN_D3);

        sdmmc_host_t host = SDMMC_HOST_DEFAULT();
        host.max_freq_khz = SDMMC_FREQ_DEFAULT;  // 20MHz standard

        sdmmc_slot_config_t slot_config = SDMMC_SLOT_CONFIG_DEFAULT();
        slot_config.clk = SDMMC_PIN_CLK;
        slot_config.cmd = SDMMC_PIN_CMD;
        slot_config.d0 = SDMMC_PIN_D0;
        slot_config.d1 = SDMMC_PIN_D1;
        slot_config.d2 = SDMMC_PIN_D2;
        slot_config.d3 = SDMMC_PIN_D3;
        slot_config.width = 4;
        slot_config.flags |= SDMMC_SLOT_FLAG_INTERNAL_PULLUP;

        esp_vfs_fat_sdmmc_mount_config_t mount_config = {
            .format_if_mount_failed = format_if_unformatted,
            .max_files = 8,
            .allocation_unit_size = 16 * 1024,
            .disk_status_check_enable = false};

        // Percobaan 1: 4-bit SDIO Mode (High Speed 20MHz)
        esp_err_t ret =
            esp_vfs_fat_sdmmc_mount("/sdcard", &host, &slot_config, &mount_config, &card_);
        if (ret != ESP_OK) {
            ESP_LOGW("SdCard", "4-bit SD mount failed (%s), fallback ke 1-bit mode...",
                     esp_err_to_name(ret));
            slot_config.width = 1;
            ret = esp_vfs_fat_sdmmc_mount("/sdcard", &host, &slot_config, &mount_config, &card_);
        }
        if (ret != ESP_OK) {
            ESP_LOGW("SdCard",
                     "1-bit SD mount failed (%s), fallback ke low freq probing (400kHz)...",
                     esp_err_to_name(ret));
            host.max_freq_khz = SDMMC_FREQ_PROBING;
            slot_config.width = 1;
            ret = esp_vfs_fat_sdmmc_mount("/sdcard", &host, &slot_config, &mount_config, &card_);
        }

        if (ret == ESP_OK && card_) {
            mounted_ = true;
            uint64_t cap_mb =
                ((uint64_t)card_->csd.capacity * card_->csd.sector_size) / (1024 * 1024);
            ESP_LOGI("SdCard",
                     "MicroSD mounted successfully! Name: %s, Cap: %llu MB, Width: %d-bit",
                     card_->cid.name, (unsigned long long)cap_mb, (int)slot_config.width);

            // Buat folder khusus musik di SD card
            mkdir("/sdcard/music", 0777);

            // Tulis file selamat datang untuk memverifikasi kemampuan tulis ke MicroSD
            FILE* f = fopen("/sdcard/welcome.txt", "w");
            if (f) {
                fprintf(f, "MicroSD SDIO 4-Bit aktif di Nova OS!\nKapasitas: %llu MB\n",
                        (unsigned long long)cap_mb);
                fclose(f);
            }
            return true;
        }

        ESP_LOGW("SdCard", "MicroSD card not detected or mount failed: %s", esp_err_to_name(ret));
        card_ = nullptr;
        mounted_ = false;
        return false;
    }

    bool Format() {
        Unmount();
        ESP_LOGI("SdCard", "Memformat MicroSD ke FAT32...");
        return Mount(true);
    }

    void Unmount() {
        if (mounted_ || card_) {
            if (card_) {
                esp_vfs_fat_sdcard_unmount("/sdcard", card_);
                card_ = nullptr;
            }
            mounted_ = false;
            ESP_LOGI("SdCard", "MicroSD card unmounted");
        }
    }

    SdCardStatus GetStatus() {
        SdCardStatus st;
        if (!mounted_) {
            Mount();
        }

        st.mounted = mounted_;
        st.inserted = mounted_;
        if (!mounted_ || !card_) {
            st.error = "Tidak ada kartu terpasang";
            return st;
        }

        snprintf(st.card_name, sizeof(st.card_name), "%s", card_->cid.name);

        uint64_t total_bytes = 0, free_bytes = 0;
        if (esp_vfs_fat_info("/sdcard", &total_bytes, &free_bytes) == ESP_OK) {
            st.total_mb = total_bytes / (1024 * 1024);
            st.free_mb = free_bytes / (1024 * 1024);
        } else {
            st.total_mb = ((uint64_t)card_->csd.capacity * card_->csd.sector_size) / (1024 * 1024);
            st.free_mb = st.total_mb;
        }

        int count = 0;
        // Pindai folder /sdcard/music terlebih dahulu untuk lagu-lagu tersimpan
        DIR* mdir = opendir("/sdcard/music");
        if (mdir) {
            struct dirent* entry;
            while ((entry = readdir(mdir)) != nullptr) {
                if (entry->d_name[0] == '.')
                    continue;
                count++;
                if (st.files.size() < 64) {
                    std::string path = std::string("/sdcard/music/") + entry->d_name;
                    struct stat s;
                    size_t sz = 0;
                    if (stat(path.c_str(), &s) == 0) {
                        sz = s.st_size;
                    }
                    std::string disp_name = std::string("music/") + entry->d_name;
                    st.files.push_back({disp_name, sz});
                }
            }
            closedir(mdir);
        }

        DIR* dir = opendir("/sdcard");
        if (dir) {
            struct dirent* entry;
            while ((entry = readdir(dir)) != nullptr) {
                if (entry->d_name[0] == '.')
                    continue;
                if (strcmp(entry->d_name, "music") == 0)
                    continue;  // Sudah dipindai di atas
                count++;
                if (st.files.size() < 64) {
                    std::string path = std::string("/sdcard/") + entry->d_name;
                    struct stat s;
                    size_t sz = 0;
                    if (stat(path.c_str(), &s) == 0) {
                        sz = s.st_size;
                    }
                    st.files.push_back({entry->d_name, sz});
                }
            }
            closedir(dir);
            st.file_count = count;
        }
        return st;
    }

private:
    sdmmc_card_t* card_ = nullptr;
    bool mounted_ = false;
};

class TouchDriver {
public:
    TouchDriver() : dev_(nullptr) {}

    bool WriteReg(uint8_t reg, uint8_t val) {
        if (!dev_)
            return false;
        uint8_t buf[2] = {reg, val};
        return i2c_master_transmit(dev_, buf, 2, 20) == ESP_OK;
    }

    bool Init(i2c_master_bus_handle_t bus, uint8_t addr) {
        i2c_device_config_t cfg = {
            .dev_addr_length = I2C_ADDR_BIT_LEN_7,
            .device_address = addr,
            .scl_speed_hz = 400000,
            .scl_wait_us = 0,
            .flags = {},
        };
        if (i2c_master_bus_add_device(bus, &cfg, &dev_) != ESP_OK)
            return false;

        // Inisialisasi parameter register FT6336 agar responsif & sensitif
        WriteReg(0x00, 0x00);  // DEV_MODE: Normal operating mode
        WriteReg(0x80, 22);    // THGROUP: Touch threshold lebih sensitif untuk sentuhan ringan
        WriteReg(0x85, 20);    // THDIFF: Filter threshold
        WriteReg(0x86, 0x00);  // CTRL: Tetap aktif (hindari masuk sleep/idle premature)
        WriteReg(0x87, 10);    // TIME_ENTER_MONITOR: 10s sebelum monitor idle
        WriteReg(0x88, 12);    // PERIODACTIVE: 12ms active scan cycle (~80Hz)
        return true;
    }

    bool Read(bool& touched, uint16_t& x, uint16_t& y) {
        touched = false;
        x = y = 0;
        if (!dev_)
            return false;

        uint8_t reg = 0x02;
        uint8_t buf[5];
        esp_err_t err = i2c_master_transmit_receive(dev_, &reg, 1, buf, 5, 20);
        if (err != ESP_OK) {
            // Immediate retry once on transient I2C arbitration / stretch
            err = i2c_master_transmit_receive(dev_, &reg, 1, buf, 5, 20);
            if (err != ESP_OK)
                return false;
        }

        uint8_t points = buf[0] & 0x0F;
        uint8_t event_flag = (buf[1] >> 6) & 0x03;

        // Sentuhan valid jika points >= 1 dan points <= 2
        bool has_touch = (points >= 1 && points <= 2);
        if (!has_touch)
            return true;

        uint16_t raw_x = ((buf[1] & 0x0F) << 8) | buf[2];
        uint16_t raw_y = ((buf[3] & 0x0F) << 8) | buf[4];

        // Basic bounds check
        if (raw_x > 350 || raw_y > 350)
            return true;

        touched = true;
        x = raw_x;
        y = raw_y;
        return true;
    }

private:
    i2c_master_dev_handle_t dev_;
};

class LCDWikiBatteryMonitor {
public:
    LCDWikiBatteryMonitor(adc_unit_t adc_unit, adc_channel_t adc_channel, float r_upper,
                          float r_lower)
        : adc_unit_(adc_unit),
          adc_channel_(adc_channel),
          divider_ratio_((r_upper + r_lower) / r_lower) {
        adc_oneshot_unit_init_cfg_t init_config = {
            .unit_id = adc_unit_,
            .ulp_mode = ADC_ULP_MODE_DISABLE,
        };
        esp_err_t err = adc_oneshot_new_unit(&init_config, &adc_handle_);
        if (err != ESP_OK) {
            ESP_LOGE("LCDWikiBattery", "Failed to init ADC unit: %s", esp_err_to_name(err));
            return;
        }

        adc_oneshot_chan_cfg_t chan_config = {
            .atten = ADC_ATTEN_DB_12,
            .bitwidth = ADC_BITWIDTH_DEFAULT,
        };
        adc_oneshot_config_channel(adc_handle_, adc_channel_, &chan_config);

#if ADC_CALI_SCHEME_CURVE_FITTING_SUPPORTED
        adc_cali_curve_fitting_config_t cali_config = {
            .unit_id = adc_unit_,
            .chan = adc_channel_,
            .atten = ADC_ATTEN_DB_12,
            .bitwidth = ADC_BITWIDTH_DEFAULT,
        };
        if (adc_cali_create_scheme_curve_fitting(&cali_config, &cali_handle_) == ESP_OK) {
            calibrated_ = true;
            ESP_LOGI("LCDWikiBattery", "ADC Curve Fitting calibration initialized");
        }
#elif ADC_CALI_SCHEME_LINE_FITTING_SUPPORTED
        adc_cali_line_fitting_config_t cali_config = {
            .unit_id = adc_unit_,
            .atten = ADC_ATTEN_DB_12,
            .bitwidth = ADC_BITWIDTH_DEFAULT,
        };
        if (adc_cali_create_scheme_line_fitting(&cali_config, &cali_handle_) == ESP_OK) {
            calibrated_ = true;
            ESP_LOGI("LCDWikiBattery", "ADC Line Fitting calibration initialized");
        }
#endif
        if (!calibrated_) {
            ESP_LOGW("LCDWikiBattery", "ADC calibration not available, using linear approximation");
        }

        // Restore persistent battery level & calibration from NVS
        Settings b_set("battery", true);
        saved_soc_ = b_set.GetInt("last_soc", -1);
        saved_mv_ = b_set.GetInt("last_mv", -1);
        int cali_x1000 = b_set.GetInt("cali_x1000", 1000);
        if (cali_x1000 >= 500 && cali_x1000 <= 2000) {
            cali_factor_ = cali_x1000 / 1000.0f;
        }
        if (saved_soc_ >= 0) {
            ESP_LOGI("LCDWikiBattery",
                     "Restored persistent battery from NVS: %d%% (%dmV), CaliFactor=%.3f",
                     saved_soc_, saved_mv_, cali_factor_);
        }

        SampleTick(true);

        // Dedicated 1 Hz sampling timer so EMA filters, step detection, and trend analysis
        // run with deterministic timing regardless of active UI mode, LED toggle, or DND.
        esp_timer_create_args_t tmr_args = {
            .callback =
                [](void* arg) {
                    static_cast<LCDWikiBatteryMonitor*>(arg)->SampleTick(false);
                },
            .arg = this,
            .dispatch_method = ESP_TIMER_TASK,
            .name = "bat_mon_tmr",
            .skip_unhandled_events = true,
        };
        if (esp_timer_create(&tmr_args, &sample_timer_) == ESP_OK) {
            esp_timer_start_periodic(sample_timer_, 1000000ULL);
        }
    }

    ~LCDWikiBatteryMonitor() {
        if (sample_timer_) {
            esp_timer_stop(sample_timer_);
            esp_timer_delete(sample_timer_);
            sample_timer_ = nullptr;
        }
        SaveStateNow();
        if (cali_handle_) {
#if ADC_CALI_SCHEME_CURVE_FITTING_SUPPORTED
            adc_cali_delete_scheme_curve_fitting(cali_handle_);
#elif ADC_CALI_SCHEME_LINE_FITTING_SUPPORTED
            adc_cali_delete_scheme_line_fitting(cali_handle_);
#endif
        }
        if (adc_handle_) {
            adc_oneshot_del_unit(adc_handle_);
        }
    }

    static bool IsUsbHostConnected() {
#if CONFIG_IDF_TARGET_ESP32S3 && CONFIG_USJ_ENABLE_USB_SERIAL_JTAG
        return usb_serial_jtag_is_connected();
#else
        return false;
#endif
    }

    // Layer 1: Hardware Oversampling (32 samples) + ADC Factory Calibration + Divider + User
    // Calibration Factor
    float ReadRawVoltageMv() {
        if (!adc_handle_)
            return 0.0f;
        int raw_sum = 0;
        int valid_samples = 0;
        for (int i = 0; i < 32; i++) {
            int raw = 0;
            if (adc_oneshot_read(adc_handle_, adc_channel_, &raw) == ESP_OK) {
                raw_sum += raw;
                valid_samples++;
            }
        }
        if (valid_samples == 0)
            return 0.0f;
        int raw_avg = raw_sum / valid_samples;

        int pin_mv = 0;
        if (calibrated_ && cali_handle_) {
            adc_cali_raw_to_voltage(cali_handle_, raw_avg, &pin_mv);
        } else {
            pin_mv = (raw_avg * 3100) / 4095;
        }

        return (float)pin_mv * divider_ratio_ * cali_factor_;
    }

    // Layer 3: Physical Li-Ion Non-Linear Lookup Table (11-point piecewise linear interpolation)
    static int CalculateLiIonPercentage(int v_mv) {
        static const struct {
            int mv;
            int pct;
        } kVoltTable[11] = {{3300, 0},  {3500, 5},  {3600, 10}, {3680, 20}, {3740, 30}, {3800, 45},
                            {3870, 60}, {3950, 75}, {4050, 88}, {4150, 96}, {4200, 100}};

        if (v_mv <= kVoltTable[0].mv)
            return 0;
        if (v_mv >= kVoltTable[10].mv)
            return 100;

        for (int i = 0; i < 10; i++) {
            if (v_mv >= kVoltTable[i].mv && v_mv <= kVoltTable[i + 1].mv) {
                int delta_v = kVoltTable[i + 1].mv - kVoltTable[i].mv;
                int delta_p = kVoltTable[i + 1].pct - kVoltTable[i].pct;
                float ratio = (float)(v_mv - kVoltTable[i].mv) / (float)delta_v;
                return kVoltTable[i].pct + (int)std::round(ratio * delta_p);
            }
        }
        return 0;
    }

    // Layer 4A: Dynamic Charger IR Drop Compensation (tapering saat mendekati 4.20V pada fase CV)
    static int GetCompensatedVoltageMv(int v_mv, bool charging) {
        if (!charging)
            return v_mv;
        const int kMaxOffsetMv = 150;  // Rata-rata lonjakan IR Drop saat arus cas masuk (~0.15V)
        if (v_mv >= 4200)
            return v_mv;  // Saat 4.20V (CV penuh), arus cas mendekati 0
        if (v_mv > 4000) {
            // Tapering bertahap antara 4000mV s/d 4200mV
            float scale = (4200.0f - (float)v_mv) / 200.0f;
            return v_mv - (int)(kMaxOffsetMv * scale);
        }
        return v_mv - kMaxOffsetMv;
    }

    void Update(bool force = false) {
        if (force) {
            SampleTick(true);
        }
        PersistStateIfNeeded();
    }

    void SaveStateNow() {
        std::lock_guard<std::mutex> lock(mutex_);
        if (displayed_percentage_ >= 0) {
            Settings b_set("battery", true);
            b_set.SetInt("last_soc", displayed_percentage_);
            b_set.SetInt("last_mv", (int)std::lround(slow_voltage_mv_));
            last_saved_soc_ = displayed_percentage_;
            ESP_LOGI("LCDWikiBattery", "Saved battery state to NVS: %d%% (%dmV)",
                     displayed_percentage_, (int)std::lround(slow_voltage_mv_));
        }
    }

    bool IsCharging() {
        PersistStateIfNeeded();
        std::lock_guard<std::mutex> lock(mutex_);
        return is_charging_;
    }

    bool IsDischarging() { return !IsCharging(); }

    int GetBatteryLevel() {
        PersistStateIfNeeded();
        std::lock_guard<std::mutex> lock(mutex_);
        return std::clamp(displayed_percentage_, 0, 100);
    }

    int GetVoltageMv() const { return last_voltage_mv_.load(); }

    int GetRawAdc() const {
        if (!adc_handle_)
            return 0;
        int raw = 0;
        adc_oneshot_read(adc_handle_, adc_channel_, &raw);
        return raw;
    }

    void SetCalibrationFactor(float factor) {
        if (factor >= 0.5f && factor <= 2.0f) {
            std::lock_guard<std::mutex> lock(mutex_);
            cali_factor_ = factor;
            Settings b_set("battery", true);
            b_set.SetInt("cali_x1000", (int)(factor * 1000.0f + 0.5f));
            ESP_LOGI("LCDWikiBattery", "Calibration factor updated: %.4f", factor);
        }
    }

    float GetCalibrationFactor() const { return cali_factor_; }

private:
    static constexpr int kStepBufSize = 10;   // 10s @ 1Hz sliding buffer for step detection
    static constexpr int kTrendBufSize = 15;  // 30s @ 0.5Hz sliding buffer for trend analysis

    void ResetDetectorsLocked(float seed_mv) {
        step_buf_[0] = seed_mv;
        step_idx_ = 1;
        step_count_ = 1;
        trend_count_ = 0;
        trend_idx_ = 0;
        trend_tick_div_ = 0;
        charge_confirm_ticks_ = 0;
        discharge_confirm_ticks_ = 0;
        high_v_ticks_ = 0;
    }

    void PushStepSampleLocked(float mv) {
        step_buf_[step_idx_] = mv;
        step_idx_ = (step_idx_ + 1) % kStepBufSize;
        if (step_count_ < kStepBufSize) {
            step_count_++;
        }
    }

    // Offset 0 = newest sample, offset 1 = 1s ago, etc.
    float GetStepSampleLocked(int age_back) const {
        int idx = (step_idx_ - 1 - age_back + kStepBufSize * 2) % kStepBufSize;
        return step_buf_[idx];
    }

    void PushTrendSampleLocked(float mv) {
        trend_buf_[trend_idx_] = mv;
        trend_idx_ = (trend_idx_ + 1) % kTrendBufSize;
        if (trend_count_ < kTrendBufSize) {
            trend_count_++;
        }
    }

    // index 0 = oldest sample in trend buffer, index (trend_count_-1) = newest
    float GetTrendSampleOldestLocked(int offset_from_oldest) const {
        int oldest_idx = (trend_idx_ - trend_count_ + kTrendBufSize) % kTrendBufSize;
        int idx = (oldest_idx + offset_from_oldest) % kTrendBufSize;
        return trend_buf_[idx];
    }

    void PersistStateIfNeeded() {
        int soc_to_save = -1;
        int mv_to_save = 0;
        uint32_t now = esp_timer_get_time() / 1000;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            if (displayed_percentage_ >= 0 && displayed_percentage_ != last_saved_soc_) {
                if (last_nvs_save_ms_ == 0 || (now - last_nvs_save_ms_ >= 60000)) {
                    last_nvs_save_ms_ = now;
                    last_saved_soc_ = displayed_percentage_;
                    soc_to_save = displayed_percentage_;
                    mv_to_save = (int)std::lround(slow_voltage_mv_);
                }
            }
        }
        if (soc_to_save >= 0) {
            Settings b_set("battery", true);
            b_set.SetInt("last_soc", soc_to_save);
            b_set.SetInt("last_mv", mv_to_save);
        }
    }

    void SampleTick(bool force) {
        if (!adc_handle_)
            return;
        std::lock_guard<std::mutex> lock(mutex_);

        uint32_t now = esp_timer_get_time() / 1000;
        if (!force && last_update_ms_ > 0 && (now - last_update_ms_) < 400) {
            return;
        }
        last_update_ms_ = now;

        // Layer 1: Baca tegangan rata-rata oversampled
        float raw_vbat_mv = ReadRawVoltageMv();
        if (raw_vbat_mv <= 0.0f)
            return;

        // Tunggu >=120ms setelah boot agar tick hook SOF USB Serial/JTAG sudah akurat
        bool usb_host = (now >= 120) && IsUsbHostConnected();

        // Inisialisasi awal saat boot
        if (!initial_detected_) {
            initial_detected_ = true;
            fast_voltage_mv_ = raw_vbat_mv;
            slow_voltage_mv_ = raw_vbat_mv;
            prev_raw_mv_ = raw_vbat_mv;
            last_voltage_mv_ = (int)std::lround(slow_voltage_mv_);

            usb_was_connected_ = usb_host;
            // Saat boot: USB Host (PC) langsung charging; atau tegangan >= 4165mV (TP4054 aktif /
            // no-battery float)
            is_charging_ = usb_host || (raw_vbat_mv >= 4165.0f);
            ResetDetectorsLocked(raw_vbat_mv);

            int comp_v = GetCompensatedVoltageMv((int)std::lround(slow_voltage_mv_), is_charging_);
            int init_pct = CalculateLiIonPercentage(comp_v);

            // Anti-sag boot: Jika tersimpan di NVS dan selisih wajar, pertahankan level tersimpan
            if (saved_soc_ >= 0 && saved_soc_ <= 100) {
                if (!is_charging_) {
                    if (init_pct <= saved_soc_ && init_pct >= saved_soc_ - 15) {
                        displayed_percentage_ = saved_soc_;
                    } else {
                        displayed_percentage_ = init_pct;
                    }
                } else {
                    displayed_percentage_ = std::max(init_pct, saved_soc_);
                }
            } else {
                displayed_percentage_ = init_pct;
            }

            last_percent_step_ms_ = now;
            ESP_LOGI("LCDWikiBattery", "Initial battery state: Vbat=%dmV, %s (usb=%d), SoC=%d%%",
                     (int)std::lround(slow_voltage_mv_), is_charging_ ? "Charging" : "Discharging",
                     usb_host ? 1 : 0, displayed_percentage_);
            return;
        }

        // Layer 2: Dual EMA Filter (deterministic 1 Hz)
        fast_voltage_mv_ = (0.50f * raw_vbat_mv) + (0.50f * fast_voltage_mv_);
        slow_voltage_mv_ = (0.15f * raw_vbat_mv) + (0.85f * slow_voltage_mv_);

        PushStepSampleLocked(raw_vbat_mv);

        // Hitung rata-rata 2 detik terbaru vs baseline 4..7 detik lalu (tidak terpotong saat plug)
        float recent_avg = (step_count_ >= 2)
                               ? (GetStepSampleLocked(0) + GetStepSampleLocked(1)) * 0.5f
                               : raw_vbat_mv;
        float older_avg = recent_avg;
        bool has_older_ref = (step_count_ >= 4);
        if (has_older_ref) {
            int older_start = (step_count_ >= 6) ? 4 : 2;
            int older_end = std::min(step_count_ - 1, older_start + 3);
            float sum = 0.0f;
            int cnt = 0;
            for (int a = older_start; a <= older_end; a++) {
                sum += GetStepSampleLocked(a);
                cnt++;
            }
            if (cnt > 0) {
                older_avg = sum / (float)cnt;
            }
        }

        // Layer 3: Hybrid Charging State Machine (USB Host SOF + Switch-ON Probe + Step + Trend)
        if (usb_host) {
            // Prioritas 1: Terhubung ke USB Host (PC/Laptop) -> VBUS 5V 100% hadir
            if (!is_charging_) {
                is_charging_ = true;
                last_percent_step_ms_ = now;
                ResetDetectorsLocked(raw_vbat_mv);
                ESP_LOGI("LCDWikiBattery", "⚡ Charger connected (USB Host)! Vbat=%dmV",
                         (int)std::lround(raw_vbat_mv));
            }
            usb_was_connected_ = true;
            switch_probe_active_ = false;

            // Jika saklar baterai baru di-ON-kan saat tercolok PC (drop dari float >=4140mV ke
            // tegangan baterai asli), resync SoC agar tidak mentok di 100%
            if (prev_raw_mv_ >= 4140.0f && raw_vbat_mv <= prev_raw_mv_ - 90.0f &&
                raw_vbat_mv < 4100.0f) {
                slow_voltage_mv_ = raw_vbat_mv;
                fast_voltage_mv_ = raw_vbat_mv;
                ResetDetectorsLocked(raw_vbat_mv);
                need_soc_resync_ticks_ = 2;
                ESP_LOGI("LCDWikiBattery",
                         "🔋 Battery switch ON detected on USB Host (%.0f -> %.0fmV), resyncing SoC",
                         prev_raw_mv_, raw_vbat_mv);
            } else if (need_soc_resync_ticks_ > 0) {
                need_soc_resync_ticks_--;
                if (need_soc_resync_ticks_ == 0) {
                    slow_voltage_mv_ = recent_avg;
                    int comp_v = GetCompensatedVoltageMv((int)std::lround(recent_avg), true);
                    displayed_percentage_ = CalculateLiIonPercentage(comp_v);
                    last_percent_step_ms_ = now;
                    ESP_LOGI("LCDWikiBattery", "SoC resynced on USB Host: Vbat=%dmV -> %d%%",
                             (int)std::lround(recent_avg), displayed_percentage_);
                }
            }
        } else if (usb_was_connected_) {
            // Baru dicabut dari USB Host -> langsung Discharging (kecuali masih di float >=4165mV)
            usb_was_connected_ = false;
            switch_probe_active_ = false;
            need_soc_resync_ticks_ = 0;
            if (is_charging_ && raw_vbat_mv < 4165.0f) {
                is_charging_ = false;
                last_percent_step_ms_ = now;
                ResetDetectorsLocked(raw_vbat_mv);
                ESP_LOGI("LCDWikiBattery", "🔋 Charger disconnected (USB Host unplugged)! Vbat=%dmV",
                         (int)std::lround(raw_vbat_mv));
            }
        } else {
            // Adaptor dinding / Powerbank / Baterai (tanpa SOF USB)
            if (recent_avg >= 4165.0f) {
                high_v_ticks_++;
            } else {
                high_v_ticks_ = 0;
            }

            if (is_charging_ && switch_probe_active_) {
                // Sedang memverifikasi drop dari tegangan float (>=4140mV):
                // Saklar baterai baru di-ON-kan (tegangan akan stabil/naik dicas TP4054)
                // vs Kabel USB benar-benar dicabut (tegangan terus turun dibebani ESP32+LCD)
                switch_probe_ticks_++;
                if (switch_probe_ticks_ == 2) {
                    probe_anchor_mv_ = recent_avg;
                } else if (switch_probe_ticks_ >= 3) {
                    if (recent_avg >= probe_anchor_mv_ + 6.0f) {
                        switch_probe_active_ = false;
                        slow_voltage_mv_ = recent_avg;
                        int comp_v = GetCompensatedVoltageMv((int)std::lround(recent_avg), true);
                        displayed_percentage_ = CalculateLiIonPercentage(comp_v);
                        last_percent_step_ms_ = now;
                        ResetDetectorsLocked(recent_avg);
                        ESP_LOGI("LCDWikiBattery",
                                 "⚡ Switch-ON confirmed while charging (rising +%.1fmV, Vbat=%dmV, "
                                 "SoC=%d%%)",
                                 recent_avg - probe_anchor_mv_, (int)std::lround(recent_avg),
                                 displayed_percentage_);
                    } else if (recent_avg <= probe_anchor_mv_ - 12.0f) {
                        switch_probe_active_ = false;
                        is_charging_ = false;
                        last_percent_step_ms_ = now;
                        ResetDetectorsLocked(recent_avg);
                        ESP_LOGI("LCDWikiBattery",
                                 "🔋 Charger disconnected (post-drop sag %.1fmV, Vbat=%dmV)",
                                 recent_avg - probe_anchor_mv_, (int)std::lround(recent_avg));
                    } else if (switch_probe_ticks_ >= 8) {
                        switch_probe_active_ = false;
                        bool steady_on_charger =
                            (recent_avg >= 4165.0f) ||
                            ((recent_avg >= probe_anchor_mv_ - 2.5f) &&
                             ((probe_pre_drop_mv_ - probe_anchor_mv_) >= 100.0f ||
                              probe_anchor_mv_ >= 4100.0f));
                        if (steady_on_charger) {
                            slow_voltage_mv_ = recent_avg;
                            int comp_v =
                                GetCompensatedVoltageMv((int)std::lround(recent_avg), true);
                            displayed_percentage_ = CalculateLiIonPercentage(comp_v);
                            last_percent_step_ms_ = now;
                            ResetDetectorsLocked(recent_avg);
                            ESP_LOGI("LCDWikiBattery",
                                     "⚡ Switch-ON confirmed while charging (steady Vbat=%dmV, "
                                     "SoC=%d%%)",
                                     (int)std::lround(recent_avg), displayed_percentage_);
                        } else {
                            is_charging_ = false;
                            last_percent_step_ms_ = now;
                            ResetDetectorsLocked(recent_avg);
                            ESP_LOGI("LCDWikiBattery",
                                     "🔋 Charger disconnected after probe (Vbat=%dmV)",
                                     (int)std::lround(recent_avg));
                        }
                    }
                }
            } else {
                if (!is_charging_) {
                    // 1. High-voltage anchor (TP4054 aktif / float)
                    if (high_v_ticks_ >= 2) {
                        is_charging_ = true;
                        last_percent_step_ms_ = now;
                        ResetDetectorsLocked(recent_avg);
                        ESP_LOGI("LCDWikiBattery",
                                 "⚡ Charger connected (High-V anchor %dmV)!",
                                 (int)std::lround(recent_avg));
                    } else if (has_older_ref) {
                        // 2. Step-UP detector (colok adaptor / powerbank)
                        float step_delta = recent_avg - older_avg;
                        if (step_delta >= 45.0f) {
                            charge_confirm_ticks_++;
                            if (charge_confirm_ticks_ >= 2) {
                                is_charging_ = true;
                                last_percent_step_ms_ = now;
                                ResetDetectorsLocked(recent_avg);
                                ESP_LOGI("LCDWikiBattery",
                                         "⚡ Charger connected (Step-UP +%.1fmV, Vbat=%dmV)!",
                                         step_delta, (int)std::lround(recent_avg));
                            }
                        } else {
                            charge_confirm_ticks_ = 0;
                        }
                    }
                } else {
                    // Sedang charging (adaptor/powerbank): cek apakah drop dari float (saklar ON)
                    // atau drop normal (cabut charger)
                    bool drop_from_float =
                        (prev_raw_mv_ >= 4140.0f && raw_vbat_mv <= prev_raw_mv_ - 80.0f) ||
                        (has_older_ref && older_avg >= 4140.0f &&
                         (recent_avg - older_avg) <= -65.0f);

                    if (drop_from_float) {
                        switch_probe_active_ = true;
                        switch_probe_ticks_ = 0;
                        probe_pre_drop_mv_ =
                            std::max(prev_raw_mv_, has_older_ref ? older_avg : prev_raw_mv_);
                        probe_anchor_mv_ = raw_vbat_mv;
                        slow_voltage_mv_ = raw_vbat_mv;
                        fast_voltage_mv_ = raw_vbat_mv;
                        ResetDetectorsLocked(raw_vbat_mv);
                        ESP_LOGI("LCDWikiBattery",
                                 "Drop from float detected (%.0f -> %.0fmV), probing switch-ON vs "
                                 "unplug...",
                                 probe_pre_drop_mv_, raw_vbat_mv);
                    } else if (has_older_ref) {
                        float step_delta = recent_avg - older_avg;
                        if (step_delta <= -50.0f) {
                            discharge_confirm_ticks_++;
                            if (discharge_confirm_ticks_ >= 2) {
                                is_charging_ = false;
                                last_percent_step_ms_ = now;
                                ResetDetectorsLocked(recent_avg);
                                ESP_LOGI("LCDWikiBattery",
                                         "🔋 Charger disconnected (Step-DOWN %.1fmV, Vbat=%dmV)",
                                         step_delta, (int)std::lround(recent_avg));
                            }
                        } else {
                            discharge_confirm_ticks_ = 0;
                        }
                    }
                }

                // 3. Windowed Trend Detector (setiap 2 detik, rentang hingga 30 detik)
                // Menangkap adaptor yang sudah tercolok sejak boot atau baterai dengan ESR rendah
                if (!switch_probe_active_) {
                    trend_tick_div_++;
                    if (trend_tick_div_ >= 2) {
                        trend_tick_div_ = 0;
                        PushTrendSampleLocked(recent_avg);

                        if (trend_count_ >= 8) {
                            float old3 = (GetTrendSampleOldestLocked(0) +
                                          GetTrendSampleOldestLocked(1) +
                                          GetTrendSampleOldestLocked(2)) /
                                         3.0f;
                            float new3 = (GetTrendSampleOldestLocked(trend_count_ - 3) +
                                          GetTrendSampleOldestLocked(trend_count_ - 2) +
                                          GetTrendSampleOldestLocked(trend_count_ - 1)) /
                                         3.0f;
                            float net_trend = new3 - old3;

                            int inc_cnt = 0;
                            int dec_cnt = 0;
                            for (int i = 1; i < trend_count_; i++) {
                                float d = GetTrendSampleOldestLocked(i) -
                                          GetTrendSampleOldestLocked(i - 1);
                                if (d >= 2.0f)
                                    inc_cnt++;
                                else if (d <= -2.0f)
                                    dec_cnt++;
                            }

                            if (!is_charging_) {
                                if (net_trend >= 14.0f && inc_cnt >= 4 && dec_cnt <= 2 &&
                                    recent_avg >= 3450.0f) {
                                    is_charging_ = true;
                                    last_percent_step_ms_ = now;
                                    ResetDetectorsLocked(recent_avg);
                                    ESP_LOGI("LCDWikiBattery",
                                             "⚡ Charger connected (Rising Trend +%.1fmV, inc=%d, "
                                             "dec=%d, Vbat=%dmV)",
                                             net_trend, inc_cnt, dec_cnt,
                                             (int)std::lround(recent_avg));
                                }
                            } else {
                                if ((recent_avg < 4120.0f && net_trend <= -22.0f && dec_cnt >= 5 &&
                                     inc_cnt <= 1) ||
                                    (recent_avg < 3400.0f && net_trend <= 0.0f)) {
                                    is_charging_ = false;
                                    last_percent_step_ms_ = now;
                                    ResetDetectorsLocked(recent_avg);
                                    ESP_LOGI("LCDWikiBattery",
                                             "🔋 Charger disconnected (Falling Trend %.1fmV, "
                                             "inc=%d, dec=%d, Vbat=%dmV)",
                                             net_trend, inc_cnt, dec_cnt,
                                             (int)std::lround(recent_avg));
                                }
                            }
                        }
                    }
                }
            }
        }

        prev_raw_mv_ = raw_vbat_mv;
        last_voltage_mv_ = (int)std::lround(slow_voltage_mv_);

        // Layer 4C: Slew-Rate Limiter (Anti-Lonjakan Persentase)
        int comp_v = GetCompensatedVoltageMv((int)std::lround(slow_voltage_mv_), is_charging_);
        int target_perc = CalculateLiIonPercentage(comp_v);

        if (is_charging_) {
            // SAAT DICAS: Persentase TIDAK BOLEH turun (kecuali saat resync saklar ON),
            // dan hanya boleh naik maksimal +1% tiap 15 detik
            if (target_perc > displayed_percentage_) {
                if (now - last_percent_step_ms_ >= 15000) {
                    displayed_percentage_++;
                    last_percent_step_ms_ = now;
                }
            }
        } else {
            // SAAT PAKAI BATERAI: Persentase TIDAK BOLEH naik sendiri.
            // Turun maksimal 1% tiap 10 detik untuk meredam voltage sag saat Wi-Fi tx / audio keras
            if (target_perc < displayed_percentage_) {
                if (now - last_percent_step_ms_ >= 10000) {
                    displayed_percentage_--;
                    last_percent_step_ms_ = now;
                }
            } else if (target_perc > displayed_percentage_ + 4) {
                // Recovery jika beban berat berakhir: naik sangat lambat (30 detik per 1%)
                if (now - last_percent_step_ms_ >= 30000) {
                    displayed_percentage_++;
                    last_percent_step_ms_ = now;
                }
            }
        }
        displayed_percentage_ = std::clamp(displayed_percentage_, 0, 100);
    }

    adc_unit_t adc_unit_;
    adc_channel_t adc_channel_;
    float divider_ratio_;
    float cali_factor_ = 1.0f;
    adc_oneshot_unit_handle_t adc_handle_ = nullptr;
    adc_cali_handle_t cali_handle_ = nullptr;
    esp_timer_handle_t sample_timer_ = nullptr;
    bool calibrated_ = false;

    float fast_voltage_mv_ = 0.0f;
    float slow_voltage_mv_ = 0.0f;
    float prev_raw_mv_ = 0.0f;
    std::atomic<int> last_voltage_mv_{0};

    float step_buf_[kStepBufSize] = {0.0f};
    int step_idx_ = 0;
    int step_count_ = 0;

    float trend_buf_[kTrendBufSize] = {0.0f};
    int trend_idx_ = 0;
    int trend_count_ = 0;
    int trend_tick_div_ = 0;

    int charge_confirm_ticks_ = 0;
    int discharge_confirm_ticks_ = 0;
    int high_v_ticks_ = 0;
    bool usb_was_connected_ = false;
    int need_soc_resync_ticks_ = 0;

    bool switch_probe_active_ = false;
    int switch_probe_ticks_ = 0;
    float probe_pre_drop_mv_ = 0.0f;
    float probe_anchor_mv_ = 0.0f;

    int displayed_percentage_ = -1;
    bool is_charging_ = false;
    bool initial_detected_ = false;

    uint32_t last_update_ms_ = 0;
    uint32_t last_percent_step_ms_ = 0;
    uint32_t last_nvs_save_ms_ = 0;
    int last_saved_soc_ = -1;
    int saved_soc_ = -1;
    int saved_mv_ = -1;
    std::mutex mutex_;
};

static bool IsDndActiveNow() {
    Settings s("nova", false);
    if (s.GetInt("dnd_en", 0) != 0) {
        return true;
    }
    if (s.GetInt("dnd_sched", 0) != 0) {
        time_t now = time(nullptr);
        struct tm info{};
        localtime_r(&now, &info);
        if (info.tm_year > (2020 - 1900)) {
            int start_h = s.GetInt("dnd_start", 22) % 24;
            int end_h = s.GetInt("dnd_end", 6) % 24;
            int h = info.tm_hour;
            if (start_h < end_h) {
                return (h >= start_h && h < end_h);
            } else if (start_h > end_h) {
                return (h >= start_h || h < end_h);
            } else {
                return (h == start_h);
            }
        }
    }
    return false;
}

class LCDWikiLed : public CircularStrip {
public:
    LCDWikiLed(gpio_num_t gpio, uint16_t max_leds) : CircularStrip(gpio, max_leds) {
        Settings b_set("battery", true);
        use_blue_for_full_ = (b_set.GetInt("full_color", 0) == 1);
    }

    void SetBatteryMonitor(LCDWikiBatteryMonitor* monitor) { battery_monitor_ = monitor; }

    void SetFullChargeColor(bool use_blue) {
        use_blue_for_full_ = use_blue;
        Settings b_set("battery", true);
        b_set.SetInt("full_color", use_blue ? 1 : 0);
        if (current_visual_ == kVisualFull) {
            current_visual_ = kVisualNone;
            UpdateChargingLed();
        }
    }

    bool IsUsingBlueForFull() const { return use_blue_for_full_; }

    void OnStateChanged() override {
        auto& app = Application::GetInstance();
        auto device_state = app.GetDeviceState();
        if (device_state == kDeviceStateIdle || device_state == kDeviceStateStarting) {
            UpdateChargingLed();
            return;
        }

        // Interaksi AI aktif (Mendengarkan, Berbicara, Menghubungkan, Konfigurasi Wi-Fi, dsb.):
        // Tampilkan animasi status standar XiaoZhi
        current_visual_ = kVisualNone;
        CircularStrip::OnStateChanged();
    }

    void CheckChargingLedUpdate() {
        if (esp_timer_get_time() < notif_led_until_us_) {
            return;
        }
        auto& app = Application::GetInstance();
        auto device_state = app.GetDeviceState();
        if (device_state == kDeviceStateIdle || device_state == kDeviceStateStarting) {
            UpdateChargingLed();
        }
    }

    void RefreshLedConfig() {
        current_visual_ = kVisualNone;
        Settings s("nova", false);
        bool en = s.GetInt("led_en", 1) != 0;
        if (!en || IsDndActiveNow()) {
            SetAllColor({0, 0, 0});
            return;
        }
        CheckChargingLedUpdate();
    }

    void FlashNotificationLed() {
        Settings s("nova", false);
        if (s.GetInt("led_en", 1) == 0 || s.GetInt("led_notif", 1) == 0 || IsDndActiveNow()) {
            return;
        }
        int bri = s.GetInt("led_bri", 75);
        int cidx = s.GetInt("led_color", 0);
        notif_led_until_us_ = esp_timer_get_time() + 5000000LL;  // Lindungi kedipan notif 5 detik saat charging
        current_visual_ = kVisualNone;
        Blink(ScaleColor(GetPresetColor(cidx), bri), 250);
    }

private:
    LCDWikiBatteryMonitor* battery_monitor_ = nullptr;
    enum ChargingVisualState { kVisualNone, kVisualCharging, kVisualFull, kVisualStandby };
    ChargingVisualState current_visual_ = kVisualNone;
    bool use_blue_for_full_ = false;
    int64_t notif_led_until_us_ = 0;

    static StripColor GetPresetColor(int idx) {
        switch (idx) {
            case 1:
                return StripColor{0, 120, 255};  // Biru
            case 2:
                return StripColor{34, 197, 94};  // Hijau
            case 3:
                return StripColor{239, 68, 68};  // Merah
            case 4:
                return StripColor{168, 85, 247};  // Ungu
            case 5:
                return StripColor{245, 158, 11};  // Kuning
            case 0:
            default:
                return StripColor{0, 229, 255};  // Cyan
        }
    }

    static StripColor ScaleColor(StripColor c, int bri_pct) {
        if (bri_pct < 5)
            bri_pct = 5;
        if (bri_pct > 100)
            bri_pct = 100;
        return StripColor{(uint8_t)((c.red * bri_pct) / 100), (uint8_t)((c.green * bri_pct) / 100),
                          (uint8_t)((c.blue * bri_pct) / 100)};
    }

    void UpdateChargingLed() {
        Settings s("nova", false);
        bool led_en = s.GetInt("led_en", 1) != 0;
        int led_bri = s.GetInt("led_bri", 75);
        int led_col = s.GetInt("led_color", 0);
        bool led_chg = s.GetInt("led_chg", 1) != 0;
        bool led_stdby = s.GetInt("led_stdby", 0) != 0;

        if (!led_en || IsDndActiveNow()) {
            if (current_visual_ != kVisualNone) {
                current_visual_ = kVisualNone;
                SetAllColor({0, 0, 0});
            }
            return;
        }

        StripColor standby_col = ScaleColor(GetPresetColor(led_col), led_bri);

        if (!battery_monitor_) {
            if (led_stdby) {
                current_visual_ = kVisualStandby;
                SetAllColor(standby_col);
            } else if (current_visual_ != kVisualNone) {
                current_visual_ = kVisualNone;
                SetAllColor({0, 0, 0});
            }
            return;
        }

        bool charging = battery_monitor_->IsCharging();
        int level = battery_monitor_->GetBatteryLevel();
        int mv = battery_monitor_->GetVoltageMv();
        bool is_full = charging && (level >= 100 || mv >= 4190);

        if (charging && led_chg) {
            if (is_full) {
                if (current_visual_ != kVisualFull) {
                    current_visual_ = kVisualFull;
                    StripColor full_color =
                        use_blue_for_full_ ? StripColor{0, 120, 255} : StripColor{0, 255, 0};
                    SetAllColor(ScaleColor(full_color, led_bri));
                }
            } else {
                if (current_visual_ != kVisualCharging) {
                    current_visual_ = kVisualCharging;
                    Blink(ScaleColor({255, 0, 0}, led_bri), 500);
                }
            }
        } else if (led_stdby) {
            current_visual_ = kVisualStandby;
            SetAllColor(standby_col);
        } else {
            if (current_visual_ != kVisualNone) {
                current_visual_ = kVisualNone;
                SetAllColor({0, 0, 0});
            }
        }
    }
};

// Lightweight playlist fetcher for the Nova "Cloud" music page.
// Playback/streaming/auth remain owned by YouTubeAudioPoller; this class only
// reads the existing playlist API using the same device identity headers.
class CloudPlaylistFetcher {
public:
    void Refresh() {
        if (fetching_.exchange(true)) {
            return;
        }
        BaseType_t result =
            xTaskCreateWithCaps(&CloudPlaylistFetcher::Task, "cloud_playlist", 8192, this, 2,
                                nullptr, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
        if (result != pdPASS) {
            fetching_ = false;
            SetError("Gagal memulai pengambilan playlist.");
            ESP_LOGE(TAG, "Cloud playlist task creation failed (free_internal=%u)",
                     (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL));
        }
    }

    std::vector<OnlineSongItem> GetItems() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return items_;
    }

    bool IsFetching() const { return fetching_.load(); }

    std::string GetError() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return error_;
    }

private:
    static void Task(void* arg) {
        static_cast<CloudPlaylistFetcher*>(arg)->Fetch();
        vTaskDeleteWithCaps(nullptr);
    }

    void SetError(const std::string& error) {
        std::lock_guard<std::mutex> lock(mutex_);
        error_ = error;
    }

    void Fetch() {
        std::string base = YouTubeAudioPoller::GetBaseUrl();
        if (base.empty()) {
            SetError("Domain server belum diatur di portal.");
            fetching_ = false;
            return;
        }
        while (!base.empty() && base.back() == '/') {
            base.pop_back();
        }

        // TLS certificate validation needs a valid RTC from SNTP. Nova can
        // request the playlist very early after Wi-Fi connects, before the
        // first SNTP sync, which otherwise fails the TLS handshake.
        for (int i = 0; i < 20 && time(nullptr) < 1700000000; ++i) {
            vTaskDelay(pdMS_TO_TICKS(500));
        }

        std::string mac = SystemInfo::GetMacAddress();
        std::string chip = CONFIG_IDF_TARGET;
        std::string url = base + "/api/v1/playlist?mac=" + mac;

        auto* network = Board::GetInstance().GetNetwork();
        if (network == nullptr) {
            SetError("Jaringan belum siap.");
            fetching_ = false;
            return;
        }

        auto http = network->CreateHttp(0);
        if (!http) {
            SetError("Tidak dapat membuka koneksi HTTP.");
            fetching_ = false;
            return;
        }

        auto open_request = [&](const std::string& target) {
            http->SetTimeout(8000);
            http->SetHeader("User-Agent", "ESP32-XiaoZhi");
            http->SetHeader("Device-Id", mac);
            http->SetHeader("X-Device-Mac", mac);
            http->SetHeader("X-Chip-Type", chip);
            http->SetHeader("X-Device-Chip", chip);
            http->SetHeader("Device-Chip", chip);
            return http->Open("GET", target);
        };

        bool opened = open_request(url).has_value();
        int status = opened ? http->GetStatusCode().value_or(0) : 0;
        if (opened && (status == 301 || status == 302 || status == 307 || status == 308)) {
            std::string location = http->GetResponseHeader("Location");
            http->Close();
            if (!location.empty()) {
                if (location.front() == '/') {
                    location = base + location;
                }
                url = location;
                opened = open_request(url).has_value();
                status = opened ? http->GetStatusCode().value_or(0) : 0;
            }
        }

        if (!opened || status != 200) {
            http->Close();
            ESP_LOGW(TAG, "Cloud playlist request failed: opened=%d status=%d", opened ? 1 : 0,
                     status);
            if (status == 401 || status == 403) {
                SetError(
                    "Perangkat belum terikat. Bicara ke XiaoZhi: \"Xiaozhi, kunci MAC saya ke "
                    "akun\".");
            } else if (status > 0) {
                SetError("Server playlist mengembalikan HTTP " + std::to_string(status) + ".");
            } else {
                SetError("Server tidak dapat dijangkau.");
            }
            fetching_ = false;
            return;
        }

        std::string body = http->ReadAll();
        http->Close();
        ESP_LOGI(TAG, "Cloud playlist: HTTP %d, body=%u bytes", status, (unsigned)body.size());
        if (body.empty()) {
            SetError("Playlist dari server kosong.");
            ESP_LOGW(TAG, "Cloud playlist: empty body");
            fetching_ = false;
            return;
        }

        cJSON* root = cJSON_Parse(body.c_str());
        if (root == nullptr) {
            SetError("Format playlist tidak valid.");
            fetching_ = false;
            return;
        }

        std::vector<OnlineSongItem> result;
        cJSON* tracks = cJSON_GetObjectItem(root, "tracks");
        if (cJSON_IsArray(tracks)) {
            cJSON* track = nullptr;
            cJSON_ArrayForEach (track, tracks) {
                if (!cJSON_IsObject(track))
                    continue;
                cJSON* j_track_no = cJSON_GetObjectItem(track, "track_number");
                cJSON* j_video = cJSON_GetObjectItem(track, "video_id");
                cJSON* j_title = cJSON_GetObjectItem(track, "title");
                cJSON* j_youtube_title = cJSON_GetObjectItem(track, "youtube_title");
                cJSON* j_artist = cJSON_GetObjectItem(track, "artist");
                cJSON* j_duration = cJSON_GetObjectItem(track, "duration");
                cJSON* j_cached = cJSON_GetObjectItem(track, "is_cached");
                cJSON* j_cache_status = cJSON_GetObjectItem(track, "cache_status");

                OnlineSongItem item;
                if (cJSON_IsNumber(j_track_no)) {
                    item.track_number = j_track_no->valueint;
                }
                if (cJSON_IsString(j_video) && j_video->valuestring) {
                    item.video_id = j_video->valuestring;
                }
                auto sanitize_ui_text = [](const char* raw) {
                    std::string out;
                    if (!raw)
                        return out;
                    out.reserve(strlen(raw));
                    for (const unsigned char* p = (const unsigned char*)raw; *p; ++p) {
                        if (*p >= 0x20 && *p < 0x7F)
                            out.push_back((char)*p);
                    }
                    while (!out.empty() && out.back() == ' ')
                        out.pop_back();
                    return out;
                };
                if (cJSON_IsString(j_youtube_title) && j_youtube_title->valuestring &&
                    j_youtube_title->valuestring[0] != '\0') {
                    item.title = sanitize_ui_text(j_youtube_title->valuestring);
                }
                if (item.title.empty() && cJSON_IsString(j_title) && j_title->valuestring) {
                    item.title = sanitize_ui_text(j_title->valuestring);
                }
                if (cJSON_IsString(j_artist) && j_artist->valuestring) {
                    item.artist = sanitize_ui_text(j_artist->valuestring);
                }
                if (cJSON_IsString(j_duration) && j_duration->valuestring) {
                    item.duration = j_duration->valuestring;
                }
                item.cached = cJSON_IsTrue(j_cached);
                if (!item.cached && cJSON_IsString(j_cache_status) && j_cache_status->valuestring) {
                    item.cached = std::string(j_cache_status->valuestring) == "ready";
                }
                if (!item.video_id.empty() && !item.title.empty()) {
                    result.push_back(std::move(item));
                }
                if (result.size() >= 24)
                    break;
            }
        }
        std::stable_sort(result.begin(), result.end(),
                         [](const OnlineSongItem& a, const OnlineSongItem& b) {
                             if (a.track_number > 0 && b.track_number > 0) {
                                 return a.track_number < b.track_number;
                             }
                             if (a.track_number > 0)
                                 return true;
                             if (b.track_number > 0)
                                 return false;
                             return false;
                         });
        cJSON_Delete(root);
        ESP_LOGI(TAG, "Cloud playlist: parsed %u tracks", (unsigned)result.size());

        {
            std::lock_guard<std::mutex> lock(mutex_);
            items_ = std::move(result);
            error_.clear();
        }
        fetching_ = false;
    }

    mutable std::mutex mutex_;
    std::vector<OnlineSongItem> items_;
    std::string error_;
    std::atomic<bool> fetching_{false};
};

static CloudPlaylistFetcher g_cloud_playlist_fetcher;

class LCDWikiES3C28P_Board : public WifiBoard {
private:
    Button boot_button_;
    LcdDisplay* display_ = nullptr;
    esp_lcd_panel_io_handle_t panel_io_ = nullptr;
    esp_lcd_panel_handle_t panel_ = nullptr;
    int rotation_ = 0;
    bool nova_audio_ready_ = false;
    i2c_master_bus_handle_t codec_i2c_bus_;
    TouchDriver touch_;
    LCDWikiBatteryMonitor* battery_monitor_ = nullptr;
    LCDWikiLed* led_ = nullptr;
    esp_timer_handle_t charging_led_timer_ = nullptr;
    esp_timer_handle_t double_tap_timer_ = nullptr;
    ChronchiDisplay* chronchi_display_ = nullptr;
    bool chronchi_mode_ = false;
    NovaDisplay* nova_display_ = nullptr;
    bool nova_mode_ = false;
    int boot_mode_ = 0;
    lv_obj_t* boot_welcome_overlay_ = nullptr;
    lv_obj_t* boot_welcome_content_ = nullptr;
    lv_obj_t* boot_welcome_arrow_ = nullptr;
    int16_t boot_welcome_drag_start_y_ = 0;
    int16_t boot_welcome_cur_y_ = 0;
    int16_t boot_welcome_height_ = DISPLAY_HEIGHT;
    int16_t boot_welcome_arrow_base_y_ = 0;
    bool boot_welcome_dismissing_ = false;
    SdCardManager sd_card_manager_;
    struct PayVoiceQueueItem {
        uint64_t amount;
        bool is_transfer;
        bool is_preview;
        int speed_idx;
        bool force_max_vol;
    };
    QueueHandle_t pay_voice_queue_ = nullptr;
    TaskHandle_t pay_voice_task_handle_ = nullptr;
    std::atomic<bool> pay_voice_active_{false};

#if CONFIG_BT_ENABLED
    ChronchiBle* chronchi_ble_ = nullptr;
    TaskHandle_t ble_task_handle_ = nullptr;
    std::atomic<bool> ble_loop_paused_{false};
    std::atomic<bool> ble_suspended_for_audio_{false};
    std::atomic<int> ble_desired_state_{1};
    std::atomic<bool> ble_stack_running_{false};
    std::atomic<bool> in_streaming_page_{false};
    uint32_t ble_resume_idle_since_ms_ = 0;
    bool ble_connected_flag_ = false;
    bool ble_notif_flag_ = false;
    bool ble_nav_flag_ = false;
    bool ble_weather_flag_ = false;
    bool ble_status_flag_ = false;
    bool ble_music_flag_ = false;
    ChronchiNotification last_notif_;
    ChronchiNavigation last_nav_;
    int64_t last_nav_timestamp_us_ = 0;
    ChronchiWeather last_weather_;
    ChronchiPhoneStatus last_phone_status_;
    ChronchiMusic last_music_;
#endif

    TaskHandle_t haptic_task_handle_ = nullptr;
    bool haptic_enabled_ = true;
    std::atomic<int> haptic_volume_{40};
    std::atomic<int> haptic_style_{0};
    QueueHandle_t sound_fx_queue_ = nullptr;
    temperature_sensor_handle_t temp_sensor_ = nullptr;

    TaskHandle_t wav_task_handle_ = nullptr;
    std::atomic<bool> wav_playing_{false};
    std::atomic<bool> wav_stop_requested_{false};
    std::atomic<bool> wav_repeat_mode_{false};
    std::atomic<bool> extreme_power_save_{false};
    std::string current_wav_path_ = "";

    virtual void StopWav() override {
        if (wav_playing_) {
            wav_stop_requested_ = true;
            int wait = 0;
            while (wav_playing_ && wait < 20) {
                vTaskDelay(pdMS_TO_TICKS(20));
                wait++;
            }
        }
    }

    void StopOnlinePlaybackForBoardAudio() {
        if (YouTubeAudioPoller::GetInstance().IsPlaying()) {
            YouTubeAudioPoller::GetInstance().Abort();
        }
        YouTubeAudioPoller::GetInstance().SetMaxBitrateKbps(0);
        ResumeBleAfterStreaming();
    }

    virtual bool PlayWav(const std::string& path) override {
        StopOnlinePlaybackForBoardAudio();
        StopWav();
        current_wav_path_ = path;
        wav_stop_requested_ = false;

        xTaskCreatePinnedToCore(
            [](void* arg) {
                auto* self = static_cast<LCDWikiES3C28P_Board*>(arg);
                self->WavPlayerTask();
                vTaskDelete(NULL);
            },
            "wav_player", 4096, this, 4, &wav_task_handle_, 1);
        return true;
    }

    virtual bool IsWavPlaying() override { return wav_playing_.load(); }

    virtual void SetWavRepeat(bool repeat) override { wav_repeat_mode_.store(repeat); }

    virtual bool GetWavRepeat() override { return wav_repeat_mode_.load(); }

    virtual bool IsSdCardMounted() override { return sd_card_manager_.GetStatus().mounted; }

    void WavPlayerTask() {
        FILE* f = fopen(current_wav_path_.c_str(), "rb");
        if (!f) {
            ESP_LOGW(TAG, "Gagal membuka berkas WAV: %s", current_wav_path_.c_str());
            return;
        }

        uint8_t header[44];
        if (fread(header, 1, 44, f) != 44) {
            fclose(f);
            return;
        }

        if (memcmp(header, "RIFF", 4) != 0 || memcmp(header + 8, "WAVE", 4) != 0) {
            ESP_LOGW(TAG, "Bukan format RIFF/WAVE: %s", current_wav_path_.c_str());
            fclose(f);
            return;
        }

        uint16_t num_channels = *reinterpret_cast<uint16_t*>(&header[22]);
        uint32_t sample_rate = *reinterpret_cast<uint32_t*>(&header[24]);
        uint16_t bits_per_sample = *reinterpret_cast<uint16_t*>(&header[34]);

        ESP_LOGI(TAG, "Memutar audio WAV: %s (ch=%u, rate=%lu, bits=%u)", current_wav_path_.c_str(),
                 num_channels, (unsigned long)sample_rate, bits_per_sample);

        auto* codec = GetAudioCodec();
        if (!codec) {
            fclose(f);
            return;
        }

        codec->EnableOutput(true);
        wav_playing_ = true;

        auto display = GetDisplay();
        if (display) {
            display->StartMusicVisualizer();
        }

        constexpr size_t kChunkSamples = 512;
        std::vector<int16_t> pcm_buf(kChunkSamples);

        while (!wav_stop_requested_) {
            size_t read_samples = fread(pcm_buf.data(), sizeof(int16_t), kChunkSamples, f);
            if (read_samples == 0) {
                if (wav_repeat_mode_.load()) {
                    ESP_LOGI(TAG, "WAV selesai, mengulang kembali dari awal (Repeat Mode)");
                    fseek(f, 44, SEEK_SET);
                    continue;
                }
                break;
            }
            if (read_samples < kChunkSamples) {
                pcm_buf.resize(read_samples);
            }
            codec->OutputData(pcm_buf);
        }

        fclose(f);
        wav_playing_ = false;
        if (display) {
            display->StopMusicVisualizer();
        }
        ESP_LOGI(TAG, "Audio playback selesai: %s", current_wav_path_.c_str());
    }

    std::string ReadTextFile(const std::string& path) {
        FILE* f = fopen(path.c_str(), "r");
        if (!f)
            return "Gagal membaca isi berkas teks.";
        char buf[1024];
        size_t read_bytes = fread(buf, 1, sizeof(buf) - 1, f);
        fclose(f);
        buf[read_bytes] = '\0';
        return std::string(buf);
    }

    void SetTouchHaptic(bool enable) {
        haptic_enabled_ = enable;
        Settings settings("touch", true);
        settings.SetInt("haptic", enable ? 1 : 0);
        ESP_LOGI(TAG, "Touch haptic click %s", enable ? "enabled" : "disabled");
    }

    bool IsTouchHapticEnabled() const { return haptic_enabled_; }

    void SetTouchHapticVolume(int vol, bool persist = true) {
        int clamped = std::clamp(vol, 10, 100);
        haptic_volume_ = clamped;
        if (persist) {
            Settings settings("touch", true);
            settings.SetInt("haptic_vol", clamped);
            ESP_LOGI(TAG, "Touch haptic volume set to %d%%", clamped);
        }
    }

    int GetTouchHapticVolume() const { return haptic_volume_.load(); }

    void SetTouchHapticStyle(int style) {
        int clamped = std::clamp(style, 0, 4);
        haptic_style_ = clamped;
        Settings settings("touch", true);
        settings.SetInt("haptic_style", clamped);
        ESP_LOGI(TAG, "Touch haptic style set to %d", clamped);
    }

    int GetTouchHapticStyle() const { return haptic_style_.load(); }

    void PreviewTouchHaptic() {
        if (sound_fx_queue_ != nullptr) {
            int fx = -1;
            xQueueSend(sound_fx_queue_, &fx, 0);
        }
    }

    void TriggerHapticClick() {
        if (haptic_enabled_ && sound_fx_queue_ != nullptr) {
            int fx = 0;
            xQueueSend(sound_fx_queue_, &fx, 0);
        }
    }

    void TriggerGameSound(int fx_id) {
        if (sound_fx_queue_ != nullptr) {
            xQueueSend(sound_fx_queue_, &fx_id, 0);
        }
    }

    static void GenerateGameSound(int fx_id, std::vector<int16_t>& out_pcm) {
        constexpr float kSampleRate = 24000.0f;
        constexpr float kMaxAmp = 28000.0f;

        switch (fx_id) {
            case 1: {  // SOUND_PADDLE_HIT (Arkanoid paddle bounce: 400Hz -> 900Hz chirp, 35ms)
                int num_samples = (int)(kSampleRate * 0.035f);
                out_pcm.resize(num_samples);
                float phase = 0.0f;
                for (int i = 0; i < num_samples; ++i) {
                    float frac = (float)i / (float)num_samples;
                    float freq = 400.0f + 500.0f * frac;
                    float env = sinf(frac * (float)M_PI);
                    phase += 2.0f * (float)M_PI * freq / kSampleRate;
                    out_pcm[i] = (int16_t)(kMaxAmp * env * sinf(phase));
                }
                break;
            }
            case 2: {  // SOUND_BRICK_HIT (Brick destroyed: crisp bright ping, 1400Hz -> 1100Hz,
                       // 45ms)
                int num_samples = (int)(kSampleRate * 0.045f);
                out_pcm.resize(num_samples);
                float phase = 0.0f;
                for (int i = 0; i < num_samples; ++i) {
                    float frac = (float)i / (float)num_samples;
                    float freq = 1400.0f - 300.0f * frac;
                    float env = expf(-frac * 4.5f);
                    phase += 2.0f * (float)M_PI * freq / kSampleRate;
                    out_pcm[i] = (int16_t)(kMaxAmp * env * sinf(phase));
                }
                break;
            }
            case 3: {  // SOUND_WALL_HIT (Wall bounce: 650Hz short pop, 25ms)
                int num_samples = (int)(kSampleRate * 0.025f);
                out_pcm.resize(num_samples);
                for (int i = 0; i < num_samples; ++i) {
                    float frac = (float)i / (float)num_samples;
                    float env = sinf(frac * (float)M_PI);
                    float val = sinf(2.0f * (float)M_PI * 650.0f * ((float)i / kSampleRate));
                    out_pcm[i] = (int16_t)(kMaxAmp * 0.8f * env * val);
                }
                break;
            }
            case 4: {  // SOUND_LOSE_BALL (Ball lost / life lost: descending wobble 600Hz -> 180Hz,
                       // 220ms)
                int num_samples = (int)(kSampleRate * 0.22f);
                out_pcm.resize(num_samples);
                float phase = 0.0f;
                for (int i = 0; i < num_samples; ++i) {
                    float frac = (float)i / (float)num_samples;
                    float freq = 600.0f - 420.0f * frac;
                    float env = (1.0f - frac);
                    phase += 2.0f * (float)M_PI * freq / kSampleRate;
                    out_pcm[i] = (int16_t)(kMaxAmp * 0.9f * env * sinf(phase));
                }
                break;
            }
            case 5: {  // SOUND_WIN (Triumphant 4-note victory arpeggio: C5, E5, G5, C6)
                float notes[] = {523.25f, 659.25f, 783.99f, 1046.50f};
                int note_dur = (int)(kSampleRate * 0.07f);
                int total = note_dur * 4;
                out_pcm.resize(total);
                for (int n = 0; n < 4; ++n) {
                    float freq = notes[n];
                    float phase = 0.0f;
                    for (int i = 0; i < note_dur; ++i) {
                        float frac = (float)i / (float)note_dur;
                        float env = sinf(frac * (float)M_PI);
                        phase += 2.0f * (float)M_PI * freq / kSampleRate;
                        out_pcm[n * note_dur + i] = (int16_t)(kMaxAmp * env * sinf(phase));
                    }
                }
                break;
            }
            case 6: {  // SOUND_MINE_CLICK (Minesweeper uncover tile: 1200Hz to 800Hz, 18ms)
                int num_samples = (int)(kSampleRate * 0.018f);
                out_pcm.resize(num_samples);
                float phase = 0.0f;
                for (int i = 0; i < num_samples; ++i) {
                    float frac = (float)i / (float)num_samples;
                    float freq = 1200.0f - 400.0f * frac;
                    float env = expf(-frac * 5.0f);
                    phase += 2.0f * (float)M_PI * freq / kSampleRate;
                    out_pcm[i] = (int16_t)(kMaxAmp * 0.7f * env * sinf(phase));
                }
                break;
            }
            case 7: {  // SOUND_MINE_FLAG (Double chirp: 1800Hz 15ms -> pause 10ms -> 2200Hz 20ms)
                int dur1 = (int)(kSampleRate * 0.015f);
                int pause = (int)(kSampleRate * 0.010f);
                int dur2 = (int)(kSampleRate * 0.020f);
                int total = dur1 + pause + dur2;
                out_pcm.assign(total, 0);
                for (int i = 0; i < dur1; ++i) {
                    float env = sinf(((float)i / (float)dur1) * (float)M_PI);
                    out_pcm[i] =
                        (int16_t)(kMaxAmp * 0.8f * env *
                                  sinf(2.0f * (float)M_PI * 1800.0f * ((float)i / kSampleRate)));
                }
                for (int i = 0; i < dur2; ++i) {
                    float env = sinf(((float)i / (float)dur2) * (float)M_PI);
                    out_pcm[dur1 + pause + i] =
                        (int16_t)(kMaxAmp * 0.8f * env *
                                  sinf(2.0f * (float)M_PI * 2200.0f * ((float)i / kSampleRate)));
                }
                break;
            }
            case 8: {  // SOUND_MINE_EXPLODE (Retro explosion: noise burst + low rumble, 300ms)
                int num_samples = (int)(kSampleRate * 0.30f);
                out_pcm.resize(num_samples);
                uint32_t lfsr = 0xACE1u;
                for (int i = 0; i < num_samples; ++i) {
                    float frac = (float)i / (float)num_samples;
                    float env = expf(-frac * 4.0f);
                    lfsr = (lfsr >> 1) ^ (-(lfsr & 1u) & 0xB400u);
                    float noise = (float)(int16_t)lfsr / 32768.0f;
                    float low_rumble = sinf(2.0f * (float)M_PI * 70.0f * ((float)i / kSampleRate));
                    float mix = 0.7f * noise + 0.3f * low_rumble;
                    out_pcm[i] = (int16_t)(kMaxAmp * env * mix);
                }
                break;
            }
            case 9: {  // SOUND_CAR_STEER (Lane switch chirp: 850Hz -> 1250Hz slide, 35ms)
                int num_samples = (int)(kSampleRate * 0.035f);
                out_pcm.resize(num_samples);
                float phase = 0.0f;
                for (int i = 0; i < num_samples; ++i) {
                    float frac = (float)i / (float)num_samples;
                    float freq = 850.0f + 400.0f * frac;
                    float env = sinf(frac * (float)M_PI);
                    phase += 2.0f * (float)M_PI * freq / kSampleRate;
                    out_pcm[i] = (int16_t)(kMaxAmp * 0.75f * env * sinf(phase));
                }
                break;
            }
            case 10: {  // SOUND_CAR_SCORE (Pass car / score point: 880Hz 35ms then 1760Hz 45ms)
                int n1 = (int)(kSampleRate * 0.035f);
                int n2 = (int)(kSampleRate * 0.045f);
                out_pcm.resize(n1 + n2);
                for (int i = 0; i < n1; ++i) {
                    float env = sinf(((float)i / (float)n1) * (float)M_PI);
                    out_pcm[i] =
                        (int16_t)(kMaxAmp * 0.8f * env *
                                  sinf(2.0f * (float)M_PI * 880.0f * ((float)i / kSampleRate)));
                }
                for (int i = 0; i < n2; ++i) {
                    float env = sinf(((float)i / (float)n2) * (float)M_PI);
                    out_pcm[n1 + i] =
                        (int16_t)(kMaxAmp * 0.8f * env *
                                  sinf(2.0f * (float)M_PI * 1760.0f * ((float)i / kSampleRate)));
                }
                break;
            }
            case 11: {  // SOUND_CAR_CRASH (High-speed car crash: crunch + rumble, 350ms)
                int num_samples = (int)(kSampleRate * 0.35f);
                out_pcm.resize(num_samples);
                uint32_t lfsr = 0x55AAu;
                for (int i = 0; i < num_samples; ++i) {
                    float frac = (float)i / (float)num_samples;
                    float env = (1.0f - frac);
                    lfsr = (lfsr >> 1) ^ (-(lfsr & 1u) & 0x002Du);
                    float noise = (float)(int16_t)lfsr / 32768.0f;
                    float rumble = sinf(2.0f * (float)M_PI * (120.0f - 80.0f * frac) *
                                        ((float)i / kSampleRate));
                    float mix = 0.75f * noise + 0.25f * rumble;
                    out_pcm[i] = (int16_t)(kMaxAmp * env * mix);
                }
                break;
            }
            case 201: {  // NOTIF_CHIME (Uplifting melodic chime: E6 -> B6)
                int n1 = (int)(kSampleRate * 0.08f);
                int n2 = (int)(kSampleRate * 0.12f);
                out_pcm.resize(n1 + n2);
                for (int i = 0; i < n1; ++i) {
                    float frac = (float)i / (float)n1;
                    float env = expf(-frac * 3.5f);
                    float s1 = sinf(2.0f * (float)M_PI * 1318.5f * ((float)i / kSampleRate));
                    float s2 =
                        0.35f * sinf(2.0f * (float)M_PI * 2637.0f * ((float)i / kSampleRate));
                    out_pcm[i] = (int16_t)(kMaxAmp * env * (s1 + s2) * 0.75f);
                }
                for (int i = 0; i < n2; ++i) {
                    float frac = (float)i / (float)n2;
                    float env = expf(-frac * 3.0f);
                    float s1 = sinf(2.0f * (float)M_PI * 1975.5f * ((float)i / kSampleRate));
                    float s2 =
                        0.35f * sinf(2.0f * (float)M_PI * 3951.0f * ((float)i / kSampleRate));
                    out_pcm[n1 + i] = (int16_t)(kMaxAmp * env * (s1 + s2) * 0.75f);
                }
                break;
            }
            case 202: {  // NOTIF_DINGDONG (Doorbell: C6 1046Hz -> G5 784Hz)
                int n1 = (int)(kSampleRate * 0.09f);
                int n2 = (int)(kSampleRate * 0.15f);
                out_pcm.resize(n1 + n2);
                for (int i = 0; i < n1; ++i) {
                    float frac = (float)i / (float)n1;
                    float env = expf(-frac * 3.0f);
                    float s = sinf(2.0f * (float)M_PI * 1046.5f * ((float)i / kSampleRate));
                    out_pcm[i] = (int16_t)(kMaxAmp * env * s * 0.85f);
                }
                for (int i = 0; i < n2; ++i) {
                    float frac = (float)i / (float)n2;
                    float env = expf(-frac * 2.5f);
                    float s = sinf(2.0f * (float)M_PI * 784.0f * ((float)i / kSampleRate));
                    out_pcm[n1 + i] = (int16_t)(kMaxAmp * env * s * 0.85f);
                }
                break;
            }
            case 203: {  // NOTIF_WHISTLE (Chirpy smooth whistle: 1200Hz -> 2400Hz -> 1800Hz)
                int num_samples = (int)(kSampleRate * 0.15f);
                out_pcm.resize(num_samples);
                float phase = 0.0f;
                for (int i = 0; i < num_samples; ++i) {
                    float frac = (float)i / (float)num_samples;
                    float freq = 1200.0f + 1200.0f * sinf(frac * (float)M_PI);
                    float env = sinf(frac * (float)M_PI);
                    phase += 2.0f * (float)M_PI * freq / kSampleRate;
                    out_pcm[i] = (int16_t)(kMaxAmp * 0.85f * env * sinf(phase));
                }
                break;
            }
            case 204: {  // NOTIF_CRYSTAL (Glass harp 3 notes: C6 -> E6 -> G6)
                float notes[] = {1046.5f, 1318.5f, 1568.0f};
                int dur = (int)(kSampleRate * 0.065f);
                out_pcm.resize(dur * 3);
                for (int n = 0; n < 3; ++n) {
                    float freq = notes[n];
                    for (int i = 0; i < dur; ++i) {
                        float frac = (float)i / (float)dur;
                        float env = expf(-frac * 2.8f);
                        float s = sinf(2.0f * (float)M_PI * freq * ((float)i / kSampleRate));
                        out_pcm[n * dur + i] = (int16_t)(kMaxAmp * 0.8f * env * s);
                    }
                }
                break;
            }
            case 205: {  // NOTIF_BUBBLE (Liquid water pop sweep: 350Hz -> 1800Hz)
                int num_samples = (int)(kSampleRate * 0.065f);
                out_pcm.resize(num_samples);
                float phase = 0.0f;
                for (int i = 0; i < num_samples; ++i) {
                    float frac = (float)i / (float)num_samples;
                    float freq = 350.0f + 1450.0f * (frac * frac);
                    float env = expf(-frac * 4.0f) * sinf(frac * (float)M_PI * 0.5f);
                    phase += 2.0f * (float)M_PI * freq / kSampleRate;
                    out_pcm[i] = (int16_t)(kMaxAmp * 0.95f * env * sinf(phase));
                }
                break;
            }
            case 206: {  // NOTIF_RADAR (Futuristic dual electronic bleep: 1900Hz / 2400Hz)
                int d1 = (int)(kSampleRate * 0.035f);
                int pause = (int)(kSampleRate * 0.025f);
                int d2 = (int)(kSampleRate * 0.045f);
                out_pcm.assign(d1 + pause + d2, 0);
                for (int i = 0; i < d1; ++i) {
                    float frac = (float)i / (float)d1;
                    float env = sinf(frac * (float)M_PI);
                    out_pcm[i] =
                        (int16_t)(kMaxAmp * 0.85f * env *
                                  sinf(2.0f * (float)M_PI * 1900.0f * ((float)i / kSampleRate)));
                }
                for (int i = 0; i < d2; ++i) {
                    float frac = (float)i / (float)d2;
                    float env = sinf(frac * (float)M_PI);
                    out_pcm[d1 + pause + i] =
                        (int16_t)(kMaxAmp * 0.85f * env *
                                  sinf(2.0f * (float)M_PI * 2400.0f * ((float)i / kSampleRate)));
                }
                break;
            }
            default: {
                if (fx_id >= 100) {
                    int inst = (fx_id - 100) / 20;
                    int note = (fx_id - 100) % 20;
                    static const float kNoteFreqs[13] = {
                        261.63f, 293.66f, 329.63f, 349.23f, 392.00f,
                        440.00f, 493.88f, 523.25f,                   // C4..C5
                        277.18f, 311.13f, 369.99f, 415.30f, 466.16f  // C#4..A#4
                    };
                    float freq = (note >= 0 && note < 13) ? kNoteFreqs[note] : 440.0f;
                    int num_samples = (int)(kSampleRate * 0.30f);  // 300ms
                    out_pcm.resize(num_samples);

                    if (inst == 0) {  // Grand Piano: warm hammer + harmonics
                        float p1 = 0, p2 = 0, p3 = 0;
                        for (int i = 0; i < num_samples; ++i) {
                            float frac = (float)i / num_samples;
                            float env = expf(-frac * 2.7f);
                            if (i < 30)
                                env *= (float)i / 30.0f;
                            p1 += 2.0f * (float)M_PI * freq / kSampleRate;
                            p2 += 2.0f * (float)M_PI * (freq * 2.0f) / kSampleRate;
                            p3 += 2.0f * (float)M_PI * (freq * 3.0f) / kSampleRate;
                            float wave = sinf(p1) + 0.36f * sinf(p2) + 0.12f * sinf(p3);
                            out_pcm[i] = (int16_t)(kMaxAmp * 0.72f * env * wave);
                        }
                    } else if (inst == 1) {  // Bell: inharmonic shimmer
                        float p1 = 0, p2 = 0;
                        for (int i = 0; i < num_samples; ++i) {
                            float frac = (float)i / num_samples;
                            float env = expf(-frac * 1.7f);
                            if (i < 10)
                                env *= (float)i / 10.0f;
                            p1 += 2.0f * (float)M_PI * freq / kSampleRate;
                            p2 += 2.0f * (float)M_PI * (freq * 2.71f) / kSampleRate;
                            out_pcm[i] =
                                (int16_t)(kMaxAmp * 0.62f * env *
                                          (sinf(p1) + 0.35f * sinf(p2) + 0.18f * sinf(p2 * 1.9f)));
                        }
                    } else if (inst == 2) {  // Organ: drawbar harmonics, soft attack
                        float p1 = 0, p2 = 0, p3 = 0, p4 = 0;
                        for (int i = 0; i < num_samples; ++i) {
                            float frac = (float)i / num_samples;
                            float env = 1.0f - frac * 0.55f;
                            if (i < 80)
                                env *= (float)i / 80.0f;
                            p1 += 2.0f * (float)M_PI * freq / kSampleRate;
                            p2 += 2.0f * (float)M_PI * (freq * 2.0f) / kSampleRate;
                            p3 += 2.0f * (float)M_PI * (freq * 3.0f) / kSampleRate;
                            p4 += 2.0f * (float)M_PI * (freq * 4.0f) / kSampleRate;
                            out_pcm[i] = (int16_t)(kMaxAmp * 0.58f * env *
                                                   (sinf(p1) + 0.28f * sinf(p2) + 0.16f * sinf(p3) +
                                                    0.08f * sinf(p4)));
                        }
                    } else if (inst == 3) {  // Harp: bright pluck, fast decay
                        float p1 = 0, p2 = 0, p3 = 0;
                        for (int i = 0; i < num_samples; ++i) {
                            float frac = (float)i / num_samples;
                            float env = expf(-frac * 4.2f);
                            if (i < 8)
                                env *= (float)i / 8.0f;
                            p1 += 2.0f * (float)M_PI * freq / kSampleRate;
                            p2 += 2.0f * (float)M_PI * (freq * 3.0f) / kSampleRate;
                            p3 += 2.0f * (float)M_PI * (freq * 5.0f) / kSampleRate;
                            out_pcm[i] =
                                (int16_t)(kMaxAmp * 0.66f * env *
                                          (sinf(p1) + 0.22f * sinf(p2) + 0.12f * sinf(p3)));
                        }
                    } else {  // Electric piano: FM tine with a soft body
                        float p1 = 0, p2 = 0;
                        for (int i = 0; i < num_samples; ++i) {
                            float frac = (float)i / num_samples;
                            float env = expf(-frac * 2.2f);
                            if (i < 20)
                                env *= (float)i / 20.0f;
                            p1 += 2.0f * (float)M_PI * freq / kSampleRate;
                            p2 += 2.0f * (float)M_PI * (freq * 2.0f) / kSampleRate;
                            float mod = (0.18f + 0.9f * env) * sinf(p2);
                            out_pcm[i] = (int16_t)(kMaxAmp * 0.66f * env * sinf(p1 + mod));
                        }
                    }
                }
                break;
            }
        }
    }

    static void GenerateHapticClick(int style, int vol_pct, std::vector<int16_t>& out_pcm) {
        constexpr float kSampleRate = 24000.0f;
        constexpr float kBaseAmp = 24000.0f;
        constexpr int kPostSilence = 60;
        const float amp_scale = powf(std::clamp(vol_pct, 10, 100) / 100.0f, 1.5f);
        const float peak = kBaseAmp * amp_scale;

        int wave_samples = 336;
        if (style == 1)
            wave_samples = 264;
        else if (style == 2)
            wave_samples = 432;
        else if (style == 3 || style == 4)
            wave_samples = 384;

        out_pcm.assign(wave_samples + kPostSilence, 0);
        float phase = 0.0f;
        for (int n = 0; n < wave_samples; ++n) {
            float frac = (float)n / (float)wave_samples;
            float val = 0.0f;
            if (style == 1) {  // Crisp Tick
                float freq = 1650.0f - 870.0f * frac;
                float env = expf(-frac * 7.5f);
                if (n < 3)
                    env *= ((float)n / 3.0f);
                phase += 2.0f * (float)M_PI * freq / kSampleRate;
                val = peak * env * sinf(phase);
            } else if (style == 2) {  // Water Drop
                float freq = 620.0f + 860.0f * frac;
                float env = sinf(frac * (float)M_PI) * expf(-frac * 3.2f);
                phase += 2.0f * (float)M_PI * freq / kSampleRate;
                val = peak * env * sinf(phase);
            } else if (style == 3) {  // Mech Key (dual micro-click)
                float f1 = expf(-frac * 14.0f) *
                           sinf(2.0f * (float)M_PI * 1450.0f * ((float)n / kSampleRate));
                float t2 = (frac > 0.42f) ? (frac - 0.42f) / 0.58f : 0.0f;
                float f2 = (frac > 0.42f)
                               ? (0.85f * expf(-t2 * 9.0f) *
                                  sinf(2.0f * (float)M_PI * 960.0f * ((float)n / kSampleRate)))
                               : 0.0f;
                val = peak * (f1 + f2);
            } else if (style == 4) {  // Wood Tap
                float env = expf(-frac * 6.0f);
                if (n < 4)
                    env *= ((float)n / 4.0f);
                float t = (float)n / kSampleRate;
                val = peak * env *
                      (0.78f * sinf(2.0f * (float)M_PI * 540.0f * t) +
                       0.22f * sinf(2.0f * (float)M_PI * 1080.0f * t));
            } else {  // 0: Soft Pop (smooth tactile thump)
                float freq = 880.0f - 460.0f * frac;
                float env =
                    expf(-frac * 6.2f) * sinf(std::min(1.0f, frac * 6.0f) * (float)M_PI * 0.5f);
                phase += 2.0f * (float)M_PI * freq / kSampleRate;
                val = peak * env * sinf(phase);
            }
            if (n >= wave_samples - 20) {
                val *= ((float)(wave_samples - n) / 20.0f);
            }
            int32_t clamped = (int32_t)roundf(val);
            if (clamped > 32767)
                clamped = 32767;
            if (clamped < -32768)
                clamped = -32768;
            out_pcm[n] = (int16_t)clamped;
        }
    }

    void HapticClickTask() {
        // SC8002B onboard amplifier has a 1uF bypass capacitor on pin 2 (C41)
        // that requires ~40-50ms to charge smoothly upon enabling (AUDIO_EN / GPIO 1 = LOW).
        // If the amp was idle (PA pin is HIGH / muted), we output 1100 samples (46ms) of silence
        // so the bypass capacitor charges silently before playing the click sound.
        constexpr int kSilenceSamples = 1100;
        std::vector<int16_t> wake_silence(kSilenceSamples, 0);

        std::vector<int16_t> click_pcm;
        int cached_style = -1;
        int cached_vol = -1;

        // Configure PA pin as input/output so we can check if it's currently active (LOW)
        gpio_set_direction(AUDIO_CODEC_PA_PIN, GPIO_MODE_INPUT_OUTPUT);

        int fx_id = 0;
        while (true) {
            if (sound_fx_queue_ == nullptr ||
                xQueueReceive(sound_fx_queue_, &fx_id, portMAX_DELAY) != pdTRUE) {
                continue;
            }
            if (fx_id == 0 && (!haptic_enabled_ || extreme_power_save_.load() || IsDndActiveNow() ||
                               pay_voice_active_.load() ||
                               YouTubeAudioPoller::GetInstance().IsPlaying())) {
                continue;
            }
            if (fx_id > 0 && pay_voice_active_.load()) {
                continue;
            }
            if (fx_id == -1 && (pay_voice_active_.load() ||
                                YouTubeAudioPoller::GetInstance().IsPlaying())) {
                continue;
            }
            auto codec = GetAudioCodec();
            if (!codec) {
                continue;
            }
            if (codec->output_volume() <= 0) {
                continue;
            }
            if (!codec->output_enabled()) {
                codec->EnableOutput(true);
            }

            // PA is active LOW on SC8002B.
            // If pin is HIGH (1), the amp was idle/in shutdown. Wake it up and charge bypass cap.
            bool pa_was_sleeping = (gpio_get_level(AUDIO_CODEC_PA_PIN) != 0);
            if (pa_was_sleeping) {
                gpio_set_level(AUDIO_CODEC_PA_PIN, 0);
                codec->OutputRawData(wake_silence);
            }

            if (fx_id == 0 || fx_id == -1) {
                int st = haptic_style_.load();
                int vl = haptic_volume_.load();
                if (st != cached_style || vl != cached_vol || click_pcm.empty()) {
                    GenerateHapticClick(st, vl, click_pcm);
                    cached_style = st;
                    cached_vol = vl;
                }
                codec->OutputRawData(click_pcm);
            } else {
                std::vector<int16_t> fx_pcm;
                GenerateGameSound(fx_id, fx_pcm);
                if (!fx_pcm.empty()) {
                    codec->OutputData(fx_pcm);
                }
            }
        }
    }

    static const PayVoiceClip* FindPayClip(const char* name) {
        for (size_t i = 0; i < kPayVoiceClipCount; ++i) {
            if (strcmp(kPayVoiceClips[i].name, name) == 0) {
                return &kPayVoiceClips[i];
            }
        }
        return nullptr;
    }

    static void AppendHundredsId(uint32_t n, std::vector<const char*>& out) {
        static const char* kDig[] = {"n_0", "n_1", "n_2", "n_3", "n_4",
                                     "n_5", "n_6", "n_7", "n_8", "n_9"};
        if (n >= 100) {
            uint32_t h = n / 100;
            if (h == 1) {
                out.push_back("seratus");
            } else {
                out.push_back(kDig[h]);
                out.push_back("ratus");
            }
            n %= 100;
        }
        if (n == 0)
            return;
        if (n < 10) {
            out.push_back(kDig[n]);
        } else if (n == 10) {
            out.push_back("n_10");
        } else if (n == 11) {
            out.push_back("n_11");
        } else if (n < 20) {
            out.push_back(kDig[n % 10]);
            out.push_back("belas");
        } else {
            out.push_back(kDig[n / 10]);
            out.push_back("puluh");
            if (n % 10 > 0) {
                out.push_back(kDig[n % 10]);
            }
        }
    }

    static void BuildPaymentClips(uint64_t amount, bool is_transfer,
                                  std::vector<const char*>& out) {
        out.push_back(is_transfer ? "pay_transfer" : "pay_masuk");
        if (amount == 0) {
            out.push_back("n_0");
            out.push_back("rupiah");
            return;
        }
        // Cap at 999.999.999.999 since we only have clips up to "juta" (expressed via "ribu juta")
        if (amount >= 1000000000000ULL) {
            out.push_back("rupiah");
            return;
        }
        uint64_t total_juta = amount / 1000000ULL;
        uint32_t ribuan = (uint32_t)((amount / 1000ULL) % 1000ULL);
        uint32_t satuan = (uint32_t)(amount % 1000ULL);
        if (total_juta >= 1000ULL) {
            uint32_t ribu_juta = (uint32_t)(total_juta / 1000ULL);
            uint32_t rem_juta = (uint32_t)(total_juta % 1000ULL);
            if (ribu_juta == 1) {
                out.push_back("seribu");
            } else {
                AppendHundredsId(ribu_juta, out);
                out.push_back("ribu");
            }
            if (rem_juta > 0) {
                AppendHundredsId(rem_juta, out);
            }
            out.push_back("juta");
        } else if (total_juta > 0) {
            AppendHundredsId((uint32_t)total_juta, out);
            out.push_back("juta");
        }
        if (ribuan > 0) {
            if (ribuan == 1) {
                out.push_back("seribu");
            } else {
                AppendHundredsId(ribuan, out);
                out.push_back("ribu");
            }
        }
        if (satuan > 0) {
            AppendHundredsId(satuan, out);
        }
        out.push_back("rupiah");
    }

    void PayVoiceTask() {
        constexpr int kSilenceSamples = 1100;
        std::vector<int16_t> wake_silence(kSilenceSamples, 0);
        PayVoiceQueueItem item{};
        while (true) {
            if (!pay_voice_queue_ ||
                xQueueReceive(pay_voice_queue_, &item, portMAX_DELAY) != pdTRUE) {
                continue;
            }
            if (YouTubeAudioPoller::GetInstance().IsPlaying()) {
                if (uxQueueMessagesWaiting(pay_voice_queue_) == 0) pay_voice_active_ = false;
                continue;
            }
            auto codec = GetAudioCodec();
            if (!codec) {
                if (uxQueueMessagesWaiting(pay_voice_queue_) == 0) pay_voice_active_ = false;
                continue;
            }
            int prev_vol = codec->output_volume();
            if (!item.force_max_vol && prev_vol <= 0) {
                if (uxQueueMessagesWaiting(pay_voice_queue_) == 0) pay_voice_active_ = false;
                continue;
            }
            pay_voice_active_ = true;
            auto& audio_service = Application::GetInstance().GetAudioService();
            audio_service.MarkOutputActivity();
            if (!codec->output_enabled()) {
                codec->EnableOutput(true);
            }
            if (item.force_max_vol && prev_vol < 100) {
                codec->SetOutputVolumeTransient(100);
            }
            if (gpio_get_level(AUDIO_CODEC_PA_PIN) != 0) {
                gpio_set_level(AUDIO_CODEC_PA_PIN, 0);
                codec->OutputRawData(wake_silence);
            }

            int spd_idx = item.speed_idx;
            static const float kSpeeds[] = {0.85f, 1.0f, 1.25f, 1.5f};
            float speed = kSpeeds[(spd_idx >= 0 && spd_idx < 4) ? spd_idx : 1];
            int out_sr = codec->output_sample_rate() > 0 ? codec->output_sample_rate() : 24000;
            float step = (12000.0f / (float)out_sr) * speed;

            std::vector<const char*> clips;
            BuildPaymentClips(item.amount, item.is_transfer, clips);
            std::vector<int16_t> chunk;
            chunk.reserve(480);

            for (const char* cname : clips) {
                const PayVoiceClip* clip = FindPayClip(cname);
                if (!clip || !clip->pcm || clip->len < 2)
                    continue;
                float pos = 0.0f;
                while (pos + 1.0f < (float)clip->len) {
                    size_t i0 = (size_t)pos;
                    float frac = pos - (float)i0;
                    float s =
                        (float)clip->pcm[i0] * (1.0f - frac) + (float)clip->pcm[i0 + 1] * frac;
                    chunk.push_back((int16_t)s);
                    if (chunk.size() >= 480) {
                        audio_service.MarkOutputActivity();
                        codec->OutputRawData(chunk);
                        chunk.clear();
                    }
                    pos += step;
                }
            }
            if (!chunk.empty()) {
                audio_service.MarkOutputActivity();
                codec->OutputRawData(chunk);
            }
            if (item.force_max_vol && prev_vol < 100) {
                codec->SetOutputVolumeTransient(prev_vol);
            }
            if (uxQueueMessagesWaiting(pay_voice_queue_) == 0) {
                pay_voice_active_ = false;
            }
        }
    }

    static uint64_t ParsePaymentAmount(const std::string& amount_str) {
        // Trim leading/trailing non-numeric characters
        size_t start = 0;
        while (start < amount_str.size() &&
               !isdigit((unsigned char)amount_str[start])) {
            start++;
        }
        size_t end = amount_str.size();
        while (end > start && !isdigit((unsigned char)amount_str[end - 1])) {
            end--;
        }
        if (start >= end) {
            return 0;
        }
        // Detect trailing decimal cents: separator (',' or '.') followed by 1-2 digits at end
        size_t last_sep = std::string::npos;
        for (size_t i = end; i > start; --i) {
            char c = amount_str[i - 1];
            if (c == ',' || c == '.') {
                last_sep = i - 1;
                break;
            }
        }
        size_t parse_end = end;
        if (last_sep != std::string::npos) {
            size_t frac_digits = end - last_sep - 1;
            if (frac_digits >= 1 && frac_digits <= 2) {
                parse_end = last_sep;
            }
        }
        uint64_t val = 0;
        constexpr uint64_t kMaxAmount = 999999999999ULL;
        for (size_t i = start; i < parse_end; ++i) {
            char c = amount_str[i];
            if (c >= '0' && c <= '9') {
                uint64_t digit = (uint64_t)(c - '0');
                if (val > (kMaxAmount - digit) / 10) {
                    val = kMaxAmount;
                    break;
                }
                val = val * 10 + digit;
            }
        }
        return val;
    }

    void TriggerSpeakPayment(const std::string& kind, const std::string& amount_str,
                             bool is_preview) {
        if (!is_preview && (IsDndActiveNow() || YouTubeAudioPoller::GetInstance().IsPlaying())) {
            return;
        }
        if (!pay_voice_queue_) {
            pay_voice_queue_ = xQueueCreate(4, sizeof(PayVoiceQueueItem));
        }
        if (!pay_voice_task_handle_ && pay_voice_queue_) {
            xTaskCreate([](void* arg) { static_cast<LCDWikiES3C28P_Board*>(arg)->PayVoiceTask(); },
                        "pay_voice", 4096, this, 3, &pay_voice_task_handle_);
        }
        if (!pay_voice_queue_)
            return;

        Settings prefs("nova", false);
        PayVoiceQueueItem item{};
        item.amount = ParsePaymentAmount(amount_str);
        item.is_transfer = (kind.find("TRANSFER") != std::string::npos);
        item.is_preview = is_preview;
        item.speed_idx = prefs.GetInt("pay_speed", 1);
        item.force_max_vol = (prefs.GetInt("pay_max_vol", 1) != 0);
        bool prev_active = pay_voice_active_.exchange(true);
        if (xQueueSend(pay_voice_queue_, &item, 0) != pdTRUE) {
            if (!prev_active) {
                pay_voice_active_ = false;
            }
        }
    }

    void StartBootWelcomeArrowAnim() {
        if (!boot_welcome_arrow_ || !lv_obj_is_valid(boot_welcome_arrow_)) {
            return;
        }
        lv_anim_delete(boot_welcome_arrow_, nullptr);
        lv_anim_t a;
        lv_anim_init(&a);
        lv_anim_set_var(&a, boot_welcome_arrow_);
        lv_anim_set_values(&a, boot_welcome_arrow_base_y_, boot_welcome_arrow_base_y_ - 8);
        lv_anim_set_time(&a, 700);
        lv_anim_set_playback_time(&a, 700);
        lv_anim_set_repeat_count(&a, LV_ANIM_REPEAT_INFINITE);
        lv_anim_set_path_cb(&a, lv_anim_path_ease_in_out);
        lv_anim_set_exec_cb(&a, [](void* var, int32_t val) {
            lv_obj_set_y(static_cast<lv_obj_t*>(var), val);
        });
        lv_anim_start(&a);
    }

    void KeepBootWelcomeOnTop() {
        if (boot_welcome_overlay_ && lv_obj_is_valid(boot_welcome_overlay_)) {
            lv_obj_move_foreground(boot_welcome_overlay_);
            if (boot_welcome_content_ && lv_obj_is_valid(boot_welcome_content_)) {
                lv_obj_set_style_opa(boot_welcome_content_, LV_OPA_COVER, 0);
            }
            if (!boot_welcome_dismissing_) {
                StartBootWelcomeArrowAnim();
            }
        }
    }

    void DismissBootWelcomeOverlay() {
        if (!boot_welcome_overlay_ || boot_welcome_dismissing_) {
            return;
        }
        boot_welcome_dismissing_ = true;
        if (boot_welcome_arrow_) {
            lv_anim_delete(boot_welcome_arrow_, nullptr);
        }
        lv_anim_delete(boot_welcome_overlay_, nullptr);
        lv_anim_t a;
        lv_anim_init(&a);
        lv_anim_set_var(&a, boot_welcome_overlay_);
        lv_anim_set_values(&a, boot_welcome_cur_y_, -boot_welcome_height_);
        lv_anim_set_time(&a, 260);
        lv_anim_set_path_cb(&a, lv_anim_path_ease_in);
        lv_anim_set_user_data(&a, this);
        lv_anim_set_exec_cb(&a, [](void* var, int32_t val) {
            lv_obj_set_y(static_cast<lv_obj_t*>(var), val);
        });
        lv_anim_set_completed_cb(&a, [](lv_anim_t* anim) {
            auto* self = static_cast<LCDWikiES3C28P_Board*>(anim->user_data);
            if (!self) {
                return;
            }
            lv_obj_t* ov = self->boot_welcome_overlay_;
            self->boot_welcome_overlay_ = nullptr;
            self->boot_welcome_content_ = nullptr;
            self->boot_welcome_arrow_ = nullptr;
            self->boot_welcome_dismissing_ = false;
            if (ov && lv_obj_is_valid(ov)) {
                lv_obj_del(ov);
            }
        });
        lv_anim_start(&a);
    }

    void ShowBootWelcomeOverlay() {
        lvgl_port_lock(0);
        lv_display_t* disp = lv_display_get_default();
        int cur_w = disp ? lv_display_get_horizontal_resolution(disp) : DISPLAY_WIDTH;
        int cur_h = disp ? lv_display_get_vertical_resolution(disp) : DISPLAY_HEIGHT;
        lv_obj_t* top = lv_layer_top();
        if (!top) {
            lvgl_port_unlock();
            return;
        }
        if (boot_welcome_overlay_ && lv_obj_is_valid(boot_welcome_overlay_)) {
            lv_obj_del(boot_welcome_overlay_);
            boot_welcome_overlay_ = nullptr;
        }

        boot_welcome_height_ = (int16_t)cur_h;
        boot_welcome_cur_y_ = 0;
        boot_welcome_dismissing_ = false;

        lv_obj_t* ov = lv_obj_create(top);
        lv_obj_set_pos(ov, 0, 0);
        lv_obj_set_size(ov, cur_w, cur_h);
        lv_obj_set_style_bg_color(ov, lv_color_hex(0x0B0F17), 0);
        lv_obj_set_style_bg_opa(ov, LV_OPA_COVER, 0);
        lv_obj_set_style_border_width(ov, 0, 0);
        lv_obj_set_style_radius(ov, 0, 0);
        lv_obj_set_style_pad_all(ov, 0, 0);
        lv_obj_clear_flag(ov, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_add_flag(ov, LV_OBJ_FLAG_CLICKABLE);
        boot_welcome_overlay_ = ov;

        // Centered content container (plain, minimalist layout with entrance animation)
        int content_w = cur_w - 28;
        int content_h = (cur_h <= 250) ? 140 : 156;
        int content_y = (cur_h - 58 - content_h) / 2;
        if (content_y < 14) {
            content_y = 14;
        }
        lv_obj_t* content = lv_obj_create(ov);
        lv_obj_set_pos(content, 14, content_y);
        lv_obj_set_size(content, content_w, content_h);
        lv_obj_set_style_bg_opa(content, LV_OPA_TRANSP, 0);
        lv_obj_set_style_border_width(content, 0, 0);
        lv_obj_set_style_pad_all(content, 0, 0);
        lv_obj_set_style_opa(content, LV_OPA_TRANSP, 0);
        lv_obj_clear_flag(content, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_clear_flag(content, LV_OBJ_FLAG_CLICKABLE);
        boot_welcome_content_ = content;

        // Subtle accent pill bar
        lv_obj_t* pill = lv_obj_create(content);
        lv_obj_set_size(pill, 40, 4);
        lv_obj_align(pill, LV_ALIGN_TOP_MID, 0, 0);
        lv_obj_set_style_bg_color(pill, lv_color_hex(0x38BDF8), 0);
        lv_obj_set_style_bg_opa(pill, LV_OPA_COVER, 0);
        lv_obj_set_style_border_width(pill, 0, 0);
        lv_obj_set_style_radius(pill, 2, 0);
        lv_obj_clear_flag(pill, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_clear_flag(pill, LV_OBJ_FLAG_CLICKABLE);

        lv_obj_t* lbl_intro = lv_label_create(content);
        lv_label_set_text(lbl_intro, "Silahkan akses website");
        lv_obj_set_width(lbl_intro, content_w);
        lv_obj_set_pos(lbl_intro, 0, 18);
        lv_obj_set_style_text_align(lbl_intro, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_set_style_text_font(lbl_intro, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(lbl_intro, lv_color_hex(0xCBD5E1), 0);
        lv_obj_clear_flag(lbl_intro, LV_OBJ_FLAG_CLICKABLE);

        lv_obj_t* lbl_url = lv_label_create(content);
        lv_label_set_text(lbl_url, "xiaozhiscig.biz.id");
        lv_obj_set_width(lbl_url, content_w);
        lv_obj_set_pos(lbl_url, 0, 40);
        lv_obj_set_style_text_align(lbl_url, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_set_style_text_font(lbl_url, &lv_font_montserrat_20, 0);
        lv_obj_set_style_text_color(lbl_url, lv_color_hex(0x38BDF8), 0);
        lv_obj_clear_flag(lbl_url, LV_OBJ_FLAG_CLICKABLE);

        lv_obj_t* lbl_desc = lv_label_create(content);
        lv_label_set_text(lbl_desc,
                          "untuk update firmware,\nkonfigurasi musik\ndan set asisten AI");
        lv_obj_set_width(lbl_desc, content_w);
        lv_obj_set_pos(lbl_desc, 0, 76);
        lv_obj_set_style_text_align(lbl_desc, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_set_style_text_font(lbl_desc, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(lbl_desc, lv_color_hex(0xE2E8F0), 0);
        lv_obj_set_style_text_line_space(lbl_desc, 4, 0);
        lv_label_set_long_mode(lbl_desc, LV_LABEL_LONG_WRAP);
        lv_obj_clear_flag(lbl_desc, LV_OBJ_FLAG_CLICKABLE);

        // Bottom swipe-up hint
        boot_welcome_arrow_base_y_ = (int16_t)(cur_h - 46);
        lv_obj_t* arrow = lv_label_create(ov);
        lv_label_set_text(arrow, LV_SYMBOL_UP);
        lv_obj_set_width(arrow, cur_w);
        lv_obj_set_pos(arrow, 0, boot_welcome_arrow_base_y_);
        lv_obj_set_style_text_align(arrow, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_set_style_text_font(arrow, &lv_font_montserrat_16, 0);
        lv_obj_set_style_text_color(arrow, lv_color_hex(0x38BDF8), 0);
        lv_obj_clear_flag(arrow, LV_OBJ_FLAG_CLICKABLE);
        boot_welcome_arrow_ = arrow;

        lv_obj_t* hint = lv_label_create(ov);
        lv_label_set_text(hint, "Slide / swipe ke atas untuk membuka");
        lv_obj_set_width(hint, cur_w - 16);
        lv_obj_set_pos(hint, 8, cur_h - 28);
        lv_obj_set_style_text_align(hint, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_set_style_text_font(hint, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(hint, lv_color_hex(0x94A3B8), 0);
        lv_obj_clear_flag(hint, LV_OBJ_FLAG_CLICKABLE);

        lv_obj_t* bar = lv_obj_create(ov);
        lv_obj_set_size(bar, 64, 4);
        lv_obj_align(bar, LV_ALIGN_BOTTOM_MID, 0, -6);
        lv_obj_set_style_bg_color(bar, lv_color_hex(0x475569), 0);
        lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, 0);
        lv_obj_set_style_border_width(bar, 0, 0);
        lv_obj_set_style_radius(bar, 2, 0);
        lv_obj_clear_flag(bar, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_clear_flag(bar, LV_OBJ_FLAG_CLICKABLE);

        // Drag/swipe-up gesture handler
        lv_obj_add_event_cb(
            ov,
            [](lv_event_t* e) {
                auto* self = static_cast<LCDWikiES3C28P_Board*>(lv_event_get_user_data(e));
                if (!self || !self->boot_welcome_overlay_ || self->boot_welcome_dismissing_) {
                    return;
                }
                lv_event_code_t code = lv_event_get_code(e);
                lv_indev_t* indev = lv_indev_active();
                lv_point_t pt{};
                if (indev) {
                    lv_indev_get_point(indev, &pt);
                }
                if (code == LV_EVENT_PRESSED) {
                    lv_anim_delete(self->boot_welcome_overlay_, nullptr);
                    self->boot_welcome_drag_start_y_ = (int16_t)pt.y;
                } else if (code == LV_EVENT_PRESSING) {
                    int dy = (int)pt.y - (int)self->boot_welcome_drag_start_y_;
                    if (dy > 0) {
                        dy = 0;
                    }
                    self->boot_welcome_cur_y_ = (int16_t)dy;
                    lv_obj_set_y(self->boot_welcome_overlay_, dy);
                } else if (code == LV_EVENT_RELEASED || code == LV_EVENT_PRESS_LOST) {
                    if (self->boot_welcome_cur_y_ <= -40) {
                        self->DismissBootWelcomeOverlay();
                    } else {
                        lv_anim_t a;
                        lv_anim_init(&a);
                        lv_anim_set_var(&a, self->boot_welcome_overlay_);
                        lv_anim_set_values(&a, self->boot_welcome_cur_y_, 0);
                        lv_anim_set_time(&a, 200);
                        lv_anim_set_path_cb(&a, lv_anim_path_ease_out);
                        lv_anim_set_exec_cb(&a, [](void* var, int32_t val) {
                            lv_obj_set_y(static_cast<lv_obj_t*>(var), val);
                        });
                        lv_anim_start(&a);
                        self->boot_welcome_cur_y_ = 0;
                    }
                }
            },
            LV_EVENT_ALL, this);

        // Entrance fade-in & slight slide-up animation
        lv_anim_t fade;
        lv_anim_init(&fade);
        lv_anim_set_var(&fade, content);
        lv_anim_set_values(&fade, 0, 255);
        lv_anim_set_time(&fade, 480);
        lv_anim_set_path_cb(&fade, lv_anim_path_ease_out);
        lv_anim_set_exec_cb(&fade, [](void* var, int32_t val) {
            lv_obj_set_style_opa(static_cast<lv_obj_t*>(var), (lv_opa_t)val, 0);
        });
        lv_anim_start(&fade);

        lv_anim_t slide;
        lv_anim_init(&slide);
        lv_anim_set_var(&slide, content);
        lv_anim_set_values(&slide, content_y + 18, content_y);
        lv_anim_set_time(&slide, 480);
        lv_anim_set_path_cb(&slide, lv_anim_path_ease_out);
        lv_anim_set_exec_cb(&slide, [](void* var, int32_t val) {
            lv_obj_set_y(static_cast<lv_obj_t*>(var), val);
        });
        lv_anim_start(&slide);

        StartBootWelcomeArrowAnim();
        lvgl_port_unlock();
    }

    void InitializeTemperatureSensor() {
        temperature_sensor_config_t temp_config = {
            .range_min = 10, .range_max = 80, .clk_src = TEMPERATURE_SENSOR_CLK_SRC_DEFAULT};
        if (temperature_sensor_install(&temp_config, &temp_sensor_) == ESP_OK) {
            temperature_sensor_enable(temp_sensor_);
            ESP_LOGI(TAG, "ESP32-S3 on-die temperature sensor initialized");
        }
    }

    float GetChipTemperature() {
        float temp_val = 0.0f;
        if (temp_sensor_) {
            temperature_sensor_get_celsius(temp_sensor_, &temp_val);
        }
        return temp_val;
    }

    void InitializeBatteryMonitor() {
        battery_monitor_ =
            new LCDWikiBatteryMonitor(BATTERY_ADC_UNIT, BATTERY_ADC_CHANNEL, 200000.0f, 200000.0f);
        static LCDWikiBatteryMonitor* s_bat_mon = battery_monitor_;
        esp_register_shutdown_handler([]() {
            if (s_bat_mon) {
                s_bat_mon->SaveStateNow();
            }
        });
    }

    void InitializeLed() {
        led_ = new LCDWikiLed(BUILTIN_LED_GPIO, 1);
        led_->SetBatteryMonitor(battery_monitor_);

        esp_timer_create_args_t chg_timer_args = {
            .callback =
                [](void* arg) {
                    auto* board = static_cast<LCDWikiES3C28P_Board*>(arg);
                    board->CheckChargingLed();
                },
            .arg = this,
            .name = "chg_led_tmr"};
        esp_timer_create(&chg_timer_args, &charging_led_timer_);
        esp_timer_start_periodic(charging_led_timer_,
                                 1000000ULL);  // Periksa status charging setiap 1.0 detik
    }

    void CheckChargingLed() {
        if (led_) {
            led_->CheckChargingLedUpdate();
        }
    }

    void StartDoubleTapTimer(uint32_t delay_ms = 260) {
        if (!double_tap_timer_)
            return;
        esp_timer_stop(double_tap_timer_);
        esp_timer_start_once(double_tap_timer_, delay_ms * 1000ULL);
    }

    void CancelDoubleTapTimer() {
        if (!double_tap_timer_)
            return;
        esp_timer_stop(double_tap_timer_);
    }

    void OnDoubleTapTriggered() {
        ESP_LOGI(TAG, "Touch Double-Tap confirmed -> Toggle Listening / Standby");
        Application::GetInstance().Schedule([]() {
            auto& app = Application::GetInstance();
            if (YouTubeAudioPoller::GetInstance().IsPlaying()) {
                YouTubeAudioPoller::GetInstance().Abort();
                return;
            }
            if (app.GetDeviceState() == kDeviceStateSpeaking) {
                app.AbortSpeaking(kAbortReasonNone);
                return;
            }
            app.ToggleChatState();
        });
    }

    virtual void RotateDisplay() override {
        if (!panel_)
            return;
        rotation_ = (rotation_ + 90) % 360;

        ApplyDisplayRotation();

        Settings settings("display", true);
        settings.SetInt("rotation", rotation_);
        if (!nova_mode_ && !chronchi_mode_ && display_) {
            display_->ShowNotification(std::string("Rotasi Layar ") + std::to_string(rotation_) +
                                       "°");
        }
        ESP_LOGI(TAG, "Rotated display to %d deg", rotation_);
    }

    void ApplyDisplayRotation() {
        if (!panel_)
            return;

        lv_display_rotation_t lv_rot = LV_DISPLAY_ROTATION_0;
        if (rotation_ == 90)
            lv_rot = LV_DISPLAY_ROTATION_90;
        else if (rotation_ == 180)
            lv_rot = LV_DISPLAY_ROTATION_180;
        else if (rotation_ == 270)
            lv_rot = LV_DISPLAY_ROTATION_270;

        lvgl_port_lock(0);
        lv_display_t* disp = lv_display_get_default();
        if (disp) {
            lv_display_set_rotation(disp, lv_rot);
        }

        if (nova_mode_ && nova_display_) {
            nova_display_->NavigateRoot(nova_display_->GetCurrentPage());
        } else if (chronchi_mode_ && chronchi_display_) {
            chronchi_display_->updateResolution();
        } else {
            if (display_) {
                display_->UpdateResolution();
            }
            lv_obj_invalidate(lv_screen_active());
        }
        lvgl_port_unlock();
    }

    void AdjustVolume(int delta) {
        auto codec = GetAudioCodec();
        if (codec) {
            int vol = std::clamp(codec->output_volume() + delta, 0, 100);
            codec->SetOutputVolume(vol);
            if (display_) {
                display_->ShowNotification(std::string("Vol: ") + std::to_string(vol) + "%");
            }
            ESP_LOGI(TAG, "AdjustVolume -> %d%%", vol);
        }
    }

    void SetVolume(int vol) {
        auto codec = GetAudioCodec();
        if (codec) {
            codec->SetOutputVolume(vol);
            if (display_) {
                display_->ShowNotification(
                    vol == 0 ? "Muted" : (std::string("Vol: ") + std::to_string(vol) + "%"));
            }
            ESP_LOGI(TAG, "SetVolume -> %d%%", vol);
        }
    }

    virtual bool IsChronchiMode() override {
        if (chronchi_mode_ || nova_mode_) {
            return true;
        }
        return (boot_mode_ == 1 || boot_mode_ == 2);
    }

    virtual void StartNetwork() override {
        WifiBoard::StartNetwork();
        if (!esp_sntp_enabled()) {
            esp_sntp_setoperatingmode(SNTP_OPMODE_POLL);
            sntp_set_sync_mode(SNTP_SYNC_MODE_IMMED);
            esp_sntp_setservername(0, "id.pool.ntp.org");
            esp_sntp_setservername(1, "time.google.com");
            esp_sntp_setservername(2, "time.cloudflare.com");
            esp_sntp_setservername(3, "pool.ntp.org");
            esp_sntp_init();
            ESP_LOGI(TAG, "SNTP client initialized after network start (IMMED)");
        }
    }

    virtual void OnNetworkEvent(NetworkEvent event, const std::string& data = "") override {
        WifiBoard::OnNetworkEvent(event, data);
        if (event == NetworkEvent::WifiConfigModeEnter) {
            // Ensure maximum Wi-Fi TX Power (20 dBm = 80 in 0.25 dBm units) for SoftAP visibility
            esp_wifi_set_max_tx_power(80);
        } else if (event == NetworkEvent::Connected) {
            // Ensure maximum Wi-Fi TX Power (20 dBm = 80 in 0.25 dBm units)
            esp_wifi_set_max_tx_power(80);
            // Inisialisasi Zona Waktu Sistem (Default: WIB UTC+7 / Indonesia Bagian Barat)
            Settings sys_settings("system", true);
            int tz_idx = sys_settings.GetInt("tz_idx", 0);
            static const char* kTimezonesEnv[] = {"WIB-7", "WITA-8", "WIT-9",
                                                  "GMT0",  "JST-9",  "EST5EDT,M3.2.0,M11.1.0"};
            const char* tz_str = kTimezonesEnv[(tz_idx >= 0 && tz_idx < 6) ? tz_idx : 0];
            setenv("TZ", tz_str, 1);
            tzset();

            // Refresh / restart SNTP immediately on Wi-Fi connection
            if (esp_sntp_enabled()) {
                esp_sntp_stop();
            }
            esp_sntp_setoperatingmode(SNTP_OPMODE_POLL);
            sntp_set_sync_mode(SNTP_SYNC_MODE_IMMED);
            esp_sntp_setservername(0, "id.pool.ntp.org");
            esp_sntp_setservername(1, "time.google.com");
            esp_sntp_setservername(2, "time.cloudflare.com");
            esp_sntp_setservername(3, "pool.ntp.org");
            esp_sntp_init();
            ESP_LOGI(TAG, "SNTP re-initialized on Wi-Fi Connected (%s, TZ: %s, IMMED)",
                     data.c_str(), tz_str);
        }
    }

    virtual bool GetBleConnected() override { return ble_connected_flag_; }

    void SuspendBleForStreaming() {
#if CONFIG_BT_ENABLED
        if (!chronchi_ble_)
            return;
        ble_desired_state_ = 0;
        ble_loop_paused_ = true;
        if (ble_suspended_for_audio_.exchange(true))
            return;
        ESP_LOGI(TAG, "Scheduling async BLE suspend for Wi-Fi audio/page...");
        ble_resume_idle_since_ms_ = 0;
        ble_connected_flag_ = false;
        if (nova_display_) {
            nova_display_->OnBleConnectionChanged(false);
            nova_display_->ShowBleStatusOverlay(true);
        }
#endif
    }

    void ResumeBleAfterStreaming() {
#if CONFIG_BT_ENABLED
        if (!chronchi_ble_ || !ble_suspended_for_audio_.load())
            return;
        if (YouTubeAudioPoller::GetInstance().IsPlaying())
            return;
        if (ble_desired_state_.exchange(1) == 1)
            return;
        ESP_LOGI(TAG, "Scheduling async BLE resume...");
        ble_resume_idle_since_ms_ = 0;
#endif
    }

    void InitializeBle() {
#if CONFIG_BT_ENABLED
        if (chronchi_ble_ != nullptr)
            return;
        ESP_LOGI(TAG, "Initializing Chronchi Bluetooth BLE (Chronos Companion)...");
        chronchi_ble_ = new ChronchiBle();
        ble_stack_running_ = chronchi_ble_->begin("Chronchi");
        ble_desired_state_ = 1;

        if (!ble_task_handle_) {
            xTaskCreatePinnedToCore(
                [](void* arg) {
                    auto* self = static_cast<LCDWikiES3C28P_Board*>(arg);
                    while (true) {
#if CONFIG_BT_ENABLED
                        if (self->chronchi_ble_) {
                            int desired = self->ble_desired_state_.load();
                            if (desired == 0 && self->ble_stack_running_.load()) {
                                self->ble_stack_running_ = false;
                                self->chronchi_ble_->shutdownStack();
                                self->ble_connected_flag_ = false;
                                ESP_LOGI(TAG, "BLE suspended cleanly (free internal RAM: %u bytes)",
                                         (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL));
                            } else if (desired == 1 && !self->ble_stack_running_.load()) {
                                if (self->chronchi_ble_->begin("Chronchi")) {
                                    self->ble_stack_running_ = true;
                                    self->ble_suspended_for_audio_ = false;
                                    self->ble_loop_paused_ = false;
                                    if (self->nova_display_) {
                                        self->nova_display_->ShowBleStatusOverlay(false);
                                    }
                                } else {
                                    vTaskDelay(pdMS_TO_TICKS(500));
                                }
                            } else if (self->ble_stack_running_.load() &&
                                       !self->ble_loop_paused_.load()) {
                                self->chronchi_ble_->loop();
                            }
                        }
#endif
                        vTaskDelay(pdMS_TO_TICKS(20));
                    }
                },
                "ble_loop", 4096, this, 3, &ble_task_handle_, 0);
        }

        chronchi_ble_->setConnectionCallback([this](bool connected) {
            ESP_LOGI(TAG, "Chronchi BLE: %s", connected ? "Connected" : "Disconnected");
            ble_connected_flag_ = connected;
            if (chronchi_display_) {
                chronchi_display_->updateBtStatus(connected);
            }
            if (nova_display_) {
                lvgl_port_lock(0);
                nova_display_->OnBleConnectionChanged(connected);
                lvgl_port_unlock();
            }
        });

        chronchi_ble_->setNotificationCallback([this](const ChronchiNotification& notif) {
            ESP_LOGI(TAG, "Notification received: app='%s', title='%s', msg='%s'",
                     notif.app.c_str(), notif.title.c_str(), notif.message.c_str());
            last_notif_ = notif;
            ble_notif_flag_ = true;

            int64_t now_us = esp_timer_get_time();
            bool nav_recently_updated =
                (last_nav_timestamp_us_ > 0) && ((now_us - last_nav_timestamp_us_) < 20000000ULL);
            bool is_on_maps_screen = false;
            if (nova_display_ && nova_display_->GetCurrentPage() == NovaDisplay::PAGE_NAV) {
                is_on_maps_screen = true;
            }
            if (chronchi_display_ &&
                chronchi_display_->getScreenState() == ChronchiDisplay::NAVIGATION) {
                is_on_maps_screen = true;
            }

            if (nova_display_) {
                nova_display_->UpdateNotif();
                bool suppress_banner =
                    last_nav_.active && nav_recently_updated && is_on_maps_screen;
                if (!suppress_banner) {
                    nova_display_->ShowNotificationBanner(notif.app, notif.title, notif.message);
                } else {
                    ESP_LOGI(TAG,
                             "Suppressing notification banner during active Google Maps screen");
                    nova_display_->MaybeSpeakPayment(notif.app, notif.title, notif.message);
                }
            }
            if (chronchi_display_) {
                chronchi_display_->showNotification(notif);
            }
            if (!IsDndActiveNow()) {
                ChronchiAlert::GetInstance().VibrateNotification();
                if (led_) {
                    led_->FlashNotificationLed();
                }
                Settings audio_s("audio", true);
                bool snd_en = audio_s.GetInt("notif_snd_en", 1) != 0;
                int snd_idx = audio_s.GetInt("notif_snd_idx", 0);
                if (snd_en && !pay_voice_active_.load() &&
                    !YouTubeAudioPoller::GetInstance().IsPlaying()) {
                    TriggerGameSound(201 + (snd_idx % 6));
                }
            }
        });

        chronchi_ble_->setNavigationCallback([this](const ChronchiNavigation& nav) {
            ESP_LOGI(TAG, "Navigation: %s - %s (%s, ETA:%s, Dur:%s, Spd:%s, active=%d)",
                     nav.title.c_str(), nav.directions.c_str(), nav.distance.c_str(),
                     nav.eta.c_str(), nav.duration.c_str(), nav.speed.c_str(), (int)nav.active);
            last_nav_ = nav;
            if (nav.active) {
                last_nav_timestamp_us_ = esp_timer_get_time();
            } else {
                last_nav_timestamp_us_ = 0;
            }
            ble_nav_flag_ = true;
            if (nova_display_) {
                nova_display_->UpdateNavData(nav.distance, nav.directions, nav.title, nav.duration,
                                             nav.eta, nav.speed, nav.active, nav.maneuver,
                                             nav.hasIcon, nav.icon);
            }
            if (chronchi_display_) {
                chronchi_display_->showNavigation(nav);
            }
        });

        chronchi_ble_->setWeatherCallback([this](const ChronchiWeather& weather) {
            ESP_LOGI(TAG, "Weather: %.0f°C %s (loc=%s, H=%d, L=%d)", weather.temperatureC,
                     weather.condition.c_str(), weather.location.c_str(), weather.highC,
                     weather.lowC);
            last_weather_ = weather;
            ble_weather_flag_ = true;
            if (nova_display_) {
                nova_display_->UpdateWeatherFull(weather.temperatureC, weather.condition,
                                                 weather.humidity, weather.location, weather.highC,
                                                 weather.lowC);
            }
            if (chronchi_display_) {
                chronchi_display_->showWeather(weather);
                chronchi_display_->updateHomeWeather(weather);
            }
        });

        chronchi_ble_->setPhoneStatusCallback([this](const ChronchiPhoneStatus& status) {
            ESP_LOGI(TAG, "Phone: %d%% %s", status.batteryLevel, status.network.transport.c_str());
            last_phone_status_ = status;
            ble_status_flag_ = true;
            if (nova_display_) {
                nova_display_->UpdatePhoneStatus(status.batteryLevel, status.charging,
                                                 status.network.transport);
            }
            if (chronchi_display_) {
                chronchi_display_->showPhoneStatus(status);
            }
        });

        chronchi_ble_->setMusicCallback([this](const ChronchiMusic& music) {
            ESP_LOGI(TAG, "Music: %s - %s", music.artist.c_str(), music.title.c_str());
            last_music_ = music;
            ble_music_flag_ = true;
            if (nova_display_) {
                nova_display_->UpdateBtMusicData(music.title, music.artist, music.state == 1);
            }
            if (chronchi_display_) {
                chronchi_display_->showMusic(music);
            }
        });

        chronchi_ble_->setWatchfaceCallback([this](uint32_t color, uint32_t layout) {
            ESP_LOGI(TAG, "Watchface customized via Chronos: color=0x%06lX layout=%lu",
                     (unsigned long)color, (unsigned long)layout);
            if (chronchi_display_) {
                chronchi_display_->setWatchfaceTheme(color, layout);
            }
        });

        chronchi_ble_->setTimeFormatCallback([this](bool is_24h) {
            if (chronchi_display_) {
                chronchi_display_->set24HourFormat(is_24h);
            }
        });

        chronchi_ble_->setFindWatchCallback([this](bool active) {
            ESP_LOGI(TAG, "Chronos Find Watch alert: %d", active);
            if (nova_display_) {
                nova_display_->ShowFindWatchAlert(active);
            }
            if (chronchi_display_) {
                chronchi_display_->showFindWatchAlert(active);
            }
            if (active) {
                StopOnlinePlaybackForBoardAudio();
                ChronchiAlert::GetInstance().StartFindDeviceAlarm();
            } else {
                ChronchiAlert::GetInstance().StopAlert();
            }
        });

        chronchi_ble_->setCameraStateCallback([this](bool ready) {
            ESP_LOGI(TAG, "Chronos Camera state: %d", ready);
            if (ready && nova_display_) {
                nova_display_->ShowNotificationBanner(
                    "Kamera HP", "Kamera Terbuka",
                    "Tekan tombol Shutter di Cari HP untuk memotret");
            }
            if (chronchi_display_) {
                chronchi_display_->showCameraPrompt(ready);
            }
        });

        chronchi_ble_->setRingerCallback([this](const std::string& caller, bool active) {
            ESP_LOGI(TAG, "Chronos Phone Call: '%s' active=%d", caller.c_str(), active);
            if (nova_display_) {
                nova_display_->ShowIncomingCallAlert(caller, active);
            }
            if (active) {
                StopOnlinePlaybackForBoardAudio();
                if (chronchi_display_) {
                    chronchi_display_->showReminderAlert(
                        "📞 PANGGILAN MASUK", caller.empty() ? "Panggilan Suara" : caller.c_str());
                }
                ChronchiAlert::GetInstance().StartCallAlert();
            } else {
                if (chronchi_display_ &&
                    chronchi_display_->getScreenState() == ChronchiDisplay::ALERT) {
                    chronchi_display_->showHome();
                }
                ChronchiAlert::GetInstance().StopAlert();
            }
        });

        chronchi_ble_->setAlarmCallback([this](uint8_t index, const ChronchiAlarm& alarm) {
            ESP_LOGI(TAG, "Chronos Alarm configured: #%d %02d:%02d en=%d rep=0x%02X", index,
                     alarm.hour, alarm.minute, alarm.enabled, alarm.repeat);
            if (alarm.enabled) {
                char buf[48];
                snprintf(buf, sizeof(buf), "Alarm #%d aktif: %02d:%02d", index + 1, alarm.hour,
                         alarm.minute);
                ChronchiNotification notif;
                notif.app = "Alarm";
                notif.title = "Alarm Disetel";
                notif.message = buf;
                notif.time = "";
                if (nova_display_) {
                    nova_display_->ShowNotificationBanner(notif.app, notif.title, notif.message);
                }
                if (chronchi_display_) {
                    chronchi_display_->showNotification(notif);
                }
                ChronchiAlert::GetInstance().VibrateNotification();
            }
        });

        chronchi_ble_->setReminderCallback([this](const std::string& type,
                                                  const ChronchiReminder& reminder) {
            ESP_LOGI(TAG, "Chronos Reminder '%s': enabled=%d (%02d:%02d - %02d:%02d, int=%d)",
                     type.c_str(), reminder.enabled, reminder.startHour, reminder.startMinute,
                     reminder.endHour, reminder.endMinute, reminder.intervalMinutes);
            if (reminder.enabled) {
                const char* title = (type == "water") ? "💧 Pengingat Minum" : "🚶 Pengingat Gerak";
                const char* msg = (type == "water") ? "Waktunya minum air putih!"
                                                    : "Waktunya berdiri & bergerak sejenak!";
                if (nova_display_) {
                    nova_display_->ShowNotificationBanner(title, "Kesehatan", msg);
                }
                if (chronchi_display_) {
                    chronchi_display_->showReminderAlert(title, msg);
                }
                ChronchiAlert::GetInstance().TriggerNotificationAlert();
            }
        });
#endif
    }

    void EnsureNovaAudio() {
        if (nova_audio_ready_)
            return;
        auto* codec = GetAudioCodec();
        if (codec == nullptr)
            return;
        auto& audio = Application::GetInstance().GetAudioService();
        audio.Initialize(codec);
        audio.Start();
        nova_audio_ready_ = true;
        ESP_LOGI(TAG, "Nova audio service started for cloud playback");
    }

    void StartNovaOS() {
        ESP_LOGI(TAG, "Starting NOVA MINI OS on LCDWiki ES3C28P (240x320)...");
        nova_mode_ = true;
        chronchi_mode_ = false;
        vTaskDelay(pdMS_TO_TICKS(100));

        // Restore Wi-Fi initialization before BLE (matching commit 188e1d60) so
        // Wi-Fi/LWIP receives clean, unfragmented internal SRAM first.
        ESP_LOGI(TAG, "Pre-Net internal free RAM: %u bytes",
                 (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL));
        StartNetwork();
        YouTubeAudioPoller::GetInstance().Start();
        ESP_LOGI(TAG, "Post-Net internal free RAM: %u bytes",
                 (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL));

        InitializeBle();
        if (ble_suspended_for_audio_.load()) {
            ResumeBleAfterStreaming();
        }
        ESP_LOGI(TAG, "Post-BLE internal free RAM: %u bytes",
                 (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL));

        xTaskCreate(
            [](void* arg) {
                for (int i = 0; i < 60; ++i) {
                    esp_netif_ip_info_t ip_info;
                    esp_netif_t* sta = esp_netif_get_handle_from_ifkey("WIFI_STA_DEF");
                    if (sta && esp_netif_get_ip_info(sta, &ip_info) == ESP_OK &&
                        ip_info.ip.addr != 0) {
                        break;
                    }
                    vTaskDelay(pdMS_TO_TICKS(500));
                }
                g_cloud_playlist_fetcher.Refresh();
                for (int i = 0; i < 40 && g_cloud_playlist_fetcher.IsFetching(); ++i) {
                    vTaskDelay(pdMS_TO_TICKS(250));
                }
                vTaskDelete(nullptr);
            },
            "nova_prefetch", 4096, this, 3, nullptr);

        NovaCallbacks cb;
        cb.switch_mode = [this](int target_mode) { SwitchToMode(target_mode); };
        cb.launch_chronchi_screen = [this](int screen) { StartChronchiWatch(screen); };
        cb.ble_music_control = [this](int cmd) {
            if (chronchi_ble_) {
                ChronosControl cc;
                if (cmd == 1)
                    cc = MUSIC_TOGGLE;
                else if (cmd == 2)
                    cc = MUSIC_PREVIOUS;
                else if (cmd == 3)
                    cc = MUSIC_NEXT;
                else if (cmd == 4)
                    cc = VOLUME_UP;
                else if (cmd == 5)
                    cc = VOLUME_DOWN;
                else
                    cc = static_cast<ChronosControl>(cmd);
                chronchi_ble_->musicControl(cc);
            }
        };
        cb.ble_find_phone = [this](bool ring) {
            if (chronchi_ble_) {
                chronchi_ble_->findPhone(ring);
            }
        };
        cb.ble_capture_photo = [this]() -> bool {
            if (chronchi_ble_) {
                return chronchi_ble_->capturePhoto();
            }
            return false;
        };
        cb.ble_sync_request = [this]() {
            if (chronchi_ble_) {
                chronchi_ble_->syncRequest();
            }
        };
        cb.on_streaming_page_changed = [this](bool active) {
            in_streaming_page_ = active;
            if (active) {
                SuspendBleForStreaming();
            } else if (!YouTubeAudioPoller::GetInstance().IsPlaying()) {
                ResumeBleAfterStreaming();
            }
        };
        cb.get_ble_notif_count = [this]() -> int {
            if (chronchi_ble_) {
                return chronchi_ble_->getNotificationCount();
            }
            return (!last_notif_.app.empty() || !last_notif_.title.empty()) ? 1 : 0;
        };
        cb.get_ble_notif_at = [this](int idx, std::string& app, std::string& title,
                                     std::string& msg, std::string& time) -> bool {
            if (chronchi_ble_ && idx < chronchi_ble_->getNotificationCount()) {
                auto n = chronchi_ble_->getNotificationAt(idx);
                app = n.app;
                title = n.title;
                msg = n.message;
                time = n.time;
                return true;
            }
            if (idx == 0 && (!last_notif_.app.empty() || !last_notif_.title.empty())) {
                app = last_notif_.app;
                title = last_notif_.title;
                msg = last_notif_.message;
                time = last_notif_.time;
                return true;
            }
            return false;
        };
        cb.get_ble_notif_icon = [this](int idx) -> int {
            if (chronchi_ble_ && idx < chronchi_ble_->getNotificationCount()) {
                return chronchi_ble_->getNotificationAt(idx).icon;
            }
            if (idx == 0)
                return last_notif_.icon;
            return 0;
        };
        cb.clear_ble_notifs = [this]() {
            if (chronchi_ble_) {
                chronchi_ble_->clearNotifications();
            }
            last_notif_ = {};
        };
        cb.get_ble_weather_full = [this](float& temp, std::string& cond, int& hum, std::string& loc,
                                         int& high, int& low) -> bool {
            temp = last_weather_.temperatureC;
            cond = last_weather_.condition;
            hum = last_weather_.humidity;
            loc = last_weather_.location;
            high = last_weather_.highC;
            low = last_weather_.lowC;
            return last_weather_.valid || !cond.empty();
        };
        cb.get_ble_music = [this](std::string& title, std::string& artist, bool& playing) {
            title = last_music_.title;
            artist = last_music_.artist;
            playing = (last_music_.state == 1);
            return !title.empty();
        };
        cb.get_ble_nav = [this](std::string& dist, std::string& dir, std::string& title,
                                std::string& dur, std::string& eta, std::string& spd,
                                bool& active) {
            dist = last_nav_.distance;
            dir = last_nav_.directions;
            title = last_nav_.title;
            dur = last_nav_.duration;
            eta = last_nav_.eta;
            spd = last_nav_.speed;
            active = last_nav_.active;
            return active || !dir.empty();
        };
        cb.get_ble_nav_extra = [this](std::string& maneuver, bool& has_icon,
                                      const uint8_t*& icon_data) {
            maneuver = last_nav_.maneuver;
            has_icon = last_nav_.hasIcon;
            icon_data = last_nav_.icon;
        };
        cb.get_ble_weather = [this](float& temp, std::string& cond, int& hum) {
            temp = last_weather_.temperatureC;
            cond = last_weather_.condition;
            hum = last_weather_.humidity;
            return last_weather_.valid || !cond.empty();
        };
        cb.get_ble_phone = [this](int& bat, bool& chg, std::string& net) {
            bat = last_phone_status_.batteryLevel;
            chg = last_phone_status_.charging;
            net = last_phone_status_.network.transport;
            return bat > 0;
        };
        cb.get_ble_notif = [this](std::string& app, std::string& title, std::string& msg,
                                  std::string& time) {
            app = last_notif_.app;
            title = last_notif_.title;
            msg = last_notif_.message;
            time = last_notif_.time;
            return !app.empty() || !title.empty();
        };
        cb.set_brightness = [this](uint8_t b) {
            uint8_t pct = (b * 100) / 255;
            GetBacklight()->SetBrightness(pct, false);
        };
        cb.set_power_save = [this](bool enabled) {
            extreme_power_save_ = enabled;
            if (!YouTubeAudioPoller::GetInstance().IsPlaying()) {
                SetPowerSaveLevel(enabled ? PowerSaveLevel::LOW_POWER : PowerSaveLevel::BALANCED);
            }
            ESP_LOGI(TAG, "Extreme Power Save: %s", enabled ? "ON" : "OFF");
        };
        cb.set_volume = [this](int vol) {
            if (GetAudioCodec())
                GetAudioCodec()->SetOutputVolume(vol);
        };
        cb.get_volume = [this]() {
            return GetAudioCodec() ? GetAudioCodec()->output_volume() : 75;
        };
        cb.set_eq_preset = [this](int preset) {
            if (GetAudioCodec())
                GetAudioCodec()->SetEqPreset(preset);
        };
        cb.get_eq_preset = [this]() { return GetAudioCodec() ? GetAudioCodec()->eq_preset() : 0; };
        cb.set_eq_custom_bands = [this](const int8_t bands[5], bool persist) {
            auto* codec = GetAudioCodec();
            if (!codec)
                return;
            std::array<int8_t, AudioCodec::kEqBandCount> arr{};
            for (int i = 0; i < AudioCodec::kEqBandCount; ++i)
                arr[i] = bands[i];
            codec->SetEqCustomBands(arr, persist);
        };
        cb.get_eq_active_bands = [this](int8_t out_bands[5]) {
            auto* codec = GetAudioCodec();
            if (!codec) {
                for (int i = 0; i < 5; ++i)
                    out_bands[i] = 0;
                return;
            }
            auto active = codec->GetActiveEqBands();
            for (int i = 0; i < AudioCodec::kEqBandCount; ++i)
                out_bands[i] = active[i];
        };
        cb.set_haptic = [this](bool en) { SetTouchHaptic(en); };
        cb.get_haptic = [this]() { return IsTouchHapticEnabled(); };
        cb.set_haptic_level = [this](int level, bool persist) {
            SetTouchHapticVolume(level, persist);
        };
        cb.get_haptic_level = [this]() { return GetTouchHapticVolume(); };
        cb.set_haptic_style = [this](int style) { SetTouchHapticStyle(style); };
        cb.get_haptic_style = [this]() { return GetTouchHapticStyle(); };
        cb.preview_haptic = [this]() { PreviewTouchHaptic(); };
        cb.get_battery = [this](int& lvl, bool& chg, int& mv, int& raw) {
            bool dchg = false;
            bool ok = GetBatteryLevel(lvl, chg, dchg);
            mv = battery_monitor_ ? battery_monitor_->GetVoltageMv() : 0;
            raw = battery_monitor_ ? battery_monitor_->GetRawAdc() : 0;
            return ok;
        };
        cb.get_ble_status = [this](bool& connected, std::string& name, std::string& mac) {
#if CONFIG_BT_ENABLED
            if (chronchi_ble_) {
                connected = chronchi_ble_->isConnected();
                name = "Chronchi";
                mac = chronchi_ble_->getAddress();
                return true;
            }
            connected = false;
            name = "Chronchi (Off)";
            uint8_t mac_bytes[6] = {0};
            esp_read_mac(mac_bytes, ESP_MAC_BT);
            char mac_str[24];
            snprintf(mac_str, sizeof(mac_str), "%02X:%02X:%02X:%02X:%02X:%02X", mac_bytes[0],
                     mac_bytes[1], mac_bytes[2], mac_bytes[3], mac_bytes[4], mac_bytes[5]);
            mac = mac_str;
            return false;
#else
            connected = false;
            name = "Tidak Aktif";
            mac = "00:00:00:00:00:00";
            return false;
#endif
        };
        cb.get_sd_status = [this]() { return sd_card_manager_.GetStatus(); };
        cb.remount_sd = [this]() {
            sd_card_manager_.Unmount();
            return sd_card_manager_.Mount();
        };
        cb.format_sd = [this]() { return sd_card_manager_.Format(); };
        cb.read_text_file = [this](const std::string& path) { return ReadTextFile(path); };
        cb.play_audio = [this](const std::string& path) { return PlayWav(path); };
        cb.stop_audio = [this]() { StopWav(); };
        cb.is_audio_playing = [this]() { return wav_playing_.load(); };
        cb.set_repeat = [this](bool repeat) { SetWavRepeat(repeat); };
        cb.get_repeat = [this]() { return GetWavRepeat(); };
        cb.get_online_playlist = []() -> std::vector<OnlineSongItem> {
            return g_cloud_playlist_fetcher.GetItems();
        };
        cb.refresh_online_playlist = [](std::function<void()> on_done) {
            (void)on_done;
            g_cloud_playlist_fetcher.Refresh();
        };
        cb.is_fetching_online_playlist = []() -> bool {
            return g_cloud_playlist_fetcher.IsFetching();
        };
        cb.get_online_playlist_error = []() -> std::string {
            return g_cloud_playlist_fetcher.GetError();
        };
        cb.play_online = [this](const std::string& vid, const std::string& title,
                                const std::string& duration) {
            SuspendBleForStreaming();
            YouTubeAudioPoller::GetInstance().SetMaxBitrateKbps(32);
            EnsureNovaAudio();
            YouTubeAudioPoller::GetInstance().Start();
            if (!vid.empty()) {
                YouTubeAudioPoller::GetInstance().PlaySong(vid, title, duration);
            } else {
                YouTubeAudioPoller::GetInstance().PlayQuery(title);
            }
        };
        cb.stop_online = [this]() {
            YouTubeAudioPoller::GetInstance().Abort();
            YouTubeAudioPoller::GetInstance().SetMaxBitrateKbps(0);
            ResumeBleAfterStreaming();
        };
        cb.is_online_playing = []() { return YouTubeAudioPoller::GetInstance().IsPlaying(); };
        cb.get_online_bitrate = []() -> std::string {
            return YouTubeAudioPoller::GetInstance().GetCurrentBitrate();
        };
        cb.download_online = [](const std::string& q, const std::string& t) -> bool {
            return false;
        };
        cb.trigger_click = [this]() { TriggerHapticClick(); };
        cb.on_led_config_changed = [this]() {
            if (led_) {
                led_->RefreshLedConfig();
            }
        };
        cb.on_speak_payment = [this](const std::string& kind, const std::string& amount,
                                     bool is_preview) {
            TriggerSpeakPayment(kind, amount, is_preview);
        };
        cb.play_sound = [this](int sound_id) { TriggerGameSound(sound_id); };
        cb.get_temperature = [this]() -> float { return GetChipTemperature(); };
        cb.on_header_icon_color_changed = [this](uint32_t clr) {
            if (display_) {
                display_->SetHeaderIconColor(clr);
            }
        };

        // Otomatis deteksi & mount MicroSD saat Nova OS aktif
        sd_card_manager_.Mount();

        lvgl_port_lock(0);
        if (chronchi_display_) {
            delete chronchi_display_;
            chronchi_display_ = nullptr;
        }
        if (nova_display_) {
            delete nova_display_;
            nova_display_ = nullptr;
        }
        lv_obj_t* scr_nova = lv_obj_create(NULL);
        lv_screen_load(scr_nova);

        nova_display_ = new NovaDisplay(cb);
        int cur_w = (rotation_ == 90 || rotation_ == 270) ? DISPLAY_HEIGHT : DISPLAY_WIDTH;
        int cur_h = (rotation_ == 90 || rotation_ == 270) ? DISPLAY_WIDTH : DISPLAY_HEIGHT;
        nova_display_->Init(cur_w, cur_h);
        if (display_) {
            display_->SetOnHeaderIconColorChanged([this](uint32_t clr) {
                if (nova_display_) {
                    nova_display_->ApplyHeaderIconColor(clr, false);
                }
            });
        }
        KeepBootWelcomeOnTop();
        lvgl_port_unlock();

        InitializeButtons();
        GetBacklight()->RestoreBrightness();
        if (Settings("chronos", false).GetInt("power", 0) != 0) {
            lvgl_port_lock(0);
            if (nova_display_) {
                nova_display_->ApplyExtremePowerSave(true, false);
            }
            lvgl_port_unlock();
        }
    }

    void NovaOSLoop() {
        static uint32_t last_ui_update = 0;
        static uint32_t last_bat_sync = 0;
        uint32_t now = esp_timer_get_time() / 1000;
        bool audio_playing = YouTubeAudioPoller::GetInstance().IsPlaying();
        bool power_save = extreme_power_save_.load() && !audio_playing;

#if CONFIG_BT_ENABLED
        if (ble_suspended_for_audio_.load()) {
            if (!audio_playing && !in_streaming_page_.load()) {
                if (ble_resume_idle_since_ms_ == 0) {
                    ble_resume_idle_since_ms_ = now;
                } else if (now - ble_resume_idle_since_ms_ >= 1500) {
                    ResumeBleAfterStreaming();
                }
            } else {
                ble_resume_idle_since_ms_ = 0;
            }
        }
#endif

        uint32_t ui_interval = power_save ? 1000 : 500;
        if (now - last_ui_update >= ui_interval) {
            last_ui_update = now;
            lvgl_port_lock(0);
            if (nova_display_) {
                nova_display_->Update();
            }
            lvgl_port_unlock();
        }

        uint32_t bat_interval = power_save ? 15000 : 5000;
        if (!audio_playing && now - last_bat_sync >= bat_interval) {
            last_bat_sync = now;
            int level = 100;
            bool chg = false, dchg = false;
            if (GetBatteryLevel(level, chg, dchg)) {
#if CONFIG_BT_ENABLED
                if (chronchi_ble_) {
                    chronchi_ble_->setBattery(level, chg);
                }
#endif
            }
        }

        vTaskDelay(pdMS_TO_TICKS(power_save ? 50 : 20));
    }

    void StartChronchiWatch(int initial_screen = 0) {
        ESP_LOGI(TAG, "Starting Chronchi mode on LCDWiki ES3C28P (initial_screen=%d)...",
                 initial_screen);
        chronchi_mode_ = true;
        nova_mode_ = false;
        vTaskDelay(pdMS_TO_TICKS(100));

        // Chronchi Smartwatch uses BLE only; stop Wi-Fi cleanly via WifiManager
        // so returning to Nova OS properly restarts the station state machine.
        auto& wifi_mgr = WifiManager::GetInstance();
        if (wifi_mgr.IsInitialized()) {
            if (wifi_mgr.IsConfigMode()) {
                wifi_mgr.StopConfigAp();
            }
            wifi_mgr.StopStation();
        }
        if (esp_netif_get_handle_from_ifkey("WIFI_STA_DEF") != nullptr) {
            esp_wifi_disconnect();
            esp_wifi_stop();
        }
        InitializeBle();
        if (ble_suspended_for_audio_.load()) {
            ResumeBleAfterStreaming();
        }

        ChronchiAlert::GetInstance().Initialize(GPIO_NUM_NC, GPIO_NUM_NC);

        lvgl_port_lock(0);
        if (nova_display_) {
            delete nova_display_;
            nova_display_ = nullptr;
        }
        if (chronchi_display_) {
            delete chronchi_display_;
            chronchi_display_ = nullptr;
        }
        chronchi_display_ = new ChronchiDisplay();
        int cur_w = (rotation_ == 90 || rotation_ == 270) ? DISPLAY_HEIGHT : DISPLAY_WIDTH;
        int cur_h = (rotation_ == 90 || rotation_ == 270) ? DISPLAY_WIDTH : DISPLAY_HEIGHT;
        chronchi_display_->init(cur_w, cur_h);
        if (initial_screen > 0) {
            chronchi_display_->setScreenState(
                static_cast<ChronchiDisplay::ScreenState>(initial_screen));
        } else {
            chronchi_display_->showHome();
        }
        KeepBootWelcomeOnTop();
        lvgl_port_unlock();

        // Update initial battery status immediately
        int level = 100;
        bool chg = false, dchg = false;
        if (GetBatteryLevel(level, chg, dchg)) {
            chronchi_display_->updateBattery(level, chg);
        }

        // Read live Bluetooth MAC address (matches Bluedroid stack & QR scanner)
        std::string mac_str;
#if CONFIG_BT_ENABLED
        if (chronchi_ble_) {
            mac_str = chronchi_ble_->getAddress();
        }
#endif
        if (mac_str.empty()) {
            uint8_t mac[6] = {0};
            esp_read_mac(mac, ESP_MAC_BT);
            char buf[24];
            snprintf(buf, sizeof(buf), "%02X:%02X:%02X:%02X:%02X:%02X", mac[0], mac[1], mac[2],
                     mac[3], mac[4], mac[5]);
            mac_str = buf;
        }
        chronchi_display_->setBleInfo("Chronchi", mac_str.c_str(), mac_str.c_str());

#if CONFIG_BT_ENABLED
        chronchi_display_->setMusicControlCallback([this](int cmd) {
            if (chronchi_ble_) {
                chronchi_ble_->musicControl(static_cast<ChronosControl>(cmd));
            }
        });

        chronchi_display_->setCameraCaptureCallback([this]() {
            if (chronchi_ble_) {
                chronchi_ble_->capturePhoto();
            }
        });

        chronchi_display_->setFindPhoneCallback([this](bool active) {
            if (chronchi_ble_) {
                chronchi_ble_->findPhone(active);
            }
        });

        chronchi_display_->updateBtStatus(chronchi_ble_ ? chronchi_ble_->isConnected() : false);
#endif

        InitializeButtons();
        GetBacklight()->RestoreBrightness();
    }

    void ChronchiWatchLoop() {
        static uint32_t last_time_update = 0;
        static uint32_t last_battery_update = 0;
        static int last_alarm_min = -1;
        uint32_t now = esp_timer_get_time() / 1000;

        if (now - last_time_update >= 1000) {
            last_time_update = now;
            time_t t = time(NULL);
            struct tm* tm_info = localtime(&t);
            if (chronchi_display_) {
                chronchi_display_->updateTime(tm_info->tm_hour, tm_info->tm_min, tm_info->tm_sec);
            }

#if CONFIG_BT_ENABLED
            // Check alarms set from Chronos companion app
            if (chronchi_ble_ && tm_info->tm_sec == 0 && tm_info->tm_min != last_alarm_min) {
                last_alarm_min = tm_info->tm_min;
                for (uint8_t i = 0; i < 8; i++) {
                    ChronchiAlarm alarm = chronchi_ble_->getAlarm(i);
                    if (alarm.enabled && alarm.hour == tm_info->tm_hour &&
                        alarm.minute == tm_info->tm_min) {
                        ESP_LOGI(TAG, "ALARM #%d BERBUNYI: %02d:%02d", i, alarm.hour, alarm.minute);
                        if (chronchi_display_) {
                            chronchi_display_->showAlarmAlert(alarm.hour, alarm.minute);
                        }
                        StopOnlinePlaybackForBoardAudio();
                        ChronchiAlert::GetInstance().StartFindDeviceAlarm();
                        break;
                    }
                }
            }
#endif
        }

        if (now - last_battery_update >= 5000) {
            last_battery_update = now;
            int level = 100;
            bool chg = false, dchg = false;
            if (GetBatteryLevel(level, chg, dchg) && chronchi_display_) {
                chronchi_display_->updateBattery(level, chg);
#if CONFIG_BT_ENABLED
                if (chronchi_ble_) {
                    chronchi_ble_->setBattery(level, chg);
                }
#endif
            }

            esp_netif_ip_info_t ip_info;
            esp_netif_t* sta_netif = esp_netif_get_handle_from_ifkey("WIFI_STA_DEF");
            bool wifi_connected =
                (sta_netif && esp_netif_get_ip_info(sta_netif, &ip_info) == ESP_OK &&
                 ip_info.ip.addr != 0);
            if (chronchi_display_) {
                chronchi_display_->updateWifi(wifi_connected);
            }
        }

        vTaskDelay(pdMS_TO_TICKS(20));
    }

    virtual void StartChronchi() override {
        if (boot_mode_ == 2) {
            StartNovaOS();
            return;
        }
        StartChronchiWatch();
    }

    virtual void ChronchiLoop() override {
        if (chronchi_mode_) {
            ChronchiWatchLoop();
        } else if (nova_mode_) {
            NovaOSLoop();
        } else {
            vTaskDelay(pdMS_TO_TICKS(20));
        }
    }

    virtual void SwitchToMode(int target_mode) override {
        boot_mode_ = target_mode;
        const char* name = (target_mode == 1)   ? "Chronchi"
                           : (target_mode == 2) ? "Nova OS"
                                                : "XiaoZhi";
        ESP_LOGI(TAG, "Switching mode to %s (mode=%d)...", name, target_mode);
        Settings settings("chronchi", true);
        settings.SetInt("mode", target_mode);

        if (battery_monitor_) {
            battery_monitor_->SaveStateNow();
        }

        bool was_in_chronchi_or_nova = (chronchi_mode_ || nova_mode_);

        // Mode 1 (Chronchi Watch) <-> Mode 2 (Nova OS):
        // 100% In-Memory Seamless Switching without reboot!
        // Bluetooth BLE and Wi-Fi stay active and connected continuously.
        // HANYA jika sebelumnya sudah aktif di mode Chronchi atau Nova OS (bukan dari mode
        // XiaoZhi)!
        if (was_in_chronchi_or_nova && (target_mode == 1 || target_mode == 2)) {
            if (target_mode == 1) {
                StartChronchiWatch(0);
            } else {
                StartNovaOS();
            }
            return;
        }

        // Switching between XiaoZhi (Mode 0) and Nova/Chronchi (Mode 1/2):
        // Clean hardware reboot guarantees 100% dedicated audio codec & network resources.
        ESP_LOGI(TAG, "Rebooting into %s...", name);
        s_skip_boot_welcome_magic = kSkipBootWelcomeMagic;
        vTaskDelay(pdMS_TO_TICKS(100));
        esp_restart();
    }

    void ToggleMode() {
        Settings settings("chronchi", true);
        int cur = settings.GetInt("mode", 0);
        int target = (cur == 1) ? 0 : 1;
        SwitchToMode(target);
    }

    static void TouchpadRead(lv_indev_t* indev, lv_indev_data_t* data) {
        auto* self = static_cast<LCDWikiES3C28P_Board*>(lv_indev_get_user_data(indev));
        if (!self) {
            data->state = LV_INDEV_STATE_RELEASED;
            return;
        }

        static int16_t last_raw_x = 0, last_raw_y = 0;
        static int16_t last_scr_x = 0, last_scr_y = 0;
        static uint32_t press_start = 0;
        static uint16_t start_scr_x = 0, start_scr_y = 0;
        static bool was_pressed = false;

        bool touched = false;
        uint16_t rx = 0, ry = 0;
        bool ok = self->touch_.Read(touched, rx, ry);
        if (!ok) {
            // Keep last valid state on transient I2C fail to avoid premature release
            data->point.x = last_raw_x;
            data->point.y = last_raw_y;
            data->state = was_pressed ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
            return;
        }

        uint32_t now = esp_timer_get_time() / 1000;

        if (touched) {
            int16_t px = std::clamp((int)rx, 0, DISPLAY_WIDTH - 1);
            int16_t py = std::clamp((int)ry, 0, DISPLAY_HEIGHT - 1);

            last_raw_x = px;
            last_raw_y = py;

            // Berikan koordinat mentah (raw unrotated) ke LVGL indev.
            // LVGL secara otomatis memutar koordinat melalui lv_display_rotate_point()
            // sesuai rotasi aktif display (disp->rotation).
            data->point.x = px;
            data->point.y = py;
            data->state = LV_INDEV_STATE_PRESSED;

            // Hitung koordinat rotasi layar aktif untuk pengenalan gestur internal & logging
            lv_display_t* disp = lv_display_get_default();
            lv_point_t scr_pt = {px, py};
            if (disp) {
                lv_display_rotate_point(disp, &scr_pt);
            }
            int16_t scr_x = scr_pt.x;
            int16_t scr_y = scr_pt.y;

            last_scr_x = scr_x;
            last_scr_y = scr_y;

            if (!was_pressed) {
                was_pressed = true;
                press_start = now;
                start_scr_x = scr_x;
                start_scr_y = scr_y;
                ESP_LOGI(TAG, "Touch PRESSED at scr(%d, %d), raw(%d, %d) [rot=%d]", scr_x, scr_y,
                         px, py, self->rotation_);

                static uint32_t last_haptic_trigger = 0;
                if (now - last_haptic_trigger >= 70) {
                    last_haptic_trigger = now;
                    self->TriggerHapticClick();
                }
            }
        } else {
            data->point.x = last_raw_x;
            data->point.y = last_raw_y;
            data->state = LV_INDEV_STATE_RELEASED;

            if (was_pressed) {
                was_pressed = false;
                if (self->boot_welcome_overlay_ != nullptr) {
                    // Let the boot welcome overlay handle its own swipe-to-unlock gesture.
                    return;
                }
                uint32_t duration = now - press_start;
                int dx = std::abs((int)last_scr_x - (int)start_scr_x);
                int dy = std::abs((int)last_scr_y - (int)start_scr_y);
                ESP_LOGI(TAG, "Touch RELEASED at scr(%d, %d), dur=%lums, dx=%d, dy=%d", last_scr_x,
                         last_scr_y, duration, dx, dy);

                lv_display_t* disp = lv_display_get_default();
                int cur_w = disp ? lv_display_get_horizontal_resolution(disp) : DISPLAY_WIDTH;
                int cur_h = disp ? lv_display_get_vertical_resolution(disp) : DISPLAY_HEIGHT;
                int top_bar_h = 36;
                int bot_bar_y = cur_h - 36;

                // Short tap (finger lifted, movement < 65px, duration < 750ms)
                if (duration < 750 && dx < 65 && dy < 65) {
                    if (self->nova_mode_) {
                        // Nova OS handles all buttons and touch UI natively through LVGL widgets!
                    } else if (self->chronchi_mode_) {
                        // --- MODE CHRONCHI ---
                        // Abaikan gestur HANYA jika tap berada di area bottom navbar (y >= cur_h -
                        // 28)
                        if (start_scr_y < (cur_h - 28)) {
                            // 1. 4x klik di tengah layar -> Beralih ke Mode Nova Mini OS!
                            if (start_scr_x >= (cur_w * 15 / 100) &&
                                start_scr_x <= (cur_w * 85 / 100) &&
                                start_scr_y >= (cur_h * 15 / 100) &&
                                start_scr_y <= (cur_h * 85 / 100)) {
                                static uint32_t last_chronchi_center_tap = 0;
                                static int chronchi_center_taps = 0;
                                if (now - last_chronchi_center_tap < 600) {
                                    chronchi_center_taps++;
                                } else {
                                    chronchi_center_taps = 1;
                                }
                                last_chronchi_center_tap = now;

                                if (chronchi_center_taps == 4) {
                                    chronchi_center_taps = 0;
                                    ESP_LOGI(TAG,
                                             "4x Tap di Tengah -> Beralih ke Mode Nova Mini OS!");
                                    self->SwitchToMode(2);
                                    return;
                                }
                            }

                            // 2. Klik 2 kali (Double-Tap) di layar -> Pindah-pindah tab layar
                            // (Semua screen Chronchi)
                            if (self->chronchi_display_) {
                                static uint32_t last_chronchi_any_tap = 0;
                                static int chronchi_any_taps = 0;
                                if (now - last_chronchi_any_tap < 850) {
                                    chronchi_any_taps++;
                                } else {
                                    chronchi_any_taps = 1;
                                }
                                last_chronchi_any_tap = now;

                                if (chronchi_any_taps == 2) {
                                    chronchi_any_taps = 0;
                                    ESP_LOGI(TAG, "Double-Tap di Chronchi -> Pindah Tab Layar!");
                                    self->chronchi_display_->cycleScreen();
                                }
                            }
                        }
                    } else {
                        // --- MODE XIAOZHI ---
                        // Abaikan gestur jika modal/control center terbuka, atau jika tap berada di
                        // area top bar atau bottom navbar
                        bool modal_active =
                            (self->display_ && (self->display_->IsControlCenterVisible() ||
                                                self->display_->IsOverlayVisible() ||
                                                self->display_->IsRecentAppsModalVisible()));
                        if (!modal_active && start_scr_y > top_bar_h && start_scr_y < bot_bar_y) {
                            static uint32_t last_xz_tap = 0;
                            static int xz_taps = 0;

                            if (now - last_xz_tap < 400) {
                                xz_taps++;
                            } else {
                                xz_taps = 1;
                            }
                            last_xz_tap = now;

                            if (xz_taps == 2) {
                                ESP_LOGI(TAG,
                                         "XiaoZhi 2x tap detected, scheduling toggle listening / "
                                         "standby...");
                                self->StartDoubleTapTimer(260);
                            } else if (xz_taps == 3) {
                                self->CancelDoubleTapTimer();
                                xz_taps = 0;

                                if (start_scr_x >= (cur_w * 15 / 100) &&
                                    start_scr_x <= (cur_w * 85 / 100) &&
                                    start_scr_y >= (cur_h * 20 / 100) &&
                                    start_scr_y <= (cur_h * 80 / 100)) {
                                    ESP_LOGI(
                                        TAG,
                                        "Triple Tap di Tengah -> Beralih ke Mode Nova Mini OS!");
                                    self->SwitchToMode(2);
                                }
                            }
                        }
                    }
                } else if (self->chronchi_mode_ && duration < 600 && dx > 45 && dy < 45) {
                    if (start_scr_y > top_bar_h && start_scr_y < bot_bar_y) {
                        if (start_scr_x > last_scr_x) {
                            // Swipe Kiri -> Pindah Tab Layar
                            ESP_LOGI(TAG, "Chronchi Swipe Kiri -> Layar Berikutnya");
                            if (self->chronchi_display_) {
                                self->chronchi_display_->cycleScreen();
                            }
                        } else {
                            // Swipe Kanan -> Layar Utama (Home)
                            ESP_LOGI(TAG, "Chronchi Swipe Kanan -> Layar Utama (Home)");
                            if (self->chronchi_display_) {
                                self->chronchi_display_->showHome();
                            }
                        }
                    }
                }
            }
        }
    }

    void InitializeTouch() {
        if (TOUCH_RST_PIN != GPIO_NUM_NC) {
            gpio_config_t rst_cfg = {
                .pin_bit_mask = (1ULL << TOUCH_RST_PIN),
                .mode = GPIO_MODE_OUTPUT,
                .pull_up_en = GPIO_PULLUP_DISABLE,
                .pull_down_en = GPIO_PULLDOWN_DISABLE,
                .intr_type = GPIO_INTR_DISABLE,
            };
            gpio_config(&rst_cfg);
            gpio_set_level(TOUCH_RST_PIN, 0);
            vTaskDelay(pdMS_TO_TICKS(10));
            gpio_set_level(TOUCH_RST_PIN, 1);
            vTaskDelay(pdMS_TO_TICKS(50));
        }

        if (!touch_.Init(codec_i2c_bus_, TOUCH_I2C_ADDR)) {
            ESP_LOGW(TAG, "Touch controller not detected (ES3N28P non-touch variant)");
            return;
        }

        bool touched = false;
        uint16_t x = 0, y = 0;
        if (!touch_.Read(touched, x, y)) {
            ESP_LOGW(TAG, "Touch controller I2C read failed (ES3N28P non-touch variant)");
            return;
        }

        lv_indev_t* indev = lv_indev_create();
        lv_indev_set_type(indev, LV_INDEV_TYPE_POINTER);
        lv_indev_set_read_cb(indev, TouchpadRead);
        lv_indev_set_user_data(indev, this);
        lv_indev_set_disp(indev, lv_display_get_default());
        lv_indev_set_scroll_limit(indev, 8);
        lv_timer_t* indev_timer = lv_indev_get_read_timer(indev);
        if (indev_timer) {
            lv_timer_set_period(indev_timer, 15);
        }
        ESP_LOGI(TAG, "Capacitive touch indev initialized successfully for LVGL (15ms polling)");
    }

    void InitializeI2c() {
        i2c_master_bus_config_t i2c_bus_cfg = {
            .i2c_port = AUDIO_CODEC_I2C_NUM,
            .sda_io_num = AUDIO_CODEC_I2C_SDA_PIN,
            .scl_io_num = AUDIO_CODEC_I2C_SCL_PIN,
            .clk_source = I2C_CLK_SRC_DEFAULT,
            .glitch_ignore_cnt = 7,
            .intr_priority = 0,
            .trans_queue_depth = 0,
            .flags =
                {
                    .enable_internal_pullup = 1,
                },
        };
        ESP_ERROR_CHECK(i2c_new_master_bus(&i2c_bus_cfg, &codec_i2c_bus_));
    }

    void InitializeSpi() {
        spi_bus_config_t buscfg = {};
        buscfg.mosi_io_num = DISPLAY_MOSI_PIN;
        buscfg.miso_io_num = DISPLAY_MIS0_PIN;
        buscfg.sclk_io_num = DISPLAY_SCK_PIN;
        buscfg.quadwp_io_num = GPIO_NUM_NC;
        buscfg.quadhd_io_num = GPIO_NUM_NC;
        buscfg.max_transfer_sz = DISPLAY_WIDTH * DISPLAY_HEIGHT * sizeof(uint16_t);
        ESP_ERROR_CHECK(spi_bus_initialize(LCD_SPI_HOST, &buscfg, SPI_DMA_CH_AUTO));
    }

    void InitializeButtons() {
        if (nova_mode_) {
            boot_button_.OnClick([this]() {
                if (nova_display_) {
                    lvgl_port_lock(0);
                    if (nova_display_->GetCurrentPage() == NovaDisplay::PAGE_HOME) {
                        nova_display_->NavigateRoot(NovaDisplay::PAGE_APPS);
                    } else {
                        nova_display_->NavigateRoot(NovaDisplay::PAGE_HOME);
                    }
                    lvgl_port_unlock();
                }
            });

            boot_button_.OnDoubleClick([this]() {
                SwitchToMode(0);  // Buka Asisten AI XiaoZhi
            });

            boot_button_.OnMultipleClick(
                [this]() {
                    SwitchToMode(1);  // Buka Chronchi Smartwatch
                },
                3);

            boot_button_.OnLongPress([this]() { EnterWifiConfigMode(); });
            return;
        }

        if (chronchi_mode_) {
            boot_button_.OnClick([this]() {
                if (chronchi_display_) {
                    chronchi_display_->cycleScreen();
                }
            });

            boot_button_.OnDoubleClick([this]() {
                SwitchToMode(2);  // Kembali ke Nova Mini OS
            });

            boot_button_.OnMultipleClick(
                [this]() {
                    SwitchToMode(0);  // Buka XiaoZhi AI
                },
                3);

            boot_button_.OnLongPress([this]() {
                SwitchToMode(2);  // Kembali ke Nova Mini OS
            });
            return;
        }

        boot_button_.OnClick([this]() {
            auto& app = Application::GetInstance();
            if (YouTubeAudioPoller::GetInstance().IsPlaying()) {
                YouTubeAudioPoller::GetInstance().Abort();
                return;
            }
            if (app.GetDeviceState() == kDeviceStateSpeaking) {
                app.AbortSpeaking(kAbortReasonNone);
                return;
            }
            app.ToggleChatState();
        });

        boot_button_.OnDoubleClick(
            [this]() { YouTubeAudioPoller::GetInstance().PlayQuery("remix"); });

        boot_button_.OnMultipleClick(
            [this]() {
                SwitchToMode(2);  // Beralih ke Nova Mini OS
            },
            3);

        boot_button_.OnLongPress([this]() { EnterWifiConfigMode(); });
    }

    void InitializeLcdDisplay() {
        ESP_LOGD(TAG, "Install panel IO");
        esp_lcd_panel_io_spi_config_t io_config = {};
        io_config.cs_gpio_num = DISPLAY_CS_PIN;
        io_config.dc_gpio_num = DISPLAY_DC_PIN;
        io_config.spi_mode = DISPLAY_SPI_MODE;
        io_config.pclk_hz = DISPLAY_SPI_SCLK_HZ;
        io_config.trans_queue_depth = 10;
        io_config.lcd_cmd_bits = 8;
        io_config.lcd_param_bits = 8;
        ESP_ERROR_CHECK(esp_lcd_new_panel_io_spi(LCD_SPI_HOST, &io_config, &panel_io_));

        ESP_LOGD(TAG, "Install LCD driver ILI9341");
        esp_lcd_panel_dev_config_t panel_config = {};
        panel_config.reset_gpio_num = DISPLAY_RST_PIN;
        panel_config.rgb_ele_order = DISPLAY_RGB_ORDER;
        panel_config.bits_per_pixel = 16;
        ESP_ERROR_CHECK(esp_lcd_new_panel_ili9341(panel_io_, &panel_config, &panel_));
        ESP_LOGI(TAG, "Install LCD driver ILI9341 done");

        esp_lcd_panel_reset(panel_);
        esp_lcd_panel_init(panel_);
        esp_lcd_panel_invert_color(panel_, DISPLAY_INVERT_COLOR);
        esp_lcd_panel_swap_xy(panel_, DISPLAY_SWAP_XY);
        esp_lcd_panel_mirror(panel_, DISPLAY_MIRROR_X, DISPLAY_MIRROR_Y);

        display_ = new SpiLcdDisplay(panel_io_, panel_, DISPLAY_WIDTH, DISPLAY_HEIGHT,
                                     DISPLAY_OFFSET_X, DISPLAY_OFFSET_Y, DISPLAY_MIRROR_X,
                                     DISPLAY_MIRROR_Y, DISPLAY_SWAP_XY);
    }

    void InitializeTools() {
        auto& mcp_server = McpServer::GetInstance();
        mcp_server.AddTool("self.system.reconfigure_wifi",
                           "End this conversation and enter WiFi configuration mode.\n"
                           "**CAUTION** You must ask the user to confirm this action.",
                           PropertyList(), [this](const PropertyList& properties) {
                               EnterWifiConfigMode();
                               return true;
                           });

        mcp_server.AddTool(
            "self.system.get_battery_level",
            "Get the current battery level, charging state, and voltage of the device.",
            PropertyList(), [this](const PropertyList& properties) {
                int level = 0;
                bool charging = false, discharging = false;
                if (GetBatteryLevel(level, charging, discharging)) {
                    char buf[80];
                    snprintf(buf, sizeof(buf), "Battery: %d%%, Charging: %s, Voltage: %dmV", level,
                             charging ? "yes" : "no",
                             battery_monitor_ ? battery_monitor_->GetVoltageMv() : 0);
                    return std::string(buf);
                }
                return std::string("Battery monitor not available");
            });

        mcp_server.AddTool("self.system.get_mac_address",
                           "Dapatkan MAC address WiFi board ESP32 ini. Gunakan tool ini ketika "
                           "pengguna meminta mengunci/ mendaftarkan board ke akun XiaoZhi, atau "
                           "ketika playlist Cloud mengatakan perangkat belum terhubung.",
                           PropertyList(), [this](const PropertyList& properties) -> ReturnValue {
                               std::string mac = SystemInfo::GetMacAddress();
                               if (mac.empty()) {
                                   return std::string("MAC address tidak tersedia.");
                               }
                               return std::string("MAC board: ") + mac;
                           });

        mcp_server.AddTool(
            "self.system.calibrate_battery",
            "Kalibrasi tegangan baterai dengan membandingkan tegangan terukur multimeter (mV). "
            "Parameter measured_mv: tegangan fisik baterai dalam milivolt (contoh: 3920 untuk "
            "3.92V).",
            PropertyList({Property("measured_mv", kPropertyTypeInteger)}),
            [this](const PropertyList& properties) -> ReturnValue {
                if (!battery_monitor_) {
                    return "Battery monitor tidak tersedia";
                }
                int measured_mv = properties["measured_mv"].value<int>();
                if (measured_mv < 2500 || measured_mv > 5000) {
                    return "Nilai tegangan tidak valid (harus antara 2500mV s/d 5000mV)";
                }
                int current_mv = battery_monitor_->GetVoltageMv();
                if (current_mv <= 0) {
                    return "Gagal membaca tegangan saat ini";
                }
                float old_factor = battery_monitor_->GetCalibrationFactor();
                float new_factor = old_factor * ((float)measured_mv / (float)current_mv);
                battery_monitor_->SetCalibrationFactor(new_factor);
                char buf[128];
                snprintf(buf, sizeof(buf),
                         "Kalibrasi berhasil! Faktor lama: %.4f -> Baru: %.4f, Vbat sekarang: %dmV",
                         old_factor, new_factor, battery_monitor_->GetVoltageMv());
                return std::string(buf);
            });

        mcp_server.AddTool("self.system.set_charging_full_led_color",
                           "Atur pilihan warna LED saat baterai terisi penuh (charging selesai). "
                           "Pilihan parameter color: 'green' (hijau - default) atau 'blue' (biru).",
                           PropertyList({Property("color", kPropertyTypeString)}),
                           [this](const PropertyList& properties) -> ReturnValue {
                               std::string col = properties["color"].value<std::string>();
                               bool use_blue = (col == "blue" || col == "biru");
                               if (led_) {
                                   led_->SetFullChargeColor(use_blue);
                               }
                               return use_blue ? "Warna LED saat baterai penuh diatur ke BIRU"
                                               : "Warna LED saat baterai penuh diatur ke HIJAU";
                           });

        mcp_server.AddTool(
            "self.system.toggle_touch_haptic",
            "Aktifkan atau nonaktifkan umpan balik suara klik haptik halus saat layar sentuh "
            "ditekan. "
            "Parameter: enabled (boolean, true untuk aktifkan, false untuk matikan).",
            PropertyList({Property("enabled", kPropertyTypeBoolean)}),
            [this](const PropertyList& properties) -> ReturnValue {
                bool enabled = properties["enabled"].value<bool>();
                SetTouchHaptic(enabled);
                return enabled ? "Suara haptik layar sentuh diaktifkan"
                               : "Suara haptik layar sentuh dinonaktifkan";
            });

        // Tool Panduan Gestur Layar Sentuh & Tombol untuk XiaoZhi AI
        auto guide_handler = [](const PropertyList& properties) -> ReturnValue {
            cJSON* root = cJSON_CreateObject();
            cJSON_AddStringToObject(root, "title",
                                    "Panduan Kontrol Layar Sentuh & Tombol Fisik (LCDWiki 2.8\")");
            cJSON_AddStringToObject(root, "device", "LCDWiki ES3C28P 2.8-inch Capacitive Touch");

            cJSON* gestures = cJSON_CreateArray();

            cJSON* g1 = cJSON_CreateObject();
            cJSON_AddStringToObject(g1, "gesture", "Ketuk 1x di Layar (Single Tap)");
            cJSON_AddStringToObject(g1, "function", "Bicara / Interupsi / Stop Lagu");
            cJSON_AddStringToObject(
                g1, "description",
                "Mulai atau hentikan percakapan AI. Jika AI sedang berbicara, ketukan 1x akan "
                "langsung menyela/menghentikan bicara AI. Jika sedang memutar lagu YouTube, "
                "ketukan 1x akan menghentikan lagu.");
            cJSON_AddItemToArray(gestures, g1);

            cJSON* g2 = cJSON_CreateObject();
            cJSON_AddStringToObject(g2, "gesture", "Ketuk 2x di Layar (Double Tap)");
            cJSON_AddStringToObject(g2, "function", "Mulai Mendengarkan / Standby (Toggle Chat)");
            cJSON_AddStringToObject(g2, "description",
                                    "Ketuk layar 2 kali untuk beralih antara mendengarkan "
                                    "(listening) dan standby. Jika AI sedang berbicara atau musik "
                                    "sedang diputar, ketukan 2x akan langsung menghentikannya.");
            cJSON_AddItemToArray(gestures, g2);
            cJSON* g_tri = cJSON_CreateObject();
            cJSON_AddStringToObject(g_tri, "gesture", "Ketuk 3x di Tengah Layar (Triple Tap)");
            cJSON_AddStringToObject(g_tri, "function", "Beralih ke Mode Jam Chronchi");
            cJSON_AddStringToObject(g_tri, "description",
                                    "Ketuk layar 3 kali secara cepat di area tengah untuk beralih "
                                    "ke mode smartwatch / jam meja Chronchi (dan sebaliknya ketuk "
                                    "4x di Chronchi untuk kembali ke XiaoZhi).");
            cJSON_AddItemToArray(gestures, g_tri);

            cJSON* g3 = cJSON_CreateObject();
            cJSON_AddStringToObject(g3, "gesture", "Geser Jari ke Atas di Sisi Kanan (Swipe UP)");
            cJSON_AddStringToObject(g3, "function", "Volume Naik (+10%)");
            cJSON_AddStringToObject(g3, "description",
                                    "Menaikkan volume speaker sebesar 10% setiap usapan.");
            cJSON_AddItemToArray(gestures, g3);

            cJSON* g4 = cJSON_CreateObject();
            cJSON_AddStringToObject(g4, "gesture",
                                    "Geser Jari ke Bawah di Sisi Kanan (Swipe DOWN)");
            cJSON_AddStringToObject(g4, "function", "Volume Turun (-10%)");
            cJSON_AddStringToObject(g4, "description",
                                    "Menurunkan volume speaker sebesar 10% setiap usapan.");
            cJSON_AddItemToArray(gestures, g4);

            cJSON* g5 = cJSON_CreateObject();
            cJSON_AddStringToObject(g5, "gesture",
                                    "Geser Layar ke Kiri atau Kanan (Swipe Horizontal)");
            cJSON_AddStringToObject(g5, "function", "Beralih ke Mode Jam Chronchi");
            cJSON_AddStringToObject(
                g5, "description",
                "Beralih antara mode Asisten Suara XiaoZhi dan mode Smartwatch/Jam Meja Chronchi.");
            cJSON_AddItemToArray(gestures, g5);

            cJSON* g6 = cJSON_CreateObject();
            cJSON_AddStringToObject(g6, "gesture", "Ketuk 2x di Pojok Kiri Atas Layar");
            cJSON_AddStringToObject(g6, "function", "Rotasi Layar 180°");
            cJSON_AddStringToObject(
                g6, "description",
                "Memutar orientasi tampilan layar 180 derajat seketika tanpa perlu restart.");
            cJSON_AddItemToArray(gestures, g6);

            cJSON* g7 = cJSON_CreateObject();
            cJSON_AddStringToObject(g7, "gesture", "Tekan dan Tahan Layar >2.5 Detik (Long Press)");
            cJSON_AddStringToObject(g7, "function", "Portal Konfigurasi Wi-Fi / Mute / Max Volume");
            cJSON_AddStringToObject(
                g7, "description",
                "Tahan di tengah layar untuk membuka hotspot Wi-Fi (192.168.4.1). Tahan di pojok "
                "kanan atas untuk Volume 100%, atau pojok kanan bawah untuk Mute 0%.");
            cJSON_AddItemToArray(gestures, g7);

            cJSON_AddItemToObject(root, "touch_gestures", gestures);

            cJSON* btn = cJSON_CreateObject();
            cJSON_AddStringToObject(btn, "button", "Tombol Fisik BOOT (GPIO 0)");
            cJSON_AddStringToObject(btn, "single_click",
                                    "Mulai bicara / Interupsi suara AI / Stop YouTube.");
            cJSON_AddStringToObject(btn, "double_click", "Putar lagu remix YouTube.");
            cJSON_AddStringToObject(btn, "triple_click", "Beralih ke mode Chronchi Smartwatch.");
            cJSON_AddStringToObject(btn, "long_press", "Masuk mode pengaturan Wi-Fi.");
            cJSON_AddItemToObject(root, "physical_button", btn);

            char* json_str = cJSON_PrintUnformatted(root);
            std::string result(json_str ? json_str : "{}");
            if (json_str)
                free(json_str);
            cJSON_Delete(root);
            return result;
        };

        mcp_server.AddTool("self.get_touch_and_buttons_guide",
                           "Dapatkan panduan lengkap kontrol gestur layar sentuh (touchscreen) dan "
                           "tombol fisik pada perangkat LCDWiki 2.8 inci ini. "
                           "Panggil tool ini jika pengguna bertanya tentang: fungsi layar sentuh, "
                           "cara pakai touchscreen, gestur apa saja yang ada, "
                           "cara menaikkan volume lewat layar, cara memutar lagu remix YouTube, "
                           "cara rotasi layar 180 derajat, cara beralih ke mode jam Chronchi, "
                           "atau fungsi tombol BOOT fisik.",
                           PropertyList(), guide_handler);
    }

public:
    LCDWikiES3C28P_Board() : boot_button_(BOOT_BUTTON_GPIO) {
        // Ensure default boot mode is XiaoZhi AI Assistant (Mode 0) & Theme 1
        Settings chronchi_settings("chronchi", true);
        if (chronchi_settings.GetInt("boot_to_xz", 0) == 0) {
            // Default to Chronchi (Chronos-style UI) on a clean install.
            chronchi_settings.SetInt("mode", 2);
            chronchi_settings.SetInt("boot_to_xz", 1);
        }
        boot_mode_ = chronchi_settings.GetInt("mode", 0);
        Settings disp_settings("display", true);
        if (disp_settings.GetInt("def_th2_v5", 0) == 0) {
            disp_settings.SetInt("ui_theme", 2);
            disp_settings.SetInt("def_th2_v5", 1);
        }
        rotation_ = disp_settings.GetInt("rotation", 0);

        // Ensure default Wi-Fi TX Power is 20 dBm (Maximum range)
        Settings wifi_settings("wifi", true);
        if (wifi_settings.GetInt("def_tx20_v1", 0) == 0) {
            wifi_settings.SetInt("max_tx_power", 20);
            wifi_settings.SetInt("def_tx20_v1", 1);
        }

        InitializeI2c();
        InitializeBatteryMonitor();
        InitializeLed();
        InitializeSpi();
        InitializeLcdDisplay();
        InitializeTouch();

        if (rotation_ != 0) {
            ApplyDisplayRotation();
        }

        // Inisialisasi Zona Waktu Sistem (Default: WIB UTC+7 / Indonesia Bagian Barat)
        Settings sys_settings("system", true);
        int tz_idx = sys_settings.GetInt("tz_idx", 0);
        static const char* kTimezonesEnv[] = {"WIB-7", "WITA-8", "WIT-9",
                                              "GMT0",  "JST-9",  "EST5EDT,M3.2.0,M11.1.0"};
        const char* tz_str = kTimezonesEnv[(tz_idx >= 0 && tz_idx < 6) ? tz_idx : 0];
        setenv("TZ", tz_str, 1);
        tzset();
        ESP_LOGI(TAG, "System timezone initialized to %s", tz_str);

        esp_timer_create_args_t dt_args = {.callback =
                                               [](void* arg) {
                                                   auto* board =
                                                       static_cast<LCDWikiES3C28P_Board*>(arg);
                                                   board->OnDoubleTapTriggered();
                                               },
                                           .arg = this,
                                           .name = "dt_timer"};
        esp_timer_create(&dt_args, &double_tap_timer_);

        Settings touch_settings("touch", true);
        haptic_enabled_ = touch_settings.GetInt("haptic", 1) != 0;
        haptic_volume_ = std::clamp<int>(touch_settings.GetInt("haptic_vol", 40), 10, 100);
        haptic_style_ = std::clamp<int>(touch_settings.GetInt("haptic_style", 0), 0, 4);

        sound_fx_queue_ = xQueueCreate(8, sizeof(int));

        xTaskCreatePinnedToCore(
            [](void* arg) {
                auto* self = static_cast<LCDWikiES3C28P_Board*>(arg);
                self->HapticClickTask();
                vTaskDelete(NULL);
            },
            "haptic_click", 4096, this, 4, &haptic_task_handle_, 1);

        InitializeTemperatureSensor();
        InitializeButtons();
        InitializeTools();
        bool skip_boot_welcome = (esp_reset_reason() == ESP_RST_SW &&
                                  s_skip_boot_welcome_magic == kSkipBootWelcomeMagic);
        s_skip_boot_welcome_magic = 0;
        if (!skip_boot_welcome) {
            ShowBootWelcomeOverlay();
        }
        GetBacklight()->RestoreBrightness();
    }

    virtual ~LCDWikiES3C28P_Board() {
#if CONFIG_BT_ENABLED
        if (ble_task_handle_) {
            vTaskDelete(ble_task_handle_);
            ble_task_handle_ = nullptr;
        }
#endif
        if (haptic_task_handle_) {
            vTaskDelete(haptic_task_handle_);
            haptic_task_handle_ = nullptr;
        }
        if (sound_fx_queue_) {
            vQueueDelete(sound_fx_queue_);
            sound_fx_queue_ = nullptr;
        }
        if (temp_sensor_) {
            temperature_sensor_disable(temp_sensor_);
            temperature_sensor_uninstall(temp_sensor_);
            temp_sensor_ = nullptr;
        }
        if (double_tap_timer_) {
            esp_timer_stop(double_tap_timer_);
            esp_timer_delete(double_tap_timer_);
        }
        if (charging_led_timer_) {
            esp_timer_stop(charging_led_timer_);
            esp_timer_delete(charging_led_timer_);
            charging_led_timer_ = nullptr;
        }
        StopWav();
        delete battery_monitor_;
        delete led_;
        delete chronchi_display_;
        delete nova_display_;
    }

    virtual Led* GetLed() override { return led_; }

    virtual AudioCodec* GetAudioCodec() override {
        static struct LCDWikiES3C28PAudioCodec : public Es8311AudioCodec {
            LCDWikiES3C28PAudioCodec(void* i2c, i2c_port_t port, int in_rate, int out_rate,
                                     gpio_num_t mclk, gpio_num_t bclk, gpio_num_t ws,
                                     gpio_num_t dout, gpio_num_t din, gpio_num_t pa, uint8_t addr,
                                     bool use_mclk, bool pa_inverted)
                : Es8311AudioCodec(i2c, port, in_rate, out_rate, mclk, bclk, ws, dout, din, pa,
                                   addr, use_mclk, pa_inverted) {
                input_gain_ = 30.0;  // High-sensitivity microphone gain (+30 dB)
            }
        } audio_codec(codec_i2c_bus_, AUDIO_CODEC_I2C_NUM, AUDIO_INPUT_SAMPLE_RATE,
                      AUDIO_OUTPUT_SAMPLE_RATE, AUDIO_I2S_GPIO_MCLK, AUDIO_I2S_GPIO_BCLK,
                      AUDIO_I2S_GPIO_WS, AUDIO_I2S_GPIO_DOUT, AUDIO_I2S_GPIO_DIN,
                      AUDIO_CODEC_PA_PIN, AUDIO_CODEC_ES8311_ADDR, true, true);
        return &audio_codec;
    }

    virtual Display* GetDisplay() override { return display_; }

    virtual Backlight* GetBacklight() override {
        static PwmBacklight backlight(DISPLAY_BACKLIGHT_PIN, DISPLAY_BACKLIGHT_OUTPUT_INVERT);
        return &backlight;
    }

    virtual bool GetBatteryLevel(int& level, bool& charging, bool& discharging) override {
        if (!battery_monitor_) {
            return false;
        }
        charging = battery_monitor_->IsCharging();
        discharging = battery_monitor_->IsDischarging();
        level = battery_monitor_->GetBatteryLevel();
        return true;
    }

    virtual void ShowDownloadProgress(const char* title, int progress_pct,
                                      const char* status_text = nullptr) override {
        // 1. Selalu perbarui animasi progress bar di kolom chat XiaoZhi (LcdDisplay)
        Board::ShowDownloadProgress(title, progress_pct, status_text);

        // 2. Jika di Nova OS (Mode 2), perbarui juga kartu modal download pop-up
        if (nova_display_) {
            lvgl_port_lock(0);
            nova_display_->ShowDownloadModal(title ? title : "Mengunduh Lagu", progress_pct,
                                             status_text ? status_text : "");
            lvgl_port_unlock();
        }
    }

    virtual void CloseDownloadProgress(bool success = true) override {
        Board::CloseDownloadProgress(success);
        if (nova_display_) {
            lvgl_port_lock(0);
            nova_display_->CloseDownloadModal(success);
            lvgl_port_unlock();
        }
    }
};

DECLARE_BOARD(LCDWikiES3C28P_Board);
