#ifndef MELOVIO_FORMAT_MVC_SCHEMA_HPP
#define MELOVIO_FORMAT_MVC_SCHEMA_HPP
#pragma once

#include "Cask.hpp"

#include <array>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace melovio::format {

/// Parametric overrides applied on top of a base Yune V3 VoiceModel.
struct MvcModelOverrides {
    float formant_scale = 1.0f;           ///< Global multiplier on F1..F3
    float f1_scale = 1.0f;
    float f2_scale = 1.0f;
    float f3_scale = 1.0f;
    float bw_scale = 1.0f;                ///< Multiplier on B1..B3
    std::array<float, 5> vowel_f1_delta = {0.f, 0.f, 0.f, 0.f, 0.f}; // a, i, u, e, o (Hz)
    std::array<float, 5> vowel_f2_delta = {0.f, 0.f, 0.f, 0.f, 0.f};
    std::array<float, 5> vowel_f3_delta = {0.f, 0.f, 0.f, 0.f, 0.f};

    float f4 = 3500.f;
    float f5 = 4500.f;
    float f6 = 5500.f;
    float singer_formant_hz = 2800.f;
    float singer_formant_bw = 500.f;

    float rd_base = 1.00f;
    float aspiration = 0.015f;
    float tilt_hz_min = 2400.f;
    float tilt_hz_max = 9000.f;
    float synthetic = 0.50f;

    float vib_depth_st = 0.25f;
    float vib_rate_hz = 5.5f;
    float vib_delay = 0.30f;
    float vib_fade = 0.35f;

    int range_low = 48;
    int range_high = 84;
    int hard_low = 36;
    int hard_high = 96;
};

/// Engine-level Tune gain overrides (mirrors wauvio::vocal::v3::Tune).
struct MvcTuneOverrides {
    float out_scale = 0.50f;
    float asp_gain = 1.50f;
    float fric_gain = 0.25f;
    float upper_gain = 2.00f;
    float sing_gain = 1.20f;
    float air_gain = 0.10f;
    float pre_gain = 1.0f;
    float f23_gain = 12.0f;
};

/// Default Melovio post-processing stage bundled with an .mvc voice.
struct MvcPostDefaults {
    std::string vocal_fx_preset = "natural"; ///< none, natural, pop, intimate, hall
    float mic_proximity = 0.0f;
    float mic_air = 0.0f;
    float mic_de_ess = 0.0f;
    float mic_mouth_noise = 0.0f;
};

/// Canonical .mvc (Melovio Voice Container) derived voicebank stored with Cask.hpp.
struct MvcVoice {
    std::uint32_t schema_version = 1u;
    std::string id = "custom_voice";
    std::string display_name = "Custom Voice";
    std::string author = "";
    std::string version = "1.0.0";
    std::string language = "ja";
    std::string notes = "Derived in Melovio Studio";
    std::vector<std::string> tags;

    /// Built-in Yune V3 base voice ID ("yune", "akari", "itsuki", "koharu", "kyouka", "mio", "reiha", "yune-old").
    std::string base_voice_id;
    /// Optional embedded .wvc text if derived from a non-builtin external bank.
    std::string embedded_base_wvc;

    MvcModelOverrides model;
    MvcTuneOverrides tune;
    float natural_amount = 0.6f;

    /// Sparse Style field overrides keyed by wauvio::vocal::v3::style_field(name).
    std::map<std::string, float> style_overrides;
    /// Custom personas: persona_name -> (style_field_name -> value).
    std::map<std::string, std::map<std::string, float>> custom_personas;

    MvcPostDefaults post;
};

} // namespace melovio::format

CASK_STRUCT(melovio::format::MvcModelOverrides,
            formant_scale, f1_scale, f2_scale, f3_scale, bw_scale,
            vowel_f1_delta, vowel_f2_delta, vowel_f3_delta,
            f4, f5, f6, singer_formant_hz, singer_formant_bw,
            rd_base, aspiration, tilt_hz_min, tilt_hz_max, synthetic,
            vib_depth_st, vib_rate_hz, vib_delay, vib_fade,
            range_low, range_high, hard_low, hard_high)

CASK_STRUCT(melovio::format::MvcTuneOverrides,
            out_scale, asp_gain, fric_gain, upper_gain,
            sing_gain, air_gain, pre_gain, f23_gain)

CASK_STRUCT(melovio::format::MvcPostDefaults,
            vocal_fx_preset, mic_proximity, mic_air, mic_de_ess, mic_mouth_noise)

CASK_STRUCT(melovio::format::MvcVoice,
            schema_version, id, display_name, author, version, language, notes, tags,
            base_voice_id, embedded_base_wvc,
            model, tune, natural_amount, style_overrides, custom_personas, post)

#endif // MELOVIO_FORMAT_MVC_SCHEMA_HPP
