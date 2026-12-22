#pragma once

#include "../core/fx_common.hpp"
#include "../core/fx_effect.hpp"
#include "dynamics.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <string>
#include <vector>

namespace wauvio {
    namespace fx {

        // =====================================================================
        //  SidechainDuck — Tempo-Synced Rhythmic Pump + External-Key Ducker
        // =====================================================================

        class SidechainDuck : public Effect {
        public:
            enum class Mode {
                TempoSync,   ///< Beat-synced ducking envelope (no external key required)
                ExternalKey  ///< Triggered by an external sidechain key signal
            };

            Mode   mode             = Mode::TempoSync;
            double bpm              = 120.0; ///< Host tempo (BPM) for TempoSync mode
            double division_beats   = 1.0;   ///< Trigger interval in beats (1.0 = quarter note, 0.5 = 8th)
            double phase_beats      = 0.0;   ///< Phase offset in beats [0..division_beats)
            double depth_db         = 14.0;  ///< Maximum attenuation in dB for TempoSync mode (positive value, e.g. 14 dB)
            double attack_ms        = 4.0;   ///< Duck down time (ms)
            double hold_ms          = 15.0;  ///< Hold at full ducking depth (ms)
            double release_ms       = 180.0; ///< Recovery time back to 0 dB (ms)
            double curve            = 1.5;   ///< Release curve shape (1.0 = linear, >1 = concave/snappy, <1 = convex/smooth)
            double mix              = 1.0;   ///< Wet/dry blend [0..1]

            // ExternalKey mode parameters
            double threshold_db     = -24.0;
            double ratio            = 8.0;
            double knee_db          = 4.0;
            double max_reduction_db = 24.0;
            double key_hpf_hz       = 0.0;   ///< Optional HPF on external key (0 = off)

            std::string name() const override { return "SidechainDuck"; }

            void reset() override {
                sample_pos_ = 0;
                env_ = 0.0;
                key_hpf_l_.reset();
                key_hpf_r_.reset();
            }

            using Effect::process;

            /// Real-time / whole-buffer streaming processing (TempoSync mode).
            void process(float* L, float* R, size_t n) override {
                if (!L || !R || n == 0) return;
                const double sr = static_cast<double>(std::max(1, sr_));
                const double wet = std::clamp(mix, 0.0, 1.0);
                if (wet <= 1e-6 || depth_db <= 1e-6) {
                    sample_pos_ += n;
                    return;
                }

                const double cycle_sec = std::max(0.02, beats_to_seconds(std::max(10.0, bpm), std::max(0.0625, division_beats)));
                const double phase_sec = std::fmod(std::max(0.0, beats_to_seconds(std::max(10.0, bpm), phase_beats)), cycle_sec);
                const double atk_sec   = std::clamp(attack_ms * 0.001, 0.0002, cycle_sec * 0.5);
                const double hold_sec  = std::clamp(hold_ms * 0.001, 0.0, std::max(0.0, cycle_sec - atk_sec));
                const double rel_sec   = std::clamp(release_ms * 0.001, 0.005, std::max(0.005, cycle_sec - atk_sec - hold_sec));
                const double min_gain  = db_to_lin(-std::fabs(depth_db));
                const double shp       = std::clamp(curve, 0.25, 4.0);

                for (size_t i = 0; i < n; ++i) {
                    const double t_sec = static_cast<double>(sample_pos_++) / sr;
                    double cyc = std::fmod(t_sec + phase_sec, cycle_sec);
                    if (cyc < 0.0) cyc += cycle_sec;

                    double duck_amt = 0.0; // 1.0 = full duck, 0.0 = no duck
                    if (cyc < atk_sec) {
                        const double u = cyc / atk_sec;
                        duck_amt = u;
                    } else if (cyc < atk_sec + hold_sec) {
                        duck_amt = 1.0;
                    } else if (cyc < atk_sec + hold_sec + rel_sec) {
                        const double u = (cyc - atk_sec - hold_sec) / rel_sec;
                        duck_amt = 1.0 - std::pow(u, shp);
                    } else {
                        duck_amt = 0.0;
                    }

                    const double target_g = 1.0 - duck_amt * (1.0 - min_gain);
                    const double g = 1.0 - wet + wet * target_g;
                    L[i] *= static_cast<float>(g);
                    R[i] *= static_cast<float>(g);
                }
            }

            /// Stream-friendly external-key ducking on raw stereo blocks.
            void process_with_key(float* L, float* R, const float* keyL, const float* keyR, size_t n) {
                if (!L || !R || !keyL || n == 0) return;
                const float* kR = keyR ? keyR : keyL;
                const double sr = static_cast<double>(std::max(1, sr_));
                const double wet = std::clamp(mix, 0.0, 1.0);
                const bool use_hpf = (key_hpf_hz > 15.0);
                if (use_hpf && std::fabs(key_hpf_hz - last_hpf_hz_) > 0.5) {
                    const auto c = design_biquad(FilterType::HighPass, sr, key_hpf_hz, 0.7071);
                    key_hpf_l_.set(c);
                    key_hpf_r_.set(c);
                    last_hpf_hz_ = key_hpf_hz;
                }

                const double ca = time_coef(std::max(0.1, attack_ms), sr);
                const double cr = time_coef(std::max(1.0, release_ms), sr);
                const double rat = std::max(1.0, ratio);
                const double knee = std::max(0.0, knee_db);
                const double max_red = std::fabs(max_reduction_db);

                for (size_t i = 0; i < n; ++i) {
                    float kl = keyL[i];
                    float kr = kR[i];
                    if (use_hpf) {
                        kl = key_hpf_l_.tick(kl);
                        kr = key_hpf_r_.tick(kr);
                    }
                    const double det = std::max(std::fabs(static_cast<double>(kl)), std::fabs(static_cast<double>(kr)));
                    const double coef = (det > env_) ? ca : cr;
                    env_ = det + coef * (env_ - det);

                    const double env_db = lin_to_db(env_);
                    double gr_db = 0.0;
                    if (knee > 0.0 && env_db > threshold_db - 0.5 * knee && env_db < threshold_db + 0.5 * knee) {
                        const double x = env_db - threshold_db + 0.5 * knee;
                        gr_db = (1.0 - 1.0 / rat) * (x * x) / (2.0 * knee);
                    } else if (env_db > threshold_db) {
                        gr_db = (1.0 - 1.0 / rat) * (env_db - threshold_db);
                    }
                    gr_db = std::clamp(gr_db, 0.0, max_red);
                    const double target_g = db_to_lin(-gr_db);
                    const double g = 1.0 - wet + wet * target_g;
                    L[i] *= static_cast<float>(g);
                    R[i] *= static_cast<float>(g);
                }
            }

            void process_with_key(StereoBuffer& target, const StereoBuffer& key, int sr = 0) {
                ensure_prepared(sr);
                reset();
                const size_t n = target.size();
                if (n == 0) return;
                if (key.size() >= n) {
                    process_with_key(target.L.data(), target.R.data(), key.L.data(), key.R.data(), n);
                } else {
                    Buffer kl(n, 0.0f), kr(n, 0.0f);
                    for (size_t i = 0; i < key.size(); ++i) { kl[i] = key.L[i]; kr[i] = key.R[i]; }
                    process_with_key(target.L.data(), target.R.data(), kl.data(), kr.data(), n);
                }
                if (!bypass) target.sub_flags = static_cast<uint8_t>(target.sub_flags | SUB_FX);
            }

        protected:
            void on_prepare() override { last_hpf_hz_ = -1.0; }

        private:
            uint64_t sample_pos_ = 0;
            double   env_        = 0.0;
            double   last_hpf_hz_ = -1.0;
            Biquad   key_hpf_l_, key_hpf_r_;
        };

        // =====================================================================
        //  TempoSyncMod — Beat-Synced Tremolo, AutoPan, AutoFilter, and Gate
        // =====================================================================

        class TempoSyncMod : public Effect {
        public:
            enum class Mode {
                Tremolo,
                AutoPan,
                AutoFilterLP,
                AutoFilterBP,
                Gate
            };

            enum class Wave {
                Sine,
                Triangle,
                SawUp,
                SawDown,
                Square
            };

            Mode   mode           = Mode::Tremolo;
            Wave   wave           = Wave::Sine;
            double bpm            = 120.0;
            double division_beats = 0.5;   ///< 1.0 = quarter, 0.5 = 8th, 0.25 = 16th, 0.75 = dotted 8th
            double depth          = 0.65;  ///< Modulation depth [0..1]
            double phase          = 0.0;   ///< Starting phase [0..1)
            double stereo_spread  = 0.0;   ///< Phase offset between L and R [0..0.5]
            double base_cutoff_hz = 600.0; ///< Base cutoff for AutoFilter modes
            double sweep_hz       = 2400.0;///< Cutoff sweep range (Hz) for AutoFilter modes
            double resonance      = 2.0;   ///< Filter Q for AutoFilter modes
            double gate_duty      = 0.5;   ///< Open duty cycle [0.05..0.95] for Gate mode
            double mix            = 1.0;

            std::string name() const override { return "TempoSyncMod"; }

            void reset() override {
                sample_pos_ = 0;
                fl_.reset();
                fr_.reset();
                gate_env_ = 1.0;
                ctrl_ctr_ = 0;
            }

            using Effect::process;

            void process(float* L, float* R, size_t n) override {
                if (!L || !R || n == 0) return;
                const double sr  = static_cast<double>(std::max(1, sr_));
                const double wet = std::clamp(mix, 0.0, 1.0);
                const double d   = std::clamp(depth, 0.0, 1.0);
                const double cycle_sec = std::max(0.01, beats_to_seconds(std::max(10.0, bpm), std::max(0.03125, division_beats)));
                const double inv_cyc_samples = 1.0 / (cycle_sec * sr);
                const double gate_smooth = time_coef(4.0, sr);

                for (size_t i = 0; i < n; ++i) {
                    const double ph_l = std::fmod(static_cast<double>(sample_pos_) * inv_cyc_samples + phase, 1.0);
                    const double ph_r = std::fmod(ph_l + stereo_spread, 1.0);
                    ++sample_pos_;

                    const double lfo_l = eval_wave(wave, ph_l); // [-1, +1]
                    const double lfo_r = eval_wave(wave, ph_r);
                    const double uni_l = 0.5 * (lfo_l + 1.0);   // [0, 1]
                    const double uni_r = 0.5 * (lfo_r + 1.0);

                    const float in_l = L[i];
                    const float in_r = R[i];
                    float out_l = in_l;
                    float out_r = in_r;

                    switch (mode) {
                        case Mode::Tremolo: {
                            const float gl = static_cast<float>(1.0 - d * (1.0 - uni_l));
                            const float gr = static_cast<float>(1.0 - d * (1.0 - uni_r));
                            out_l = in_l * gl;
                            out_r = in_r * gr;
                            break;
                        }
                        case Mode::AutoPan: {
                            const double p = std::clamp(lfo_l * d, -1.0, 1.0); // -1 L .. +1 R
                            const double ang = (p + 1.0) * 0.25 * PI;
                            out_l = in_l * static_cast<float>(std::cos(ang) * 1.41421356);
                            out_r = in_r * static_cast<float>(std::sin(ang) * 1.41421356);
                            break;
                        }
                        case Mode::AutoFilterLP:
                        case Mode::AutoFilterBP: {
                            if ((ctrl_ctr_++ & 15) == 0) {
                                const auto ftype = (mode == Mode::AutoFilterLP) ? FilterType::LowPass : FilterType::BandPass;
                                const double fc_l = std::clamp(base_cutoff_hz + d * sweep_hz * uni_l, 30.0, sr * 0.45);
                                const double fc_r = std::clamp(base_cutoff_hz + d * sweep_hz * uni_r, 30.0, sr * 0.45);
                                fl_.set(design_biquad(ftype, sr, fc_l, std::max(0.3, resonance)));
                                fr_.set(design_biquad(ftype, sr, fc_r, std::max(0.3, resonance)));
                            }
                            out_l = fl_.tick(in_l);
                            out_r = fr_.tick(in_r);
                            break;
                        }
                        case Mode::Gate: {
                            const double target = (ph_l < std::clamp(gate_duty, 0.05, 0.95)) ? 1.0 : (1.0 - d);
                            gate_env_ = target + gate_smooth * (gate_env_ - target);
                            out_l = in_l * static_cast<float>(gate_env_);
                            out_r = in_r * static_cast<float>(gate_env_);
                            break;
                        }
                    }

                    L[i] = static_cast<float>(in_l * (1.0 - wet) + out_l * wet);
                    R[i] = static_cast<float>(in_r * (1.0 - wet) + out_r * wet);
                }
            }

        private:
            static double eval_wave(Wave w, double p) noexcept {
                p -= std::floor(p);
                switch (w) {
                    case Wave::Sine:     return std::sin(TWO_PI * p);
                    case Wave::Triangle: return (p < 0.5) ? (4.0 * p - 1.0) : (3.0 - 4.0 * p);
                    case Wave::SawUp:    return 2.0 * p - 1.0;
                    case Wave::SawDown:  return 1.0 - 2.0 * p;
                    case Wave::Square:   return (p < 0.5) ? 1.0 : -1.0;
                }
                return 0.0;
            }

            uint64_t sample_pos_ = 0;
            Biquad   fl_, fr_;
            double   gate_env_ = 1.0;
            uint32_t ctrl_ctr_ = 0;
        };

        // =====================================================================
        //  TempoSyncDelay — Beat-Synced Stereo / Ping-Pong Delay
        // =====================================================================

        class TempoSyncDelay : public Effect {
        public:
            double bpm          = 120.0;
            double left_beats   = 0.75;   ///< Dotted 8th default
            double right_beats  = 0.5;    ///< 8th default
            double feedback     = 0.38;   ///< [0..0.95]
            double damping_hz   = 5500.0; ///< Low-pass damping in feedback loop
            bool   ping_pong    = true;
            double mix          = 0.28;

            std::string name() const override { return "TempoSyncDelay"; }

            double tail_seconds() const override {
                const double t_max = std::max(beats_to_seconds(std::max(10.0, bpm), std::max(0.05, left_beats)),
                                              beats_to_seconds(std::max(10.0, bpm), std::max(0.05, right_beats)));
                const double fb = std::clamp(feedback, 0.0, 0.95);
                if (fb <= 0.01) return t_max;
                const double decays = std::log(0.001) / std::log(fb);
                return std::clamp(t_max * decays, t_max, 8.0);
            }

            void reset() override {
                std::fill(buf_l_.begin(), buf_l_.end(), 0.0f);
                std::fill(buf_r_.begin(), buf_r_.end(), 0.0f);
                wp_ = 0;
                lp_l_ = lp_r_ = 0.0f;
            }

            using Effect::process;

            void process(float* L, float* R, size_t n) override {
                if (!L || !R || n == 0) return;
                const size_t sr = static_cast<size_t>(std::max(1, sr_));
                const size_t dl = std::clamp<size_t>(
                    static_cast<size_t>(std::llround(beats_to_seconds(std::max(10.0, bpm), std::max(0.03125, left_beats)) * sr)),
                    1, max_samples_ - 1);
                const size_t dr = std::clamp<size_t>(
                    static_cast<size_t>(std::llround(beats_to_seconds(std::max(10.0, bpm), std::max(0.03125, right_beats)) * sr)),
                    1, max_samples_ - 1);

                const float fb = static_cast<float>(std::clamp(feedback, 0.0, 0.95));
                const float wet = static_cast<float>(std::clamp(mix, 0.0, 1.0));
                const float dry = 1.0f - wet;
                const float damp_a = static_cast<float>(std::exp(-TWO_PI * std::clamp(damping_hz, 200.0, sr * 0.45) / static_cast<double>(sr)));

                for (size_t i = 0; i < n; ++i) {
                    const size_t rl = (wp_ + max_samples_ - dl) % max_samples_;
                    const size_t rr = (wp_ + max_samples_ - dr) % max_samples_;
                    const float tap_l = buf_l_[rl];
                    const float tap_r = buf_r_[rr];

                    lp_l_ = flush_denormal(tap_l * (1.0f - damp_a) + lp_l_ * damp_a);
                    lp_r_ = flush_denormal(tap_r * (1.0f - damp_a) + lp_r_ * damp_a);

                    const float in_l = L[i];
                    const float in_r = R[i];

                    if (ping_pong) {
                        buf_l_[wp_] = flush_denormal(0.5f * (in_l + in_r) + lp_r_ * fb);
                        buf_r_[wp_] = flush_denormal(lp_l_ * fb);
                    } else {
                        buf_l_[wp_] = flush_denormal(in_l + lp_l_ * fb);
                        buf_r_[wp_] = flush_denormal(in_r + lp_r_ * fb);
                    }
                    wp_ = (wp_ + 1) % max_samples_;

                    L[i] = in_l * dry + tap_l * wet;
                    R[i] = in_r * dry + tap_r * wet;
                }
            }

        protected:
            void on_prepare() override {
                max_samples_ = static_cast<size_t>(std::max(1, sr_) * 4) + 16; // up to 4 seconds
                buf_l_.assign(max_samples_, 0.0f);
                buf_r_.assign(max_samples_, 0.0f);
                wp_ = 0;
            }

        private:
            size_t             max_samples_ = 44100 * 4 + 16;
            std::vector<float> buf_l_, buf_r_;
            size_t             wp_ = 0;
            float              lp_l_ = 0.0f, lp_r_ = 0.0f;
        };

    } // namespace fx
} // namespace wauvio
