#pragma once

// =============================================================================
//  Wauvio Retune — Multi-Voice Morphing & Timbre/Style Transplantation
//  Namespace: wauvio::retune
//
//  Blends two or more Yune V3 VoiceProfiles using perceptually accurate
//  log-frequency formant interpolation, with independent timbre/style/range
//  weights and coherent persona merging.
// =============================================================================

#include "traits.hpp"

#include <algorithm>
#include <cmath>
#include <set>
#include <string>
#include <vector>

namespace wauvio {
    namespace retune {

        struct MorphEntry {
            vocal::v3::VoiceProfile profile;
            float weight        = 1.0f;  ///< Overall blend weight (>= 0)
            float timbre_weight = -1.0f; ///< Optional override for VoiceModel/formants (< 0 uses weight)
            float style_weight  = -1.0f; ///< Optional override for Style/personas (< 0 uses weight)
            float range_weight  = -1.0f; ///< Optional override for MIDI range (< 0 uses weight)
        };

        struct MorphOptions {
            std::string        id                     = "morphed_voice";
            std::string        display                = "Morphed Voice";
            std::string        notes;
            bool               log_frequency          = true;  ///< Geometric interpolation for Hz formants & bandwidths
            bool               merge_personas         = true;  ///< Blend shared personas across inputs
            bool               derive_missing_personas = true; ///< Ensure standard persona pack exists
            bool               rebalance_gains        = false; ///< Optional dynamic rebalance of VoiceModel::Tune
            bool               sanitize               = true;
            PersonaPackOptions persona_options;
        };

        namespace morph_detail {
            inline std::vector<float> normalize_weights(const std::vector<float>& raw) {
                std::vector<float> w(raw.size(), 0.0f);
                double sum = 0.0;
                for (size_t i = 0; i < raw.size(); ++i) {
                    const float v = (std::isfinite(raw[i]) && raw[i] > 0.0f) ? raw[i] : 0.0f;
                    w[i] = v;
                    sum += static_cast<double>(v);
                }
                if (sum <= 1e-12) {
                    const float eq = raw.empty() ? 0.0f : (1.0f / static_cast<float>(raw.size()));
                    std::fill(w.begin(), w.end(), eq);
                } else {
                    for (float& x : w) x = static_cast<float>(static_cast<double>(x) / sum);
                }
                return w;
            }

            template <typename Getter>
            inline float blend_linear(const std::vector<MorphEntry>& entries, const std::vector<float>& w, Getter get) {
                double acc = 0.0;
                for (size_t i = 0; i < entries.size(); ++i) {
                    acc += static_cast<double>(w[i]) * static_cast<double>(get(entries[i].profile));
                }
                return static_cast<float>(acc);
            }

            template <typename Getter>
            inline float blend_freq(const std::vector<MorphEntry>& entries, const std::vector<float>& w, bool log_freq, Getter get) {
                if (!log_freq) return blend_linear(entries, w, get);
                double acc = 0.0;
                for (size_t i = 0; i < entries.size(); ++i) {
                    const double val = std::max(1.0, static_cast<double>(get(entries[i].profile)));
                    acc += static_cast<double>(w[i]) * std::log(val);
                }
                return static_cast<float>(std::exp(acc));
            }

            inline vocal::v3::Style blend_styles_weighted(const std::vector<vocal::v3::Style>& styles,
                                                          const std::vector<float>& w) {
                using namespace vocal::v3;
                if (styles.empty()) return Style{};
                Style out = styles.front();
                const auto& names = profile_detail::style_names();
                for (const std::string& k : names) {
                    float Style::* f = style_field(k);
                    if (!f) continue;
                    const bool sentinel = (f == &Style::vibrato_depth || f == &Style::vibrato_rate ||
                                           f == &Style::vibrato_delay || f == &Style::vibrato_fade);
                    if (sentinel) {
                        double acc = 0.0, wsum = 0.0;
                        for (size_t i = 0; i < styles.size(); ++i) {
                            const float v = styles[i].*f;
                            if (v >= 0.0f && w[i] > 0.0f) {
                                acc += static_cast<double>(w[i]) * static_cast<double>(v);
                                wsum += static_cast<double>(w[i]);
                            }
                        }
                        out.*f = (wsum > 1e-6) ? static_cast<float>(acc / wsum) : -1.0f;
                    } else {
                        double acc = 0.0;
                        for (size_t i = 0; i < styles.size(); ++i) {
                            acc += static_cast<double>(w[i]) * static_cast<double>(styles[i].*f);
                        }
                        out.*f = static_cast<float>(acc);
                    }
                }
                // Majority vote for boolean devoicing
                double dev_w = 0.0;
                for (size_t i = 0; i < styles.size(); ++i) {
                    if (styles[i].devoicing) dev_w += static_cast<double>(w[i]);
                }
                out.devoicing = (dev_w >= 0.5);
                return out;
            }
        } // namespace morph_detail

        /// Morphs N VoiceProfiles using weighted (log-frequency) interpolation.
        inline vocal::v3::VoiceProfile morph_voices(const std::vector<MorphEntry>& entries,
                                                    const MorphOptions& opt = {}) {
            using namespace vocal::v3;
            using namespace morph_detail;
            if (entries.empty()) return default_profile();
            if (entries.size() == 1) {
                VoiceProfile p = entries.front().profile;
                if (!opt.id.empty()) p.id = opt.id;
                if (!opt.display.empty()) p.display = opt.display;
                if (!opt.notes.empty()) p.notes = opt.notes;
                if (opt.sanitize) sanitize_profile(p);
                return p;
            }

            std::vector<float> raw_t(entries.size()), raw_s(entries.size()), raw_r(entries.size());
            for (size_t i = 0; i < entries.size(); ++i) {
                raw_t[i] = entries[i].timbre_weight >= 0.0f ? entries[i].timbre_weight : entries[i].weight;
                raw_s[i] = entries[i].style_weight  >= 0.0f ? entries[i].style_weight  : entries[i].weight;
                raw_r[i] = entries[i].range_weight  >= 0.0f ? entries[i].range_weight  : entries[i].weight;
            }
            const auto wt = normalize_weights(raw_t);
            const auto ws = normalize_weights(raw_s);
            const auto wr = normalize_weights(raw_r);

            VoiceProfile out = default_profile();
            out.id       = opt.id.empty() ? "morphed_voice" : opt.id;
            out.display  = opt.display.empty() ? out.id : opt.display;
            out.language = entries.front().profile.language;
            if (!opt.notes.empty()) {
                out.notes = opt.notes;
            } else {
                std::string desc = "Morphed from ";
                for (size_t i = 0; i < entries.size(); ++i) {
                    if (i > 0) desc += " + ";
                    desc += entries[i].profile.id + "(" + std::to_string(static_cast<int>(std::lround(wt[i] * 100.0f))) + "%)";
                }
                out.notes = desc;
            }
            out.natural_amount = blend_linear(entries, ws, [](const VoiceProfile& p) { return p.natural_amount; });

            VoiceModel& m = out.model;
            m.name = out.display;

            // 1. Range
            m.range_low  = static_cast<int>(std::lround(blend_linear(entries, wr, [](const VoiceProfile& p) { return static_cast<float>(p.model.range_low); })));
            m.range_high = static_cast<int>(std::lround(blend_linear(entries, wr, [](const VoiceProfile& p) { return static_cast<float>(p.model.range_high); })));
            m.hard_low   = static_cast<int>(std::lround(blend_linear(entries, wr, [](const VoiceProfile& p) { return static_cast<float>(p.model.hard_low); })));
            m.hard_high  = static_cast<int>(std::lround(blend_linear(entries, wr, [](const VoiceProfile& p) { return static_cast<float>(p.model.hard_high); })));

            // 2. 5-vowel formant targets
            for (int v = 0; v < 5; ++v) {
                VowelTarget& dst = m.vowel[v];
                dst.f1       = blend_freq  (entries, wt, opt.log_frequency, [v](const VoiceProfile& p) { return p.model.vowel[v].f1; });
                dst.f2       = blend_freq  (entries, wt, opt.log_frequency, [v](const VoiceProfile& p) { return p.model.vowel[v].f2; });
                dst.f3       = blend_freq  (entries, wt, opt.log_frequency, [v](const VoiceProfile& p) { return p.model.vowel[v].f3; });
                dst.b1       = blend_freq  (entries, wt, opt.log_frequency, [v](const VoiceProfile& p) { return p.model.vowel[v].b1; });
                dst.b2       = blend_freq  (entries, wt, opt.log_frequency, [v](const VoiceProfile& p) { return p.model.vowel[v].b2; });
                dst.b3       = blend_freq  (entries, wt, opt.log_frequency, [v](const VoiceProfile& p) { return p.model.vowel[v].b3; });
                dst.gain     = blend_linear(entries, wt,                    [v](const VoiceProfile& p) { return p.model.vowel[v].gain; });
                dst.f1_track = blend_linear(entries, wt,                    [v](const VoiceProfile& p) { return p.model.vowel[v].f1_track; });
                dst.f2_track = blend_linear(entries, wt,                    [v](const VoiceProfile& p) { return p.model.vowel[v].f2_track; });
            }

            // 3. Upper formants & singer's formant
            m.f4 = blend_freq(entries, wt, opt.log_frequency, [](const VoiceProfile& p) { return p.model.f4; });
            m.f5 = blend_freq(entries, wt, opt.log_frequency, [](const VoiceProfile& p) { return p.model.f5; });
            m.f6 = blend_freq(entries, wt, opt.log_frequency, [](const VoiceProfile& p) { return p.model.f6; });
            m.b4 = blend_freq(entries, wt, opt.log_frequency, [](const VoiceProfile& p) { return p.model.b4; });
            m.b5 = blend_freq(entries, wt, opt.log_frequency, [](const VoiceProfile& p) { return p.model.b5; });
            m.b6 = blend_freq(entries, wt, opt.log_frequency, [](const VoiceProfile& p) { return p.model.b6; });
            m.singer_formant_hz = blend_freq(entries, wt, opt.log_frequency, [](const VoiceProfile& p) { return p.model.singer_formant_hz; });
            m.singer_formant_bw = blend_freq(entries, wt, opt.log_frequency, [](const VoiceProfile& p) { return p.model.singer_formant_bw; });

            // 4. Glottal source & vibrato model
            m.rd_base      = blend_linear(entries, wt,                    [](const VoiceProfile& p) { return p.model.rd_base; });
            m.aspiration   = blend_linear(entries, wt,                    [](const VoiceProfile& p) { return p.model.aspiration; });
            m.tilt_hz_min  = blend_freq  (entries, wt, opt.log_frequency, [](const VoiceProfile& p) { return p.model.tilt_hz_min; });
            m.tilt_hz_max  = blend_freq  (entries, wt, opt.log_frequency, [](const VoiceProfile& p) { return p.model.tilt_hz_max; });
            m.vib_depth_st = blend_linear(entries, ws,                    [](const VoiceProfile& p) { return p.model.vib_depth_st; });
            m.vib_rate_hz  = blend_linear(entries, ws,                    [](const VoiceProfile& p) { return p.model.vib_rate_hz; });
            m.vib_delay    = blend_linear(entries, ws,                    [](const VoiceProfile& p) { return p.model.vib_delay; });
            m.vib_fade     = blend_linear(entries, ws,                    [](const VoiceProfile& p) { return p.model.vib_fade; });
            m.synthetic    = blend_linear(entries, wt,                    [](const VoiceProfile& p) { return p.model.synthetic; });

            // 5. Consonant loci & nasal model
            for (int i = 0; i < 4; ++i) {
                m.loci[i].s2 = blend_linear(entries, wt, [i](const VoiceProfile& p) { return p.model.loci[i].s2; });
                m.loci[i].c2 = blend_linear(entries, wt, [i](const VoiceProfile& p) { return p.model.loci[i].c2; });
                m.loci[i].s3 = blend_linear(entries, wt, [i](const VoiceProfile& p) { return p.model.loci[i].s3; });
                m.loci[i].c3 = blend_linear(entries, wt, [i](const VoiceProfile& p) { return p.model.loci[i].c3; });
            }
            m.nasal_zero_q     = blend_linear(entries, wt, [](const VoiceProfile& p) { return p.model.nasal_zero_q; });
            m.nasal_zero_depth = blend_linear(entries, wt, [](const VoiceProfile& p) { return p.model.nasal_zero_depth; });
            m.nasal_pole_hz    = blend_freq  (entries, wt, opt.log_frequency, [](const VoiceProfile& p) { return p.model.nasal_pole_hz; });
            m.nasal_pole_gain  = blend_linear(entries, wt, [](const VoiceProfile& p) { return p.model.nasal_pole_gain; });
            m.nasal_bw_widen   = blend_linear(entries, wt, [](const VoiceProfile& p) { return p.model.nasal_bw_widen; });

            // 6. Engine Tune gains
            m.tune.out_scale  = blend_linear(entries, wt, [](const VoiceProfile& p) { return p.model.tune.out_scale; });
            m.tune.asp_gain   = blend_linear(entries, wt, [](const VoiceProfile& p) { return p.model.tune.asp_gain; });
            m.tune.fric_gain  = blend_linear(entries, wt, [](const VoiceProfile& p) { return p.model.tune.fric_gain; });
            m.tune.upper_gain = blend_linear(entries, wt, [](const VoiceProfile& p) { return p.model.tune.upper_gain; });
            m.tune.sing_gain  = blend_linear(entries, wt, [](const VoiceProfile& p) { return p.model.tune.sing_gain; });
            m.tune.air_gain   = blend_linear(entries, wt, [](const VoiceProfile& p) { return p.model.tune.air_gain; });
            m.tune.pre_gain   = blend_linear(entries, wt, [](const VoiceProfile& p) { return p.model.tune.pre_gain; });
            m.tune.f23_gain   = blend_linear(entries, wt, [](const VoiceProfile& p) { return p.model.tune.f23_gain; });

            // 7. Style & parse options
            std::vector<Style> styles;
            styles.reserve(entries.size());
            double w_merge = 0.0, w_cute = 0.0, w_part = 0.0;
            for (size_t i = 0; i < entries.size(); ++i) {
                styles.push_back(entries[i].profile.style);
                if (entries[i].profile.parse.merge_long_vowels) w_merge += ws[i];
                if (entries[i].profile.parse.cute)              w_cute  += ws[i];
                if (entries[i].profile.parse.particles)         w_part  += ws[i];
            }
            out.style = blend_styles_weighted(styles, ws);
            out.parse.merge_long_vowels = (w_merge >= 0.5);
            out.parse.cute              = (w_cute  >= 0.5);
            out.parse.particles         = (w_part  >= 0.5);

            if (opt.rebalance_gains) {
                rebalance_tune(out.model, estimate_traits(out));
            }
            if (opt.sanitize) {
                sanitize_profile(out);
            }

            // 8. Persona merging
            if (opt.derive_missing_personas) {
                derive_personas(out, opt.persona_options);
            } else {
                out.personas = PersonaLibrary{};
                out.personas.add("normal", out.style);
            }
            if (opt.merge_personas) {
                std::set<std::string> all_names;
                for (const auto& e : entries) {
                    for (const std::string& pn : e.profile.personas.names()) all_names.insert(pn);
                }
                for (const std::string& pn : all_names) {
                    if (pn == "normal") continue;
                    std::vector<Style> p_styles;
                    std::vector<float> p_weights;
                    for (size_t i = 0; i < entries.size(); ++i) {
                        if (ws[i] <= 0.0f) continue;
                        if (const Persona* ps = entries[i].profile.personas.find(pn)) {
                            p_styles.push_back(ps->look);
                            p_weights.push_back(ws[i]);
                        }
                    }
                    if (!p_styles.empty()) {
                        Style blended = blend_styles_weighted(p_styles, normalize_weights(p_weights));
                        if (opt.sanitize) sanitize_style(blended);
                        out.personas.add(pn, blended);
                    }
                }
                out.personas.add("normal", out.style);
            }

            return out;
        }

        /// Convenience 2-voice morph: t = 0 -> a, t = 1 -> b.
        inline vocal::v3::VoiceProfile blend_voices(const vocal::v3::VoiceProfile& a,
                                                    const vocal::v3::VoiceProfile& b,
                                                    float t,
                                                    const MorphOptions& opt = {}) {
            const float u = clamp01(t);
            MorphOptions o = opt;
            if (o.id == "morphed_voice") o.id = a.id + "_" + b.id;
            if (o.display == "Morphed Voice") o.display = a.display + " x " + b.display;
            return morph_voices({ { a, 1.0f - u, -1.f, -1.f, -1.f }, { b, u, -1.f, -1.f, -1.f } }, o);
        }

        /// Keeps `timbre_src`'s vocal tract & formants, while applying `style_src`'s singing style & personas.
        inline vocal::v3::VoiceProfile transplant_style(const vocal::v3::VoiceProfile& timbre_src,
                                                        const vocal::v3::VoiceProfile& style_src,
                                                        float amount = 1.0f,
                                                        const MorphOptions& opt = {}) {
            const float u = clamp01(amount);
            MorphOptions o = opt;
            if (o.id == "morphed_voice") o.id = timbre_src.id + "_styled";
            if (o.display == "Morphed Voice") o.display = timbre_src.display + " (" + style_src.display + " style)";
            return morph_voices({
                { timbre_src, 1.0f, 1.0f, 1.0f - u, 1.0f },
                { style_src,  1.0f, 0.0f, u,        0.0f }
            }, o);
        }

        /// Keeps `base`'s style & range, while transplanting `timbre_src`'s vocal-tract formants & source color.
        inline vocal::v3::VoiceProfile transplant_timbre(const vocal::v3::VoiceProfile& base,
                                                         const vocal::v3::VoiceProfile& timbre_src,
                                                         float amount = 1.0f,
                                                         const MorphOptions& opt = {}) {
            const float u = clamp01(amount);
            MorphOptions o = opt;
            if (o.id == "morphed_voice") o.id = base.id + "_" + timbre_src.id + "_timbre";
            if (o.display == "Morphed Voice") o.display = base.display + " (" + timbre_src.display + " timbre)";
            return morph_voices({
                { base,       1.0f, 1.0f - u, 1.0f, 1.0f },
                { timbre_src, 1.0f, u,        0.0f, 0.0f }
            }, o);
        }

    } // namespace retune
} // namespace wauvio
