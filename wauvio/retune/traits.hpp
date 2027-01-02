#pragma once

// =============================================================================
//  Wauvio Retune — Voice Character Traits, Seeded Generation & Persona Packing
//  Namespace: wauvio::retune
//
//  Generates, retunes, and mutates Yune V3 VoiceProfiles purely from acoustic
//  vocal-tract & glottal physics (zero hardcoded character voicebanks).
//  Designed for both C++ / CLI workflows and direct slider binding in Melovio.
// =============================================================================

#include "common.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <string>
#include <vector>

namespace wauvio {
    namespace retune {

        // ---------------------------------------------------------------------
        //  High-Level Character Trait Sliders (Melovio UI-ready)
        // ---------------------------------------------------------------------

        struct VoiceTraits {
            float pitch_register = 0.0f;  ///< -1.0 deep bass .. 0.0 alto/tenor .. +1.0 high soprano
            float tract_length   = 0.0f;  ///< -1.0 short/bright/young .. 0.0 neutral .. +1.0 long/deep/mature
            float age            = 0.45f; ///<  0.0 youthful .. 0.5 adult .. 1.0 mature
            float weight         = 0.45f; ///<  0.0 light/delicate .. 1.0 heavy/chesty/powerful
            float brightness     = 0.55f; ///<  0.0 dark/mellow .. 1.0 crystalline/bright
            float breathiness    = 0.22f; ///<  0.0 pure/clean .. 1.0 airy/whispery
            float resonance      = 0.55f; ///<  0.0 soft/diffuse .. 1.0 focused/ringing
            float nasality       = 0.35f; ///<  0.0 open/oral .. 1.0 forward/nasal
            float clarity        = 0.60f; ///<  0.0 rounded/mellow .. 1.0 crisp/peripheral vowels
            float vibrato        = 0.45f; ///<  0.0 straight .. 0.5 pop .. 1.0 lush/wide
            float expressiveness = 0.60f; ///<  0.0 steady/precise .. 1.0 emotive/human
            float synthetic      = 0.45f; ///<  0.0 organic .. 1.0 vocal-synth sheen
        };

        enum class Archetype {
            Neutral,
            BrightSoprano,
            SoftAlto,
            WarmMezzo,
            CrispTenor,
            DeepBaritone,
            YouthfulHigh,
            AiryWhisper,
            PowerBelter,
            ClassicSynth
        };

        struct ArchetypeInfo {
            Archetype   id;
            const char* name;
            const char* summary;
            VoiceTraits traits;
        };

        inline const std::vector<ArchetypeInfo>& archetype_catalog() {
            static const std::vector<ArchetypeInfo> kList = {
                { Archetype::Neutral, "neutral", "Balanced mid-range acoustic template",
                  VoiceTraits{ 0.00f,  0.00f, 0.45f, 0.45f, 0.55f, 0.22f, 0.55f, 0.35f, 0.60f, 0.45f, 0.60f, 0.45f } },
                { Archetype::BrightSoprano, "soprano", "Clear, bright upper-register female voice",
                  VoiceTraits{ 0.65f, -0.45f, 0.35f, 0.36f, 0.78f, 0.20f, 0.64f, 0.38f, 0.76f, 0.52f, 0.64f, 0.55f } },
                { Archetype::SoftAlto, "alto", "Warm, relaxed lower female voice",
                  VoiceTraits{ 0.12f,  0.10f, 0.55f, 0.42f, 0.42f, 0.38f, 0.48f, 0.28f, 0.48f, 0.46f, 0.70f, 0.32f } },
                { Archetype::WarmMezzo, "mezzo", "Expressive, balanced mid-high female voice",
                  VoiceTraits{ 0.35f, -0.18f, 0.45f, 0.50f, 0.60f, 0.22f, 0.62f, 0.34f, 0.65f, 0.55f, 0.68f, 0.42f } },
                { Archetype::CrispTenor, "tenor", "Focused, agile male tenor voice",
                  VoiceTraits{-0.42f,  0.32f, 0.48f, 0.58f, 0.58f, 0.16f, 0.66f, 0.36f, 0.66f, 0.46f, 0.60f, 0.44f } },
                { Archetype::DeepBaritone, "baritone", "Dark, resonant deep male voice",
                  VoiceTraits{-0.82f,  0.72f, 0.72f, 0.76f, 0.36f, 0.15f, 0.64f, 0.26f, 0.50f, 0.42f, 0.58f, 0.34f } },
                { Archetype::YouthfulHigh, "youthful", "Delicate, crystalline high-pitched young voice",
                  VoiceTraits{ 0.90f, -0.82f, 0.15f, 0.24f, 0.84f, 0.26f, 0.58f, 0.44f, 0.78f, 0.38f, 0.62f, 0.58f } },
                { Archetype::AiryWhisper, "airy", "Intimate, breathy close-mic ballad voice",
                  VoiceTraits{ 0.30f, -0.15f, 0.40f, 0.20f, 0.48f, 0.78f, 0.36f, 0.22f, 0.45f, 0.42f, 0.78f, 0.22f } },
                { Archetype::PowerBelter, "power", "Strong, projecting chest-driven rock/anisong voice",
                  VoiceTraits{ 0.28f, -0.12f, 0.52f, 0.86f, 0.74f, 0.10f, 0.82f, 0.42f, 0.78f, 0.62f, 0.72f, 0.48f } },
                { Archetype::ClassicSynth, "synth", "Tight, crisp classic vocal-synth sheen",
                  VoiceTraits{ 0.55f, -0.38f, 0.30f, 0.40f, 0.86f, 0.14f, 0.72f, 0.48f, 0.86f, 0.35f, 0.36f, 0.90f } }
            };
            return kList;
        }

        inline VoiceTraits archetype_traits(Archetype a) {
            for (const auto& item : archetype_catalog()) {
                if (item.id == a) return item.traits;
            }
            return VoiceTraits{};
        }

        inline bool archetype_from_name(const std::string& raw, Archetype& out) {
            std::string s = raw;
            for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            for (const auto& item : archetype_catalog()) {
                if (s == item.name) { out = item.id; return true; }
            }
            if (s == "bright_soprano" || s == "brightsoprano") { out = Archetype::BrightSoprano; return true; }
            if (s == "soft_alto"      || s == "softalto")      { out = Archetype::SoftAlto;      return true; }
            if (s == "warm_mezzo"     || s == "warmmezzo")     { out = Archetype::WarmMezzo;     return true; }
            if (s == "crisp_tenor"    || s == "crisptenor")    { out = Archetype::CrispTenor;    return true; }
            if (s == "deep_baritone"  || s == "deepbaritone" || s == "bass") { out = Archetype::DeepBaritone; return true; }
            if (s == "youthful_high"  || s == "young")         { out = Archetype::YouthfulHigh;  return true; }
            if (s == "airy_whisper"   || s == "whisper")       { out = Archetype::AiryWhisper;   return true; }
            if (s == "power_belter"   || s == "belter" || s == "rock") { out = Archetype::PowerBelter; return true; }
            if (s == "classic_synth"  || s == "vocaloid")      { out = Archetype::ClassicSynth;  return true; }
            return false;
        }

        inline VoiceTraits sanitize_traits(VoiceTraits t) noexcept {
            t.pitch_register = clamp11(t.pitch_register);
            t.tract_length   = clamp11(t.tract_length);
            t.age            = clamp01(t.age);
            t.weight         = clamp01(t.weight);
            t.brightness     = clamp01(t.brightness);
            t.breathiness    = clamp01(t.breathiness);
            t.resonance      = clamp01(t.resonance);
            t.nasality       = clamp01(t.nasality);
            t.clarity        = clamp01(t.clarity);
            t.vibrato        = clamp01(t.vibrato);
            t.expressiveness = clamp01(t.expressiveness);
            t.synthetic      = clamp01(t.synthetic);
            return t;
        }

        // ---------------------------------------------------------------------
        //  Dynamic Engine Tune Balancing
        // ---------------------------------------------------------------------

        /// Dynamically balances Yune V3 VoiceModel::Tune gains to match the voice's
        /// formant geometry, brightness, weight, breathiness, and resonance.
        inline void rebalance_tune(vocal::v3::VoiceModel& m, const VoiceTraits& raw_traits) {
            const VoiceTraits t = sanitize_traits(raw_traits);
            const float ts = safe_clamp(m.tract_scale(), 0.72f, 1.30f, 1.0f);

            // Narrower bandwidths (higher resonance) peak slightly hotter, so trim out_scale gently.
            const float base_out = 0.70f - 0.08f * (ts - 0.90f) - 0.06f * (t.resonance - 0.5f) + 0.04f * (t.weight - 0.5f);
            m.tune.out_scale  = safe_clamp(base_out, 0.52f, 0.82f, 0.65f);
            m.tune.asp_gain   = safe_clamp(1.80f + 2.20f * t.breathiness + 0.35f * (1.0f - t.weight), 1.40f, 4.40f, 2.50f);
            m.tune.fric_gain  = safe_clamp(0.24f + 0.12f * t.clarity + 0.06f * t.brightness, 0.20f, 0.42f, 0.30f);
            m.tune.upper_gain = safe_clamp(2.40f + 2.10f * t.brightness + 0.90f * (ts - 0.90f) + 0.40f * t.synthetic, 1.80f, 5.20f, 3.60f);
            m.tune.sing_gain  = safe_clamp(1.45f + 1.45f * t.resonance + 0.55f * t.weight, 1.10f, 3.60f, 2.20f);
            m.tune.air_gain   = safe_clamp(0.04f + 0.18f * t.breathiness + 0.03f * t.brightness, 0.03f, 0.26f, 0.09f);
            m.tune.pre_gain   = safe_clamp(0.88f + 0.28f * t.brightness, 0.80f, 1.25f, 1.00f);
            m.tune.f23_gain   = safe_clamp(19.0f + 12.0f * t.brightness + 5.0f * t.clarity + 4.0f * (ts - 0.90f), 14.0f, 38.0f, 26.0f);
        }

        // ---------------------------------------------------------------------
        //  Automatic Persona Pack Derivation
        // ---------------------------------------------------------------------

        struct PersonaPackOptions {
            bool include_extended = true; ///< Adds power, airy, sweet, dark, cool, whisper, tearful alongside normal & soft
            float contrast        = 1.0f; ///< 0.5 = subtle personas .. 1.0 = standard .. 1.3 = dramatic
        };

        /// Populates a voice-coherent PersonaLibrary derived from the profile's own Normal Style.
        inline void derive_personas(vocal::v3::VoiceProfile& p, const PersonaPackOptions& opt = {}) {
            using namespace vocal::v3;
            const float c = safe_clamp(opt.contrast, 0.2f, 1.5f, 1.0f);
            const Style base = p.style;

            auto shift = [&](float val, float delta, float lo = 0.0f, float hi = 1.0f) {
                return safe_clamp(val + delta * c, lo, hi, val);
            };

            PersonaLibrary lib;
            lib.add("normal", base);

            // soft: rounder, gentler, warmer, slightly breathier
            {
                Style s = base;
                s.brightness         = shift(s.brightness, -0.14f);
                s.breathiness        = shift(s.breathiness, +0.16f);
                s.tension            = shift(s.tension, -0.15f);
                s.softness           = shift(s.softness, +0.34f);
                s.power              = shift(s.power, -0.18f);
                s.attack_sharpness   = shift(s.attack_sharpness, -0.18f);
                s.consonant_strength = shift(s.consonant_strength, -0.10f);
                s.release            = shift(s.release, +0.14f);
                s.legato             = shift(s.legato, +0.10f);
                s.air                = shift(s.air, +0.10f);
                s.grit               = shift(s.grit, -0.35f);
                sanitize_style(s);
                lib.add("soft", s);
            }

            if (opt.include_extended) {
                // power: stronger chest projection, higher tension, crisper attack
                {
                    Style s = base;
                    s.brightness         = shift(s.brightness, +0.12f);
                    s.breathiness        = shift(s.breathiness, -0.10f);
                    s.tension            = shift(s.tension, +0.24f);
                    s.softness           = shift(s.softness, -0.25f);
                    s.power              = shift(s.power, +0.34f);
                    s.resonance          = shift(s.resonance, +0.14f);
                    s.attack_sharpness   = shift(s.attack_sharpness, +0.18f);
                    s.consonant_strength = shift(s.consonant_strength, +0.12f);
                    s.grit               = shift(s.grit, +0.26f);
                    s.glottal_onset      = shift(s.glottal_onset, +0.15f);
                    sanitize_style(s);
                    lib.add("power", s);
                }
                // airy: floating, high-air ballad look
                {
                    Style s = base;
                    s.brightness         = shift(s.brightness, +0.04f);
                    s.breathiness        = shift(s.breathiness, +0.32f);
                    s.tension            = shift(s.tension, -0.20f);
                    s.softness           = shift(s.softness, +0.30f);
                    s.power              = shift(s.power, -0.24f);
                    s.air                = shift(s.air, +0.32f);
                    s.reg                = shift(s.reg, +0.22f);
                    s.noise_blend        = shift(s.noise_blend, +0.35f);
                    s.release            = shift(s.release, +0.16f);
                    sanitize_style(s);
                    lib.add("airy", s);
                }
                // sweet: brighter, gently lifted formant & open smile
                {
                    Style s = base;
                    s.brightness         = shift(s.brightness, +0.10f);
                    s.breathiness        = shift(s.breathiness, +0.08f);
                    s.softness           = shift(s.softness, +0.20f);
                    s.femininity         = shift(s.femininity, +0.12f);
                    s.formant_shift      = safe_clamp(s.formant_shift + 0.35f * c, -6.0f, 6.0f, s.formant_shift);
                    s.mouth_open         = safe_clamp(s.mouth_open + 0.14f * c, -1.0f, 1.0f, s.mouth_open);
                    s.legato             = shift(s.legato, +0.12f);
                    s.scoop              = safe_clamp(s.scoop + 0.12f * c, 0.0f, 2.5f, s.scoop);
                    sanitize_style(s);
                    lib.add("sweet", s);
                }
                // dark: deeper tract tilt, warmer body, heavier mood
                {
                    Style s = base;
                    s.brightness         = shift(s.brightness, -0.24f);
                    s.tension            = shift(s.tension, +0.08f);
                    s.resonance          = shift(s.resonance, +0.06f);
                    s.body_warmth        = shift(s.body_warmth, +0.24f);
                    s.formant_shift      = safe_clamp(s.formant_shift - 0.65f * c, -6.0f, 6.0f, s.formant_shift);
                    s.mumble             = safe_clamp(s.mumble + 0.14f * c, -1.0f, 1.0f, s.mumble);
                    s.reg                = shift(s.reg, -0.10f);
                    sanitize_style(s);
                    lib.add("dark", s);
                }
                // cool: crisp, restrained vibrato and tight pitch tracking
                {
                    Style s = base;
                    s.tension            = shift(s.tension, +0.06f);
                    s.softness           = shift(s.softness, -0.18f);
                    s.consonant_strength = shift(s.consonant_strength, +0.10f);
                    s.vowel_clarity      = shift(s.vowel_clarity, +0.10f);
                    s.pitch_response     = shift(s.pitch_response, +0.18f);
                    s.overshoot          = shift(s.overshoot, -0.14f);
                    s.scoop              = safe_clamp(s.scoop * (1.0f - 0.55f * clamp01(c)), 0.0f, 2.5f, s.scoop);
                    if (s.vibrato_depth > 0.0f) s.vibrato_depth *= std::max(0.25f, 1.0f - 0.45f * c);
                    sanitize_style(s);
                    lib.add("cool", s);
                }
                // whisper: intimate un-tensed whisper-adjacent delivery
                {
                    Style s = base;
                    s.brightness         = shift(s.brightness, -0.18f);
                    s.breathiness        = shift(s.breathiness, +0.52f);
                    s.tension            = shift(s.tension, -0.32f);
                    s.softness           = shift(s.softness, +0.50f);
                    s.power              = shift(s.power, -0.34f);
                    s.air                = shift(s.air, +0.46f);
                    s.noise_blend        = shift(s.noise_blend, +0.55f);
                    s.attack_sharpness   = shift(s.attack_sharpness, -0.24f);
                    s.consonant_strength = shift(s.consonant_strength, -0.16f);
                    sanitize_style(s);
                    lib.add("whisper", s);
                }
                // tearful: delicate tremor, poignant scoops, soft glottal edge
                {
                    Style s = base;
                    s.breathiness        = shift(s.breathiness, +0.18f);
                    s.softness           = shift(s.softness, +0.20f);
                    s.tremor             = shift(s.tremor, +0.28f);
                    s.tremor_rate        = 7.2f;
                    s.fry                = shift(s.fry, +0.10f);
                    s.scoop              = safe_clamp(s.scoop + 0.28f * c, 0.0f, 2.5f, s.scoop);
                    s.overshoot          = shift(s.overshoot, +0.15f);
                    s.exit_fall          = safe_clamp(s.exit_fall + 0.22f * c, 0.0f, 2.5f, s.exit_fall);
                    s.release            = shift(s.release, +0.16f);
                    sanitize_style(s);
                    lib.add("tearful", s);
                }
            }

            p.personas = std::move(lib);
        }

        /// Derives the persona pack of a changed voice, but keeps the personas `base` came with, moved as far as its Normal style moved.
        inline void rebuild_personas_from(vocal::v3::VoiceProfile& out, const vocal::v3::VoiceProfile& base, const PersonaPackOptions& opt = {}) {
            derive_personas(out, opt);
            for (const std::string& name : base.personas.names())
                if (const auto* persona = base.personas.find(name); persona && name != "normal")
                    out.personas.add(name, shift_style(persona->look, base.style, out.style));
        }

        // ---------------------------------------------------------------------
        //  Acoustic Physics Mapping: VoiceTraits <-> VoiceProfile
        // ---------------------------------------------------------------------

        namespace detail {
            // Generic Japanese 5-vowel acoustic midpoint (neutral adult, tract_scale ~ 0.935).
            // Pure textbook vowel geometry (a, i, u, e, o) with no character voicebank data.
            struct BaseVowel { float f1, f2, f3, b1, b2, b3, f1_track; };
            inline const std::array<BaseVowel, 5>& neutral_japanese_vowels() {
                static const std::array<BaseVowel, 5> kV = {{
                    /* a */ { 805.0f, 1365.0f, 2820.0f, 122.0f, 124.0f, 182.0f, 0.80f },
                    /* i */ { 310.0f, 2620.0f, 3300.0f,  90.0f, 142.0f, 192.0f, 0.42f },
                    /* u */ { 352.0f, 1340.0f, 2610.0f,  96.0f, 120.0f, 174.0f, 0.42f },
                    /* e */ { 530.0f, 2240.0f, 3000.0f, 106.0f, 130.0f, 182.0f, 0.72f },
                    /* o */ { 540.0f,  925.0f, 2660.0f, 106.0f, 115.0f, 174.0f, 0.72f }
                }};
                return kV;
            }
        } // namespace detail

        /// Builds a complete Yune V3 VoiceProfile deterministically from VoiceTraits.
        /// Every acoustic parameter (formants, bandwidths, upper resonances, glottal source,
        /// range, Tune gains, Style, and personas) is derived coherently from vocal-tract physics.
        inline vocal::v3::VoiceProfile build_voice_from_traits(const VoiceTraits& raw_traits,
                                                               const std::string& id = "retuned_voice",
                                                               const std::string& display = "Retuned Voice",
                                                               const std::string& notes = "",
                                                               const PersonaPackOptions& persona_opt = {}) {
            using namespace vocal::v3;
            const VoiceTraits t = sanitize_traits(raw_traits);

            VoiceProfile p = default_profile();
            p.id = id.empty() ? "retuned_voice" : id;
            p.display = display.empty() ? p.id : display;
            p.language = "ja";
            p.notes = notes.empty() ? "Generated with wauvio::retune" : notes;
            p.natural_amount = safe_clamp(0.18f + 0.34f * t.expressiveness * (1.0f - 0.55f * t.synthetic), 0.05f, 0.65f, 0.30f);

            VoiceModel& m = p.model;
            m.name = p.display;

            // 1. Vocal tract length scaling (short tract = higher formants, long tract = lower)
            const float s_tract = safe_clamp(
                1.00f - 0.165f * t.tract_length + 0.068f * t.pitch_register - 0.048f * (t.age - 0.45f),
                0.78f, 1.24f, 1.00f);

            // Differential Fant-style scaling: F1 shifts slightly more on open vowels, F2 on front vowels
            const float s_f1 = std::pow(s_tract, 0.94f);
            const float s_f2 = std::pow(s_tract, 1.02f);
            const float s_f3 = std::pow(s_tract, 0.98f);

            // Neutral schwa center scaled to this vocal tract (for clarity / vowel triangle expansion)
            const float schwa_f1 = 505.0f * s_f1;
            const float schwa_f2 = 1520.0f * s_f2;
            const float periph   = lerpf(0.84f, 1.12f, t.clarity);

            // Bandwidth scaling: tighter when resonant, wider when breathy or youthful
            const float bw_scale = s_tract * lerpf(1.20f, 0.84f, t.resonance)
                                 * (1.0f + 0.16f * t.breathiness)
                                 * lerpf(1.06f, 0.95f, t.age);

            const auto& base_v = detail::neutral_japanese_vowels();
            for (int v = 0; v < 5; ++v) {
                VowelTarget& dst = m.vowel[v];
                const float raw_f1 = base_v[v].f1 * s_f1;
                const float raw_f2 = base_v[v].f2 * s_f2;
                const float raw_f3 = base_v[v].f3 * s_f3;

                dst.f1 = schwa_f1 + (raw_f1 - schwa_f1) * periph;
                dst.f2 = schwa_f2 + (raw_f2 - schwa_f2) * periph;
                dst.f3 = raw_f3 * lerpf(0.97f, 1.03f, t.brightness);

                dst.b1 = base_v[v].b1 * bw_scale * (1.0f + 0.10f * t.breathiness);
                dst.b2 = base_v[v].b2 * bw_scale;
                dst.b3 = base_v[v].b3 * bw_scale;
                dst.gain = 1.0f;
                dst.f1_track = safe_clamp(base_v[v].f1_track * lerpf(0.88f, 1.08f, clamp01(0.5f + 0.5f * t.pitch_register)), 0.25f, 0.95f, 0.65f);
                dst.f2_track = 0.0f;
            }

            // 2. Upper formants & singer's formant cluster
            m.f4 = 3980.0f * s_tract * lerpf(0.97f, 1.03f, t.brightness);
            m.f5 = 5150.0f * s_tract * lerpf(0.97f, 1.03f, t.brightness);
            m.f6 = 6600.0f * s_tract * lerpf(0.97f, 1.03f, t.brightness);
            m.b4 = 250.0f * s_tract * lerpf(1.14f, 0.88f, t.resonance);
            m.b5 = 315.0f * s_tract * lerpf(1.14f, 0.88f, t.resonance);
            m.b6 = 475.0f * s_tract * lerpf(1.14f, 0.88f, t.resonance);

            m.singer_formant_hz = (2920.0f * std::pow(s_tract, 0.72f)) + 160.0f * (t.brightness - 0.5f);
            m.singer_formant_bw = lerpf(690.0f, 440.0f, t.resonance);

            // 3. Comfortable & hard MIDI pitch ranges
            const float center_midi = 62.5f + 11.5f * t.pitch_register;
            const float half_span   = 13.5f + 3.0f * (1.0f - t.weight * 0.45f) + 1.5f * clamp01(0.5f + 0.5f * t.pitch_register);
            m.range_low  = static_cast<int>(std::lround(center_midi - half_span));
            m.range_high = static_cast<int>(std::lround(center_midi + half_span));
            m.hard_low   = m.range_low  - (t.pitch_register < -0.3f ? 7 : 10);
            m.hard_high  = m.range_high + (t.pitch_register >  0.5f ? 8 : 9);

            // 4. Glottal LF source & spectral tilt
            m.rd_base     = safe_clamp(1.04f - 0.26f * (t.weight - 0.45f) + 0.34f * (t.breathiness - 0.22f) - 0.08f * (t.age - 0.45f), 0.68f, 1.52f, 0.96f);
            m.aspiration  = safe_clamp(0.011f + 0.028f * t.breathiness + 0.004f * (1.0f - t.weight), 0.006f, 0.050f, 0.018f);
            m.tilt_hz_min = 1750.0f + 950.0f * t.brightness + 420.0f * (s_tract - 0.95f);
            m.tilt_hz_max = 7200.0f + 4200.0f * t.brightness + 1600.0f * (s_tract - 0.95f);
            m.synthetic   = safe_clamp(0.18f + 0.72f * t.synthetic, 0.15f, 0.95f, 0.55f);

            // 5. Vibrato defaults
            m.vib_depth_st = lerpf(0.06f, 0.54f, t.vibrato);
            m.vib_rate_hz  = safe_clamp(5.15f + 0.55f * (1.0f - t.age) + 0.45f * t.vibrato + 0.20f * t.pitch_register, 4.4f, 6.8f, 5.5f);
            m.vib_delay    = lerpf(0.46f, 0.20f, t.vibrato);
            m.vib_fade     = lerpf(0.48f, 0.22f, t.vibrato);

            // 6. Nasal acoustic coupling
            m.nasal_zero_q     = lerpf(3.6f, 2.5f, t.nasality);
            m.nasal_zero_depth = lerpf(0.45f, 0.85f, t.nasality);
            m.nasal_pole_hz    = 265.0f * std::pow(s_tract, 0.35f);
            m.nasal_pole_gain  = lerpf(1.05f, 1.85f, t.nasality);
            m.nasal_bw_widen   = lerpf(0.35f, 0.60f, t.nasality);

            // 7. Dynamic engine Tune gains
            rebalance_tune(m, t);

            // 8. Default Normal Style
            Style& s = p.style;
            s.brightness         = safe_clamp(0.34f + 0.56f * t.brightness, 0.25f, 0.95f, 0.65f);
            s.breathiness        = safe_clamp(0.07f + 0.42f * t.breathiness, 0.04f, 0.62f, 0.18f);
            s.tension            = safe_clamp(0.24f + 0.44f * t.weight - 0.16f * t.breathiness, 0.15f, 0.82f, 0.44f);
            s.softness           = safe_clamp(0.12f + 0.46f * (1.0f - t.weight) + 0.22f * t.breathiness, 0.0f, 0.80f, 0.30f);
            s.power              = safe_clamp(0.20f + 0.56f * t.weight - 0.14f * t.breathiness, 0.12f, 0.88f, 0.42f);
            s.resonance          = safe_clamp(0.38f + 0.42f * t.resonance, 0.30f, 0.88f, 0.58f);
            s.femininity         = safe_clamp(0.50f - 0.12f * t.tract_length + 0.08f * t.pitch_register, 0.32f, 0.72f, 0.50f);

            s.vibrato_depth      = m.vib_depth_st * 0.92f;
            s.vibrato_rate       = m.vib_rate_hz;
            s.vibrato_delay      = m.vib_delay;
            s.vibrato_fade       = m.vib_fade;

            s.portamento         = safe_clamp(0.045f + 0.065f * t.expressiveness * (1.0f - 0.35f * t.clarity), 0.025f, 0.13f, 0.075f);
            s.pitch_response     = safe_clamp(0.42f + 0.36f * (1.0f - t.expressiveness * 0.5f) + 0.14f * t.synthetic, 0.35f, 0.88f, 0.55f);
            s.overshoot          = safe_clamp(0.06f + 0.30f * t.expressiveness, 0.02f, 0.45f, 0.22f);
            s.scoop              = safe_clamp(0.10f + 0.38f * t.expressiveness, 0.02f, 0.65f, 0.30f);
            s.exit_fall          = safe_clamp(0.08f + 0.28f * t.expressiveness, 0.02f, 0.48f, 0.22f);
            s.micro              = safe_clamp(0.04f + 0.18f * t.expressiveness * (1.0f - 0.6f * t.synthetic), 0.0f, 0.30f, 0.08f);

            s.consonant_strength = safe_clamp(0.36f + 0.34f * t.clarity, 0.28f, 0.80f, 0.52f);
            s.consonant_duration = safe_clamp(1.06f - 0.14f * t.clarity, 0.85f, 1.18f, 1.00f);
            s.vowel_clarity      = safe_clamp(0.40f + 0.42f * t.clarity, 0.35f, 0.88f, 0.60f);
            s.legato             = safe_clamp(0.45f + 0.32f * t.expressiveness - 0.12f * t.clarity, 0.30f, 0.85f, 0.60f);
            s.attack_sharpness   = safe_clamp(0.32f + 0.34f * t.weight + 0.14f * t.clarity - 0.16f * t.breathiness, 0.22f, 0.80f, 0.48f);
            s.release            = safe_clamp(0.42f + 0.28f * t.expressiveness + 0.12f * t.breathiness, 0.30f, 0.85f, 0.56f);
            s.dynamic_timbre     = safe_clamp(0.42f + 0.28f * t.expressiveness, 0.30f, 0.78f, 0.55f);

            s.formant_shift      = safe_clamp(-0.25f * t.tract_length, -0.8f, 0.8f, 0.0f);
            s.air                = safe_clamp(0.03f + 0.24f * t.breathiness, 0.02f, 0.35f, 0.09f);
            s.reg                = safe_clamp(0.04f + 0.18f * (1.0f - t.weight) + 0.08f * t.breathiness, 0.0f, 0.35f, 0.08f);
            s.reg_auto           = safe_clamp(0.25f + 0.40f * t.expressiveness, 0.0f, 0.75f, 0.45f);
            s.porta_interval     = safe_clamp(0.15f + 0.35f * t.expressiveness, 0.0f, 0.65f, 0.30f);
            s.bidakuon           = safe_clamp(0.15f + 0.35f * t.nasality, 0.0f, 0.60f, 0.25f);
            s.n_nasalize         = safe_clamp(0.35f + 0.45f * t.nasality, 0.25f, 0.88f, 0.50f);
            s.mumble             = safe_clamp(0.14f - 0.26f * t.clarity, -0.20f, 0.22f, 0.0f);
            s.grit               = safe_clamp(0.42f * std::max(0.0f, t.weight - 0.45f) / 0.55f, 0.0f, 0.55f, 0.0f);
            s.natural            = 0.0f; // Singer::natural() applies profile.natural_amount at render setup

            // V3.6–V3.10 phrasing & acoustic realism fields
            const float organic  = clamp01(1.0f - 0.55f * t.synthetic);
            s.elision            = safe_clamp(0.42f + 0.30f * t.expressiveness, 0.25f, 0.82f, 0.55f);
            s.phrase_shaping     = safe_clamp(0.42f + 0.36f * t.expressiveness, 0.25f, 0.86f, 0.60f);
            s.fast_clarity       = safe_clamp(0.48f + 0.34f * t.clarity, 0.35f, 0.88f, 0.65f);
            s.fricative_polish   = safe_clamp(0.55f + 0.22f * organic, 0.45f, 0.85f, 0.65f);
            s.body_warmth        = safe_clamp(0.38f + 0.34f * t.weight + 0.14f * (1.0f - t.brightness), 0.30f, 0.84f, 0.55f);
            s.low_reg_identity   = safe_clamp(0.45f + 0.30f * clamp01(0.5f + 0.5f * t.pitch_register), 0.35f, 0.80f, 0.62f);
            s.transition_glue    = safe_clamp(0.45f + 0.28f * t.expressiveness, 0.30f, 0.80f, 0.60f);
            s.glottal_realism    = safe_clamp(0.42f + 0.34f * organic, 0.25f, 0.82f, 0.60f);
            s.open_tract         = safe_clamp(0.50f + 0.28f * t.resonance, 0.40f, 0.85f, 0.65f);
            s.source_realism     = safe_clamp(0.40f + 0.36f * organic, 0.25f, 0.82f, 0.60f);
            s.coart_bursts       = safe_clamp(0.50f + 0.26f * t.clarity, 0.40f, 0.82f, 0.65f);
            s.head_bloom         = safe_clamp(0.48f + 0.30f * t.expressiveness, 0.35f, 0.84f, 0.65f);
            s.micro_prosody      = safe_clamp(0.38f + 0.36f * t.expressiveness, 0.20f, 0.82f, 0.60f);
            s.noise_blend        = safe_clamp(0.55f * std::max(0.0f, t.breathiness - 0.30f) / 0.70f, 0.0f, 0.65f, 0.0f);

            p.parse.cute = (t.age < 0.25f && t.pitch_register > 0.55f);

            sanitize_profile(p);
            derive_personas(p, persona_opt);
            return p;
        }

        /// Inverse estimation: inspects any existing VoiceProfile (.wvc / .mvc) and
        /// estimates its position along all 12 VoiceTraits sliders (ideal for Melovio UI binding).
        inline VoiceTraits estimate_traits(const vocal::v3::VoiceProfile& p) {
            using namespace vocal::v3;
            const VoiceModel& m = p.model;
            const Style& s = p.style;
            VoiceTraits t;

            const float center_midi = 0.5f * static_cast<float>(m.range_low + m.range_high);
            t.pitch_register = clamp11((center_midi - 62.5f) / 11.5f);

            // Invert vocal tract scale relative to neutral midpoint (~0.935)
            const float ts_rel = safe_clamp(m.tract_scale() / 0.935f, 0.72f, 1.32f, 1.0f);
            t.tract_length = clamp11((1.00f - ts_rel + 0.068f * t.pitch_register) / 0.165f);

            // Age from tract length, vibrato rate, and range maturity
            const float vib_r = (s.vibrato_rate > 0.f ? s.vibrato_rate : m.vib_rate_hz);
            t.age = clamp01(0.45f + 0.30f * t.tract_length - 0.18f * (vib_r - 5.5f) - 0.12f * t.pitch_register);

            // Weight from Rd, power, tension, softness
            const float w_rd = clamp01((1.16f - m.rd_base) / 0.44f);
            t.weight = clamp01(0.35f * w_rd + 0.30f * s.power + 0.25f * s.tension + 0.10f * (1.0f - s.softness));

            // Brightness from style brightness and glottal tilt
            const float b_tilt = clamp01((m.tilt_hz_max - 7000.0f) / 4500.0f);
            t.brightness = clamp01(0.55f * ((s.brightness - 0.34f) / 0.56f) + 0.45f * b_tilt);

            // Breathiness from aspiration, style breathiness, air, noise_blend
            const float br_asp = clamp01((m.aspiration - 0.011f) / 0.028f);
            const float br_st  = clamp01((s.breathiness - 0.07f) / 0.42f);
            t.breathiness = clamp01(0.40f * br_asp + 0.40f * br_st + 0.12f * (s.air / 0.30f) + 0.08f * s.noise_blend);

            // Resonance from bandwidth tightness + style resonance
            const float avg_bw = (m.vowel[0].b1 + m.vowel[0].b2 + m.vowel[1].b1 + m.vowel[4].b1) * 0.25f;
            const float res_bw = clamp01((135.0f * ts_rel - avg_bw) / (45.0f * ts_rel));
            t.resonance = clamp01(0.55f * ((s.resonance - 0.38f) / 0.42f) + 0.45f * res_bw);

            // Nasality from nasal pole gain & n_nasalize
            t.nasality = clamp01(0.50f * ((m.nasal_pole_gain - 1.05f) / 0.80f) + 0.50f * ((s.n_nasalize - 0.35f) / 0.45f));

            // Clarity from Bark vowel triangle area (typical Japanese 5-vowel span ~6.0..10.8 Bark^2) + style clarity
            const ProfileAudit aud = audit_profile(p);
            const float vsa_n = clamp01((aud.vowel_triangle_bark2 - 6.0f) / 4.8f);
            t.clarity = clamp01(0.40f * vsa_n + 0.35f * ((s.vowel_clarity - 0.40f) / 0.42f) + 0.25f * ((s.consonant_strength - 0.36f) / 0.34f));

            // Vibrato from depth
            const float vd = (s.vibrato_depth >= 0.f ? s.vibrato_depth : m.vib_depth_st);
            t.vibrato = clamp01((vd - 0.06f) / 0.48f);

            // Expressiveness from scoop, overshoot, phrase_shaping, legato
            t.expressiveness = clamp01(0.30f * (s.scoop / 0.50f) + 0.25f * (s.overshoot / 0.38f) +
                                       0.25f * s.phrase_shaping + 0.20f * s.legato);

            // Synthetic sheen
            t.synthetic = clamp01((m.synthetic - 0.18f) / 0.72f);

            return sanitize_traits(t);
        }

        // ---------------------------------------------------------------------
        //  Relative Trait Retuning on Any Existing VoiceProfile
        // ---------------------------------------------------------------------

        /// Applies a VoiceTraits target onto an existing VoiceProfile with blending `strength` (0..1),
        /// preserving the existing voice's unique formant fingerprint while moving it toward `target`.
        inline vocal::v3::VoiceProfile apply_traits(const vocal::v3::VoiceProfile& base,
                                                    const VoiceTraits& target_traits,
                                                    float strength = 1.0f,
                                                    bool rebuild_personas = true) {
            using namespace vocal::v3;
            const float a = clamp01(strength);
            if (a <= 1e-6f) return base;

            const VoiceTraits cur = estimate_traits(base);
            const VoiceProfile synth_cur = build_voice_from_traits(cur, base.id, base.display, base.notes);
            const VoiceProfile synth_tgt = build_voice_from_traits(target_traits, base.id, base.display, base.notes);

            VoiceProfile out = base;
            VoiceModel& m = out.model;

            // The other values move by the difference the traits make, so traits that stay the same change nothing
            const auto moved = [](float val, float c0, float c1, float amount) { return val + (c1 - c0) * amount; };

            // Apply multiplicative log-ratios on formants & bandwidths so the base voice's unique character stays intact
            for (int v = 0; v < 5; ++v) {
                auto scale_ratio = [&](float val, float c0, float c1) {
                    const float ratio = std::max(0.55f, std::min(1.80f, c1 / std::max(1.0f, c0)));
                    return val * std::pow(ratio, a);
                };
                m.vowel[v].f1 = scale_ratio(m.vowel[v].f1, synth_cur.model.vowel[v].f1, synth_tgt.model.vowel[v].f1);
                m.vowel[v].f2 = scale_ratio(m.vowel[v].f2, synth_cur.model.vowel[v].f2, synth_tgt.model.vowel[v].f2);
                m.vowel[v].f3 = scale_ratio(m.vowel[v].f3, synth_cur.model.vowel[v].f3, synth_tgt.model.vowel[v].f3);
                m.vowel[v].b1 = scale_ratio(m.vowel[v].b1, synth_cur.model.vowel[v].b1, synth_tgt.model.vowel[v].b1);
                m.vowel[v].b2 = scale_ratio(m.vowel[v].b2, synth_cur.model.vowel[v].b2, synth_tgt.model.vowel[v].b2);
                m.vowel[v].b3 = scale_ratio(m.vowel[v].b3, synth_cur.model.vowel[v].b3, synth_tgt.model.vowel[v].b3);
                m.vowel[v].f1_track = moved(m.vowel[v].f1_track, synth_cur.model.vowel[v].f1_track, synth_tgt.model.vowel[v].f1_track, a);
            }

            auto delta_ratio = [&](float val, float c0, float c1) {
                const float ratio = std::max(0.55f, std::min(1.80f, c1 / std::max(1e-4f, c0)));
                return val * std::pow(ratio, a);
            };
            m.f4 = delta_ratio(m.f4, synth_cur.model.f4, synth_tgt.model.f4);
            m.f5 = delta_ratio(m.f5, synth_cur.model.f5, synth_tgt.model.f5);
            m.f6 = delta_ratio(m.f6, synth_cur.model.f6, synth_tgt.model.f6);
            m.b4 = delta_ratio(m.b4, synth_cur.model.b4, synth_tgt.model.b4);
            m.b5 = delta_ratio(m.b5, synth_cur.model.b5, synth_tgt.model.b5);
            m.b6 = delta_ratio(m.b6, synth_cur.model.b6, synth_tgt.model.b6);
            m.singer_formant_hz = delta_ratio(m.singer_formant_hz, synth_cur.model.singer_formant_hz, synth_tgt.model.singer_formant_hz);
            m.singer_formant_bw = delta_ratio(m.singer_formant_bw, synth_cur.model.singer_formant_bw, synth_tgt.model.singer_formant_bw);

            m.rd_base      = moved(m.rd_base, synth_cur.model.rd_base, synth_tgt.model.rd_base, a);
            m.aspiration   = moved(m.aspiration, synth_cur.model.aspiration, synth_tgt.model.aspiration, a);
            m.tilt_hz_min  = delta_ratio(m.tilt_hz_min, synth_cur.model.tilt_hz_min, synth_tgt.model.tilt_hz_min);
            m.tilt_hz_max  = delta_ratio(m.tilt_hz_max, synth_cur.model.tilt_hz_max, synth_tgt.model.tilt_hz_max);
            m.vib_depth_st = moved(m.vib_depth_st, synth_cur.model.vib_depth_st, synth_tgt.model.vib_depth_st, a);
            m.vib_rate_hz  = moved(m.vib_rate_hz, synth_cur.model.vib_rate_hz, synth_tgt.model.vib_rate_hz, a);
            m.vib_delay    = moved(m.vib_delay, synth_cur.model.vib_delay, synth_tgt.model.vib_delay, a);
            m.vib_fade     = moved(m.vib_fade, synth_cur.model.vib_fade, synth_tgt.model.vib_fade, a);
            m.synthetic    = moved(m.synthetic, synth_cur.model.synthetic, synth_tgt.model.synthetic, a);

            m.nasal_zero_q     = moved(m.nasal_zero_q, synth_cur.model.nasal_zero_q, synth_tgt.model.nasal_zero_q, a);
            m.nasal_zero_depth = moved(m.nasal_zero_depth, synth_cur.model.nasal_zero_depth, synth_tgt.model.nasal_zero_depth, a);
            m.nasal_pole_hz    = moved(m.nasal_pole_hz, synth_cur.model.nasal_pole_hz, synth_tgt.model.nasal_pole_hz, a);
            m.nasal_pole_gain  = moved(m.nasal_pole_gain, synth_cur.model.nasal_pole_gain, synth_tgt.model.nasal_pole_gain, a);
            m.nasal_bw_widen   = moved(m.nasal_bw_widen, synth_cur.model.nasal_bw_widen, synth_tgt.model.nasal_bw_widen, a);

            m.range_low  += static_cast<int>(std::lround(a * static_cast<float>(synth_tgt.model.range_low - synth_cur.model.range_low)));
            m.range_high += static_cast<int>(std::lround(a * static_cast<float>(synth_tgt.model.range_high - synth_cur.model.range_high)));
            m.hard_low   += static_cast<int>(std::lround(a * static_cast<float>(synth_tgt.model.hard_low - synth_cur.model.hard_low)));
            m.hard_high  += static_cast<int>(std::lround(a * static_cast<float>(synth_tgt.model.hard_high - synth_cur.model.hard_high)));

            // Blend engine Tune gains gently toward balanced target
            m.tune.out_scale  = moved(m.tune.out_scale, synth_cur.model.tune.out_scale, synth_tgt.model.tune.out_scale, a * 0.7f);
            m.tune.asp_gain   = moved(m.tune.asp_gain, synth_cur.model.tune.asp_gain, synth_tgt.model.tune.asp_gain, a * 0.8f);
            m.tune.fric_gain  = moved(m.tune.fric_gain, synth_cur.model.tune.fric_gain, synth_tgt.model.tune.fric_gain, a * 0.7f);
            m.tune.upper_gain = moved(m.tune.upper_gain, synth_cur.model.tune.upper_gain, synth_tgt.model.tune.upper_gain, a * 0.8f);
            m.tune.sing_gain  = moved(m.tune.sing_gain, synth_cur.model.tune.sing_gain, synth_tgt.model.tune.sing_gain, a * 0.8f);
            m.tune.air_gain   = moved(m.tune.air_gain, synth_cur.model.tune.air_gain, synth_tgt.model.tune.air_gain, a * 0.8f);
            m.tune.pre_gain   = moved(m.tune.pre_gain, synth_cur.model.tune.pre_gain, synth_tgt.model.tune.pre_gain, a * 0.7f);
            m.tune.f23_gain   = moved(m.tune.f23_gain, synth_cur.model.tune.f23_gain, synth_tgt.model.tune.f23_gain, a * 0.8f);

            out.style = blend_expressive(out.style, shift_style(out.style, synth_cur.style, synth_tgt.style), a);
            out.natural_amount = moved(out.natural_amount, synth_cur.natural_amount, synth_tgt.natural_amount, a);

            sanitize_profile(out);
            if (rebuild_personas) rebuild_personas_from(out, base);
            return out;
        }

        // ---------------------------------------------------------------------
        //  Seeded Voicebank Generation & Mutation
        // ---------------------------------------------------------------------

        struct SeedOptions {
            std::string        id               = "seeded_voice";
            std::string        display          = "Seeded Voice";
            std::string        notes;
            Archetype          archetype        = Archetype::Neutral;
            bool               use_custom_traits = false;
            VoiceTraits        traits;          ///< Used when use_custom_traits == true (otherwise archetype_traits(archetype))
            float              variation        = 0.35f; ///< 0.0 = pure deterministic traits .. 1.0 = bold seeded character quirks
            bool               preserve_range   = false; ///< Keeps pitch_register fixed when seeding variation
            PersonaPackOptions personas;
            bool               derive_personas  = true;
        };

        /// Deterministically seeds a unique, acoustically coherent VoiceProfile.
        /// Same (seed, options) always yields the exact same voicebank.
        inline vocal::v3::VoiceProfile seed_voice(uint64_t seed, const SeedOptions& opt = {}) {
            using namespace vocal::v3;
            Rng rng(seed);
            const float var = clamp01(opt.variation);

            VoiceTraits t = sanitize_traits(opt.use_custom_traits ? opt.traits : archetype_traits(opt.archetype));

            // 1. Seeded macro-trait jitter (triangular distribution keeps voices natural)
            if (var > 0.0f) {
                if (!opt.preserve_range) {
                    t.pitch_register = clamp11(t.pitch_register + 0.16f * var * rng.triangular());
                }
                t.tract_length   = clamp11(t.tract_length   + 0.14f * var * rng.triangular());
                t.age            = clamp01(t.age            + 0.14f * var * rng.triangular());
                t.weight         = clamp01(t.weight         + 0.18f * var * rng.triangular());
                t.brightness     = clamp01(t.brightness     + 0.18f * var * rng.triangular());
                t.breathiness    = clamp01(t.breathiness    + 0.16f * var * rng.triangular());
                t.resonance      = clamp01(t.resonance      + 0.16f * var * rng.triangular());
                t.nasality       = clamp01(t.nasality       + 0.16f * var * rng.triangular());
                t.clarity        = clamp01(t.clarity        + 0.16f * var * rng.triangular());
                t.vibrato        = clamp01(t.vibrato        + 0.20f * var * rng.triangular());
                t.expressiveness = clamp01(t.expressiveness + 0.16f * var * rng.triangular());
                t.synthetic      = clamp01(t.synthetic      + 0.14f * var * rng.triangular());
            }

            std::string notes = opt.notes;
            if (notes.empty()) {
                notes = "Seeded with wauvio::retune (seed=" + std::to_string(seed) + ")";
            }

            VoiceProfile p = build_voice_from_traits(t, opt.id, opt.display, notes, opt.personas);

            // 2. Seeded per-vowel vocal-tract fingerprint (makes every seed genuinely distinct)
            if (var > 0.0f) {
                VoiceModel& m = p.model;
                for (int v = 0; v < 5; ++v) {
                    m.vowel[v].f1 *= (1.0f + 0.045f * var * rng.triangular());
                    m.vowel[v].f2 *= (1.0f + 0.045f * var * rng.triangular());
                    m.vowel[v].f3 *= (1.0f + 0.035f * var * rng.triangular());
                    m.vowel[v].b1 *= (1.0f + 0.090f * var * rng.triangular());
                    m.vowel[v].b2 *= (1.0f + 0.090f * var * rng.triangular());
                    m.vowel[v].b3 *= (1.0f + 0.080f * var * rng.triangular());
                }
                m.f4 *= (1.0f + 0.035f * var * rng.triangular());
                m.f5 *= (1.0f + 0.035f * var * rng.triangular());
                m.f6 *= (1.0f + 0.035f * var * rng.triangular());
                m.singer_formant_hz *= (1.0f + 0.050f * var * rng.triangular());
                m.singer_formant_bw *= (1.0f + 0.120f * var * rng.triangular());

                // Unique vibrato & articulation signature
                m.vib_rate_hz  += 0.45f * var * rng.triangular();
                m.vib_depth_st *= (1.0f + 0.22f * var * rng.triangular());
                p.style.vibrato_rate  = m.vib_rate_hz;
                p.style.vibrato_depth = m.vib_depth_st * 0.92f;
                p.style.portamento   *= (1.0f + 0.20f * var * rng.triangular());
                p.style.scoop        *= (1.0f + 0.25f * var * rng.triangular());

                rebalance_tune(m, t);
            }

            sanitize_profile(p);
            if (opt.derive_personas) derive_personas(p, opt.personas);
            else {
                PersonaLibrary minimal;
                minimal.add("normal", p.style);
                p.personas = std::move(minimal);
            }
            return p;
        }

        /// String-seed convenience overload (e.g., seed_voice("sakura-alto", opt)).
        inline vocal::v3::VoiceProfile seed_voice(const std::string& seed_text, const SeedOptions& opt = {}) {
            return seed_voice(hash_seed(seed_text), opt);
        }

        /// Creates a mutated sibling variation around any existing VoiceProfile (.wvc / .mvc).
        inline vocal::v3::VoiceProfile mutate_voice(const vocal::v3::VoiceProfile& base,
                                                    uint64_t seed,
                                                    float amount = 0.28f,
                                                    bool preserve_range = false,
                                                    const std::string& new_id = "",
                                                    const std::string& new_display = "") {
            using namespace vocal::v3;
            Rng rng(seed);
            const float a = clamp01(amount);
            VoiceProfile out = base;
            out.id = new_id.empty() ? (base.id + "_v" + std::to_string(seed % 10000ULL)) : new_id;
            out.display = new_display.empty() ? (base.display + " (Var " + std::to_string(seed % 1000ULL) + ")") : new_display;
            out.notes = "Mutated from " + base.id + " via wauvio::retune (seed=" + std::to_string(seed) + ")";

            if (a <= 1e-6f) return out;

            VoiceModel& m = out.model;
            const float global_tract = 1.0f + 0.085f * a * rng.triangular();
            for (int v = 0; v < 5; ++v) {
                m.vowel[v].f1 *= global_tract * (1.0f + 0.050f * a * rng.triangular());
                m.vowel[v].f2 *= global_tract * (1.0f + 0.050f * a * rng.triangular());
                m.vowel[v].f3 *= global_tract * (1.0f + 0.040f * a * rng.triangular());
                m.vowel[v].b1 *= (1.0f + 0.14f * a * rng.triangular());
                m.vowel[v].b2 *= (1.0f + 0.14f * a * rng.triangular());
                m.vowel[v].b3 *= (1.0f + 0.12f * a * rng.triangular());
            }
            m.f4 *= global_tract * (1.0f + 0.04f * a * rng.triangular());
            m.f5 *= global_tract * (1.0f + 0.04f * a * rng.triangular());
            m.f6 *= global_tract * (1.0f + 0.04f * a * rng.triangular());
            m.singer_formant_hz *= (1.0f + 0.06f * a * rng.triangular());
            m.singer_formant_bw *= (1.0f + 0.15f * a * rng.triangular());

            m.rd_base     += 0.18f * a * rng.triangular();
            m.aspiration  *= (1.0f + 0.35f * a * rng.triangular());
            m.tilt_hz_min *= (1.0f + 0.14f * a * rng.triangular());
            m.tilt_hz_max *= (1.0f + 0.14f * a * rng.triangular());
            m.vib_rate_hz += 0.55f * a * rng.triangular();
            m.vib_depth_st *= (1.0f + 0.28f * a * rng.triangular());

            if (!preserve_range) {
                const int shift = static_cast<int>(std::lround(4.0f * a * rng.triangular()));
                m.range_low  += shift;
                m.range_high += shift;
                m.hard_low   += shift;
                m.hard_high  += shift;
            }

            Style& s = out.style;
            s.brightness         += 0.16f * a * rng.triangular();
            s.breathiness        += 0.14f * a * rng.triangular();
            s.tension            += 0.14f * a * rng.triangular();
            s.softness           += 0.16f * a * rng.triangular();
            s.power              += 0.14f * a * rng.triangular();
            s.resonance          += 0.14f * a * rng.triangular();
            s.consonant_strength += 0.12f * a * rng.triangular();
            s.vowel_clarity      += 0.12f * a * rng.triangular();
            s.portamento         *= (1.0f + 0.24f * a * rng.triangular());
            s.scoop              *= (1.0f + 0.26f * a * rng.triangular());
            s.air                += 0.10f * a * rng.triangular();
            if (s.vibrato_rate  > 0.f) s.vibrato_rate  += m.vib_rate_hz - base.model.vib_rate_hz;
            if (s.vibrato_depth > 0.f && base.model.vib_depth_st > 0.f) s.vibrato_depth *= m.vib_depth_st / base.model.vib_depth_st;

            // Rebalance the engine gains for what changed, on top of the gains the base voice was tuned with
            VoiceModel was = base.model, is = m;
            rebalance_tune(was, estimate_traits(base));
            rebalance_tune(is, estimate_traits(out));
            for (float Tune::* g : { &Tune::out_scale, &Tune::asp_gain, &Tune::fric_gain, &Tune::upper_gain, &Tune::sing_gain, &Tune::air_gain, &Tune::pre_gain, &Tune::f23_gain })
                m.tune.*g *= is.tune.*g / was.tune.*g;
            sanitize_profile(out);
            rebuild_personas_from(out, base);
            return out;
        }

    } // namespace retune
} // namespace wauvio
