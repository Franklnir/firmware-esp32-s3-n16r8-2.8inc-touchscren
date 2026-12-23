#include "audio_codec.h"
#include "board.h"
#include "settings.h"

#include "esp_ae_eq.h"
#include <esp_log.h>
#include <esp_memory_utils.h>
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <driver/i2s_common.h>

#define TAG "AudioCodec"

namespace {

struct EqBandSpec {
    esp_ae_eq_filter_type_t type;
    uint32_t nominal_fc;
    float q;
};

constexpr EqBandSpec kEqBandSpecs[AudioCodec::kEqBandCount] = {
    {ESP_AE_EQ_FILTER_LOW_SHELF, 160, 0.707f},
    {ESP_AE_EQ_FILTER_PEAK, 420, 1.0f},
    {ESP_AE_EQ_FILTER_PEAK, 1100, 1.0f},
    {ESP_AE_EQ_FILTER_PEAK, 3200, 1.1f},
    {ESP_AE_EQ_FILTER_HIGH_SHELF, 7200, 0.707f},
};

const std::array<std::array<int8_t, AudioCodec::kEqBandCount>, AudioCodec::kEqPresetCount> kEqPresetTable = {{
    {{0, 0, 0, 0, 0}},     // 0: Normal (Flat)
    {{7, 4, -1, -2, 1}},   // 1: Bass+ (Bass Boost)
    {{-3, -1, 6, 6, 3}},   // 2: Vokal (Vokal Jernih / AI / Berita)
    {{4, 1, 0, 4, 5}},     // 3: Pop (Musik & Radio Hits)
    {{4, 3, -1, -3, -4}},  // 4: Malam (Hangat / Lembut)
}};

const char* const kEqPresetNames[AudioCodec::kEqPresetCount + 1] = {
    "Normal", "Bass+", "Vokal", "Pop", "Malam", "Custom",
};

int8_t ClampGainDb(int val) {
    return static_cast<int8_t>(std::clamp<int>(val, AudioCodec::kEqMinGainDb, AudioCodec::kEqMaxGainDb));
}

uint16_t ComputePreScaleQ8(const std::array<int8_t, AudioCodec::kEqBandCount>& gains) {
    int8_t max_pos = 0;
    for (int8_t g : gains) {
        if (g > max_pos) {
            max_pos = g;
        }
    }
    if (max_pos <= 2) return 256;
    if (max_pos <= 4) return 224;
    if (max_pos <= 6) return 192;
    if (max_pos <= 8) return 166;
    return 144;
}

esp_ae_eq_filter_para_t BuildFilterPara(int band_idx, int sample_rate, int8_t gain_db) {
    const auto& spec = kEqBandSpecs[band_idx];
    uint32_t max_fc = std::max<uint32_t>(300, static_cast<uint32_t>((sample_rate * 42) / 100));
    uint32_t fc = std::min<uint32_t>(spec.nominal_fc, max_fc);
    return esp_ae_eq_filter_para_t{
        .filter_type = spec.type,
        .fc = fc,
        .q = spec.q,
        .gain = static_cast<float>(gain_db),
    };
}

}  // namespace

AudioCodec::AudioCodec() {
    Settings settings("audio", false);
    output_volume_ = settings.GetInt("output_volume", 75);
    if (output_volume_ < 0) {
        output_volume_ = 0;
    }
    if (output_volume_ > 100) {
        output_volume_ = 100;
    }
    LoadEqSettings();
}

AudioCodec::~AudioCodec() {
    std::lock_guard<std::mutex> lock(eq_mutex_);
    if (eq_handle_ != nullptr) {
        esp_ae_eq_close(static_cast<esp_ae_eq_handle_t>(eq_handle_));
        eq_handle_ = nullptr;
    }
}

void AudioCodec::OutputData(std::vector<int16_t>& data) {
    if (Board::GetInstance().IsChronchiMode()) {
        ApplyEqualizer(data);
    }
    Write(data.data(), data.size());
}

void AudioCodec::OutputRawData(const std::vector<int16_t>& data) {
    if (!data.empty()) {
        Write(data.data(), data.size());
    }
}

bool AudioCodec::InputData(std::vector<int16_t>& data) {
    int samples = Read(data.data(), data.size());
    if (samples > 0) {
        return true;
    }
    return false;
}

void AudioCodec::Start() {
    Settings settings("audio", false);
    output_volume_ = settings.GetInt("output_volume", output_volume_);
    if (output_volume_ < 0) {
        output_volume_ = 0;
    }
    if (output_volume_ > 100) {
        output_volume_ = 100;
    }

    ESP_LOGI(TAG, "Audio codec started (volume=%d, eq=%s)", output_volume_, GetEqPresetName(eq_preset_));
    SetOutputVolume(output_volume_);
    {
        std::lock_guard<std::mutex> lock(eq_mutex_);
        if (eq_has_non_zero_) {
            EnsureEqHandleLocked();
        }
    }
}

void AudioCodec::LoadEqSettings() {
    Settings settings("audio", false);
    int preset = settings.GetInt("eq_preset", 0);
    if (preset < 0 || preset > kEqPresetCustom) {
        preset = 0;
    }
    std::array<int8_t, kEqBandCount> custom{};
    for (int i = 0; i < kEqBandCount; ++i) {
        char key[8];
        snprintf(key, sizeof(key), "eq_c%d", i);
        custom[i] = ClampGainDb(settings.GetInt(key, 0));
    }

    std::lock_guard<std::mutex> lock(eq_mutex_);
    eq_preset_ = preset;
    eq_custom_gains_ = custom;
    RefreshEqParametersLocked();
}

const std::array<int8_t, AudioCodec::kEqBandCount>& AudioCodec::GetEqPresetBands(int preset) {
    if (preset < 0 || preset >= kEqPresetCount) {
        return kEqPresetTable[0];
    }
    return kEqPresetTable[preset];
}

const char* AudioCodec::GetEqPresetName(int preset) {
    if (preset < 0 || preset > kEqPresetCustom) {
        return kEqPresetNames[0];
    }
    return kEqPresetNames[preset];
}

std::array<int8_t, AudioCodec::kEqBandCount> AudioCodec::eq_custom_bands() const {
    std::lock_guard<std::mutex> lock(eq_mutex_);
    return eq_custom_gains_;
}

std::array<int8_t, AudioCodec::kEqBandCount> AudioCodec::GetActiveEqBands() const {
    std::lock_guard<std::mutex> lock(eq_mutex_);
    if (eq_preset_ == kEqPresetCustom) {
        return eq_custom_gains_;
    }
    return GetEqPresetBands(eq_preset_);
}

void AudioCodec::RefreshEqParametersLocked() {
    const auto active = (eq_preset_ == kEqPresetCustom) ? eq_custom_gains_ : GetEqPresetBands(eq_preset_);
    bool non_zero = false;
    for (int8_t g : active) {
        if (g != 0) {
            non_zero = true;
            break;
        }
    }
    eq_has_non_zero_ = non_zero;
    eq_pre_scale_q8_ = ComputePreScaleQ8(active);

    if (eq_handle_ != nullptr && eq_sample_rate_ > 0) {
        for (int i = 0; i < kEqBandCount; ++i) {
            esp_ae_eq_filter_para_t para = BuildFilterPara(i, eq_sample_rate_, active[i]);
            esp_ae_eq_set_filter_para(static_cast<esp_ae_eq_handle_t>(eq_handle_), static_cast<uint8_t>(i), &para);
        }
    }
}

bool AudioCodec::EnsureEqHandleLocked() {
    if (output_sample_rate_ <= 0 || output_channels_ <= 0) {
        return false;
    }
    if (eq_handle_ != nullptr && eq_sample_rate_ == output_sample_rate_ && eq_channels_ == output_channels_) {
        return true;
    }
    if (eq_handle_ != nullptr) {
        esp_ae_eq_close(static_cast<esp_ae_eq_handle_t>(eq_handle_));
        eq_handle_ = nullptr;
    }

    const auto active = (eq_preset_ == kEqPresetCustom) ? eq_custom_gains_ : GetEqPresetBands(eq_preset_);
    esp_ae_eq_filter_para_t paras[kEqBandCount];
    for (int i = 0; i < kEqBandCount; ++i) {
        paras[i] = BuildFilterPara(i, output_sample_rate_, active[i]);
    }

    esp_ae_eq_cfg_t cfg = {
        .sample_rate = static_cast<uint32_t>(output_sample_rate_),
        .channel = static_cast<uint8_t>(output_channels_),
        .bits_per_sample = 16,
        .filter_num = kEqBandCount,
        .para = paras,
    };

    esp_ae_eq_handle_t hd = nullptr;
    esp_ae_err_t rc = esp_ae_eq_open(&cfg, &hd);
    if (rc != ESP_AE_ERR_OK || hd == nullptr) {
        ESP_LOGW(TAG, "esp_ae_eq_open failed (rc=%d, rate=%d, ch=%d)", rc, output_sample_rate_, output_channels_);
        return false;
    }
    eq_handle_ = hd;
    eq_sample_rate_ = output_sample_rate_;
    eq_channels_ = output_channels_;
    return true;
}

void AudioCodec::SetEqPreset(int preset) {
    if (preset < 0 || preset > kEqPresetCustom) {
        preset = 0;
    }
    {
        std::lock_guard<std::mutex> lock(eq_mutex_);
        eq_preset_ = preset;
        RefreshEqParametersLocked();
        if (eq_has_non_zero_) {
            EnsureEqHandleLocked();
        }
    }
    Settings settings("audio", true);
    settings.SetInt("eq_preset", preset);
    ESP_LOGI(TAG, "Equalizer preset set to %s (%d)", GetEqPresetName(preset), preset);
}

void AudioCodec::SetEqCustomBands(const std::array<int8_t, kEqBandCount>& bands, bool persist) {
    std::array<int8_t, kEqBandCount> clamped{};
    for (int i = 0; i < kEqBandCount; ++i) {
        clamped[i] = ClampGainDb(bands[i]);
    }
    {
        std::lock_guard<std::mutex> lock(eq_mutex_);
        eq_preset_ = kEqPresetCustom;
        eq_custom_gains_ = clamped;
        RefreshEqParametersLocked();
        if (eq_has_non_zero_) {
            EnsureEqHandleLocked();
        }
    }
    if (persist) {
        Settings settings("audio", true);
        settings.SetInt("eq_preset", kEqPresetCustom);
        for (int i = 0; i < kEqBandCount; ++i) {
            char key[8];
            snprintf(key, sizeof(key), "eq_c%d", i);
            settings.SetInt(key, clamped[i]);
        }
        ESP_LOGI(TAG, "Custom EQ saved: [%d, %d, %d, %d, %d] dB",
                 clamped[0], clamped[1], clamped[2], clamped[3], clamped[4]);
    }
}

void AudioCodec::ApplyEqualizer(std::vector<int16_t>& data) {
    if (data.empty()) {
        return;
    }
    std::lock_guard<std::mutex> lock(eq_mutex_);
    if (!eq_has_non_zero_ || !EnsureEqHandleLocked()) {
        return;
    }

    if (eq_pre_scale_q8_ < 256) {
        const int32_t scale = static_cast<int32_t>(eq_pre_scale_q8_);
        for (size_t i = 0; i < data.size(); ++i) {
            data[i] = static_cast<int16_t>((static_cast<int32_t>(data[i]) * scale) >> 8);
        }
    }

    const uint32_t sample_num = static_cast<uint32_t>(data.size() / static_cast<size_t>(std::max(1, output_channels_)));
    if (sample_num > 0) {
        esp_ae_eq_process(static_cast<esp_ae_eq_handle_t>(eq_handle_), sample_num,
                          reinterpret_cast<esp_ae_sample_t>(data.data()),
                          reinterpret_cast<esp_ae_sample_t>(data.data()));
    }
}

void AudioCodec::SetOutputVolume(int volume) {
    if (volume < 0) {
        volume = 0;
    }
    if (volume > 100) {
        volume = 100;
    }
    output_volume_ = volume;
    ESP_LOGI(TAG, "Set output volume to %d", output_volume_);

    int stack_probe = 0;
    if (esp_ptr_internal(&stack_probe)) {
        Settings settings("audio", true);
        settings.SetInt("output_volume", output_volume_);
    }
}

void AudioCodec::SetOutputVolumeTransient(int volume) {
    SetOutputVolume(volume);
}

void AudioCodec::SetInputGain(float gain) {
    input_gain_ = gain;
    ESP_LOGI(TAG, "Set input gain to %.1f", input_gain_);
}

void AudioCodec::EnableInput(bool enable) {
    if (enable == input_enabled_) {
        return;
    }
    input_enabled_ = enable;
    ESP_LOGI(TAG, "Set input enable to %s", enable ? "true" : "false");
}

void AudioCodec::EnableOutput(bool enable) {
    if (enable == output_enabled_) {
        return;
    }
    output_enabled_ = enable;
    ESP_LOGI(TAG, "Set output enable to %s", enable ? "true" : "false");
}
