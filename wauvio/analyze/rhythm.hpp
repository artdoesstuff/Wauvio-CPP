#pragma once

#include "../core/common.hpp"
#include "fft.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <vector>

namespace wauvio {
    namespace analyze {

        // =====================================================================
        //  Onset Detection, Tempo (BPM) Estimation & DP Beat Tracking
        // =====================================================================

        struct OnsetConfig {
            size_t fft_size           = 1024;
            size_t hop_size           = 256;
            double log_compression    = 100.0; ///< Log compression gamma: log(1 + gamma * |X|)
            double hfc_weight         = 0.25;  ///< Blend of High-Frequency Content weighting [0..1]
            double threshold_delta    = 0.12;  ///< Adaptive peak-picking offset above local median
            double threshold_mult     = 1.35;  ///< Multiplier on local median/deviation
            double min_ioi_sec        = 0.05;  ///< Minimum time between consecutive onsets (50 ms)
            double silence_db         = -55.0; ///< Ignore frames below this RMS dBFS
            bool   superflux_maxfilt  = true;  ///< 3-bin spectral max-filter to suppress vibrato false onsets
        };

        struct Onset {
            double time_sec    = 0.0;
            double strength    = 0.0; ///< Normalized onset strength [0..1+]
            size_t frame_index = 0;
        };

        struct OnsetResult {
            int                sample_rate = 44100;
            size_t             hop_size    = 256;
            std::vector<float> envelope;  ///< Normalized onset strength function (per hop frame)
            std::vector<Onset> onsets;
        };

        inline OnsetResult detect_onsets(const float* data, size_t n, int sr = 0, const OnsetConfig& cfg = {}) {
            if (sr <= 0) sr = global_config().sample_rate;
            const size_t fft_size = next_pow2(std::max<size_t>(cfg.fft_size, 128));
            const size_t hop_size = std::max<size_t>(1, cfg.hop_size);

            OnsetResult res;
            res.sample_rate = sr;
            res.hop_size    = hop_size;
            if (!data || n == 0) return res;

            const auto stft = compute_stft(data, n, sr, fft_size, hop_size, WindowType::Hann);
            const size_t T = stft.frames.size();
            if (T == 0) return res;

            const size_t bins = stft.num_bins();
            const double gamma = std::max(1.0, cfg.log_compression);
            const double hfc_w = std::clamp(cfg.hfc_weight, 0.0, 1.0);
            const double silence_rms = std::pow(10.0, cfg.silence_db / 20.0);

            std::vector<double> env(T, 0.0);
            std::vector<double> prev_log(bins, 0.0);
            std::vector<double> cur_log(bins, 0.0);

            for (size_t t = 0; t < T; ++t) {
                const auto& fr = stft.frames[t];
                for (size_t k = 0; k < bins; ++k) {
                    cur_log[k] = std::log1p(gamma * static_cast<double>(fr.mag[k]));
                }
                if (t > 0 && fr.rms >= silence_rms) {
                    double flux = 0.0;
                    for (size_t k = 1; k < bins; ++k) {
                        double ref = prev_log[k];
                        if (cfg.superflux_maxfilt) {
                            if (k > 1 && prev_log[k - 1] > ref) ref = prev_log[k - 1];
                            if (k + 1 < bins && prev_log[k + 1] > ref) ref = prev_log[k + 1];
                        }
                        const double diff = cur_log[k] - ref;
                        if (diff > 0.0) {
                            const double w = (1.0 - hfc_w) + hfc_w * (static_cast<double>(k) / static_cast<double>(bins));
                            flux += diff * w;
                        }
                    }
                    env[t] = flux / static_cast<double>(bins);
                }
                prev_log.swap(cur_log);
            }

            // Normalize envelope to [0, 1] using 99th percentile / max
            double max_env = 0.0;
            for (double v : env) if (v > max_env) max_env = v;
            res.envelope.resize(T, 0.0f);
            if (max_env <= 1e-9) return res;
            for (size_t t = 0; t < T; ++t) {
                env[t] /= max_env;
                res.envelope[t] = static_cast<float>(env[t]);
            }

            // Adaptive local median threshold + peak picking
            const double hop_sec = static_cast<double>(hop_size) / static_cast<double>(sr);
            const size_t half_win = std::max<size_t>(2, static_cast<size_t>(std::llround(0.12 / hop_sec)));
            const size_t min_ioi_frames = std::max<size_t>(1, static_cast<size_t>(std::llround(cfg.min_ioi_sec / hop_sec)));
            const size_t pre_max  = std::max<size_t>(1, static_cast<size_t>(std::llround(0.02 / hop_sec)));
            const size_t post_max = std::max<size_t>(1, static_cast<size_t>(std::llround(0.02 / hop_sec)));

            std::vector<double> scratch;
            scratch.reserve(2 * half_win + 1);
            size_t last_onset = 0;
            bool has_last = false;

            for (size_t t = 1; t + 1 < T; ++t) {
                if (stft.frames[t].rms < silence_rms) continue;

                // Must be local maximum in [t - pre_max, t + post_max]
                bool is_peak = true;
                const size_t p0 = (t > pre_max) ? (t - pre_max) : 0;
                const size_t p1 = std::min(T - 1, t + post_max);
                for (size_t k = p0; k <= p1; ++k) {
                    if (k != t && env[k] > env[t]) { is_peak = false; break; }
                    if (k < t && env[k] >= env[t]) { is_peak = false; break; }
                }
                if (!is_peak) continue;

                // Local median in [t - half_win, t + half_win]
                const size_t w0 = (t > half_win) ? (t - half_win) : 0;
                const size_t w1 = std::min(T - 1, t + half_win);
                scratch.clear();
                for (size_t k = w0; k <= w1; ++k) scratch.push_back(env[k]);
                std::nth_element(scratch.begin(), scratch.begin() + scratch.size() / 2, scratch.end());
                const double med = scratch[scratch.size() / 2];

                const double thr = med * cfg.threshold_mult + cfg.threshold_delta;
                if (env[t] <= thr) continue;

                if (has_last && (t - last_onset) < min_ioi_frames) {
                    // Replace previous onset if this one is significantly stronger
                    if (!res.onsets.empty() && env[t] > res.onsets.back().strength) {
                        res.onsets.pop_back();
                    } else {
                        continue;
                    }
                }

                // Parabolic refinement of peak time
                const double y0 = env[t - 1], y1 = env[t], y2 = env[t + 1];
                const double denom = 2.0 * (2.0 * y1 - y0 - y2);
                const double frac = (std::fabs(denom) > 1e-12) ? std::clamp((y2 - y0) / denom, -0.5, 0.5) : 0.0;
                // Align to onset attack edge (start of frame + refined offset)
                const double onset_time = std::max(0.0, (static_cast<double>(t) + frac) * hop_sec);

                Onset o;
                o.time_sec    = onset_time;
                o.strength    = env[t];
                o.frame_index = t;
                res.onsets.push_back(o);
                last_onset = t;
                has_last = true;
            }

            return res;
        }

        inline OnsetResult detect_onsets(const Buffer& buf, int sr = 0, const OnsetConfig& cfg = {}) {
            return detect_onsets(buf.data(), buf.size(), sr, cfg);
        }

        inline OnsetResult detect_onsets(const StereoBuffer& buf, int sr = 0, const OnsetConfig& cfg = {}) {
            const Buffer mono = buf.to_mono();
            return detect_onsets(mono.data(), mono.size(), sr, cfg);
        }

        struct TempoConfig {
            double      min_bpm        = 60.0;
            double      max_bpm        = 200.0;
            double      prior_bpm      = 120.0; ///< Perceptual tempo prior center (BPM)
            double      prior_sigma    = 0.65;  ///< Perceptual prior width in octaves
            double      beat_tightness = 100.0; ///< DP beat-tracking tempo adherence
            OnsetConfig onset_cfg      = {};
        };

        struct TempoCandidate {
            double bpm   = 120.0;
            double score = 0.0;
        };

        struct TempoEstimate {
            double                      bpm        = 0.0;
            double                      confidence = 0.0; ///< [0..1]
            std::vector<TempoCandidate> candidates;       ///< Top tempo hypotheses
            std::vector<double>         beats_sec;        ///< Tracked beat timestamps (seconds)
            std::vector<Onset>          onsets;           ///< Detected onsets used for estimation
        };

        inline TempoEstimate detect_tempo(const float* data, size_t n, int sr = 0, const TempoConfig& cfg = {}) {
            if (sr <= 0) sr = global_config().sample_rate;
            TempoEstimate est;
            if (!data || n == 0) return est;

            const auto onset_res = detect_onsets(data, n, sr, cfg.onset_cfg);
            est.onsets = onset_res.onsets;
            const auto& env = onset_res.envelope;
            const size_t T = env.size();
            if (T < 16) return est;

            const double hop_sec = static_cast<double>(onset_res.hop_size) / static_cast<double>(sr);
            const double env_fps = 1.0 / hop_sec;

            // Zero-mean onset envelope for autocorrelation
            double mean = 0.0;
            for (float v : env) mean += static_cast<double>(v);
            mean /= static_cast<double>(T);

            const size_t fft_n = next_pow2(T * 2);
            std::vector<Complex> spec(fft_n, Complex{0.0, 0.0});
            for (size_t t = 0; t < T; ++t) spec[t].re = std::max(0.0, static_cast<double>(env[t]) - 0.5 * mean);
            fft_inplace(spec, false);
            for (size_t i = 0; i < fft_n; ++i) spec[i] = Complex{spec[i].mag_sq(), 0.0};
            fft_inplace(spec, true);

            const double r0 = std::max(spec[0].re, 1e-12);
            std::vector<double> acf(T, 0.0);
            for (size_t lag = 0; lag < T; ++lag) {
                // Mildly normalized autocorrelation
                acf[lag] = std::max(0.0, spec[lag].re / r0);
            }

            const double min_bpm = std::clamp(cfg.min_bpm, 30.0, 300.0);
            const double max_bpm = std::clamp(cfg.max_bpm, min_bpm + 1.0, 320.0);
            const size_t lag_min = std::max<size_t>(2, static_cast<size_t>(std::floor(60.0 * env_fps / max_bpm)));
            const size_t lag_max = std::min<size_t>(T / 2, static_cast<size_t>(std::ceil(60.0 * env_fps / min_bpm)));
            if (lag_max <= lag_min + 1) return est;

            auto sample_acf = [&](double lag_f) -> double {
                if (lag_f < 1.0 || lag_f >= static_cast<double>(T - 1)) return 0.0;
                const size_t i0 = static_cast<size_t>(lag_f);
                const double frac = lag_f - static_cast<double>(i0);
                return acf[i0] * (1.0 - frac) + acf[i0 + 1] * frac;
            };

            // Evaluate tempo strength curve across lags with harmonic comb reinforcement & log-normal prior
            std::vector<double> score(lag_max + 1, 0.0);
            const double inv_2sig2 = 1.0 / (2.0 * std::max(0.1, cfg.prior_sigma) * std::max(0.1, cfg.prior_sigma));

            for (size_t lag = lag_min; lag <= lag_max; ++lag) {
                const double bpm = 60.0 * env_fps / static_cast<double>(lag);
                const double oct = std::log2(bpm / std::max(30.0, cfg.prior_bpm));
                const double prior = std::exp(-oct * oct * inv_2sig2);

                // Comb reinforcement: fundamental + 2x period (bar/half-note) + 3x + 0.5x (subdivision)
                const double lf = static_cast<double>(lag);
                const double raw = sample_acf(lf)
                                 + 0.50 * sample_acf(2.0 * lf)
                                 + 0.25 * sample_acf(3.0 * lf)
                                 + 0.20 * sample_acf(0.5 * lf);
                score[lag] = raw * prior;
            }

            // Pick local peaks in tempo score
            std::vector<TempoCandidate> cands;
            for (size_t lag = lag_min + 1; lag < lag_max; ++lag) {
                if (score[lag] >= score[lag - 1] && score[lag] >= score[lag + 1] && score[lag] > 0.0) {
                    const double y0 = score[lag - 1], y1 = score[lag], y2 = score[lag + 1];
                    const double denom = 2.0 * (2.0 * y1 - y0 - y2);
                    const double frac = (std::fabs(denom) > 1e-12) ? std::clamp((y2 - y0) / denom, -0.5, 0.5) : 0.0;
                    const double ref_lag = static_cast<double>(lag) + frac;
                    TempoCandidate tc;
                    tc.bpm   = 60.0 * env_fps / ref_lag;
                    tc.score = y1;
                    cands.push_back(tc);
                }
            }
            if (cands.empty()) {
                size_t best_lag = lag_min;
                for (size_t lag = lag_min + 1; lag <= lag_max; ++lag) {
                    if (score[lag] > score[best_lag]) best_lag = lag;
                }
                cands.push_back({60.0 * env_fps / static_cast<double>(best_lag), score[best_lag]});
            }

            std::sort(cands.begin(), cands.end(), [](const auto& a, const auto& b) { return a.score > b.score; });
            if (cands.size() > 5) cands.resize(5);

            est.bpm = cands[0].bpm;
            // Confidence based on peak-to-mean score ratio & autocorrelation peak
            double score_sum = 0.0;
            for (size_t lag = lag_min; lag <= lag_max; ++lag) score_sum += score[lag];
            const double score_mean = score_sum / static_cast<double>(lag_max - lag_min + 1);
            const double ratio = (score_mean > 1e-9) ? (cands[0].score / score_mean) : 0.0;
            est.confidence = std::clamp((ratio - 1.0) / 4.0, 0.0, 1.0);
            est.candidates = std::move(cands);

            // Ellis (2007) Dynamic Programming beat tracker
            if (est.bpm > 0.0) {
                const double period = 60.0 * env_fps / est.bpm;
                if (period >= 2.0 && period < static_cast<double>(T)) {
                    // Smooth onset envelope slightly with a narrow Gaussian kernel for stable beat peaks
                    std::vector<double> local_score(T, 0.0);
                    const int k_rad = std::max(1, static_cast<int>(std::llround(period * 0.08)));
                    for (size_t t = 0; t < T; ++t) {
                        double acc = 0.0;
                        for (int d = -k_rad; d <= k_rad; ++d) {
                            const int idx = static_cast<int>(t) + d;
                            if (idx >= 0 && idx < static_cast<int>(T)) {
                                const double w = std::exp(-0.5 * std::pow(static_cast<double>(d) / std::max(1.0, 0.5 * k_rad), 2.0));
                                acc += w * static_cast<double>(env[static_cast<size_t>(idx)]);
                            }
                        }
                        local_score[t] = acc;
                    }

                    std::vector<double> cumscore(T, 0.0);
                    std::vector<int> backlink(T, -1);
                    const int d_min = std::max(1, static_cast<int>(std::floor(0.5 * period)));
                    const int d_max = std::max(d_min + 1, static_cast<int>(std::ceil(2.0 * period)));
                    const double alpha = cfg.beat_tightness * 0.01;

                    for (size_t t = 0; t < T; ++t) {
                        double best_prev_score = 0.0;
                        int best_prev = -1;
                        if (static_cast<int>(t) >= d_min) {
                            best_prev_score = -std::numeric_limits<double>::infinity();
                            const int p_start = std::max(0, static_cast<int>(t) - d_max);
                            const int p_end   = static_cast<int>(t) - d_min;
                            for (int p = p_start; p <= p_end; ++p) {
                                const double dt = static_cast<double>(static_cast<int>(t) - p);
                                const double err = std::log(dt / period);
                                const double sc = cumscore[static_cast<size_t>(p)] - alpha * err * err;
                                if (sc > best_prev_score) {
                                    best_prev_score = sc;
                                    best_prev = p;
                                }
                            }
                        }
                        cumscore[t] = local_score[t] + std::max(0.0, best_prev_score);
                        backlink[t] = best_prev;
                    }

                    // Start backtracking from best frame in the final beat period
                    const size_t tail_start = (T > static_cast<size_t>(std::ceil(period)))
                                            ? (T - static_cast<size_t>(std::ceil(period)))
                                            : 0;
                    int cur = static_cast<int>(tail_start);
                    for (size_t t = tail_start + 1; t < T; ++t) {
                        if (cumscore[t] > cumscore[static_cast<size_t>(cur)]) cur = static_cast<int>(t);
                    }

                    std::vector<double> beats;
                    while (cur >= 0) {
                        beats.push_back(static_cast<double>(cur) * hop_sec);
                        cur = backlink[static_cast<size_t>(cur)];
                    }
                    std::reverse(beats.begin(), beats.end());
                    est.beats_sec = std::move(beats);
                }
            }

            return est;
        }

        inline TempoEstimate detect_tempo(const Buffer& buf, int sr = 0, const TempoConfig& cfg = {}) {
            return detect_tempo(buf.data(), buf.size(), sr, cfg);
        }

        inline TempoEstimate detect_tempo(const StereoBuffer& buf, int sr = 0, const TempoConfig& cfg = {}) {
            const Buffer mono = buf.to_mono();
            return detect_tempo(mono.data(), mono.size(), sr, cfg);
        }

    } // namespace analyze
} // namespace wauvio
