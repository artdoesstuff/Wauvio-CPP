#pragma once

#include "../core/common.hpp"
#include "../core/theory.hpp"
#include "fft.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <limits>
#include <vector>

namespace wauvio {
    namespace analyze {

        // =====================================================================
        //  YIN / pYIN Pitch & Energy Tracker
        // =====================================================================

        struct EnergyFrame {
            double time_sec  = 0.0;
            double rms       = 0.0;
            double peak      = 0.0;
            double energy_db = -120.0;
            double zcr       = 0.0;   ///< Zero-crossing rate in [0, 1]
        };

        inline std::vector<EnergyFrame> track_energy(const float* data, size_t n, int sr = 0,
                                                     size_t frame_size = 1024, size_t hop_size = 256) {
            if (sr <= 0) sr = global_config().sample_rate;
            if (frame_size < 16) frame_size = 16;
            if (hop_size == 0) hop_size = frame_size / 4;
            std::vector<EnergyFrame> out;
            if (!data || n == 0) return out;

            const size_t num_frames = (n <= frame_size) ? 1 : (1 + (n - frame_size) / hop_size);
            out.reserve(num_frames);

            for (size_t f = 0; f < num_frames; ++f) {
                const size_t start = f * hop_size;
                double sum_sq = 0.0;
                double pk = 0.0;
                size_t zc = 0;
                float prev = (start < n) ? data[start] : 0.0f;
                for (size_t i = 0; i < frame_size; ++i) {
                    const float s = (start + i < n) ? data[start + i] : 0.0f;
                    const double ds = static_cast<double>(s);
                    sum_sq += ds * ds;
                    const double a = std::fabs(ds);
                    if (a > pk) pk = a;
                    if (i > 0 && ((prev >= 0.0f && s < 0.0f) || (prev < 0.0f && s >= 0.0f))) ++zc;
                    prev = s;
                }
                const double rms = std::sqrt(sum_sq / static_cast<double>(frame_size));
                EnergyFrame ef;
                ef.time_sec  = (static_cast<double>(start) + 0.5 * static_cast<double>(frame_size)) / static_cast<double>(sr);
                ef.rms       = rms;
                ef.peak      = pk;
                ef.energy_db = (rms > 1e-6) ? (20.0 * std::log10(rms)) : -120.0;
                ef.zcr       = static_cast<double>(zc) / static_cast<double>(frame_size - 1);
                out.push_back(ef);
            }
            return out;
        }

        inline std::vector<EnergyFrame> track_energy(const Buffer& buf, int sr = 0,
                                                     size_t frame_size = 1024, size_t hop_size = 256) {
            return track_energy(buf.data(), buf.size(), sr, frame_size, hop_size);
        }

        inline std::vector<EnergyFrame> track_energy(const StereoBuffer& buf, int sr = 0,
                                                     size_t frame_size = 1024, size_t hop_size = 256) {
            const Buffer mono = buf.to_mono();
            return track_energy(mono.data(), mono.size(), sr, frame_size, hop_size);
        }

        struct PitchConfig {
            double min_hz                    = 60.0;   ///< Lowest detectable F0 (~B1)
            double max_hz                    = 1200.0; ///< Highest detectable F0 (~D6)
            size_t frame_size                = 2048;   ///< Analysis window (samples); lag search uses frame_size/2
            size_t hop_size                  = 256;    ///< Step between frames (samples)
            double yin_threshold             = 0.15;   ///< YIN CMNDF threshold (used by classic YIN)
            double silence_db                = -55.0;  ///< Frames below this RMS dBFS are treated as unvoiced
            bool   use_pyin                  = true;   ///< True = pYIN (Beta prior + Viterbi HMM), false = classic YIN
            double voicing_bias              = 0.0;    ///< Positive biases toward voiced, negative toward unvoiced
            double pitch_transition_semitones = 1.5;   ///< Smoothness scale for pYIN Viterbi pitch transitions
            double unvoiced_switch_prob      = 0.08;   ///< HMM voiced<->unvoiced transition probability
        };

        struct PitchFrame {
            double time_sec     = 0.0;
            double f0_hz        = 0.0;     ///< 0.0 when unvoiced
            double midi_note    = -1.0;    ///< Continuous fractional MIDI note (-1 when unvoiced)
            double cents_offset = 0.0;     ///< Deviation in cents [-50, +50] from nearest MIDI note
            double confidence   = 0.0;     ///< 1 - CMNDF at chosen lag, in [0, 1]
            double voiced_prob  = 0.0;     ///< Estimated probability that the frame is voiced
            double rms          = 0.0;
            double energy_db    = -120.0;
            double zcr          = 0.0;
            bool   voiced       = false;
        };

        struct NoteEvent {
            double start_sec       = 0.0;
            double duration_sec    = 0.0;
            double midi_note       = 60.0;  ///< Median fractional MIDI pitch
            int    nearest_midi    = 60;
            double mean_f0_hz      = 0.0;
            double peak_db         = -120.0;
            double mean_confidence = 0.0;
        };

        struct PitchContour {
            int                     sample_rate = 44100;
            size_t                  hop_size    = 256;
            std::vector<PitchFrame> frames;

            double voiced_ratio() const noexcept {
                if (frames.empty()) return 0.0;
                size_t v = 0;
                for (const auto& f : frames) if (f.voiced) ++v;
                return static_cast<double>(v) / static_cast<double>(frames.size());
            }

            double median_f0_hz() const {
                std::vector<double> vals;
                vals.reserve(frames.size());
                for (const auto& f : frames) if (f.voiced && f.f0_hz > 0.0) vals.push_back(f.f0_hz);
                if (vals.empty()) return 0.0;
                std::nth_element(vals.begin(), vals.begin() + vals.size() / 2, vals.end());
                return vals[vals.size() / 2];
            }

            /// Segment continuous pitch frames into discrete note events (useful for melody/vocal transcription).
            std::vector<NoteEvent> segment_notes(double min_note_sec = 0.06,
                                                 double pitch_change_semi = 0.75,
                                                 double onset_db_jump = 8.0) const {
                std::vector<NoteEvent> notes;
                if (frames.empty()) return notes;
                const double hop_sec = static_cast<double>(hop_size) / static_cast<double>(std::max(1, sample_rate));

                size_t i = 0;
                while (i < frames.size()) {
                    if (!frames[i].voiced) { ++i; continue; }
                    size_t j = i + 1;
                    double ref_midi = frames[i].midi_note;
                    double prev_db  = frames[i].energy_db;
                    double running_sum = ref_midi;
                    size_t count = 1;

                    while (j < frames.size() && frames[j].voiced) {
                        const double cur_midi = frames[j].midi_note;
                        const double mean_m   = running_sum / static_cast<double>(count);
                        const bool pitch_jump = std::fabs(cur_midi - mean_m) >= pitch_change_semi;
                        const bool energy_reattack = (count >= 3) && ((frames[j].energy_db - prev_db) >= onset_db_jump);
                        if (pitch_jump || energy_reattack) break;
                        running_sum += cur_midi;
                        ++count;
                        prev_db = frames[j].energy_db;
                        ++j;
                    }

                    const double start = frames[i].time_sec - 0.5 * hop_sec;
                    const double dur   = static_cast<double>(j - i) * hop_sec;
                    if (dur >= min_note_sec) {
                        std::vector<double> midis;
                        midis.reserve(j - i);
                        double f0_sum = 0.0, conf_sum = 0.0, peak_db = -120.0;
                        for (size_t k = i; k < j; ++k) {
                            midis.push_back(frames[k].midi_note);
                            f0_sum   += frames[k].f0_hz;
                            conf_sum += frames[k].confidence;
                            if (frames[k].energy_db > peak_db) peak_db = frames[k].energy_db;
                        }
                        std::nth_element(midis.begin(), midis.begin() + midis.size() / 2, midis.end());
                        NoteEvent ev;
                        ev.start_sec       = std::max(0.0, start);
                        ev.duration_sec    = dur;
                        ev.midi_note       = midis[midis.size() / 2];
                        ev.nearest_midi    = static_cast<int>(std::llround(ev.midi_note));
                        ev.mean_f0_hz      = f0_sum / static_cast<double>(j - i);
                        ev.peak_db         = peak_db;
                        ev.mean_confidence = conf_sum / static_cast<double>(j - i);
                        notes.push_back(ev);
                    }
                    i = j;
                }
                return notes;
            }
        };

        namespace pitch_detail {

            struct YinCandidate {
                double tau        = 0.0;
                double f0_hz      = 0.0;
                double midi_note  = -1.0;
                double cmndf      = 1.0;
                double prob       = 0.0;
            };

            inline double parabolic_refine(const std::vector<double>& y, size_t idx) noexcept {
                if (idx == 0 || idx + 1 >= y.size()) return static_cast<double>(idx);
                const double y0 = y[idx - 1];
                const double y1 = y[idx];
                const double y2 = y[idx + 1];
                const double denom = 2.0 * (2.0 * y1 - y0 - y2);
                if (std::fabs(denom) < 1e-12) return static_cast<double>(idx);
                const double delta = std::clamp((y2 - y0) / denom, -0.5, 0.5);
                return static_cast<double>(idx) + delta;
            }

            /// Compute exact YIN Cumulative Mean Normalized Difference Function using FFT cross-correlation.
            inline void compute_cmndf(const float* frame, size_t frame_size, size_t W,
                                      std::vector<double>& cmndf,
                                      std::vector<Complex>& fft_a,
                                      std::vector<Complex>& fft_b,
                                      std::vector<double>& prefix_sq) {
                const size_t fft_n = fft_a.size();
                prefix_sq[0] = 0.0;
                for (size_t i = 0; i < frame_size; ++i) {
                    const double s = static_cast<double>(frame[i]);
                    prefix_sq[i + 1] = prefix_sq[i] + s * s;
                    fft_a[i] = (i < W) ? Complex{s, 0.0} : Complex{0.0, 0.0};
                    fft_b[i] = Complex{s, 0.0};
                }
                for (size_t i = frame_size; i < fft_n; ++i) {
                    fft_a[i] = Complex{0.0, 0.0};
                    fft_b[i] = Complex{0.0, 0.0};
                }

                fft_inplace(fft_a, false);
                fft_inplace(fft_b, false);
                for (size_t i = 0; i < fft_n; ++i) {
                    fft_a[i] = fft_a[i].conj() * fft_b[i];
                }
                fft_inplace(fft_a, true);

                const double e0 = prefix_sq[W];
                cmndf[0] = 1.0;
                double running_sum = 0.0;
                const size_t max_lag = std::min(W, frame_size - W);
                for (size_t tau = 1; tau <= max_lag; ++tau) {
                    const double e_tau = prefix_sq[tau + W] - prefix_sq[tau];
                    const double d = std::max(0.0, e0 + e_tau - 2.0 * fft_a[tau].re);
                    running_sum += d;
                    cmndf[tau] = (running_sum > 1e-12) ? (d * static_cast<double>(tau) / running_sum) : 1.0;
                }
            }

            /// Precompute normalized Beta(2, 18) prior weights across 100 thresholds s in (0, 1].
            inline const std::array<double, 100>& pyin_beta_prior() noexcept {
                static const std::array<double, 100> prior = [] {
                    std::array<double, 100> w{};
                    double sum = 0.0;
                    for (size_t i = 0; i < 100; ++i) {
                        const double s = (static_cast<double>(i) + 0.5) / 100.0;
                        // Beta(alpha=2, beta=18) unnormalized pdf: s^(1) * (1-s)^(17)
                        const double pdf = s * std::pow(1.0 - s, 17.0);
                        w[i] = pdf;
                        sum += pdf;
                    }
                    for (double& v : w) v /= sum;
                    return w;
                }();
                return prior;
            }

            inline void fill_pitch_fields(PitchFrame& pf, double f0_hz, double cmndf_val, double voiced_prob, bool voiced) noexcept {
                pf.voiced      = voiced;
                pf.voiced_prob = std::clamp(voiced_prob, 0.0, 1.0);
                if (voiced && f0_hz > 0.0) {
                    pf.f0_hz        = f0_hz;
                    pf.midi_note    = theory::freq_to_midi(f0_hz);
                    pf.cents_offset = (pf.midi_note - std::round(pf.midi_note)) * 100.0;
                    pf.confidence   = std::clamp(1.0 - cmndf_val, 0.0, 1.0);
                } else {
                    pf.f0_hz        = 0.0;
                    pf.midi_note    = -1.0;
                    pf.cents_offset = 0.0;
                    pf.confidence   = 0.0;
                }
            }

        } // namespace pitch_detail

        /// Classic YIN pitch & energy tracker (de Cheveigne & Kawahara 2002) with FFT-accelerated difference function.
        inline PitchContour track_pitch_yin(const float* data, size_t n, int sr = 0, const PitchConfig& cfg = {}) {
            if (sr <= 0) sr = global_config().sample_rate;
            const size_t frame_size = std::max<size_t>(256, cfg.frame_size);
            const size_t W          = frame_size / 2;
            const size_t hop_size   = std::max<size_t>(1, cfg.hop_size);

            PitchContour out;
            out.sample_rate = sr;
            out.hop_size    = hop_size;
            if (!data || n == 0) return out;

            const size_t max_lag = std::min(W, frame_size - W);
            const size_t tau_min = std::clamp<size_t>(
                static_cast<size_t>(std::floor(static_cast<double>(sr) / std::max(cfg.max_hz, 20.0))),
                2, max_lag - 1);
            const size_t tau_max = std::clamp<size_t>(
                static_cast<size_t>(std::ceil(static_cast<double>(sr) / std::max(cfg.min_hz, 20.0))),
                tau_min + 1, max_lag);

            const size_t num_frames = (n <= frame_size) ? 1 : (1 + (n - frame_size) / hop_size);
            out.frames.reserve(num_frames);

            const size_t fft_n = next_pow2(frame_size + W);
            std::vector<float>   frame_buf(frame_size, 0.0f);
            std::vector<double>  cmndf(max_lag + 1, 1.0);
            std::vector<Complex> fft_a(fft_n);
            std::vector<Complex> fft_b(fft_n);
            std::vector<double>  prefix_sq(frame_size + 1, 0.0);

            for (size_t f = 0; f < num_frames; ++f) {
                const size_t start = f * hop_size;
                double sum_sq = 0.0;
                size_t zc = 0;
                float prev = 0.0f;
                for (size_t i = 0; i < frame_size; ++i) {
                    const float s = (start + i < n) ? data[start + i] : 0.0f;
                    frame_buf[i] = s;
                    sum_sq += static_cast<double>(s) * static_cast<double>(s);
                    if (i > 0 && ((prev >= 0.0f && s < 0.0f) || (prev < 0.0f && s >= 0.0f))) ++zc;
                    prev = s;
                }

                PitchFrame pf;
                pf.time_sec  = (static_cast<double>(start) + 0.5 * static_cast<double>(frame_size)) / static_cast<double>(sr);
                pf.rms       = std::sqrt(sum_sq / static_cast<double>(frame_size));
                pf.energy_db = (pf.rms > 1e-6) ? (20.0 * std::log10(pf.rms)) : -120.0;
                pf.zcr       = static_cast<double>(zc) / static_cast<double>(frame_size - 1);

                if (pf.energy_db < cfg.silence_db) {
                    pitch_detail::fill_pitch_fields(pf, 0.0, 1.0, 0.0, false);
                    out.frames.push_back(pf);
                    continue;
                }

                pitch_detail::compute_cmndf(frame_buf.data(), frame_size, W, cmndf, fft_a, fft_b, prefix_sq);

                // First dip below yin_threshold
                size_t best_tau = 0;
                for (size_t tau = tau_min; tau <= tau_max; ++tau) {
                    if (cmndf[tau] < cfg.yin_threshold) {
                        while (tau + 1 <= tau_max && cmndf[tau + 1] < cmndf[tau]) ++tau;
                        best_tau = tau;
                        break;
                    }
                }

                if (best_tau > 0) {
                    const double refined = pitch_detail::parabolic_refine(cmndf, best_tau);
                    const double f0 = static_cast<double>(sr) / std::max(refined, 1.0);
                    const bool in_range = (f0 >= cfg.min_hz && f0 <= cfg.max_hz);
                    const double vp = std::clamp(1.0 - cmndf[best_tau], 0.0, 1.0);
                    pitch_detail::fill_pitch_fields(pf, f0, cmndf[best_tau], vp, in_range);
                } else {
                    // Check global minimum for diagnostic voicing probability, mark unvoiced
                    size_t gmin = tau_min;
                    for (size_t tau = tau_min + 1; tau <= tau_max; ++tau) {
                        if (cmndf[tau] < cmndf[gmin]) gmin = tau;
                    }
                    const double vp = std::clamp(1.0 - cmndf[gmin], 0.0, 0.49);
                    pitch_detail::fill_pitch_fields(pf, 0.0, cmndf[gmin], vp, false);
                }
                out.frames.push_back(pf);
            }
            return out;
        }

        /// Probabilistic YIN (pYIN — Mauch & Dixon 2014): multi-threshold Beta prior over YIN dips
        /// followed by Viterbi HMM decoding to eliminate octave errors and spurious glitches.
        inline PitchContour track_pitch_pyin(const float* data, size_t n, int sr = 0, const PitchConfig& cfg = {}) {
            if (sr <= 0) sr = global_config().sample_rate;
            const size_t frame_size = std::max<size_t>(256, cfg.frame_size);
            const size_t W          = frame_size / 2;
            const size_t hop_size   = std::max<size_t>(1, cfg.hop_size);

            PitchContour out;
            out.sample_rate = sr;
            out.hop_size    = hop_size;
            if (!data || n == 0) return out;

            const size_t max_lag = std::min(W, frame_size - W);
            const size_t tau_min = std::clamp<size_t>(
                static_cast<size_t>(std::floor(static_cast<double>(sr) / std::max(cfg.max_hz, 20.0))),
                2, max_lag - 1);
            const size_t tau_max = std::clamp<size_t>(
                static_cast<size_t>(std::ceil(static_cast<double>(sr) / std::max(cfg.min_hz, 20.0))),
                tau_min + 1, max_lag);

            const size_t num_frames = (n <= frame_size) ? 1 : (1 + (n - frame_size) / hop_size);
            out.frames.resize(num_frames);

            const size_t fft_n = next_pow2(frame_size + W);
            std::vector<float>   frame_buf(frame_size, 0.0f);
            std::vector<double>  cmndf(max_lag + 1, 1.0);
            std::vector<Complex> fft_a(fft_n);
            std::vector<Complex> fft_b(fft_n);
            std::vector<double>  prefix_sq(frame_size + 1, 0.0);

            const auto& beta_w = pitch_detail::pyin_beta_prior();

            struct FrameLattice {
                std::vector<pitch_detail::YinCandidate> cands; // up to 8 strongest pitch dips
                double unvoiced_prob = 1.0;
            };
            std::vector<FrameLattice> lattice(num_frames);

            // Pass 1: Extract multi-threshold YIN candidates & Beta-prior observation probabilities
            for (size_t f = 0; f < num_frames; ++f) {
                const size_t start = f * hop_size;
                double sum_sq = 0.0;
                size_t zc = 0;
                float prev = 0.0f;
                for (size_t i = 0; i < frame_size; ++i) {
                    const float s = (start + i < n) ? data[start + i] : 0.0f;
                    frame_buf[i] = s;
                    sum_sq += static_cast<double>(s) * static_cast<double>(s);
                    if (i > 0 && ((prev >= 0.0f && s < 0.0f) || (prev < 0.0f && s >= 0.0f))) ++zc;
                    prev = s;
                }

                PitchFrame& pf = out.frames[f];
                pf.time_sec  = (static_cast<double>(start) + 0.5 * static_cast<double>(frame_size)) / static_cast<double>(sr);
                pf.rms       = std::sqrt(sum_sq / static_cast<double>(frame_size));
                pf.energy_db = (pf.rms > 1e-6) ? (20.0 * std::log10(pf.rms)) : -120.0;
                pf.zcr       = static_cast<double>(zc) / static_cast<double>(frame_size - 1);

                if (pf.energy_db < cfg.silence_db) {
                    lattice[f].unvoiced_prob = 0.999;
                    continue;
                }

                pitch_detail::compute_cmndf(frame_buf.data(), frame_size, W, cmndf, fft_a, fft_b, prefix_sq);

                // Collect all local minima in [tau_min, tau_max]
                std::vector<pitch_detail::YinCandidate> dips;
                size_t global_min_idx = tau_min;
                for (size_t tau = tau_min; tau <= tau_max; ++tau) {
                    if (cmndf[tau] < cmndf[global_min_idx]) global_min_idx = tau;
                    if (tau > tau_min && tau < tau_max &&
                        cmndf[tau] <= cmndf[tau - 1] && cmndf[tau] < cmndf[tau + 1]) {
                        const double refined = pitch_detail::parabolic_refine(cmndf, tau);
                        const double f0 = static_cast<double>(sr) / std::max(refined, 1.0);
                        if (f0 >= cfg.min_hz && f0 <= cfg.max_hz) {
                            pitch_detail::YinCandidate c;
                            c.tau       = refined;
                            c.f0_hz     = f0;
                            c.midi_note = theory::freq_to_midi(f0);
                            c.cmndf     = cmndf[tau];
                            dips.push_back(c);
                        }
                    }
                }
                if (dips.empty()) {
                    const double refined = pitch_detail::parabolic_refine(cmndf, global_min_idx);
                    const double f0 = static_cast<double>(sr) / std::max(refined, 1.0);
                    if (f0 >= cfg.min_hz && f0 <= cfg.max_hz) {
                        pitch_detail::YinCandidate c;
                        c.tau       = refined;
                        c.f0_hz     = f0;
                        c.midi_note = theory::freq_to_midi(f0);
                        c.cmndf     = cmndf[global_min_idx];
                        dips.push_back(c);
                    }
                }

                // Distribute Beta prior across dips by threshold s_k = (k + 0.5) / 100
                // Note: dips are ordered by increasing tau (decreasing frequency), just like YIN's first-dip rule.
                double voiced_mass = 0.0;
                double unvoiced_mass = 0.0;
                const double fall_weight = 0.01; // small weight for global min when above threshold

                size_t best_dip_global = 0;
                for (size_t i = 1; i < dips.size(); ++i) {
                    if (dips[i].cmndf < dips[best_dip_global].cmndf) best_dip_global = i;
                }

                for (size_t k = 0; k < 100; ++k) {
                    const double s = (static_cast<double>(k) + 0.5) / 100.0;
                    const double w = beta_w[k];
                    bool hit = false;
                    for (size_t i = 0; i < dips.size(); ++i) {
                        if (dips[i].cmndf < s) {
                            dips[i].prob += w;
                            voiced_mass  += w;
                            hit = true;
                            break;
                        }
                    }
                    if (!hit && !dips.empty()) {
                        dips[best_dip_global].prob += w * fall_weight;
                        voiced_mass += w * fall_weight;
                        unvoiced_mass += w * (1.0 - fall_weight);
                    } else if (!hit) {
                        unvoiced_mass += w;
                    }
                }

                // Apply optional voicing bias in logit space
                double vp = std::clamp(voiced_mass, 1e-4, 1.0 - 1e-4);
                if (std::fabs(cfg.voicing_bias) > 1e-9) {
                    const double logit = std::log(vp / (1.0 - vp)) + cfg.voicing_bias;
                    vp = 1.0 / (1.0 + std::exp(-logit));
                }
                const double scale_v = (voiced_mass > 1e-9) ? (vp / voiced_mass) : 0.0;

                // Keep top 8 candidates by probability
                std::sort(dips.begin(), dips.end(), [](const auto& a, const auto& b) { return a.prob > b.prob; });
                if (dips.size() > 8) dips.resize(8);
                for (auto& c : dips) c.prob = std::max(1e-6, c.prob * scale_v);

                lattice[f].cands         = std::move(dips);
                lattice[f].unvoiced_prob = std::clamp(1.0 - vp, 1e-4, 0.999);
            }

            // Pass 2: Viterbi HMM decoding across candidate lattice
            // State index 0 .. K_t-1 = pitch candidate i; index K_t = UNVOICED
            const double p_switch   = std::clamp(cfg.unvoiced_switch_prob, 1e-4, 0.45);
            const double log_stay_u = std::log(1.0 - p_switch);
            const double log_sw_uv  = std::log(p_switch);
            const double log_stay_v = std::log(1.0 - p_switch);
            const double trans_scale = std::max(0.25, cfg.pitch_transition_semitones);
            const double max_jump_cost = -12.0; // cap cost so genuine musical leaps remain reachable

            std::vector<std::vector<int>> backptr(num_frames);
            std::vector<double> prev_dp, cur_dp;

            // Initialize frame 0
            {
                const size_t K0 = lattice[0].cands.size();
                prev_dp.resize(K0 + 1);
                backptr[0].assign(K0 + 1, -1);
                for (size_t i = 0; i < K0; ++i) {
                    prev_dp[i] = std::log(std::max(1e-6, lattice[0].cands[i].prob));
                }
                prev_dp[K0] = std::log(std::max(1e-6, lattice[0].unvoiced_prob));
            }

            for (size_t f = 1; f < num_frames; ++f) {
                const auto& prev_c = lattice[f - 1].cands;
                const auto& cur_c  = lattice[f].cands;
                const size_t Kp = prev_c.size();
                const size_t Kc = cur_c.size();

                cur_dp.assign(Kc + 1, -std::numeric_limits<double>::infinity());
                backptr[f].assign(Kc + 1, static_cast<int>(Kp));

                // Transitions into each voiced candidate i
                for (size_t i = 0; i < Kc; ++i) {
                    const double obs = std::log(std::max(1e-6, cur_c[i].prob));
                    double best_score = prev_dp[Kp] + log_sw_uv; // from unvoiced
                    int best_prev = static_cast<int>(Kp);

                    for (size_t p = 0; p < Kp; ++p) {
                        const double d_semi = std::fabs(cur_c[i].midi_note - prev_c[p].midi_note);
                        const double pitch_pen = std::max(max_jump_cost, -d_semi / trans_scale);
                        const double sc = prev_dp[p] + log_stay_v + pitch_pen;
                        if (sc > best_score) {
                            best_score = sc;
                            best_prev  = static_cast<int>(p);
                        }
                    }
                    cur_dp[i] = best_score + obs;
                    backptr[f][i] = best_prev;
                }

                // Transitions into UNVOICED state (index Kc)
                {
                    const double obs_u = std::log(std::max(1e-6, lattice[f].unvoiced_prob));
                    double best_score = prev_dp[Kp] + log_stay_u;
                    int best_prev = static_cast<int>(Kp);
                    for (size_t p = 0; p < Kp; ++p) {
                        const double sc = prev_dp[p] + log_sw_uv;
                        if (sc > best_score) {
                            best_score = sc;
                            best_prev  = static_cast<int>(p);
                        }
                    }
                    cur_dp[Kc] = best_score + obs_u;
                    backptr[f][Kc] = best_prev;
                }

                // Normalize dp scores to prevent numerical underflow over long tracks
                const double max_v = *std::max_element(cur_dp.begin(), cur_dp.end());
                if (std::isfinite(max_v)) {
                    for (double& v : cur_dp) v -= max_v;
                }
                prev_dp.swap(cur_dp);
            }

            // Backtrack optimal state sequence
            int best_state = static_cast<int>(
                std::distance(prev_dp.begin(), std::max_element(prev_dp.begin(), prev_dp.end())));
            std::vector<int> path(num_frames, 0);
            for (size_t f = num_frames; f-- > 0;) {
                path[f] = best_state;
                best_state = backptr[f][static_cast<size_t>(best_state)];
                if (best_state < 0) best_state = 0;
            }

            for (size_t f = 0; f < num_frames; ++f) {
                const size_t K = lattice[f].cands.size();
                const size_t st = static_cast<size_t>(path[f]);
                const double vp = 1.0 - lattice[f].unvoiced_prob;
                if (st < K) {
                    const auto& c = lattice[f].cands[st];
                    pitch_detail::fill_pitch_fields(out.frames[f], c.f0_hz, c.cmndf, vp, true);
                } else {
                    pitch_detail::fill_pitch_fields(out.frames[f], 0.0, 1.0, vp, false);
                }
            }
            return out;
        }

        /// Unified pitch & energy tracker (uses pYIN when `cfg.use_pyin == true`, else classic YIN).
        inline PitchContour track_pitch(const float* data, size_t n, int sr = 0, const PitchConfig& cfg = {}) {
            return cfg.use_pyin ? track_pitch_pyin(data, n, sr, cfg)
                                : track_pitch_yin(data, n, sr, cfg);
        }

        inline PitchContour track_pitch(const Buffer& buf, int sr = 0, const PitchConfig& cfg = {}) {
            return track_pitch(buf.data(), buf.size(), sr, cfg);
        }

        inline PitchContour track_pitch(const StereoBuffer& buf, int sr = 0, const PitchConfig& cfg = {}) {
            const Buffer mono = buf.to_mono();
            return track_pitch(mono.data(), mono.size(), sr, cfg);
        }

    } // namespace analyze
} // namespace wauvio
