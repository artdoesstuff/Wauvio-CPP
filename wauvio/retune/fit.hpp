#pragma once

// =============================================================================
//  Wauvio Retune — Audio-Guided Voice Fitting & Closed-Loop Acoustic Calibration
//  Namespace: wauvio::retune
//
//  1) analyze_voice_audio() / seed_from_audio():
//     Extracts pitch tessitura (pYIN), LPC vocal-tract formants (F1..F3, B1..B3),
//     spectral tilt, breathiness/HNR, and vibrato from a reference vocal recording,
//     then seeds a coherent Yune V3 VoiceProfile.
//
//  2) calibrate_voice():
//     Closed-loop acoustic calibration that probes the voice across all 5 Japanese
//     vowels, measures actual rendered loudness and spectral balance, and
//     dynamically trims vowel gains, out_scale, and upper-band Tune gains.
// =============================================================================

#include "traits.hpp"
#include "morph.hpp"
#include "../analyze/fft.hpp"
#include "../analyze/pitch.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <string>
#include <vector>

namespace wauvio {
    namespace retune {

        // ---------------------------------------------------------------------
        //  Audio-Guided Voice Analysis (LPC Formants + pYIN + Tilt + Vibrato)
        // ---------------------------------------------------------------------

        struct AudioVoiceAnalysis {
            bool   valid                 = false;
            int    sample_rate           = 44100;
            double duration_sec          = 0.0;
            double voiced_seconds        = 0.0;
            size_t voiced_frames         = 0;

            // Pitch tessitura
            double median_f0_hz          = 0.0;
            double p05_midi              = 55.0;
            double p50_midi              = 64.0;
            double p95_midi              = 74.0;

            // Global formant & tract estimates
            float  median_f1_hz          = 520.0f;
            float  median_f2_hz          = 1550.0f;
            float  median_f3_hz          = 2780.0f;
            float  median_b1_hz          = 110.0f;
            float  median_b2_hz          = 130.0f;
            float  median_b3_hz          = 190.0f;
            float  estimated_tract_scale = 0.96f;

            // Soft-clustered per-vowel estimates (a, i, u, e, o)
            std::array<float, 5> vowel_f1 = { 805.f, 310.f, 352.f, 530.f, 540.f };
            std::array<float, 5> vowel_f2 = { 1365.f, 2620.f, 1340.f, 2240.f, 925.f };
            std::array<float, 5> vowel_f3 = { 2820.f, 3300.f, 2610.f, 3000.f, 2660.f };
            std::array<float, 5> vowel_weight = { 0.f, 0.f, 0.f, 0.f, 0.f };

            // Spectral & source measurements
            float  presence_vs_body_db   = -10.0f; ///< 2–5.5 kHz vs 150–950 Hz (dB)
            float  air_vs_body_db        = -24.0f; ///< 6–11 kHz vs 150–950 Hz (dB)
            float  high_band_flatness    = 0.15f;  ///< High-freq Wiener entropy [0..1]
            float  mean_voicing_conf     = 0.85f;  ///< Mean pYIN confidence [0..1]
            float  estimated_brightness  = 0.55f;
            float  estimated_breathiness = 0.22f;

            // Vibrato measurements
            bool   vibrato_detected      = false;
            float  vibrato_rate_hz       = 5.5f;
            float  vibrato_depth_st      = 0.24f;

            VoiceTraits estimated_traits;
            std::vector<std::string> warnings;
        };

        namespace fit_detail {

            struct LpcPeak {
                float hz = 0.0f;
                float bw = 120.0f;
                float db = -120.0f;
            };

            inline double percentile_sorted(const std::vector<double>& s, double p) {
                if (s.empty()) return 0.0;
                const double idx = std::clamp(p, 0.0, 1.0) * static_cast<double>(s.size() - 1);
                const size_t lo = static_cast<size_t>(std::floor(idx));
                const size_t hi = std::min(s.size() - 1, lo + 1);
                const double f  = idx - static_cast<double>(lo);
                return s[lo] * (1.0 - f) + s[hi] * f;
            }

            inline float percentile_sorted_f(const std::vector<float>& s, float p) {
                if (s.empty()) return 0.0f;
                const float idx = std::clamp(p, 0.0f, 1.0f) * static_cast<float>(s.size() - 1);
                const size_t lo = static_cast<size_t>(std::floor(idx));
                const size_t hi = std::min(s.size() - 1, lo + 1);
                const float f   = idx - static_cast<float>(lo);
                return s[lo] * (1.0f - f) + s[hi] * f;
            }

            /// Simple 2nd-order Butterworth lowpass + linear decimation to target_sr for LPC formant analysis.
            inline std::vector<float> downsample_for_lpc(const float* data, size_t n, int sr, int target_sr) {
                if (!data || n == 0 || sr <= 0) return {};
                if (sr <= target_sr) return std::vector<float>(data, data + n);

                // 2-pass 2nd-order Butterworth lowpass at 0.44 * target_sr
                const double fc = 0.44 * static_cast<double>(target_sr);
                const double w0 = TWO_PI * fc / static_cast<double>(sr);
                const double cw = std::cos(w0), sw = std::sin(w0);
                const double alpha = sw / std::sqrt(2.0);
                const double a0 = 1.0 + alpha;
                const double b0 = ((1.0 - cw) * 0.5) / a0;
                const double b1 = (1.0 - cw) / a0;
                const double b2 = b0;
                const double a1 = (-2.0 * cw) / a0;
                const double a2 = (1.0 - alpha) / a0;

                std::vector<float> filt(n, 0.0f);
                double z1 = 0.0, z2 = 0.0;
                for (size_t i = 0; i < n; ++i) {
                    const double x = static_cast<double>(data[i]);
                    const double y = b0 * x + z1;
                    z1 = b1 * x - a1 * y + z2;
                    z2 = b2 * x - a2 * y;
                    filt[i] = static_cast<float>(y);
                }

                const double ratio = static_cast<double>(sr) / static_cast<double>(target_sr);
                const size_t out_n = static_cast<size_t>(static_cast<double>(n) / ratio);
                std::vector<float> out(out_n, 0.0f);
                for (size_t i = 0; i < out_n; ++i) {
                    const double pos = static_cast<double>(i) * ratio;
                    const size_t idx = static_cast<size_t>(pos);
                    const double frac = pos - static_cast<double>(idx);
                    const float s0 = filt[std::min(idx, n - 1)];
                    const float s1 = filt[std::min(idx + 1, n - 1)];
                    out[i] = static_cast<float>(s0 + (s1 - s0) * frac);
                }
                return out;
            }

            /// Levinson-Durbin LPC recursion (order p) on a windowed, pre-emphasized frame.
            inline bool solve_lpc(const std::vector<double>& frame, int order, std::vector<double>& a_out) {
                const size_t N = frame.size();
                if (N <= static_cast<size_t>(order + 1)) return false;

                std::vector<double> r(static_cast<size_t>(order + 1), 0.0);
                for (int lag = 0; lag <= order; ++lag) {
                    double acc = 0.0;
                    const size_t lim = N - static_cast<size_t>(lag);
                    for (size_t i = 0; i < lim; ++i) acc += frame[i] * frame[i + static_cast<size_t>(lag)];
                    r[static_cast<size_t>(lag)] = acc;
                }
                if (r[0] <= 1e-12) return false;
                // Gentle diagonal white-noise floor for numerical stability
                r[0] *= 1.0001;

                std::vector<double> a(static_cast<size_t>(order + 1), 0.0);
                std::vector<double> prev(static_cast<size_t>(order + 1), 0.0);
                a[0] = 1.0;
                double err = r[0];

                for (int m = 1; m <= order; ++m) {
                    double acc = r[static_cast<size_t>(m)];
                    for (int j = 1; j < m; ++j) acc += a[static_cast<size_t>(j)] * r[static_cast<size_t>(m - j)];
                    const double k = -acc / err;
                    if (!std::isfinite(k) || std::fabs(k) >= 0.9995) return false;
                    prev = a;
                    for (int j = 1; j < m; ++j) a[static_cast<size_t>(j)] = prev[static_cast<size_t>(j)] + k * prev[static_cast<size_t>(m - j)];
                    a[static_cast<size_t>(m)] = k;
                    err *= (1.0 - k * k);
                    if (err <= 1e-14) return false;
                }

                a_out = std::move(a);
                return true;
            }

            /// Extracts resonant formant peaks (Hz + -3 dB bandwidth) from LPC coefficients.
            inline std::vector<LpcPeak> extract_lpc_peaks(const std::vector<double>& a, int lpc_sr) {
                constexpr int kBins = 256;
                constexpr double kMinHz = 160.0;
                const double max_hz = std::min(4600.0, 0.46 * static_cast<double>(lpc_sr));
                const double df = (max_hz - kMinHz) / static_cast<double>(kBins - 1);

                std::array<double, kBins> db{};
                const int order = static_cast<int>(a.size()) - 1;
                for (int b = 0; b < kBins; ++b) {
                    const double f = kMinHz + static_cast<double>(b) * df;
                    const double w = TWO_PI * f / static_cast<double>(lpc_sr);
                    double re = 1.0, im = 0.0;
                    for (int k = 1; k <= order; ++k) {
                        const double ang = w * static_cast<double>(k);
                        re += a[static_cast<size_t>(k)] * std::cos(ang);
                        im -= a[static_cast<size_t>(k)] * std::sin(ang);
                    }
                    const double mag2 = std::max(1e-14, re * re + im * im);
                    db[static_cast<size_t>(b)] = -10.0 * std::log10(mag2);
                }

                std::vector<LpcPeak> peaks;
                for (int b = 1; b + 1 < kBins; ++b) {
                    const double y0 = db[static_cast<size_t>(b - 1)];
                    const double y1 = db[static_cast<size_t>(b)];
                    const double y2 = db[static_cast<size_t>(b + 1)];
                    if (y1 <= y0 || y1 < y2) continue;

                    // Parabolic refinement
                    const double denom = (y0 - 2.0 * y1 + y2);
                    double delta = 0.0;
                    if (std::fabs(denom) > 1e-12) delta = std::clamp(0.5 * (y0 - y2) / denom, -0.5, 0.5);
                    const double peak_hz = kMinHz + (static_cast<double>(b) + delta) * df;

                    // Measure -3 dB bandwidth around the peak
                    const double thresh = y1 - 3.0;
                    int lo = b;
                    while (lo > 0 && db[static_cast<size_t>(lo)] > thresh) --lo;
                    int hi = b;
                    while (hi + 1 < kBins && db[static_cast<size_t>(hi)] > thresh) ++hi;
                    const double bw = std::max(df, static_cast<double>(hi - lo) * df);

                    if (peak_hz >= 200.0 && peak_hz <= 4300.0 && bw < 750.0) {
                        if (!peaks.empty() && peak_hz - static_cast<double>(peaks.back().hz) < 170.0) {
                            if (static_cast<float>(y1) > peaks.back().db) {
                                peaks.back() = { static_cast<float>(peak_hz), static_cast<float>(bw), static_cast<float>(y1) };
                            }
                        } else {
                            peaks.push_back({ static_cast<float>(peak_hz), static_cast<float>(bw), static_cast<float>(y1) });
                        }
                    }
                }
                return peaks;
            }

            inline double band_rms_db(const std::vector<float>& mag, double bin_hz, double lo_hz, double hi_hz) {
                const size_t k0 = static_cast<size_t>(std::max(1.0, std::floor(lo_hz / bin_hz)));
                const size_t k1 = std::min(mag.size(), static_cast<size_t>(std::ceil(hi_hz / bin_hz)) + 1);
                if (k1 <= k0) return -120.0;
                double e = 0.0;
                for (size_t k = k0; k < k1; ++k) e += static_cast<double>(mag[k]) * static_cast<double>(mag[k]);
                return 10.0 * std::log10(std::max(1e-16, e / static_cast<double>(k1 - k0)));
            }

        } // namespace fit_detail

        /// Analyzes a solo vocal recording (singing or speech) to estimate pitch range,
        /// vocal-tract formants, spectral brightness, breathiness, vibrato, and VoiceTraits.
        inline AudioVoiceAnalysis analyze_voice_audio(const Buffer& mono, int sr = 0) {
            using namespace fit_detail;
            if (sr <= 0) sr = global_config().sample_rate;
            AudioVoiceAnalysis out;
            out.sample_rate = sr;
            if (mono.empty() || sr < 8000) {
                out.warnings.push_back("empty audio or unsupported sample rate");
                return out;
            }
            out.duration_sec = static_cast<double>(mono.size()) / static_cast<double>(sr);

            // 1. Pitch tracking (pYIN)
            analyze::PitchConfig pcfg;
            pcfg.min_hz = 65.0;
            pcfg.max_hz = 1250.0;
            pcfg.frame_size = (sr >= 32000) ? 2048u : 1024u;
            pcfg.hop_size   = (sr >= 32000) ? 256u  : 128u;
            pcfg.silence_db = -48.0;
            pcfg.use_pyin   = true;

            const analyze::PitchContour pc = analyze::track_pitch(mono, sr, pcfg);
            const double hop_sec = static_cast<double>(pc.hop_size) / static_cast<double>(sr);

            std::vector<double> voiced_midis;
            std::vector<double> voiced_f0s;
            double conf_sum = 0.0;
            for (const auto& f : pc.frames) {
                if (f.voiced && f.f0_hz > 55.0 && f.midi_note > 24.0 && f.confidence >= 0.35) {
                    voiced_midis.push_back(f.midi_note);
                    voiced_f0s.push_back(f.f0_hz);
                    conf_sum += f.confidence;
                }
            }

            out.voiced_frames  = voiced_midis.size();
            out.voiced_seconds = static_cast<double>(out.voiced_frames) * hop_sec;
            if (out.voiced_frames < 6) {
                out.warnings.push_back("too little voiced audio detected (< 6 voiced frames); falling back to neutral defaults");
                out.estimated_traits = VoiceTraits{};
                return out;
            }
            out.valid = true;
            out.mean_voicing_conf = static_cast<float>(conf_sum / static_cast<double>(out.voiced_frames));

            std::sort(voiced_midis.begin(), voiced_midis.end());
            std::sort(voiced_f0s.begin(), voiced_f0s.end());
            out.median_f0_hz = percentile_sorted(voiced_f0s, 0.50);
            out.p05_midi     = percentile_sorted(voiced_midis, 0.05);
            out.p50_midi     = percentile_sorted(voiced_midis, 0.50);
            out.p95_midi     = percentile_sorted(voiced_midis, 0.95);

            // 2. Vibrato detection on steady sustained voiced runs (>= 0.35 s)
            {
                const size_t min_run = static_cast<size_t>(std::ceil(0.35 / std::max(1e-4, hop_sec)));
                const size_t lag_min = static_cast<size_t>(std::max(2.0, std::floor((1.0 / 8.5) / hop_sec)));
                const size_t lag_max = static_cast<size_t>(std::ceil((1.0 / 3.5) / hop_sec));
                double rate_acc = 0.0, depth_acc = 0.0, weight_acc = 0.0;

                size_t i = 0;
                while (i < pc.frames.size()) {
                    if (!pc.frames[i].voiced) { ++i; continue; }
                    size_t j = i + 1;
                    double anchor = pc.frames[i].midi_note;
                    double sum_m  = anchor;
                    while (j < pc.frames.size() && pc.frames[j].voiced) {
                        const double cur_m = pc.frames[j].midi_note;
                        if (std::fabs(cur_m - pc.frames[j - 1].midi_note) > 0.45) break;
                        if (std::fabs(cur_m - anchor) > 0.75) break;
                        sum_m += cur_m;
                        anchor = sum_m / static_cast<double>(j - i + 1);
                        ++j;
                    }
                    const size_t len = j - i;
                    if (len >= min_run && len > lag_max + 4) {
                        // Trim first/last 18% (avoid scoops/falls) and linearly detrend
                        const size_t a = i + len / 6;
                        const size_t b = j - len / 6;
                        const size_t M = (b > a) ? (b - a) : 0;
                        const size_t max_search_lag = std::min(lag_max, M / 2);
                        if (M > lag_max + 2 && max_search_lag > lag_min + 2) {
                            double sx = 0.0, sy = 0.0, sxx = 0.0, sxy = 0.0;
                            for (size_t k = 0; k < M; ++k) {
                                const double x = static_cast<double>(k);
                                const double y = pc.frames[a + k].midi_note;
                                sx += x; sy += y; sxx += x * x; sxy += x * y;
                            }
                            const double denom = static_cast<double>(M) * sxx - sx * sx;
                            const double slope = (std::fabs(denom) > 1e-12) ? ((static_cast<double>(M) * sxy - sx * sy) / denom) : 0.0;
                            const double inter = (sy - slope * sx) / static_cast<double>(M);

                            std::vector<double> det(M, 0.0);
                            double var = 0.0;
                            for (size_t k = 0; k < M; ++k) {
                                det[k] = pc.frames[a + k].midi_note - (inter + slope * static_cast<double>(k));
                                var += det[k] * det[k];
                            }
                            const double rms_st = std::sqrt(var / static_cast<double>(M));
                            if (var > 1e-6 && rms_st >= 0.035 && rms_st <= 0.65) {
                                std::vector<double> ac(max_search_lag + 1, 0.0);
                                for (size_t lag = lag_min; lag <= max_search_lag; ++lag) {
                                    double c = 0.0, e0 = 0.0, e1 = 0.0;
                                    for (size_t k = 0; k + lag < M; ++k) {
                                        c  += det[k] * det[k + lag];
                                        e0 += det[k] * det[k];
                                        e1 += det[k + lag] * det[k + lag];
                                    }
                                    ac[lag] = (e0 * e1 > 1e-12) ? (c / std::sqrt(e0 * e1)) : 0.0;
                                }
                                double best_r = 0.0;
                                size_t best_lag = 0;
                                // Require a true interior local maximum so monotonically decaying glides are rejected
                                for (size_t lag = lag_min + 1; lag < max_search_lag; ++lag) {
                                    if (ac[lag] >= ac[lag - 1] && ac[lag] >= ac[lag + 1] && ac[lag] > best_r) {
                                        best_r = ac[lag];
                                        best_lag = lag;
                                    }
                                }
                                if (best_r >= 0.48 && best_lag > 0) {
                                    const double rate = 1.0 / (static_cast<double>(best_lag) * hop_sec);
                                    const double peak_st = rms_st * 1.41421356;
                                    const double w = static_cast<double>(M) * best_r;
                                    rate_acc  += rate * w;
                                    depth_acc += peak_st * w;
                                    weight_acc += w;
                                }
                            }
                        }
                    }
                    i = j;
                }
                if (weight_acc > 0.0) {
                    out.vibrato_detected = true;
                    out.vibrato_rate_hz  = safe_clamp(static_cast<float>(rate_acc / weight_acc), 4.0f, 7.8f, 5.5f);
                    out.vibrato_depth_st = safe_clamp(static_cast<float>(depth_acc / weight_acc), 0.05f, 0.90f, 0.26f);
                }
            }

            // 3. Spectral brightness & breathiness from voiced STFT frames
            {
                const size_t fft_n = (sr >= 32000) ? 2048u : 1024u;
                const double bin_hz = static_cast<double>(sr) / static_cast<double>(fft_n);
                double pres_acc = 0.0, air_acc = 0.0, flat_acc = 0.0;
                size_t spec_cnt = 0;
                const size_t stride = std::max<size_t>(1, pc.frames.size() / 160);

                for (size_t fi = 0; fi < pc.frames.size(); fi += stride) {
                    const auto& f = pc.frames[fi];
                    if (!f.voiced || f.confidence < 0.45) continue;
                    const size_t center = static_cast<size_t>(std::max(0.0, f.time_sec * static_cast<double>(sr)));
                    if (center < fft_n / 2 || center + fft_n / 2 > mono.size()) continue;
                    const auto mag = analyze::magnitude_spectrum(mono.data() + (center - fft_n / 2), fft_n, fft_n);
                    const double body_db = band_rms_db(mag, bin_hz, 150.0, 950.0);
                    const double pres_db = band_rms_db(mag, bin_hz, 1900.0, std::min(5500.0, 0.45 * sr));
                    const double air_db  = band_rms_db(mag, bin_hz, 5500.0, std::min(11000.0, 0.48 * sr));

                    // High-band spectral flatness (3..8 kHz) measures aspiration noise vs crisp harmonics
                    const size_t k0 = static_cast<size_t>(std::max(1.0, std::floor(3000.0 / bin_hz)));
                    const size_t k1 = std::min(mag.size(), static_cast<size_t>(std::ceil(std::min(8000.0, 0.46 * sr) / bin_hz)));
                    double log_sum = 0.0, lin_sum = 0.0;
                    size_t cnt = 0;
                    for (size_t k = k0; k < k1; ++k) {
                        const double p2 = std::max(1e-14, static_cast<double>(mag[k]) * static_cast<double>(mag[k]));
                        log_sum += std::log(p2);
                        lin_sum += p2;
                        ++cnt;
                    }
                    const double flat = (cnt > 2 && lin_sum > 1e-14)
                        ? std::exp(log_sum / static_cast<double>(cnt)) / (lin_sum / static_cast<double>(cnt))
                        : 0.15;

                    pres_acc += (pres_db - body_db);
                    air_acc  += (air_db - body_db);
                    flat_acc += flat;
                    ++spec_cnt;
                }

                if (spec_cnt > 0) {
                    out.presence_vs_body_db = static_cast<float>(pres_acc / static_cast<double>(spec_cnt));
                    out.air_vs_body_db      = static_cast<float>(air_acc  / static_cast<double>(spec_cnt));
                    out.high_band_flatness  = clamp01(static_cast<float>(flat_acc / static_cast<double>(spec_cnt)));
                }
            }

            // 4. Downsampled LPC Formant Extraction (F1, F2, F3 & B1, B2, B3)
            const int lpc_sr = std::min(sr, 10000);
            const std::vector<float> ds = downsample_for_lpc(mono.data(), mono.size(), sr, lpc_sr);
            const size_t lpc_win = static_cast<size_t>(std::max(128.0, std::round(0.030 * static_cast<double>(lpc_sr))));
            const auto hamming = analyze::make_window(lpc_win, analyze::WindowType::Hamming);

            struct ObsFormant { float f1, f2, f3, b1, b2, b3, w; };
            std::vector<ObsFormant> obs;
            std::vector<float> f1s, f2s, f3s, b1s, b2s, b3s;
            const size_t lpc_stride = std::max<size_t>(1, pc.frames.size() / 220);

            std::vector<double> frame_buf(lpc_win, 0.0);
            for (size_t fi = 0; fi < pc.frames.size(); fi += lpc_stride) {
                const auto& f = pc.frames[fi];
                if (!f.voiced || f.confidence < 0.45) continue;
                const size_t center = static_cast<size_t>(std::max(0.0, f.time_sec * static_cast<double>(lpc_sr)));
                if (center < lpc_win / 2 + 1 || center + lpc_win / 2 >= ds.size()) continue;
                const size_t start = center - lpc_win / 2;

                // Pre-emphasis (0.97) + Hamming window
                for (size_t k = 0; k < lpc_win; ++k) {
                    const double x = static_cast<double>(ds[start + k]) - 0.97 * static_cast<double>(ds[start + k - 1]);
                    frame_buf[k] = x * static_cast<double>(hamming[k]);
                }

                std::vector<double> a;
                if (!solve_lpc(frame_buf, 12, a)) continue;
                const auto peaks = extract_lpc_peaks(a, lpc_sr);
                if (peaks.size() < 3) continue;

                // Select physically plausible F1..F3 triplet
                const LpcPeak* p1 = nullptr;
                const LpcPeak* p2 = nullptr;
                const LpcPeak* p3 = nullptr;
                for (const auto& pk : peaks) {
                    if (!p1 && pk.hz >= 210.0f && pk.hz <= 1150.0f && pk.hz >= static_cast<float>(f.f0_hz * 0.85)) {
                        p1 = &pk;
                    } else if (p1 && !p2 && pk.hz >= std::max(650.0f, p1->hz + 200.0f) && pk.hz <= 3100.0f) {
                        p2 = &pk;
                    } else if (p2 && !p3 && pk.hz >= std::max(1850.0f, p2->hz + 280.0f) && pk.hz <= 4200.0f) {
                        p3 = &pk;
                        break;
                    }
                }
                if (p1 && p2 && p3) {
                    const float w = static_cast<float>(f.confidence * std::clamp(f.rms * 6.0, 0.2, 1.5));
                    obs.push_back({ p1->hz, p2->hz, p3->hz, p1->bw, p2->bw, p3->bw, w });
                    f1s.push_back(p1->hz); f2s.push_back(p2->hz); f3s.push_back(p3->hz);
                    b1s.push_back(p1->bw); b2s.push_back(p2->bw); b3s.push_back(p3->bw);
                }
            }

            // Estimate vocal-tract scale from LPC medians blended with a gentle F0 prior
            const float f0_prior_scale = safe_clamp(0.78f + 0.0115f * static_cast<float>(out.p50_midi - 46.0), 0.78f, 1.18f, 0.96f);
            if (f1s.size() >= 4) {
                std::sort(f1s.begin(), f1s.end());
                std::sort(f2s.begin(), f2s.end());
                std::sort(f3s.begin(), f3s.end());
                std::sort(b1s.begin(), b1s.end());
                std::sort(b2s.begin(), b2s.end());
                std::sort(b3s.begin(), b3s.end());

                out.median_f1_hz = percentile_sorted_f(f1s, 0.50f);
                out.median_f2_hz = percentile_sorted_f(f2s, 0.50f);
                out.median_f3_hz = percentile_sorted_f(f3s, 0.50f);
                out.median_b1_hz = safe_clamp(percentile_sorted_f(b1s, 0.50f), 60.0f, 220.0f, 105.0f);
                out.median_b2_hz = safe_clamp(percentile_sorted_f(b2s, 0.50f), 70.0f, 280.0f, 125.0f);
                out.median_b3_hz = safe_clamp(percentile_sorted_f(b3s, 0.50f), 95.0f, 360.0f, 185.0f);

                // F3 is the most vowel-invariant vocal-tract length cue (average ~2860 Hz at tract_scale ~0.94)
                const float f3_scale = safe_clamp((out.median_f3_hz / 2880.0f) * 0.94f, 0.76f, 1.24f, f0_prior_scale);
                const float f2_scale = safe_clamp((out.median_f2_hz / 1700.0f) * 0.94f, 0.76f, 1.24f, f0_prior_scale);
                const float obs_conf = clamp01(static_cast<float>(f1s.size()) / 24.0f);
                out.estimated_tract_scale = lerpf(f0_prior_scale, 0.65f * f3_scale + 0.35f * f2_scale, 0.45f + 0.45f * obs_conf);
            } else {
                out.estimated_tract_scale = f0_prior_scale;
                out.warnings.push_back("few clear LPC formant frames; vocal-tract scale estimated mostly from pitch");
            }

            // 5. Soft Gaussian responsibility clustering onto the 5 Japanese vowels
            const auto& base_v = detail::neutral_japanese_vowels();
            const float rel_s = out.estimated_tract_scale / 0.935f;
            std::array<double, 5> prior_f1{}, prior_f2{}, prior_f3{};
            for (int v = 0; v < 5; ++v) {
                prior_f1[v] = base_v[v].f1 * rel_s;
                prior_f2[v] = base_v[v].f2 * rel_s;
                prior_f3[v] = base_v[v].f3 * rel_s;
            }

            // Regularized prior strength so missing vowels in a short clip stay realistic
            constexpr double kPriorW = 6.0;
            std::array<double, 5> sum_w{}, sum_lf1{}, sum_lf2{}, sum_lf3{};
            for (int v = 0; v < 5; ++v) {
                sum_w[v]   = kPriorW;
                sum_lf1[v] = kPriorW * std::log(prior_f1[v]);
                sum_lf2[v] = kPriorW * std::log(prior_f2[v]);
                sum_lf3[v] = kPriorW * std::log(prior_f3[v]);
            }

            for (const auto& o : obs) {
                const double lf1 = std::log(static_cast<double>(o.f1));
                const double lf2 = std::log(static_cast<double>(o.f2));
                const double lf3 = std::log(static_cast<double>(o.f3));
                std::array<double, 5> resp{};
                double rsum = 0.0;
                for (int v = 0; v < 5; ++v) {
                    const double d1 = (lf1 - std::log(prior_f1[v])) / 0.24;
                    const double d2 = (lf2 - std::log(prior_f2[v])) / 0.24;
                    resp[v] = std::exp(-0.5 * (d1 * d1 + d2 * d2));
                    rsum += resp[v];
                }
                if (rsum > 1e-6) {
                    for (int v = 0; v < 5; ++v) {
                        const double w = static_cast<double>(o.w) * (resp[v] / rsum);
                        sum_w[v]   += w;
                        sum_lf1[v] += w * lf1;
                        sum_lf2[v] += w * lf2;
                        sum_lf3[v] += w * lf3;
                        out.vowel_weight[v] += static_cast<float>(w);
                    }
                }
            }
            for (int v = 0; v < 5; ++v) {
                out.vowel_f1[v] = static_cast<float>(std::exp(sum_lf1[v] / sum_w[v]));
                out.vowel_f2[v] = static_cast<float>(std::exp(sum_lf2[v] / sum_w[v]));
                out.vowel_f3[v] = static_cast<float>(std::exp(sum_lf3[v] / sum_w[v]));
            }

            // 6. Map measurements -> high-level VoiceTraits (calibrated to vocal STFT tilt & HNR curves)
            out.estimated_brightness = clamp01((out.presence_vs_body_db + 33.0f) / 14.5f);
            const float air_excess = out.air_vs_body_db - out.presence_vs_body_db;
            const float br_flat = clamp01((out.high_band_flatness - 0.01f) / 0.38f);
            const float br_air  = clamp01((air_excess + 25.0f) / 17.0f);
            const float br_conf = clamp01((1.0f - out.mean_voicing_conf) / 0.16f);
            out.estimated_breathiness = clamp01(0.08f + 0.46f * br_flat + 0.32f * br_air + 0.14f * br_conf);

            VoiceTraits& t = out.estimated_traits;
            t.pitch_register = clamp11((static_cast<float>(out.p50_midi) - 62.5f) / 11.5f);
            t.tract_length   = clamp11((1.00f - rel_s + 0.068f * t.pitch_register) / 0.165f);
            t.age            = clamp01(0.45f + 0.25f * t.tract_length - 0.15f * t.pitch_register);
            t.brightness     = out.estimated_brightness;
            t.breathiness    = out.estimated_breathiness;
            t.weight         = clamp01(0.55f - 0.35f * t.breathiness + 0.20f * t.tract_length - 0.15f * t.pitch_register);
            t.resonance      = clamp01((155.0f - out.median_b2_hz) / 80.0f);
            t.clarity        = clamp01(0.45f + 0.35f * t.brightness - 0.15f * t.breathiness);
            t.vibrato        = out.vibrato_detected ? clamp01((out.vibrato_depth_st - 0.05f) / 0.48f) : 0.35f;
            t.expressiveness = 0.62f;
            t.synthetic      = clamp01(0.35f - 0.25f * t.breathiness + 0.15f * t.brightness);
            t = sanitize_traits(t);

            return out;
        }

        inline AudioVoiceAnalysis analyze_voice_audio(const StereoBuffer& stereo, int sr = 0) {
            return analyze_voice_audio(stereo.to_mono(), sr);
        }

        // ---------------------------------------------------------------------
        //  Closed-Loop Acoustic Calibration (5-Vowel Render Probe + Dynamic Trim)
        // ---------------------------------------------------------------------

        struct CalibrationOptions {
            int   sample_rate        = 22050; ///< Fast probe sample rate (22050 is ~2x faster than 44100)
            int   max_iterations     = 2;     ///< Closed-loop refinement passes
            float target_peak_db     = -9.0f; ///< Desired raw peak headroom (dBFS) on vel=0.78 vowel probe
            bool  balance_vowels     = true;  ///< Equalize per-vowel RMS loudness via vowel[v].gain
            bool  balance_level      = true;  ///< Trim VoiceModel::Tune::out_scale toward target_peak_db
            bool  balance_spectrum   = true;  ///< Gently trim f23_gain & upper_gain to prevent mud/harshness
            float damping            = 0.72f; ///< Per-iteration correction damping (0.3..1.0)
        };

        struct CalibrationReport {
            int   iterations_run          = 0;
            int   probe_midi              = 64;
            std::array<float, 5> vowel_db_before = { 0.f, 0.f, 0.f, 0.f, 0.f };
            std::array<float, 5> vowel_db_after  = { 0.f, 0.f, 0.f, 0.f, 0.f };
            float vowel_spread_db_before  = 0.0f; ///< max - min vowel dB before calibration
            float vowel_spread_db_after   = 0.0f; ///< max - min vowel dB after calibration
            float peak_db_before          = -120.0f;
            float peak_db_after           = -120.0f;
            float presence_vs_body_before = 0.0f;
            float presence_vs_body_after  = 0.0f;
            float out_scale_before        = 0.5f;
            float out_scale_after         = 0.5f;
        };

        namespace cal_detail {
            struct ProbeMetrics {
                std::array<float, 5> vowel_rms = { 0.f, 0.f, 0.f, 0.f, 0.f };
                std::array<float, 5> vowel_db  = { -120.f, -120.f, -120.f, -120.f, -120.f };
                float spread_db                = 0.0f;
                float peak_linear              = 0.0f;
                float peak_db                  = -120.0f;
                float presence_vs_body_db      = -25.0f;
            };

            inline ProbeMetrics run_vowel_probe(const vocal::v3::VoiceProfile& p, int probe_midi, int sr) {
                using namespace vocal::v3;
                static const char* kVowelKana[5] = { "あ", "い", "う", "え", "お" };
                ProbeMetrics m;
                float min_db = 1e9f, max_db = -1e9f;
                double pres_acc = 0.0;
                int pres_cnt = 0;

                const size_t fft_n = 1024;
                const double bin_hz = static_cast<double>(sr) / static_cast<double>(fft_n);

                for (int v = 0; v < 5; ++v) {
                    Singer s(p);
                    s.natural(0.0f);
                    s.auto_expression(false);
                    s.style().vibrato_depth = 0.0f;
                    s.style().scoop = 0.0f;
                    s.style().exit_fall = 0.0f;
                    s.note_sec(probe_midi, 0.24, kVowelKana[v], 0.78f);
                    const Buffer buf = s.render(sr);

                    for (float x : buf) m.peak_linear = std::max(m.peak_linear, std::fabs(x));

                    const size_t i0 = std::min(buf.size(), static_cast<size_t>(0.06 * sr));
                    const size_t i1 = std::min(buf.size(), static_cast<size_t>(0.20 * sr));
                    double sq = 0.0;
                    if (i1 > i0) {
                        for (size_t i = i0; i < i1; ++i) sq += static_cast<double>(buf[i]) * static_cast<double>(buf[i]);
                        m.vowel_rms[v] = static_cast<float>(std::sqrt(sq / static_cast<double>(i1 - i0)));
                    }
                    m.vowel_db[v] = 20.0f * std::log10(std::max(1e-6f, m.vowel_rms[v]));
                    min_db = std::min(min_db, m.vowel_db[v]);
                    max_db = std::max(max_db, m.vowel_db[v]);

                    if (i1 >= i0 + fft_n) {
                        const size_t mid = i0 + (i1 - i0 - fft_n) / 2;
                        const auto mag = analyze::magnitude_spectrum(buf.data() + mid, fft_n, fft_n);
                        const double body_db = fit_detail::band_rms_db(mag, bin_hz, 160.0, 900.0);
                        const double pres_db = fit_detail::band_rms_db(mag, bin_hz, 1900.0, std::min(5000.0, 0.45 * sr));
                        pres_acc += (pres_db - body_db);
                        ++pres_cnt;
                    }
                }
                m.spread_db = (max_db > min_db) ? (max_db - min_db) : 0.0f;
                m.peak_db   = 20.0f * std::log10(std::max(1e-6f, m.peak_linear));
                if (pres_cnt > 0) m.presence_vs_body_db = static_cast<float>(pres_acc / static_cast<double>(pres_cnt));
                return m;
            }
        } // namespace cal_detail

        /// Closed-loop acoustic calibration of any VoiceProfile: renders all 5 vowels,
        /// measures true rendered loudness and spectral balance, and dynamically trims
        /// per-vowel gains, out_scale, and upper-band Tune gains.
        inline CalibrationReport calibrate_voice(vocal::v3::VoiceProfile& p, const CalibrationOptions& opt = {}) {
            using namespace cal_detail;
            sanitize_profile(p);

            CalibrationReport rep;
            const int sr = std::clamp(opt.sample_rate, 16000, 48000);
            const int mid = std::clamp((p.model.range_low + p.model.range_high) / 2,
                                       p.model.range_low + 3, p.model.range_high - 3);
            rep.probe_midi = mid;
            rep.out_scale_before = p.model.tune.out_scale;

            const float damp = safe_clamp(opt.damping, 0.2f, 1.0f, 0.72f);
            const int iters = std::clamp(opt.max_iterations, 1, 5);

            ProbeMetrics cur = run_vowel_probe(p, mid, sr);
            rep.vowel_db_before         = cur.vowel_db;
            rep.vowel_spread_db_before  = cur.spread_db;
            rep.peak_db_before          = cur.peak_db;
            rep.presence_vs_body_before = cur.presence_vs_body_db;

            // Desired presence-vs-body tilt empirically matched to Yune V3's formant/glottal curve
            const float target_pres_db = -31.5f + 10.5f * clamp01(p.style.brightness) + 1.5f * (clamp01(p.style.resonance) - 0.5f);

            for (int it = 0; it < iters; ++it) {
                ++rep.iterations_run;

                // 1. Equalize per-vowel loudness via vowel[v].gain
                if (opt.balance_vowels) {
                    double mean_db = 0.0;
                    for (int v = 0; v < 5; ++v) mean_db += static_cast<double>(cur.vowel_db[v]);
                    mean_db /= 5.0;
                    for (int v = 0; v < 5; ++v) {
                        const double err_db = std::clamp(mean_db - static_cast<double>(cur.vowel_db[v]), -6.0, 6.0);
                        const float mult = static_cast<float>(std::pow(10.0, (err_db * static_cast<double>(damp)) / 20.0));
                        p.model.vowel[v].gain = safe_clamp(p.model.vowel[v].gain * mult, 0.65f, 1.48f, 1.0f);
                    }
                }

                // 2. Gentle spectral tilt trim (keep presence in musical range)
                if (opt.balance_spectrum) {
                    const float err_pres = std::clamp(target_pres_db - cur.presence_vs_body_db, -6.0f, 6.0f);
                    if (std::fabs(err_pres) > 1.2f) {
                        const float factor = std::pow(10.0f, (err_pres * 0.35f * damp) / 20.0f);
                        p.model.tune.f23_gain   = safe_clamp(p.model.tune.f23_gain   * factor, 12.0f, 40.0f, 24.0f);
                        p.model.tune.upper_gain = safe_clamp(p.model.tune.upper_gain * std::pow(factor, 0.8f), 1.4f, 6.0f, 3.4f);
                    }
                }

                // 3. Headroom level trim via out_scale
                if (opt.balance_level && cur.peak_linear > 1e-5f) {
                    const float err_pk = std::clamp(opt.target_peak_db - cur.peak_db, -9.0f, 9.0f);
                    const float mult = std::pow(10.0f, (err_pk * damp) / 20.0f);
                    p.model.tune.out_scale = safe_clamp(p.model.tune.out_scale * mult, 0.32f, 1.15f, 0.65f);
                }

                sanitize_profile(p);
                cur = run_vowel_probe(p, mid, sr);
            }

            rep.vowel_db_after         = cur.vowel_db;
            rep.vowel_spread_db_after  = cur.spread_db;
            rep.peak_db_after          = cur.peak_db;
            rep.presence_vs_body_after = cur.presence_vs_body_db;
            rep.out_scale_after        = p.model.tune.out_scale;
            return rep;
        }

        // ---------------------------------------------------------------------
        //  Audio -> VoiceProfile Seeder
        // ---------------------------------------------------------------------

        struct FitOptions {
            std::string        id                 = "fitted_voice";
            std::string        display            = "Fitted Voice";
            std::string        notes;
            bool               use_anchor_profile = false;
            vocal::v3::VoiceProfile anchor_profile;
            float              anchor_strength    = 0.35f; ///< Blend toward anchor_profile if provided (0..1)
            float              vowel_fit_strength = 0.65f; ///< 0 = pure tract-scaled vowels .. 1 = full observed vowel fit
            bool               run_calibration    = true;  ///< Run closed-loop calibrate_voice() after fitting
            CalibrationOptions calibration;
            PersonaPackOptions personas;
        };

        /// Seeds a full Yune V3 VoiceProfile directly from a reference singing/speech recording.
        inline vocal::v3::VoiceProfile seed_from_audio(const Buffer& mono, int sr = 0,
                                                       const FitOptions& opt = {},
                                                       AudioVoiceAnalysis* out_analysis = nullptr,
                                                       CalibrationReport* out_cal = nullptr) {
            using namespace vocal::v3;
            const AudioVoiceAnalysis an = analyze_voice_audio(mono, sr);
            if (out_analysis) *out_analysis = an;

            std::string notes = opt.notes;
            if (notes.empty()) {
                notes = "Fitted from audio with wauvio::retune (median F0 " +
                        std::to_string(static_cast<int>(std::lround(an.median_f0_hz))) + " Hz)";
            }

            VoiceProfile p = build_voice_from_traits(an.estimated_traits, opt.id, opt.display, notes, opt.personas);

            if (an.valid) {
                // Refine comfortable pitch range directly from observed p05..p95 tessitura
                const int obs_lo = std::clamp(static_cast<int>(std::floor(an.p05_midi)) - 5, 32, 74);
                const int obs_hi = std::clamp(static_cast<int>(std::ceil(an.p95_midi))  + 7, obs_lo + 20, 94);
                p.model.range_low  = obs_lo;
                p.model.range_high = obs_hi;
                p.model.hard_low   = std::max(24, obs_lo - 9);
                p.model.hard_high  = std::min(104, obs_hi + 8);

                // Blend observed per-vowel LPC formants onto the tract-scaled template.
                // At high singing F0 (>300 Hz), wide harmonic spacing biases LPC F1 upward on close
                // vowels (/i/, /u/), so bound deviations around the tract-scaled prior and weight F1 carefully.
                const float vf = clamp01(opt.vowel_fit_strength);
                const float hi_f0_att = clamp01(1.0f - static_cast<float>((an.median_f0_hz - 260.0) / 360.0));
                for (int v = 0; v < 5; ++v) {
                    const float obs_conf = clamp01(an.vowel_weight[v] / 10.0f) * vf;
                    const bool close_vowel = (v == 1 || v == 2); // /i/, /u/
                    const float f1_conf = obs_conf * (close_vowel ? (0.20f + 0.65f * hi_f0_att) : (0.55f + 0.35f * hi_f0_att));

                    const float p_f1 = p.model.vowel[v].f1;
                    const float p_f2 = p.model.vowel[v].f2;
                    const float p_f3 = p.model.vowel[v].f3;
                    const float clamped_f1 = safe_clamp(an.vowel_f1[v], p_f1 * 0.82f, p_f1 * 1.22f, p_f1);
                    const float clamped_f2 = safe_clamp(an.vowel_f2[v], p_f2 * 0.82f, p_f2 * 1.22f, p_f2);
                    const float clamped_f3 = safe_clamp(an.vowel_f3[v], p_f3 * 0.85f, p_f3 * 1.18f, p_f3);

                    p.model.vowel[v].f1 = log_lerpf(p_f1, clamped_f1, f1_conf);
                    p.model.vowel[v].f2 = log_lerpf(p_f2, clamped_f2, obs_conf * 0.80f);
                    p.model.vowel[v].f3 = log_lerpf(p_f3, clamped_f3, obs_conf * 0.70f);
                }

                if (an.vibrato_detected) {
                    p.model.vib_rate_hz   = an.vibrato_rate_hz;
                    p.model.vib_depth_st  = an.vibrato_depth_st;
                    p.style.vibrato_rate  = an.vibrato_rate_hz;
                    p.style.vibrato_depth = an.vibrato_depth_st * 0.92f;
                }
            }

            if (opt.use_anchor_profile && opt.anchor_strength > 0.0f) {
                MorphOptions mo;
                mo.id = opt.id;
                mo.display = opt.display;
                mo.notes = notes;
                mo.rebalance_gains = true;
                mo.persona_options = opt.personas;
                p = blend_voices(p, opt.anchor_profile, clamp01(opt.anchor_strength), mo);
            }

            sanitize_profile(p);
            derive_personas(p, opt.personas);

            if (opt.run_calibration) {
                const CalibrationReport cr = calibrate_voice(p, opt.calibration);
                if (out_cal) *out_cal = cr;
            }
            return p;
        }

        inline vocal::v3::VoiceProfile seed_from_audio(const StereoBuffer& stereo, int sr = 0,
                                                       const FitOptions& opt = {},
                                                       AudioVoiceAnalysis* out_analysis = nullptr,
                                                       CalibrationReport* out_cal = nullptr) {
            return seed_from_audio(stereo.to_mono(), sr, opt, out_analysis, out_cal);
        }

    } // namespace retune
} // namespace wauvio
