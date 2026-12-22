#pragma once

#include "../core/common.hpp"
#include "../core/theory.hpp"
#include "fft.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <limits>
#include <string>
#include <vector>

namespace wauvio {
    namespace analyze {

        // =====================================================================
        //  Chromagram, Chord Detection (Viterbi HMM) & Key Detection (K-S)
        // =====================================================================

        inline const char* pitch_class_name(int pc, bool prefer_flats = false) noexcept {
            static constexpr const char* kSharps[12] = {
                "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"
            };
            static constexpr const char* kFlats[12] = {
                "C", "Db", "D", "Eb", "E", "F", "Gb", "G", "Ab", "A", "Bb", "B"
            };
            const int idx = ((pc % 12) + 12) % 12;
            return prefer_flats ? kFlats[idx] : kSharps[idx];
        }

        struct ChromaConfig {
            size_t fft_size        = 8192;
            size_t hop_size        = 2048;
            double min_hz          = 65.0;   ///< ~C2
            double max_hz          = 2100.0; ///< ~C7
            bool   estimate_tuning = true;   ///< Auto-compensate global tuning deviation from A4=440 Hz
            double silence_db      = -55.0;
        };

        struct ChromaFrame {
            double                 time_sec = 0.0;
            std::array<double, 12> bins{};       ///< L2-normalized pitch-class energy [C, C#, D, ..., B]
            std::array<double, 12> bass_bins{};  ///< L2-normalized low-register pitch-class energy (< 250 Hz)
            double                 energy   = 0.0;
            bool                   silent   = false;
        };

        struct Chromagram {
            int                      sample_rate  = 44100;
            size_t                   hop_size     = 2048;
            double                   tuning_cents = 0.0; ///< Estimated deviation from A4=440 Hz
            std::vector<ChromaFrame> frames;

            std::array<double, 12> mean_chroma() const noexcept {
                std::array<double, 12> avg{};
                double total_w = 0.0;
                for (const auto& f : frames) {
                    if (f.silent) continue;
                    const double w = std::max(f.energy, 1e-6);
                    for (int pc = 0; pc < 12; ++pc) avg[pc] += f.bins[pc] * w;
                    total_w += w;
                }
                if (total_w > 1e-12) {
                    for (double& v : avg) v /= total_w;
                }
                return avg;
            }
        };

        inline Chromagram compute_chromagram(const float* data, size_t n, int sr = 0, const ChromaConfig& cfg = {}) {
            if (sr <= 0) sr = global_config().sample_rate;
            const size_t fft_size = next_pow2(std::max<size_t>(cfg.fft_size, 2048));
            const size_t hop_size = std::max<size_t>(1, cfg.hop_size);

            Chromagram out;
            out.sample_rate = sr;
            out.hop_size    = hop_size;
            if (!data || n == 0) return out;

            const auto stft = compute_stft(data, n, sr, fft_size, hop_size, WindowType::Hann);
            const size_t T = stft.frames.size();
            if (T == 0) return out;

            const size_t bins = stft.num_bins();
            const double bin_hz = static_cast<double>(sr) / static_cast<double>(fft_size);
            const size_t k_min = std::max<size_t>(2, static_cast<size_t>(std::floor(cfg.min_hz / bin_hz)));
            const size_t k_max = std::min<size_t>(bins - 2, static_cast<size_t>(std::ceil(cfg.max_hz / bin_hz)));
            const double silence_rms = std::pow(10.0, cfg.silence_db / 20.0);

            auto refine_peak_hz = [&](const std::vector<float>& mag, size_t k) -> double {
                const double l0 = std::log(std::max<double>(mag[k - 1], 1e-12));
                const double l1 = std::log(std::max<double>(mag[k],     1e-12));
                const double l2 = std::log(std::max<double>(mag[k + 1], 1e-12));
                const double denom = l0 - 2.0 * l1 + l2;
                const double delta = (std::fabs(denom) > 1e-12)
                    ? std::clamp(0.5 * (l0 - l2) / denom, -0.5, 0.5)
                    : 0.0;
                return (static_cast<double>(k) + delta) * bin_hz;
            };

            // Optional global tuning estimation via circular mean of parabolically-refined spectral peaks
            double tuning_semis = 0.0;
            if (cfg.estimate_tuning && k_max > k_min + 2) {
                double cs = 0.0, sn = 0.0;
                const size_t tk_min = std::max(k_min, static_cast<size_t>(std::floor(180.0 / bin_hz)));
                for (const auto& fr : stft.frames) {
                    if (fr.rms < silence_rms) continue;
                    for (size_t k = tk_min; k <= k_max; ++k) {
                        const double m1 = fr.mag[k];
                        if (m1 > fr.mag[k - 1] && m1 >= fr.mag[k + 1] && m1 > 1e-2) {
                            const double hz   = refine_peak_hz(fr.mag, k);
                            const double midi = theory::freq_to_midi(hz);
                            const double dev  = midi - std::round(midi);
                            const double ang  = TWO_PI * dev;
                            const double w    = m1 * m1;
                            cs += w * std::cos(ang);
                            sn += w * std::sin(ang);
                        }
                    }
                }
                if (cs * cs + sn * sn > 1e-12) {
                    tuning_semis = std::atan2(sn, cs) / TWO_PI;
                }
            }
            out.tuning_cents = tuning_semis * 100.0;

            auto add_midi_energy = [](std::array<double, 12>& dst, double midi, double energy) {
                const double nearest = std::round(midi);
                const double d0 = midi - nearest;
                const int pc0 = ((static_cast<int>(nearest) % 12) + 12) % 12;
                const int step = (d0 >= 0.0) ? 1 : -1;
                const int pc1 = ((pc0 + step) % 12 + 12) % 12;
                const double d1 = d0 - static_cast<double>(step);
                constexpr double inv_2s2 = 1.0 / (2.0 * 0.22 * 0.22);
                dst[static_cast<size_t>(pc0)] += energy * std::exp(-d0 * d0 * inv_2s2);
                dst[static_cast<size_t>(pc1)] += energy * std::exp(-d1 * d1 * inv_2s2);
            };

            out.frames.reserve(T);
            for (size_t t = 0; t < T; ++t) {
                const auto& fr = stft.frames[t];
                ChromaFrame cf;
                cf.time_sec = fr.time_sec;
                cf.energy   = fr.rms;
                cf.silent   = (fr.rms < silence_rms);
                if (!cf.silent) {
                    // Find frame spectral peak magnitude for relative noise-floor gating
                    double max_mag = 0.0;
                    for (size_t k = k_min; k <= k_max; ++k) {
                        if (fr.mag[k] > max_mag) max_mag = fr.mag[k];
                    }
                    const double peak_floor = max_mag * 0.03;

                    // HPCP: accumulate parabolically-reassigned spectral peaks (zero low-register bin bleed)
                    bool found_peaks = false;
                    for (size_t k = k_min; k <= k_max; ++k) {
                        const double m1 = fr.mag[k];
                        if (m1 > peak_floor && m1 > fr.mag[k - 1] && m1 >= fr.mag[k + 1]) {
                            found_peaks = true;
                            const double hz   = refine_peak_hz(fr.mag, k);
                            const double midi = theory::freq_to_midi(hz) - tuning_semis;
                            const double oct_w = std::exp(-0.5 * std::pow((midi - 62.0) / 24.0, 2.0));
                            const double e = m1 * m1 * oct_w;
                            add_midi_energy(cf.bins, midi, e);
                            if (hz <= 260.0) {
                                // Emphasize lowest register for chord root disambiguation
                                const double bass_w = std::exp(-0.5 * std::pow((hz - 110.0) / 80.0, 2.0));
                                add_midi_energy(cf.bass_bins, midi, m1 * m1 * bass_w);
                            }
                        }
                    }

                    // Fallback for purely broadband/non-peaky frames
                    if (!found_peaks) {
                        for (size_t k = k_min; k <= k_max; ++k) {
                            const double m = fr.mag[k];
                            if (m <= 1e-6) continue;
                            const double hz   = static_cast<double>(k) * bin_hz;
                            const double midi = theory::freq_to_midi(hz) - tuning_semis;
                            add_midi_energy(cf.bins, midi, m * m);
                        }
                    }

                    auto normalize_chroma = [](std::array<double, 12>& vec, double compress) -> bool {
                        double max_b = 0.0;
                        for (double v : vec) if (v > max_b) max_b = v;
                        if (max_b <= 1e-12) return false;
                        double norm_sq = 0.0;
                        for (int pc = 0; pc < 12; ++pc) {
                            const double rel = vec[pc] / max_b;
                            vec[pc] = (compress > 0.0) ? std::log1p(compress * rel) : rel;
                            norm_sq += vec[pc] * vec[pc];
                        }
                        const double norm = std::sqrt(norm_sq);
                        if (norm <= 1e-12) return false;
                        for (double& v : vec) v /= norm;
                        return true;
                    };

                    if (!normalize_chroma(cf.bins, 2.5)) {
                        cf.silent = true;
                    }
                    normalize_chroma(cf.bass_bins, 0.0);
                }
                out.frames.push_back(cf);
            }
            return out;
        }

        inline Chromagram compute_chromagram(const Buffer& buf, int sr = 0, const ChromaConfig& cfg = {}) {
            return compute_chromagram(buf.data(), buf.size(), sr, cfg);
        }

        inline Chromagram compute_chromagram(const StereoBuffer& buf, int sr = 0, const ChromaConfig& cfg = {}) {
            const Buffer mono = buf.to_mono();
            return compute_chromagram(mono.data(), mono.size(), sr, cfg);
        }

        // =====================================================================
        //  Chord Detection
        // =====================================================================

        struct ChordConfig {
            ChromaConfig chroma_cfg       = {};
            bool         include_extended = true;  ///< Include 7, maj7, m7, m7b5, 6, m6, sus2, sus4, add9
            double       stay_penalty     = 0.45;  ///< Viterbi transition penalty for changing chords
            double       min_chord_sec    = 0.15;  ///< Drop/merge chord blips shorter than this
            double       no_chord_thresh  = 0.42;  ///< Below this template correlation, emit "N"
            double       bass_root_weight = 0.08;  ///< Bonus when low-register bass matches chord root
            bool         prefer_flats     = false;
        };

        struct ChordSegment {
            double      start_sec    = 0.0;
            double      duration_sec = 0.0;
            int         root_pc      = -1;   ///< 0=C .. 11=B, -1 for "N" (no chord)
            std::string quality;             ///< "", "m", "dim", "aug", "7", "maj7", "m7", "sus4", ...
            std::string label        = "N";  ///< Full label, e.g. "Am7", "Fmaj7", "C", "N"
            double      confidence   = 0.0;  ///< Mean template cosine similarity in [0..1]
        };

        namespace harmony_detail {
            struct ChordTemplate {
                int                    root_pc = -1;
                std::string            quality;
                std::string            label;
                std::array<double, 12> vec{};       ///< L2-normalized template
                double                 prior = 0.0; ///< Small parsimony bias favoring triads over 4-note chords
            };

            inline std::vector<ChordTemplate> build_chord_templates(bool include_extended, bool prefer_flats) {
                struct QualitySpec {
                    const char*             suffix;
                    std::vector<std::pair<int, double>> tones; // (semitone offset, weight)
                    double                  prior;
                };
                std::vector<QualitySpec> specs = {
                    {"",    {{0, 1.0}, {4, 0.92}, {7, 0.85}},  0.000},
                    {"m",   {{0, 1.0}, {3, 0.92}, {7, 0.85}},  0.000},
                    {"dim", {{0, 1.0}, {3, 0.90}, {6, 0.85}}, -0.020},
                    {"aug", {{0, 1.0}, {4, 0.90}, {8, 0.85}}, -0.025},
                };
                if (include_extended) {
                    specs.push_back({"sus2", {{0, 1.0}, {2, 0.88}, {7, 0.85}},            -0.022});
                    specs.push_back({"sus4", {{0, 1.0}, {5, 0.88}, {7, 0.85}},            -0.020});
                    specs.push_back({"7",    {{0, 1.0}, {4, 0.88}, {7, 0.82}, {10, 0.78}}, -0.026});
                    specs.push_back({"maj7", {{0, 1.0}, {4, 0.88}, {7, 0.82}, {11, 0.78}}, -0.026});
                    specs.push_back({"m7",   {{0, 1.0}, {3, 0.88}, {7, 0.82}, {10, 0.78}}, -0.026});
                    specs.push_back({"m7b5", {{0, 1.0}, {3, 0.88}, {6, 0.82}, {10, 0.78}}, -0.032});
                    specs.push_back({"6",    {{0, 1.0}, {4, 0.88}, {7, 0.82}, {9,  0.76}}, -0.032});
                    specs.push_back({"m6",   {{0, 1.0}, {3, 0.88}, {7, 0.82}, {9,  0.76}}, -0.032});
                    specs.push_back({"add9", {{0, 1.0}, {4, 0.88}, {7, 0.82}, {2,  0.74}}, -0.032});
                }

                std::vector<ChordTemplate> out;
                out.reserve(1 + 12 * specs.size());

                // Index 0 = No-chord ("N")
                ChordTemplate nc;
                nc.root_pc = -1;
                nc.quality = "";
                nc.label   = "N";
                out.push_back(nc);

                for (int root = 0; root < 12; ++root) {
                    const std::string rname = pitch_class_name(root, prefer_flats);
                    for (const auto& sp : specs) {
                        ChordTemplate ct;
                        ct.root_pc = root;
                        ct.quality = sp.suffix;
                        ct.label   = rname + sp.suffix;
                        ct.prior   = sp.prior;
                        double norm_sq = 0.0;
                        for (const auto& t : sp.tones) {
                            const int pc = (root + t.first) % 12;
                            ct.vec[static_cast<size_t>(pc)] = t.second;
                            norm_sq += t.second * t.second;
                        }
                        const double inv_n = 1.0 / std::sqrt(norm_sq);
                        for (double& v : ct.vec) v *= inv_n;
                        out.push_back(std::move(ct));
                    }
                }
                return out;
            }
        } // namespace harmony_detail

        inline std::vector<ChordSegment> detect_chords(const Chromagram& chroma, const ChordConfig& cfg = {}) {
            std::vector<ChordSegment> segs;
            const size_t T = chroma.frames.size();
            if (T == 0) return segs;

            const auto templates = harmony_detail::build_chord_templates(cfg.include_extended, cfg.prefer_flats);
            const size_t S = templates.size();
            const double hop_sec = static_cast<double>(chroma.hop_size) / static_cast<double>(std::max(1, chroma.sample_rate));

            // Compute raw emission similarity matrix [T][S]
            std::vector<std::vector<double>> emit(T, std::vector<double>(S, 0.0));
            for (size_t t = 0; t < T; ++t) {
                const auto& cf = chroma.frames[t];
                if (cf.silent) {
                    emit[t][0] = 1.0; // "N"
                    continue;
                }
                emit[t][0] = cfg.no_chord_thresh;
                for (size_t s = 1; s < S; ++s) {
                    double dot = 0.0;
                    for (int pc = 0; pc < 12; ++pc) dot += cf.bins[pc] * templates[s].vec[pc];
                    const double bass_bonus = (templates[s].root_pc >= 0)
                        ? (cfg.bass_root_weight * cf.bass_bins[static_cast<size_t>(templates[s].root_pc)])
                        : 0.0;
                    emit[t][s] = dot + templates[s].prior + bass_bonus;
                }
            }

            // Viterbi HMM decoding (O(T * S) since non-stay transition penalty is uniform!)
            std::vector<std::vector<int>> backptr(T, std::vector<int>(S, 0));
            std::vector<double> prev_dp = emit[0];
            std::vector<double> cur_dp(S, 0.0);
            const double pen = std::max(0.0, cfg.stay_penalty);

            for (size_t t = 1; t < T; ++t) {
                // Best overall previous state
                int best_global = 0;
                for (size_t s = 1; s < S; ++s) {
                    if (prev_dp[s] > prev_dp[static_cast<size_t>(best_global)]) best_global = static_cast<int>(s);
                }
                const double best_switch_val = prev_dp[static_cast<size_t>(best_global)] - pen;

                for (size_t s = 0; s < S; ++s) {
                    const double stay_val = prev_dp[s];
                    if (stay_val >= best_switch_val) {
                        cur_dp[s] = stay_val + emit[t][s];
                        backptr[t][s] = static_cast<int>(s);
                    } else {
                        cur_dp[s] = best_switch_val + emit[t][s];
                        backptr[t][s] = best_global;
                    }
                }
                const double max_v = *std::max_element(cur_dp.begin(), cur_dp.end());
                for (double& v : cur_dp) v -= max_v;
                prev_dp.swap(cur_dp);
            }

            int cur_state = static_cast<int>(
                std::distance(prev_dp.begin(), std::max_element(prev_dp.begin(), prev_dp.end())));
            std::vector<int> path(T, 0);
            for (size_t t = T; t-- > 0;) {
                path[t] = cur_state;
                cur_state = backptr[t][static_cast<size_t>(cur_state)];
            }

            // Merge consecutive frames with the same chord state
            size_t i = 0;
            while (i < T) {
                size_t j = i + 1;
                while (j < T && path[j] == path[i]) ++j;
                const size_t s = static_cast<size_t>(path[i]);
                double conf_sum = 0.0;
                for (size_t k = i; k < j; ++k) conf_sum += std::clamp(emit[k][s], 0.0, 1.0);
                ChordSegment seg;
                seg.start_sec    = std::max(0.0, chroma.frames[i].time_sec - 0.5 * hop_sec);
                seg.duration_sec = static_cast<double>(j - i) * hop_sec;
                seg.root_pc      = templates[s].root_pc;
                seg.quality      = templates[s].quality;
                seg.label        = templates[s].label;
                seg.confidence   = conf_sum / static_cast<double>(j - i);
                segs.push_back(std::move(seg));
                i = j;
            }

            // Filter/absorb ultra-short blips shorter than min_chord_sec
            if (cfg.min_chord_sec > 0.0 && segs.size() > 1) {
                std::vector<ChordSegment> merged;
                for (auto& seg : segs) {
                    if (seg.duration_sec < cfg.min_chord_sec && !merged.empty()) {
                        merged.back().duration_sec += seg.duration_sec;
                    } else if (!merged.empty() && merged.back().label == seg.label) {
                        const double tot = merged.back().duration_sec + seg.duration_sec;
                        merged.back().confidence = (merged.back().confidence * merged.back().duration_sec
                                                  + seg.confidence * seg.duration_sec) / std::max(tot, 1e-9);
                        merged.back().duration_sec = tot;
                    } else {
                        merged.push_back(std::move(seg));
                    }
                }
                segs = std::move(merged);
            }

            return segs;
        }

        inline std::vector<ChordSegment> detect_chords(const float* data, size_t n, int sr = 0, const ChordConfig& cfg = {}) {
            const auto chroma = compute_chromagram(data, n, sr, cfg.chroma_cfg);
            return detect_chords(chroma, cfg);
        }

        inline std::vector<ChordSegment> detect_chords(const Buffer& buf, int sr = 0, const ChordConfig& cfg = {}) {
            return detect_chords(buf.data(), buf.size(), sr, cfg);
        }

        inline std::vector<ChordSegment> detect_chords(const StereoBuffer& buf, int sr = 0, const ChordConfig& cfg = {}) {
            const Buffer mono = buf.to_mono();
            return detect_chords(mono.data(), mono.size(), sr, cfg);
        }

        // =====================================================================
        //  Key Detection (Krumhansl-Schmuckler Profile Correlation)
        // =====================================================================

        struct KeyScore {
            int         root_pc     = 0;
            bool        is_minor    = false;
            std::string label;
            double      correlation = 0.0;
        };

        struct KeyEstimate {
            int                   root_pc        = 0;
            bool                  is_minor       = false;
            std::string           label          = "C major";
            std::string           relative_label = "A minor";
            double                correlation    = 0.0;
            std::vector<KeyScore> all_scores;
        };

        inline KeyEstimate detect_key(const Chromagram& chroma, bool prefer_flats = false) {
            // Standard Krumhansl-Schmuckler key profiles
            static constexpr std::array<double, 12> kMajor = {
                6.35, 2.23, 3.48, 2.33, 4.38, 4.09, 2.52, 5.19, 2.39, 3.66, 2.29, 2.88
            };
            static constexpr std::array<double, 12> kMinor = {
                6.33, 2.68, 3.52, 5.38, 2.60, 3.53, 2.54, 4.75, 3.98, 2.69, 3.34, 3.17
            };

            const auto profile = chroma.mean_chroma();
            double p_mean = 0.0;
            for (double v : profile) p_mean += v;
            p_mean /= 12.0;

            auto pearson = [&](const std::array<double, 12>& tmpl, int root) {
                double t_mean = 0.0;
                for (double v : tmpl) t_mean += v;
                t_mean /= 12.0;
                double num = 0.0, dp = 0.0, dt = 0.0;
                for (int pc = 0; pc < 12; ++pc) {
                    const double x = profile[static_cast<size_t>(pc)] - p_mean;
                    const double y = tmpl[static_cast<size_t>((pc - root + 12) % 12)] - t_mean;
                    num += x * y;
                    dp  += x * x;
                    dt  += y * y;
                }
                const double denom = std::sqrt(dp * dt);
                return (denom > 1e-12) ? (num / denom) : 0.0;
            };

            KeyEstimate est;
            est.all_scores.reserve(24);
            for (int r = 0; r < 12; ++r) {
                const std::string rn = pitch_class_name(r, prefer_flats);
                est.all_scores.push_back({r, false, rn + " major", pearson(kMajor, r)});
                est.all_scores.push_back({r, true,  rn + " minor", pearson(kMinor, r)});
            }

            std::sort(est.all_scores.begin(), est.all_scores.end(),
                      [](const auto& a, const auto& b) { return a.correlation > b.correlation; });

            if (!est.all_scores.empty()) {
                const auto& best = est.all_scores[0];
                est.root_pc     = best.root_pc;
                est.is_minor    = best.is_minor;
                est.label       = best.label;
                est.correlation = best.correlation;
                const int rel_root = best.is_minor ? ((best.root_pc + 3) % 12) : ((best.root_pc + 9) % 12);
                est.relative_label = std::string(pitch_class_name(rel_root, prefer_flats))
                                   + (best.is_minor ? " major" : " minor");
            }
            return est;
        }

        inline KeyEstimate detect_key(const float* data, size_t n, int sr = 0,
                                      const ChromaConfig& cfg = {}, bool prefer_flats = false) {
            return detect_key(compute_chromagram(data, n, sr, cfg), prefer_flats);
        }

        inline KeyEstimate detect_key(const Buffer& buf, int sr = 0,
                                      const ChromaConfig& cfg = {}, bool prefer_flats = false) {
            return detect_key(buf.data(), buf.size(), sr, cfg, prefer_flats);
        }

        inline KeyEstimate detect_key(const StereoBuffer& buf, int sr = 0,
                                      const ChromaConfig& cfg = {}, bool prefer_flats = false) {
            const Buffer mono = buf.to_mono();
            return detect_key(mono.data(), mono.size(), sr, cfg, prefer_flats);
        }

    } // namespace analyze
} // namespace wauvio
