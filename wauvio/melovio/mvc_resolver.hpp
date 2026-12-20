#ifndef MELOVIO_FORMAT_MVC_RESOLVER_HPP
#define MELOVIO_FORMAT_MVC_RESOLVER_HPP
#pragma once

#include "mvc_schema.hpp"

#include "../vocal/v3.hpp"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <string>

namespace melovio::format {

inline constexpr const char* MVC_EXT = ".mvc";

inline bool isMvcPath(const std::string& path) {
    if (path.size() < 4u) return false;
    std::string ext = path.substr(path.size() - 4u);
    for (char& c : ext) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return ext == MVC_EXT;
}

inline wauvio::vocal::v3::VoiceProfile findBuiltinVoiceProfile(const std::string& base_id) {
    wauvio::vocal::v3::VoiceProfile prof;
    if (!base_id.empty() && wauvio::vocal::v3::make_voice(base_id, prof)) return prof;
    return wauvio::vocal::v3::default_profile();
}

/// Builds an MvcVoice from any VoiceProfile. When embed_wvc is true, embeds the
/// serialized .wvc profile text so custom vowel formants and personas are preserved standalone.
inline MvcVoice makeMvcFromProfile(const wauvio::vocal::v3::VoiceProfile& base, bool embed_wvc = true) {
    MvcVoice mvc;
    mvc.base_voice_id = embed_wvc ? std::string() : base.id;
    if (embed_wvc) {
        mvc.embedded_base_wvc = wauvio::vocal::v3::profile_to_text(base);
    }
    mvc.id = base.id.empty() ? "custom_voice" : base.id;
    mvc.display_name = base.display.empty() ? mvc.id : base.display;
    mvc.language = base.language;
    mvc.notes = base.notes;
    mvc.natural_amount = base.natural_amount;

    mvc.model.f4 = base.model.f4;
    mvc.model.f5 = base.model.f5;
    mvc.model.f6 = base.model.f6;
    mvc.model.singer_formant_hz = base.model.singer_formant_hz;
    mvc.model.singer_formant_bw = base.model.singer_formant_bw;
    mvc.model.rd_base = base.model.rd_base;
    mvc.model.aspiration = base.model.aspiration;
    mvc.model.tilt_hz_min = base.model.tilt_hz_min;
    mvc.model.tilt_hz_max = base.model.tilt_hz_max;
    mvc.model.synthetic = base.model.synthetic;
    mvc.model.vib_depth_st = base.model.vib_depth_st;
    mvc.model.vib_rate_hz = base.model.vib_rate_hz;
    mvc.model.vib_delay = base.model.vib_delay;
    mvc.model.vib_fade = base.model.vib_fade;
    mvc.model.range_low = base.model.range_low;
    mvc.model.range_high = base.model.range_high;
    mvc.model.hard_low = base.model.hard_low;
    mvc.model.hard_high = base.model.hard_high;

    mvc.tune.out_scale = base.model.tune.out_scale;
    mvc.tune.asp_gain = base.model.tune.asp_gain;
    mvc.tune.fric_gain = base.model.tune.fric_gain;
    mvc.tune.upper_gain = base.model.tune.upper_gain;
    mvc.tune.sing_gain = base.model.tune.sing_gain;
    mvc.tune.air_gain = base.model.tune.air_gain;
    mvc.tune.pre_gain = base.model.tune.pre_gain;
    mvc.tune.f23_gain = base.model.tune.f23_gain;

    // Seed commonly sculpted default style controls
    mvc.style_overrides["brightness"] = base.style.brightness;
    mvc.style_overrides["breathiness"] = base.style.breathiness;
    mvc.style_overrides["tension"] = base.style.tension;
    mvc.style_overrides["power"] = base.style.power;
    mvc.style_overrides["resonance"] = base.style.resonance;
    mvc.style_overrides["femininity"] = base.style.femininity;
    mvc.style_overrides["formant_shift"] = base.style.formant_shift;
    mvc.style_overrides["growl"] = base.style.growl;
    mvc.style_overrides["fry"] = base.style.fry;
    mvc.style_overrides["air"] = base.style.air;
    mvc.style_overrides["reg"] = base.style.reg;
    mvc.style_overrides["reg_auto"] = base.style.reg_auto;
    mvc.style_overrides["elision"] = base.style.elision;
    mvc.style_overrides["phrase_shaping"] = base.style.phrase_shaping;
    mvc.style_overrides["fast_clarity"] = base.style.fast_clarity;
    mvc.style_overrides["fricative_polish"] = base.style.fricative_polish;
    mvc.style_overrides["body_warmth"] = base.style.body_warmth;
    mvc.style_overrides["low_reg_identity"] = base.style.low_reg_identity;
    mvc.style_overrides["transition_glue"] = base.style.transition_glue;
    mvc.style_overrides["glottal_realism"] = base.style.glottal_realism;

    return mvc;
}

/// Initializes an MvcVoice derived from a Yune V3 voice ID or .wvc path.
inline MvcVoice makeMvcFromBase(const std::string& base_id) {
    const auto base = findBuiltinVoiceProfile(base_id);
    MvcVoice mvc = makeMvcFromProfile(base, false);
    mvc.base_voice_id = base.id;
    mvc.id = base.id.empty() ? "custom_voice" : (base.id + "_custom");
    mvc.display_name = base.display.empty() ? "Custom Voice" : (base.display + " (Derived)");
    mvc.notes = base.display.empty() ? std::string() : ("Derived from " + base.display);
    return mvc;
}

/// Resolves an MvcVoice into a full Yune V3 VoiceProfile ready for Singer::set_profile().
inline wauvio::vocal::v3::VoiceProfile resolveMvcToProfile(const MvcVoice& mvc) {
    using namespace wauvio::vocal::v3;
    VoiceProfile p = findBuiltinVoiceProfile(mvc.base_voice_id);
    if (!mvc.embedded_base_wvc.empty()) {
        VoiceProfile parsed;
        if (profile_from_text(mvc.embedded_base_wvc, parsed)) {
            p = std::move(parsed);
        }
    }

    p.id = mvc.id;
    p.display = mvc.display_name;
    p.language = mvc.language;
    p.notes = mvc.notes;
    p.natural_amount = std::clamp(mvc.natural_amount, 0.0f, 1.0f);
    p.model.name = mvc.display_name;

    // Apply formant scaling & per-vowel Hz deltas
    for (int v = 0; v < 5; ++v) {
        auto& vt = p.model.vowel[v];
        vt.f1 = std::clamp(vt.f1 * mvc.model.formant_scale * mvc.model.f1_scale +
                               mvc.model.vowel_f1_delta[static_cast<std::size_t>(v)],
                           180.f, 1600.f);
        vt.f2 = std::clamp(vt.f2 * mvc.model.formant_scale * mvc.model.f2_scale +
                               mvc.model.vowel_f2_delta[static_cast<std::size_t>(v)],
                           500.f, 3600.f);
        vt.f3 = std::clamp(vt.f3 * mvc.model.formant_scale * mvc.model.f3_scale +
                               mvc.model.vowel_f3_delta[static_cast<std::size_t>(v)],
                           1500.f, 4800.f);
        vt.b1 = std::clamp(vt.b1 * mvc.model.bw_scale, 20.f, 500.f);
        vt.b2 = std::clamp(vt.b2 * mvc.model.bw_scale, 30.f, 600.f);
        vt.b3 = std::clamp(vt.b3 * mvc.model.bw_scale, 40.f, 800.f);
    }

    auto safe_f = [](float v, float lo, float hi, float def) { return std::isfinite(v) ? std::clamp(v, lo, hi) : def; };
    p.model.f4 = safe_f(mvc.model.f4, 1500.f, 6500.f, p.model.f4);
    p.model.f5 = safe_f(mvc.model.f5, 2000.f, 8000.f, p.model.f5);
    p.model.f6 = safe_f(mvc.model.f6, 2500.f, 10000.f, p.model.f6);
    p.model.singer_formant_hz = safe_f(mvc.model.singer_formant_hz, 1500.f, 5500.f, p.model.singer_formant_hz);
    p.model.singer_formant_bw = safe_f(mvc.model.singer_formant_bw, 40.f, 1200.f, p.model.singer_formant_bw);
    p.model.rd_base = mvc.model.rd_base;
    p.model.aspiration = mvc.model.aspiration;
    p.model.tilt_hz_min = mvc.model.tilt_hz_min;
    p.model.tilt_hz_max = mvc.model.tilt_hz_max;
    p.model.synthetic = mvc.model.synthetic;
    p.model.vib_depth_st = mvc.model.vib_depth_st;
    p.model.vib_rate_hz = mvc.model.vib_rate_hz;
    p.model.vib_delay = mvc.model.vib_delay;
    p.model.vib_fade = mvc.model.vib_fade;
    p.model.range_low = mvc.model.range_low;
    p.model.range_high = mvc.model.range_high;
    p.model.hard_low = mvc.model.hard_low;
    p.model.hard_high = mvc.model.hard_high;

    p.model.tune.out_scale = mvc.tune.out_scale;
    p.model.tune.asp_gain = mvc.tune.asp_gain;
    p.model.tune.fric_gain = mvc.tune.fric_gain;
    p.model.tune.upper_gain = mvc.tune.upper_gain;
    p.model.tune.sing_gain = mvc.tune.sing_gain;
    p.model.tune.air_gain = mvc.tune.air_gain;
    p.model.tune.pre_gain = mvc.tune.pre_gain;
    p.model.tune.f23_gain = mvc.tune.f23_gain;

    // Apply sparse Style overrides
    for (const auto& [k, val] : mvc.style_overrides) {
        if (auto field = style_field(k)) {
            p.style.*field = val;
        }
    }

    // Add/override custom personas
    for (const auto& [pname, fields] : mvc.custom_personas) {
        Style ps = p.style;
        for (const auto& [k, val] : fields) {
            if (auto field = style_field(k)) {
                ps.*field = val;
            }
        }
        p.personas.add(pname, ps);
    }

    return p;
}

inline cask::Result<void> saveMvc(const std::filesystem::path& path, const MvcVoice& mvc) {
    return cask::try_save(path, mvc, cask::SaveOptions{true, false});
}

inline cask::Result<MvcVoice> loadMvc(const std::filesystem::path& path) {
    return cask::try_load<MvcVoice>(path);
}

inline bool exportMvcToWvc(const std::filesystem::path& path, const MvcVoice& mvc) {
    const auto profile = resolveMvcToProfile(mvc);
    return wauvio::vocal::v3::save_profile(profile, path.string());
}

/// Loads a plain-text .wvc voicebank and exports a self-contained .mvc (Cask binary) file.
inline bool exportWvcToMvc(const std::filesystem::path& wvc_path,
                           const std::filesystem::path& mvc_out_path,
                           std::string* err = nullptr) {
    wauvio::vocal::v3::VoiceProfile profile;
    if (!wauvio::vocal::v3::load_profile(wvc_path.string(), profile, err)) {
        return false;
    }
    const MvcVoice mvc = makeMvcFromProfile(profile, true);
    const auto r = saveMvc(mvc_out_path, mvc);
    if (!r.ok()) {
        if (err) *err = r.error();
        return false;
    }
    return true;
}

/// Unified loader accepting either Melovio .mvc (Cask binary) or Wauvio .wvc (plain text).
inline bool loadAnyVoicebank(const std::string& path,
                             wauvio::vocal::v3::VoiceProfile& out,
                             std::string* err = nullptr) {
    if (isMvcPath(path)) {
        auto r = loadMvc(path);
        if (!r.ok()) {
            if (err) *err = r.error();
            return false;
        }
        out = resolveMvcToProfile(r.value());
        return true;
    }
    return wauvio::vocal::v3::load_profile(path, out, err);
}

} // namespace melovio::format

#endif // MELOVIO_FORMAT_MVC_RESOLVER_HPP
