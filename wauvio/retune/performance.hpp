#pragma once

// =============================================================================
//  Wauvio Retune — Automated Vocal Performance Parameter Retuner
//  Namespace: wauvio::retune
//
//  Analyzes a Singer's melody (tempo/density, phrase contours, pitch leaps,
//  tessitura relative to the voice's comfortable range) and dynamically tunes:
//    - Yune V3 Style parameters (fast_clarity, elision, portamento, reg_auto,
//      vibrato, head_bloom, low_reg_identity, phrase_shaping, noise_blend, ...)
//    - Yune 3.11 Realism settings (inhale, exhale, noise_bands, vib_formant, ...)
//    - Smooth phrase-level automation lanes (register, tension, brightness,
//      breathiness, vib_depth)
// =============================================================================

#include "common.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <string>
#include <vector>

namespace wauvio {
    namespace retune {

        enum class PerformanceStyle {
            Balanced,
            Pop,
            Ballad,
            Rock,
            Anisong,
            Intimate,
            Choir,
            Electronic,
            SpeechLike
        };

        inline bool performance_style_from_name(const std::string& raw, PerformanceStyle& out) {
            std::string s = raw;
            for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            if (s == "balanced" || s == "auto" || s == "default") { out = PerformanceStyle::Balanced;   return true; }
            if (s == "pop" || s == "jpop")                        { out = PerformanceStyle::Pop;        return true; }
            if (s == "ballad" || s == "slow")                     { out = PerformanceStyle::Ballad;     return true; }
            if (s == "rock" || s == "power" || s == "metal")      { out = PerformanceStyle::Rock;       return true; }
            if (s == "anisong" || s == "anime" || s == "upbeat")  { out = PerformanceStyle::Anisong;    return true; }
            if (s == "intimate" || s == "acoustic" || s == "soft"){ out = PerformanceStyle::Intimate;   return true; }
            if (s == "choir" || s == "choral")                    { out = PerformanceStyle::Choir;      return true; }
            if (s == "electronic" || s == "edm" || s == "synth")  { out = PerformanceStyle::Electronic; return true; }
            if (s == "speech" || s == "speechlike" || s == "rap") { out = PerformanceStyle::SpeechLike; return true; }
            return false;
        }

        struct PerformanceOptions {
            PerformanceStyle style                = PerformanceStyle::Balanced;
            float            intensity            = 0.75f; ///< 0 = leave defaults alone .. 1 = full adaptive tuning
            float            realism_strength     = 0.75f; ///< Scales Yune 3.11 Realism settings (0..1)
            bool             enable_realism       = true;  ///< Enable and dynamically tune Yune 3.11 Realism
            bool             auto_transpose       = false; ///< If true, octave/semitone-shift melody into comfortable range when needed
            bool             generate_lanes       = true;  ///< Add phrase-aware register, tension, brightness & vibrato lanes
            bool             retune_existing_notes = true; ///< Apply style & realism adjustments to notes already in the Singer
            double           phrase_gap_sec       = 0.28;  ///< Silence gap defining phrase boundaries
            uint32_t         take_seed            = 1;     ///< Seed passed to Singer::natural()
        };

        struct PhraseSpan {
            size_t first_note   = 0;
            size_t last_note    = 0;     ///< Exclusive
            double start_sec    = 0.0;
            double end_sec      = 0.0;
            int    min_midi     = 60;
            int    max_midi     = 60;
            double mean_midi    = 60.0;
            size_t climax_index = 0;     ///< Highest-pitch (tie-broken by longest) note in phrase
        };

        struct PhraseAnalysis {
            size_t note_count           = 0;
            size_t phrase_count         = 0;
            size_t out_of_comfort_count = 0;
            size_t out_of_hard_count    = 0;
            int    min_midi             = 60;
            int    max_midi             = 60;
            int    median_midi          = 60;
            int    recommended_transpose = 0;   ///< Suggested semitone shift (prefers multiples of 12)
            double total_duration_sec   = 0.0;
            double notes_per_second     = 0.0;
            double median_note_dur      = 0.4;
            double longest_note_dur     = 0.0;
            double mean_leap_st         = 2.0;
            double max_leap_st          = 0.0;
            float  tessitura_ratio      = 0.5f; ///< 0 = bottom of comfortable range .. 1 = top
            float  speed_factor         = 0.5f; ///< 0 = slow ballad .. 1 = rapid 16th-note run
            std::vector<PhraseSpan> phrases;
        };

        struct PerformanceReport {
            PhraseAnalysis       analysis;
            int                  applied_transpose = 0;
            vocal::v3::Style     tuned_style;
            vocal::v3::Realism   tuned_realism;
            size_t               lanes_added       = 0;
            std::vector<std::string> notes;
        };

        /// Analyzes the melody currently loaded in `singer` relative to its VoiceModel range.
        inline PhraseAnalysis analyze_singer(const vocal::v3::Singer& singer, double phrase_gap_sec = 0.28) {
            using namespace vocal::v3;
            PhraseAnalysis pa;
            const auto& ns = singer.notes();
            const VoiceModel& vm = singer.voice();

            std::vector<size_t> idx;
            idx.reserve(ns.size());
            for (size_t i = 0; i < ns.size(); ++i) {
                if (ns[i].kind == NoteKind::Normal && ns[i].event.empty() && ns[i].dur > 0.0) {
                    idx.push_back(i);
                }
            }
            if (idx.empty()) return pa;

            std::stable_sort(idx.begin(), idx.end(), [&](size_t a, size_t b) { return ns[a].start < ns[b].start; });
            pa.note_count = idx.size();

            std::vector<int> midis;
            std::vector<double> durs;
            midis.reserve(idx.size());
            durs.reserve(idx.size());

            int mn = 999, mx = -999;
            double leap_sum = 0.0;
            size_t leap_cnt = 0;
            double active_span = 0.0;

            for (size_t k = 0; k < idx.size(); ++k) {
                const SynthNote& n = ns[idx[k]];
                midis.push_back(n.midi);
                durs.push_back(n.dur);
                mn = std::min(mn, n.midi);
                mx = std::max(mx, n.midi);
                pa.longest_note_dur   = std::max(pa.longest_note_dur, n.dur);
                pa.total_duration_sec = std::max(pa.total_duration_sec, n.start + n.dur);
                if (n.midi < vm.range_low || n.midi > vm.range_high) ++pa.out_of_comfort_count;
                if (n.midi < vm.hard_low  || n.midi > vm.hard_high)  ++pa.out_of_hard_count;

                if (k > 0) {
                    const SynthNote& prev = ns[idx[k - 1]];
                    const double gap = n.start - (prev.start + prev.dur);
                    if (gap < phrase_gap_sec) {
                        const double leap = std::fabs(static_cast<double>(n.midi - prev.midi));
                        leap_sum += leap;
                        pa.max_leap_st = std::max(pa.max_leap_st, leap);
                        ++leap_cnt;
                    }
                }
            }

            std::sort(midis.begin(), midis.end());
            std::sort(durs.begin(), durs.end());
            pa.min_midi        = mn;
            pa.max_midi        = mx;
            pa.median_midi     = midis[midis.size() / 2];
            pa.median_note_dur = durs[durs.size() / 2];
            pa.mean_leap_st    = leap_cnt > 0 ? (leap_sum / static_cast<double>(leap_cnt)) : 0.0;

            // Segment into phrases
            size_t s0 = 0;
            double last_end = ns[idx[0]].start + ns[idx[0]].dur;
            auto emit_phrase = [&](size_t a, size_t b) {
                PhraseSpan ph;
                ph.first_note = a;
                ph.last_note  = b;
                ph.start_sec  = ns[idx[a]].start;
                ph.end_sec    = last_end;
                ph.min_midi   = 999;
                ph.max_midi   = -999;
                double msum   = 0.0;
                double best_score = -1e9;
                for (size_t k = a; k < b; ++k) {
                    const SynthNote& n = ns[idx[k]];
                    ph.min_midi = std::min(ph.min_midi, n.midi);
                    ph.max_midi = std::max(ph.max_midi, n.midi);
                    msum += static_cast<double>(n.midi);
                    const double sc = static_cast<double>(n.midi) + 2.5 * std::min(1.5, n.dur);
                    if (sc > best_score) { best_score = sc; ph.climax_index = idx[k]; }
                }
                ph.mean_midi = msum / static_cast<double>(std::max<size_t>(1, b - a));
                active_span += std::max(0.05, ph.end_sec - ph.start_sec);
                pa.phrases.push_back(ph);
            };

            for (size_t k = 1; k < idx.size(); ++k) {
                const SynthNote& n = ns[idx[k]];
                if (n.start - last_end >= phrase_gap_sec) {
                    emit_phrase(s0, k);
                    s0 = k;
                }
                last_end = std::max(last_end, n.start + n.dur);
            }
            emit_phrase(s0, idx.size());
            pa.phrase_count = pa.phrases.size();

            pa.notes_per_second = (active_span > 1e-4) ? (static_cast<double>(pa.note_count) / active_span) : 0.0;
            const float span = static_cast<float>(std::max(1, vm.range_high - vm.range_low));
            pa.tessitura_ratio = clamp01(static_cast<float>(pa.median_midi - vm.range_low) / span);
            pa.speed_factor    = clamp01(static_cast<float>((pa.notes_per_second - 1.5) / 5.5));

            // Recommend octave shift if > 20% of notes sit outside comfortable range
            if (pa.out_of_comfort_count * 5 > pa.note_count) {
                const double voice_mid = 0.5 * static_cast<double>(vm.range_low + vm.range_high);
                const double diff = voice_mid - static_cast<double>(pa.median_midi);
                const int oct = static_cast<int>(std::lround(diff / 12.0)) * 12;
                if (oct != 0) {
                    pa.recommended_transpose = oct;
                } else if (pa.out_of_hard_count > 0) {
                    pa.recommended_transpose = static_cast<int>(std::lround(diff));
                }
            }

            return pa;
        }

        /// Computes dynamically adapted Yune 3.11 Realism settings for a melody & style.
        inline vocal::v3::Realism recommend_realism(const PhraseAnalysis& pa, const PerformanceOptions& opt = {}) {
            using namespace vocal::v3;
            Realism r;
            if (!opt.enable_realism || opt.realism_strength <= 0.0f) return r;

            const float k = clamp01(opt.realism_strength) * clamp01(opt.intensity);
            const Realism tuned = Realism::tuned();
            const float fast = pa.speed_factor;

            float breath_scale = 1.0f;
            float source_scale = 1.0f;
            float artic_scale  = 1.0f;

            switch (opt.style) {
                case PerformanceStyle::Ballad:
                    breath_scale = 1.10f; source_scale = 1.05f; artic_scale = 1.00f; break;
                case PerformanceStyle::Intimate:
                    breath_scale = 1.15f; source_scale = 1.10f; artic_scale = 0.90f; break;
                case PerformanceStyle::Rock:
                    breath_scale = 0.72f; source_scale = 0.92f; artic_scale = 1.05f; break;
                case PerformanceStyle::Anisong:
                    breath_scale = 0.68f; source_scale = 0.95f; artic_scale = 1.10f; break;
                case PerformanceStyle::Choir:
                    breath_scale = 0.50f; source_scale = 0.85f; artic_scale = 0.80f; break;
                case PerformanceStyle::Electronic:
                    breath_scale = 0.25f; source_scale = 0.45f; artic_scale = 0.70f; break;
                case PerformanceStyle::SpeechLike:
                    breath_scale = 0.80f; source_scale = 1.00f; artic_scale = 1.15f; break;
                case PerformanceStyle::Pop:
                case PerformanceStyle::Balanced:
                default:
                    breath_scale = 0.90f; source_scale = 1.00f; artic_scale = 1.00f; break;
            }

            // Reduce inhale/exhale clutter on rapid melodies so fast runs stay crisp
            const float speed_breath = lerpf(1.0f, 0.45f, fast);

            r.noise_bands    = clamp01(tuned.noise_bands    * k * source_scale);
            r.phase_scatter  = clamp01(tuned.phase_scatter  * k * source_scale);
            r.breath_tract   = clamp01(tuned.breath_tract   * k * source_scale);
            r.piriform       = clamp01(tuned.piriform       * k * source_scale);
            r.open_damping   = clamp01(tuned.open_damping   * k * source_scale);

            r.inhale         = clamp01(tuned.inhale         * k * breath_scale * speed_breath);
            r.exhale         = clamp01(tuned.exhale         * k * breath_scale * speed_breath);
            r.vib_formant    = clamp01(tuned.vib_formant    * k * (opt.style == PerformanceStyle::Electronic ? 0.35f : 1.0f));
            r.tap            = clamp01(tuned.tap            * k * artic_scale);
            r.sibilant_glide = clamp01(tuned.sibilant_glide * k * artic_scale);
            r.burst_click    = clamp01(tuned.burst_click    * k * artic_scale * lerpf(0.85f, 1.15f, fast));
            return r;
        }

        /// Computes dynamically tuned Style defaults given a voice profile, melody analysis, and target style.
        inline vocal::v3::Style retune_style_for_melody(const vocal::v3::VoiceProfile& profile,
                                                        const PhraseAnalysis& pa,
                                                        const PerformanceOptions& opt = {}) {
            using namespace vocal::v3;
            Style s = profile.style;
            const float k = clamp01(opt.intensity);
            if (k <= 1e-6f) return s;

            auto move = [&](float& field, float target, float weight = 1.0f) {
                field = lerpf(field, target, clamp01(k * weight));
            };

            // 1. Genre/performance baseline preset
            switch (opt.style) {
                case PerformanceStyle::Pop:
                    apply_singer_phrasing_preset(s, "jpop", 0.75f * k);
                    break;
                case PerformanceStyle::Ballad:
                    apply_singer_phrasing_preset(s, "ballad", 0.85f * k);
                    move(s.noise_blend, std::max(s.noise_blend, 0.25f), 0.7f);
                    break;
                case PerformanceStyle::Rock:
                    apply_singer_phrasing_preset(s, "fast_rock", 0.80f * k);
                    move(s.power, std::min(0.92f, s.power + 0.18f), 0.8f);
                    move(s.tension, std::min(0.85f, s.tension + 0.14f), 0.8f);
                    move(s.grit, std::max(s.grit, 0.35f), 0.8f);
                    break;
                case PerformanceStyle::Anisong:
                    apply_singer_phrasing_preset(s, "jpop", 0.55f * k);
                    apply_singer_phrasing_preset(s, "fast_rock", 0.45f * k);
                    move(s.brightness, std::min(0.92f, s.brightness + 0.08f), 0.7f);
                    move(s.consonant_strength, std::min(0.80f, s.consonant_strength + 0.10f), 0.8f);
                    break;
                case PerformanceStyle::Intimate:
                    apply_singer_phrasing_preset(s, "intimate", 0.85f * k);
                    move(s.noise_blend, std::max(s.noise_blend, 0.42f), 0.8f);
                    move(s.air, std::min(0.42f, s.air + 0.12f), 0.7f);
                    break;
                case PerformanceStyle::Choir:
                    move(s.elision, 0.70f, 0.8f);
                    move(s.legato, 0.80f, 0.8f);
                    move(s.scoop, 0.10f, 0.8f);
                    move(s.overshoot, 0.08f, 0.8f);
                    move(s.softness, std::min(0.75f, s.softness + 0.18f), 0.8f);
                    move(s.body_warmth, 0.72f, 0.8f);
                    break;
                case PerformanceStyle::Electronic:
                    move(s.pitch_response, 0.82f, 0.85f);
                    move(s.pitch_snap, 0.25f, 0.75f);
                    move(s.scoop, 0.08f, 0.85f);
                    move(s.overshoot, 0.06f, 0.85f);
                    move(s.fast_clarity, 0.85f, 0.85f);
                    move(s.portamento, 0.032f, 0.8f);
                    break;
                case PerformanceStyle::SpeechLike:
                    move(s.mora_weighting, 0.90f, 0.9f);
                    move(s.medial_vot, 0.65f, 0.85f);
                    move(s.vc_transition, 0.80f, 0.85f);
                    move(s.coarticulation, 0.55f, 0.85f);
                    move(s.portamento, 0.030f, 0.8f);
                    break;
                case PerformanceStyle::Balanced:
                default:
                    apply_singer_phrasing_preset(s, "jpop", 0.35f * k);
                    break;
            }

            // 2. Speed-adaptive adjustments (from actual melody density!)
            const float fast = pa.speed_factor;
            move(s.fast_clarity,       lerpf(0.50f, 0.92f, fast), 0.85f);
            move(s.portamento,         lerpf(0.082f, 0.034f, fast), 0.80f);
            move(s.consonant_duration, lerpf(1.04f, 0.84f, fast), 0.70f);
            move(s.transition_speed,   lerpf(0.95f, 1.32f, fast), 0.70f);
            move(s.coart_bursts,       lerpf(0.60f, 0.80f, fast), 0.75f);

            // 3. Tessitura-adaptive adjustments (high notes -> smooth passaggio & head bloom; low -> character lock)
            if (pa.tessitura_ratio > 0.62f) {
                const float hi = clamp01((pa.tessitura_ratio - 0.62f) / 0.38f);
                move(s.reg_auto,   lerpf(0.45f, 0.78f, hi), 0.85f);
                move(s.head_bloom, lerpf(0.68f, 0.90f, hi), 0.85f);
            } else if (pa.tessitura_ratio < 0.35f) {
                const float lo = clamp01((0.35f - pa.tessitura_ratio) / 0.35f);
                move(s.low_reg_identity, lerpf(0.68f, 0.92f, lo), 0.85f);
                move(s.body_warmth,      lerpf(0.60f, 0.80f, lo), 0.80f);
            }

            // 4. Leap-aware portamento & micro-prosody
            if (pa.max_leap_st >= 5.0) {
                const float leap_k = clamp01(static_cast<float>((pa.max_leap_st - 4.0) / 8.0));
                move(s.porta_interval, lerpf(0.25f, 0.62f, leap_k), 0.80f);
                move(s.micro_prosody,  lerpf(0.62f, 0.82f, leap_k), 0.75f);
            }

            // 5. Vibrato adaptation to note durations
            if (opt.style != PerformanceStyle::Electronic && opt.style != PerformanceStyle::SpeechLike) {
                const float base_vd = (s.vibrato_depth >= 0.f ? s.vibrato_depth : profile.model.vib_depth_st);
                if (pa.longest_note_dur >= 0.65 && base_vd > 0.0f) {
                    const float sustain_k = clamp01(static_cast<float>((pa.longest_note_dur - 0.50) / 1.50));
                    s.vibrato_delay = lerpf(0.32f, 0.22f, sustain_k * k);
                    s.vibrato_fade  = lerpf(0.38f, 0.28f, sustain_k * k);
                    if (opt.style == PerformanceStyle::Ballad) {
                        s.vibrato_depth = safe_clamp(base_vd * (1.0f + 0.18f * k), 0.0f, 0.85f, base_vd);
                    }
                } else if (pa.longest_note_dur < 0.30 && base_vd > 0.0f) {
                    s.vibrato_depth = base_vd * (1.0f - 0.55f * k);
                }
            } else if (opt.style == PerformanceStyle::Electronic) {
                const float base_vd = (s.vibrato_depth >= 0.f ? s.vibrato_depth : profile.model.vib_depth_st);
                s.vibrato_depth = base_vd * (1.0f - 0.65f * k);
            }

            sanitize_style(s);
            return s;
        }

        /// Automatically retunes a Yune V3 Singer's voice parameters, Yune 3.11 Realism,
        /// already-loaded notes, and song-wide expressive automation lanes to fit its melody.
        /// What the singer already has (a persona, style changes, notes with a look of their own) stays and is moved along.
        /// With intensity 0 only the optional transposition happens.
        inline PerformanceReport retune_singer(vocal::v3::Singer& singer, const PerformanceOptions& opt = {}) {
            using namespace vocal::v3;
            PerformanceReport rep;
            rep.analysis = analyze_singer(singer, opt.phrase_gap_sec);

            // 1. Optional auto-transpose into comfortable range
            if (opt.auto_transpose && rep.analysis.recommended_transpose != 0) {
                const int shift = rep.analysis.recommended_transpose;
                for (SynthNote& n : singer.mutable_notes()) {
                    if (n.kind == NoteKind::Normal) {
                        n.midi += shift;
                        if (n.glide_from >= 0.0) n.glide_from += shift;
                    }
                }
                rep.applied_transpose = shift;
                rep.notes.push_back("auto-transposed melody by " + std::to_string(shift) + " semitones into comfortable range");
                rep.analysis = analyze_singer(singer, opt.phrase_gap_sec);
            } else if (rep.analysis.recommended_transpose != 0) {
                rep.notes.push_back("melody sits outside comfortable range (recommended transpose: " +
                                    std::to_string(rep.analysis.recommended_transpose) + " st)");
            }

            const Style style_before = singer.style();
            if (clamp01(opt.intensity) <= 1e-6f) {
                rep.tuned_style   = style_before;
                rep.tuned_realism = singer.voice().realism;
                return rep;
            }

            // 2. Tune Style & Realism, starting from the style the singer has now
            VoiceProfile now = singer.profile();
            now.style = style_before;
            rep.tuned_style   = retune_style_for_melody(now, rep.analysis, opt);
            rep.tuned_realism = recommend_realism(rep.analysis, opt);

            singer.style() = rep.tuned_style;
            if (opt.enable_realism) {
                singer.realism(rep.tuned_realism);
                rep.notes.push_back("tuned Yune 3.11 Realism (inhale=" +
                                    std::to_string(static_cast<int>(std::lround(rep.tuned_realism.inhale * 100.f))) +
                                    "%, exhale=" +
                                    std::to_string(static_cast<int>(std::lround(rep.tuned_realism.exhale * 100.f))) + "%)");
            }

            // Tune natural() humanization strength to style
            float nat = singer.profile().natural_amount;
            if (opt.style == PerformanceStyle::Electronic)      nat *= (1.0f - 0.70f * clamp01(opt.intensity));
            else if (opt.style == PerformanceStyle::Ballad)     nat = clamp01(nat + 0.14f * clamp01(opt.intensity));
            else if (opt.style == PerformanceStyle::Intimate)   nat = clamp01(nat + 0.16f * clamp01(opt.intensity));
            singer.natural(nat, opt.take_seed);
            singer.auto_expression(true, opt.phrase_gap_sec);

            // 3. Propagate tuned style defaults onto notes that are already loaded on the Singer
            if (opt.retune_existing_notes && !singer.mutable_notes().empty()) {
                const float k = clamp01(opt.intensity);
                const VoiceModel& vm = singer.voice();
                auto& mnotes = singer.mutable_notes();

                for (size_t i = 0; i < mnotes.size(); ++i) {
                    SynthNote& n = mnotes[i];
                    if (n.kind != NoteKind::Normal || !n.event.empty()) continue;

                    // Move the note as far as the singer's own style moved, so a persona or a change on this note is kept
                    const Style moved = shift_style(n.style, style_before, rep.tuned_style);
                    n.style = blend_expressive(n.style, moved, k * 0.85f);
                    n.style.fast_clarity     = moved.fast_clarity;
                    n.style.elision          = moved.elision;
                    n.style.phrase_shaping   = moved.phrase_shaping;
                    n.style.fricative_polish = moved.fricative_polish;
                    n.style.body_warmth      = moved.body_warmth;
                    n.style.low_reg_identity = moved.low_reg_identity;
                    n.style.transition_glue  = moved.transition_glue;
                    n.style.glottal_realism  = moved.glottal_realism;
                    n.style.open_tract       = moved.open_tract;
                    n.style.source_realism   = moved.source_realism;
                    n.style.coart_bursts     = moved.coart_bursts;
                    n.style.head_bloom       = moved.head_bloom;
                    n.style.micro_prosody    = moved.micro_prosody;
                    if (n.style.reg_auto == style_before.reg_auto) n.style.reg_auto = rep.tuned_style.reg_auto;
                    n.style.porta_interval   = moved.porta_interval;
                    n.style.noise_blend      = moved.noise_blend;

                    // Per-note duration intelligence: tight articulation on very short notes, lush on long sustains
                    if (n.dur < 0.16) {
                        n.style.portamento = std::min(n.style.portamento, 0.032f);
                        n.style.consonant_strength = clamp01(n.style.consonant_strength + 0.10f * k);
                        if (n.style.vibrato_depth > 0.0f) n.style.vibrato_depth *= 0.25f;
                    } else if (n.dur >= 0.70 && opt.style != PerformanceStyle::Electronic) {
                        n.style.release = clamp01(n.style.release + 0.12f * k);
                    }

                    // Per-note high-register easing near/above range_high
                    if (n.midi >= vm.range_high - 3) {
                        const float over = clamp01(static_cast<float>(n.midi - (vm.range_high - 4)) / 6.0f);
                        n.style.reg = clamp01(n.style.reg + 0.22f * over * k);
                    }
                    sanitize_style(n.style);
                }
                rep.notes.push_back("retuned " + std::to_string(rep.analysis.note_count) + " notes across " +
                                    std::to_string(rep.analysis.phrase_count) + " phrases");
            }

            // 4. Generate smooth song-wide expressive automation lanes across phrases
            if (opt.generate_lanes && !rep.analysis.phrases.empty()) {
                const float k = clamp01(opt.intensity);
                const VoiceModel& vm = singer.voice();
                const auto& ns = singer.notes();

                Curve reg_curve, tension_curve, vib_depth_curve, breath_curve;
                auto push_zero_bracket = [](Curve& c, double t0, double t1) {
                    if (c.empty() || t0 - c.back().first > 0.02) c.push_back({ std::max(0.0, t0 - 0.01), 0.0 });
                    (void)t1;
                };

                for (const PhraseSpan& ph : rep.analysis.phrases) {
                    if (ph.climax_index >= ns.size()) continue;
                    const SynthNote& cl = ns[ph.climax_index];
                    const double t_mid = cl.start + 0.5 * cl.dur;

                    // Climax tension & slight register lift for high climaxes
                    const float climax_rel = static_cast<float>(cl.midi - vm.range_low) /
                                             static_cast<float>(std::max(1, vm.range_high - vm.range_low));
                    if (climax_rel > 0.55f) {
                        const double amt = static_cast<double>(clamp01((climax_rel - 0.55f) / 0.45f) * k);
                        push_zero_bracket(tension_curve, ph.start_sec, ph.end_sec);
                        tension_curve.push_back({ t_mid, 0.14 * amt });
                        tension_curve.push_back({ ph.end_sec + 0.01, 0.0 });

                        if (climax_rel > 0.72f) {
                            push_zero_bracket(reg_curve, ph.start_sec, ph.end_sec);
                            reg_curve.push_back({ t_mid, 0.18 * amt });
                            reg_curve.push_back({ ph.end_sec + 0.01, 0.0 });
                        }
                    }

                    // Gentle vibrato depth bloom on long climax sustains
                    if (cl.dur >= 0.55 && opt.style != PerformanceStyle::Electronic && opt.style != PerformanceStyle::SpeechLike) {
                        const double bloom = static_cast<double>(0.25f * k * clamp01(static_cast<float>((cl.dur - 0.45) / 1.2)));
                        push_zero_bracket(vib_depth_curve, cl.start, cl.start + cl.dur);
                        vib_depth_curve.push_back({ cl.start + 0.35 * cl.dur, 0.0 });
                        vib_depth_curve.push_back({ cl.start + 0.85 * cl.dur, bloom });
                        vib_depth_curve.push_back({ cl.start + cl.dur + 0.01, 0.0 });
                    }

                    // Soft breath release at phrase tail on ballad / intimate styles
                    if ((opt.style == PerformanceStyle::Ballad || opt.style == PerformanceStyle::Intimate) &&
                        (ph.end_sec - ph.start_sec) >= 0.5) {
                        const double tail = std::min(0.28, 0.35 * (ph.end_sec - ph.start_sec));
                        push_zero_bracket(breath_curve, ph.end_sec - tail, ph.end_sec);
                        breath_curve.push_back({ ph.end_sec, 0.14 * static_cast<double>(k) });
                        breath_curve.push_back({ ph.end_sec + 0.02, 0.0 });
                    }
                }

                if (!tension_curve.empty())   { singer.lane("tension",     tension_curve);   ++rep.lanes_added; }
                if (!reg_curve.empty())       { singer.lane("register",    reg_curve);       ++rep.lanes_added; }
                if (!vib_depth_curve.empty()) { singer.lane("vib_depth",   vib_depth_curve); ++rep.lanes_added; }
                if (!breath_curve.empty())    { singer.lane("breathiness", breath_curve);    ++rep.lanes_added; }
            }

            return rep;
        }

    } // namespace retune
} // namespace wauvio
