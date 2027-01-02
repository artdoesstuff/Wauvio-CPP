#pragma once

// =============================================================================
//  Wauvio Retune — Common Utilities, RNG, Acoustic Sanitizer & Profile Audit
//  Namespace: wauvio::retune
// =============================================================================

#include "../vocal/yune-v3/voices/voices.hpp"
#include "../vocal/yune-v3/singer.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <sstream>
#include <string>
#include <vector>

namespace wauvio {
    namespace retune {

        // ---------------------------------------------------------------------
        //  Deterministic RNG & Seed Hashing (SplitMix64 + FNV-1a)
        // ---------------------------------------------------------------------

        /// Hashes an arbitrary string into a deterministic 64-bit seed (FNV-1a).
        inline uint64_t hash_seed(const std::string& text) noexcept {
            uint64_t h = 14695981039346656037ULL;
            for (unsigned char c : text) {
                h ^= static_cast<uint64_t>(c);
                h *= 1099511628211ULL;
            }
            return h == 0ULL ? 0x9E3779B97F4A7C15ULL : h;
        }

        class Rng {
        public:
            explicit Rng(uint64_t seed = 1ULL) noexcept : state_(seed ? seed : 0x9E3779B97F4A7C15ULL) {}

            uint64_t next_u64() noexcept {
                uint64_t z = (state_ += 0x9E3779B97F4A7C15ULL);
                z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
                z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
                return z ^ (z >> 31);
            }

            /// Uniform double in [0, 1).
            double unit_d() noexcept {
                return static_cast<double>(next_u64() >> 11) * (1.0 / 9007199254740992.0);
            }

            /// Uniform float in [0, 1).
            float unit() noexcept { return static_cast<float>(unit_d()); }

            /// Uniform float in [-1, 1].
            float signed_unit() noexcept { return unit() * 2.0f - 1.0f; }

            /// Symmetric triangular distribution in [-1, 1] (mean 0, bounded tails).
            float triangular() noexcept { return unit() - unit(); }

            /// Uniform float in [lo, hi].
            float range(float lo, float hi) noexcept { return lo + (hi - lo) * unit(); }

        private:
            uint64_t state_;
        };

        // ---------------------------------------------------------------------
        //  Numeric & Acoustic Helpers
        // ---------------------------------------------------------------------

        inline float safe_clamp(float v, float lo, float hi, float fallback) noexcept {
            if (!std::isfinite(v)) return fallback;
            return v < lo ? lo : (v > hi ? hi : v);
        }

        inline float clamp01(float v) noexcept { return safe_clamp(v, 0.0f, 1.0f, 0.0f); }
        inline float clamp11(float v) noexcept { return safe_clamp(v, -1.0f, 1.0f, 0.0f); }

        inline float lerpf(float a, float b, float t) noexcept { return a + (b - a) * t; }

        /// Geometric (log-frequency) interpolation for strictly positive quantities (Hz).
        inline float log_lerpf(float a, float b, float t) noexcept {
            const float aa = std::max(1.0f, a);
            const float bb = std::max(1.0f, b);
            return std::exp(std::log(aa) * (1.0f - t) + std::log(bb) * t);
        }

        /// Traunmuller Bark frequency mapping (Hz -> Bark).
        inline float hz_to_bark(float hz) noexcept {
            const float f = std::max(1.0f, hz);
            return (26.81f * f) / (1960.0f + f) - 0.53f;
        }

        /// Approximate vocal tract length in cm derived from Yune's tract_scale().
        inline float estimate_tract_length_cm(const vocal::v3::VoiceModel& m) noexcept {
            const float ts = safe_clamp(m.tract_scale(), 0.60f, 1.50f, 1.0f);
            return 14.2f / ts;
        }

        /// Human-readable MIDI note name (e.g. 60 -> "C4").
        inline std::string midi_note_name(int midi) {
            static const char* kNames[12] = {
                "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"
            };
            const int pc = ((midi % 12) + 12) % 12;
            const int oct = (midi >= 0 ? (midi / 12) : ((midi - 11) / 12)) - 1;
            return std::string(kNames[pc]) + std::to_string(oct);
        }

        // ---------------------------------------------------------------------
        //  Acoustic Sanitizer — enforces physically valid, artifact-free ranges
        // ---------------------------------------------------------------------

        /// Clamps and enforces acoustic invariants on a Yune V3 Style struct.
        /// Preserves negative sentinel values on vibrato_* (-1 = voice model default).
        inline void sanitize_style(vocal::v3::Style& s) {
            s.brightness         = clamp01(s.brightness);
            s.breathiness        = clamp01(s.breathiness);
            s.tension            = clamp01(s.tension);
            s.softness           = clamp01(s.softness);
            s.power              = clamp01(s.power);
            s.resonance          = clamp01(s.resonance);
            s.femininity         = clamp01(s.femininity);

            if (!(s.vibrato_depth < 0.0f)) s.vibrato_depth = safe_clamp(s.vibrato_depth, 0.0f, 1.5f, 0.25f);
            if (!(s.vibrato_rate < 0.0f)) s.vibrato_rate = safe_clamp(s.vibrato_rate,  3.0f, 9.0f, 5.5f);
            if (!(s.vibrato_delay < 0.0f)) s.vibrato_delay = safe_clamp(s.vibrato_delay, 0.0f, 1.5f, 0.30f);
            if (!(s.vibrato_fade < 0.0f)) s.vibrato_fade = safe_clamp(s.vibrato_fade,  0.02f, 1.5f, 0.35f);

            s.portamento         = safe_clamp(s.portamento, 0.005f, 0.35f, 0.06f);
            s.pitch_response     = clamp01(s.pitch_response);
            s.overshoot          = clamp01(s.overshoot);
            s.scoop              = safe_clamp(s.scoop, 0.0f, 2.5f, 0.30f);
            s.exit_fall          = safe_clamp(s.exit_fall, 0.0f, 2.5f, 0.20f);
            s.drift              = safe_clamp(s.drift, 0.0f, 0.6f, 0.0f);
            s.micro              = clamp01(s.micro);

            s.consonant_strength = clamp01(s.consonant_strength);
            s.consonant_duration = safe_clamp(s.consonant_duration, 0.45f, 1.8f, 1.0f);
            s.vowel_clarity      = clamp01(s.vowel_clarity);
            s.legato             = clamp01(s.legato);
            s.attack_sharpness   = clamp01(s.attack_sharpness);
            s.release            = clamp01(s.release);

            s.volume             = safe_clamp(s.volume, 0.1f, 2.0f, 1.0f);
            s.velocity_response  = clamp01(s.velocity_response);
            s.compression        = clamp01(s.compression);
            s.dynamic_timbre     = clamp01(s.dynamic_timbre);

            s.formant_shift      = safe_clamp(s.formant_shift, -6.0f, 6.0f, 0.0f);
            s.mouth_open         = clamp11(s.mouth_open);
            s.growl              = clamp01(s.growl);
            s.tremor             = clamp01(s.tremor);
            s.tremor_rate        = safe_clamp(s.tremor_rate, 3.0f, 16.0f, 9.0f);
            s.fry                = clamp01(s.fry);
            s.air                = clamp01(s.air);
            s.reg                = clamp01(s.reg);
            s.reg_auto           = clamp01(s.reg_auto);
            s.glottal_onset      = clamp01(s.glottal_onset);
            s.pitch_loud         = safe_clamp(s.pitch_loud, -0.5f, 0.5f, 0.0f);
            s.pitch_snap         = clamp01(s.pitch_snap);
            s.undershoot         = clamp01(s.undershoot);
            s.porta_interval     = clamp01(s.porta_interval);
            s.exit_fall_min      = safe_clamp(s.exit_fall_min, 0.05f, 1.0f, 0.20f);
            s.bidakuon           = clamp01(s.bidakuon);
            s.n_nasalize         = clamp01(s.n_nasalize);
            s.mumble             = clamp11(s.mumble);
            s.transition_speed   = safe_clamp(s.transition_speed, 0.4f, 2.2f, 1.0f);
            s.vv_glide           = clamp01(s.vv_glide);
            s.devoice_max        = safe_clamp(s.devoice_max, 0.0f, 0.30f, 0.11f);
            s.mora_weighting     = clamp01(s.mora_weighting);
            s.glottal_final      = clamp01(s.glottal_final);
            s.grit               = clamp01(s.grit);
            s.natural            = clamp01(s.natural);

            s.vib_am             = clamp01(s.vib_am);
            s.vib_shape          = clamp01(s.vib_shape);
            s.vib_accel          = clamp01(s.vib_accel);
            s.coarticulation     = clamp01(s.coarticulation);
            s.medial_vot         = clamp01(s.medial_vot);
            s.vc_transition      = clamp01(s.vc_transition);
            s.prevoice_initial   = clamp01(s.prevoice_initial);
            s.elision            = clamp01(s.elision);
            s.phrase_shaping     = clamp01(s.phrase_shaping);
            s.fast_clarity       = clamp01(s.fast_clarity);
            s.fricative_polish   = clamp01(s.fricative_polish);
            s.body_warmth        = clamp01(s.body_warmth);
            s.low_reg_identity   = clamp01(s.low_reg_identity);
            s.transition_glue    = clamp01(s.transition_glue);
            s.glottal_realism    = clamp01(s.glottal_realism);
            s.open_tract         = clamp01(s.open_tract);
            s.source_realism     = clamp01(s.source_realism);
            s.coart_bursts       = clamp01(s.coart_bursts);
            s.head_bloom         = clamp01(s.head_bloom);
            s.micro_prosody      = clamp01(s.micro_prosody);
            s.noise_blend        = clamp01(s.noise_blend);
        }

        /// Moves the expressive fields of `s` by the difference between two other styles, so that whatever makes `s` special stays.
        /// A vibrato field that is a voice default (negative) on any side follows `to` only if `s` had the value of `from`.
        inline vocal::v3::Style shift_style(vocal::v3::Style s, const vocal::v3::Style& from, const vocal::v3::Style& to) {
            using vocal::v3::Style;
            for (float Style::* f : vocal::v3::expressive_fields()) {
                const bool vibrato = f == &Style::vibrato_depth || f == &Style::vibrato_rate || f == &Style::vibrato_delay || f == &Style::vibrato_fade;
                if (s.*f == from.*f) s.*f = to.*f;
                else if (!vibrato || (s.*f >= 0.0f && from.*f >= 0.0f && to.*f >= 0.0f)) s.*f += to.*f - from.*f;
            }
            sanitize_style(s);
            return s;
        }

        /// Enforces physical formant ordering, safe bandwidths, valid MIDI ranges,
        /// and finite engine gains on a VoiceProfile so it always loads & renders cleanly.
        inline void sanitize_profile(vocal::v3::VoiceProfile& p) {
            using namespace vocal::v3;
            if (p.id.empty()) p.id = "retuned_voice";
            if (p.display.empty()) p.display = p.id;
            if (p.language.empty()) p.language = "ja";
            p.natural_amount = clamp01(p.natural_amount);

            VoiceModel& m = p.model;
            if (m.name.empty()) m.name = p.display;

            // Range invariants (at least 14 semitones comfortable span, matching audit_profile)
            m.range_low  = std::clamp(m.range_low,  28, 84);
            m.range_high = std::clamp(m.range_high, m.range_low + 14, 100);
            m.hard_low   = std::clamp(m.hard_low,   21, m.range_low);
            m.hard_high  = std::clamp(m.hard_high,  m.range_high, 108);

            // Vowel formants & bandwidths (strict F1 < F2 < F3 with safe separation)
            float max_f3 = 2200.0f;
            for (int v = 0; v < 5; ++v) {
                VowelTarget& t = m.vowel[v];
                t.f1 = safe_clamp(t.f1, 200.0f, 1250.0f, 500.0f);
                t.f2 = safe_clamp(t.f2, std::max(600.0f, t.f1 + 140.0f), 3400.0f, 1500.0f);
                t.f3 = safe_clamp(t.f3, std::max(1700.0f, t.f2 + 240.0f), 4400.0f, 2700.0f);
                t.b1 = safe_clamp(t.b1, 45.0f, 260.0f, 100.0f);
                t.b2 = safe_clamp(t.b2, 60.0f, 340.0f, 120.0f);
                t.b3 = safe_clamp(t.b3, 85.0f, 440.0f, 180.0f);
                t.gain     = safe_clamp(t.gain, 0.45f, 1.85f, 1.0f);
                t.f1_track = clamp01(t.f1_track);
                t.f2_track = clamp01(t.f2_track);
                max_f3 = std::max(max_f3, t.f3);
            }

            // Upper formants strictly ascending below safe Nyquist margin
            m.f4 = safe_clamp(m.f4, std::max(2800.0f, max_f3 + 220.0f), 5800.0f, 3900.0f);
            m.f5 = safe_clamp(m.f5, m.f4 + 450.0f, 7600.0f, 5000.0f);
            m.f6 = safe_clamp(m.f6, m.f5 + 550.0f, 9400.0f, 6400.0f);
            m.b4 = safe_clamp(m.b4, 120.0f, 650.0f, 250.0f);
            m.b5 = safe_clamp(m.b5, 150.0f, 800.0f, 320.0f);
            m.b6 = safe_clamp(m.b6, 200.0f, 1000.0f, 460.0f);

            m.singer_formant_hz = safe_clamp(m.singer_formant_hz, 2100.0f, 4200.0f, 2950.0f);
            m.singer_formant_bw = safe_clamp(m.singer_formant_bw, 220.0f, 1100.0f, 540.0f);

            // Glottal source
            m.rd_base     = safe_clamp(m.rd_base, 0.55f, 1.85f, 0.98f);
            m.aspiration  = safe_clamp(m.aspiration, 0.002f, 0.08f, 0.018f);
            m.tilt_hz_min = safe_clamp(m.tilt_hz_min, 1100.0f, 4800.0f, 2300.0f);
            m.tilt_hz_max = safe_clamp(m.tilt_hz_max, m.tilt_hz_min + 1500.0f, 15000.0f, 9500.0f);

            // Vibrato model defaults
            m.vib_depth_st = safe_clamp(m.vib_depth_st, 0.0f, 1.2f, 0.28f);
            m.vib_rate_hz  = safe_clamp(m.vib_rate_hz,  3.5f, 8.5f, 5.5f);
            m.vib_delay    = safe_clamp(m.vib_delay,    0.05f, 1.2f, 0.30f);
            m.vib_fade     = safe_clamp(m.vib_fade,     0.05f, 1.2f, 0.35f);
            m.synthetic    = clamp01(m.synthetic);

            // Consonant loci (finite bounds)
            for (int i = 0; i < 4; ++i) {
                m.loci[i].s2 = safe_clamp(m.loci[i].s2, -0.5f, 1.5f, 0.5f);
                m.loci[i].c2 = safe_clamp(m.loci[i].c2, -500.0f, 3200.0f, 1000.0f);
                m.loci[i].s3 = safe_clamp(m.loci[i].s3, -0.5f, 1.6f, 0.5f);
                m.loci[i].c3 = safe_clamp(m.loci[i].c3, -500.0f, 3800.0f, 1500.0f);
            }

            // Nasal parameters
            m.nasal_zero_q     = safe_clamp(m.nasal_zero_q,     1.2f, 8.0f, 3.2f);
            m.nasal_zero_depth = clamp01(m.nasal_zero_depth);
            m.nasal_pole_hz    = safe_clamp(m.nasal_pole_hz,    180.0f, 450.0f, 270.0f);
            m.nasal_pole_gain  = safe_clamp(m.nasal_pole_gain,  0.4f, 3.5f, 1.4f);
            m.nasal_bw_widen   = clamp01(m.nasal_bw_widen);

            // Engine Tune gains
            m.tune.out_scale  = safe_clamp(m.tune.out_scale,  0.20f, 1.50f, 0.65f);
            m.tune.asp_gain   = safe_clamp(m.tune.asp_gain,   0.35f, 6.50f, 2.50f);
            m.tune.fric_gain  = safe_clamp(m.tune.fric_gain,  0.08f, 0.90f, 0.28f);
            m.tune.upper_gain = safe_clamp(m.tune.upper_gain, 0.50f, 8.50f, 3.40f);
            m.tune.sing_gain  = safe_clamp(m.tune.sing_gain,  0.25f, 5.50f, 2.10f);
            m.tune.air_gain   = safe_clamp(m.tune.air_gain,   0.01f, 0.50f, 0.10f);
            m.tune.pre_gain   = safe_clamp(m.tune.pre_gain,   0.35f, 2.20f, 1.00f);
            m.tune.f23_gain   = safe_clamp(m.tune.f23_gain,   5.0f,  52.0f, 24.0f);

            sanitize_style(p.style);
            for (const std::string& pname : p.personas.names()) {
                if (const Persona* ps = p.personas.find(pname)) {
                    Style look = ps->look;
                    sanitize_style(look);
                    p.personas.add(pname, look);
                }
            }
        }

        // ---------------------------------------------------------------------
        //  Acoustic Profile Audit / Diagnostics
        // ---------------------------------------------------------------------

        struct ProfileAudit {
            float tract_scale            = 1.0f;
            float estimated_tract_cm     = 14.2f;
            int   comfortable_span_st    = 0;
            int   hard_span_st           = 0;
            float vowel_triangle_bark2   = 0.0f; ///< Bark-space area of /a/-/i/-/u/ triangle (typical 8..22)
            float min_formant_gap_hz     = 0.0f; ///< Smallest F2-F1 or F3-F2 gap across all 5 vowels
            size_t persona_count         = 0;
            std::vector<std::string> warnings;

            bool ok() const noexcept { return warnings.empty(); }
        };

        /// Audits a VoiceProfile for acoustic health, vowel separation, and parameter safety.
        inline ProfileAudit audit_profile(const vocal::v3::VoiceProfile& p) {
            using namespace vocal::v3;
            ProfileAudit a;
            const VoiceModel& m = p.model;
            a.tract_scale         = m.tract_scale();
            a.estimated_tract_cm  = estimate_tract_length_cm(m);
            a.comfortable_span_st = m.range_high - m.range_low;
            a.hard_span_st        = m.hard_high - m.hard_low;
            a.persona_count       = p.personas.names().size();

            if (m.range_high <= m.range_low) a.warnings.push_back("range_high <= range_low");
            else if (a.comfortable_span_st < 14) a.warnings.push_back("narrow comfortable range (< 14 semitones)");
            if (m.hard_low > m.range_low || m.hard_high < m.range_high)
                a.warnings.push_back("hard range does not enclose comfortable range");

            float min_gap = 1e9f;
            static const char* kVowels = "aiueo";
            for (int v = 0; v < 5; ++v) {
                const VowelTarget& t = m.vowel[v];
                if (!(std::isfinite(t.f1) && std::isfinite(t.f2) && std::isfinite(t.f3) &&
                      t.f1 > 0.f && t.f2 > 0.f && t.f3 > 0.f)) {
                    a.warnings.push_back(std::string("vowel /") + kVowels[v] + "/ has non-positive or non-finite formants");
                    continue;
                }
                const float g12 = t.f2 - t.f1;
                const float g23 = t.f3 - t.f2;
                min_gap = std::min(min_gap, std::min(g12, g23));
                if (g12 < 120.0f) a.warnings.push_back(std::string("vowel /") + kVowels[v] + "/ has crowded or inverted F1/F2");
                if (g23 < 200.0f) a.warnings.push_back(std::string("vowel /") + kVowels[v] + "/ has crowded or inverted F2/F3");
                if (t.b1 < 35.f || t.b2 < 45.f || t.b3 < 65.f)
                    a.warnings.push_back(std::string("vowel /") + kVowels[v] + "/ has very narrow bandwidths (may ring)");
            }
            a.min_formant_gap_hz = (min_gap < 1e8f) ? min_gap : 0.0f;

            // Bark-space vowel triangle area for /a/ (0), /i/ (1), /u/ (2)
            const float ax = hz_to_bark(m.vowel[0].f1), ay = hz_to_bark(m.vowel[0].f2);
            const float ix = hz_to_bark(m.vowel[1].f1), iy = hz_to_bark(m.vowel[1].f2);
            const float ux = hz_to_bark(m.vowel[2].f1), uy = hz_to_bark(m.vowel[2].f2);
            a.vowel_triangle_bark2 = 0.5f * std::fabs((ix - ax) * (uy - ay) - (ux - ax) * (iy - ay));
            if (a.vowel_triangle_bark2 < 5.0f)
                a.warnings.push_back("collapsed vowel triangle (vowels /a, i, u/ may sound indistinct)");

            if (!(m.f4 < m.f5 && m.f5 < m.f6))
                a.warnings.push_back("upper formants f4 < f5 < f6 are out of order");
            if (m.tilt_hz_max <= m.tilt_hz_min)
                a.warnings.push_back("tilt_hz_max <= tilt_hz_min");
            if (m.rd_base < 0.5f || m.rd_base > 2.0f)
                a.warnings.push_back("rd_base outside realistic glottal range [0.5, 2.0]");
            if (m.tune.out_scale > 1.35f)
                a.warnings.push_back("tune.out_scale is high (risk of clipping before normalization)");
            if (!p.personas.find("normal"))
                a.warnings.push_back("missing 'normal' persona");

            return a;
        }

    } // namespace retune
} // namespace wauvio
