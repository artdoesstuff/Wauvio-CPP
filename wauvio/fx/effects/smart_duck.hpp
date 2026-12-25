#pragma once

#include "../core/fx_common.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <vector>

namespace wauvio {
    namespace fx {

        // =====================================================================
        //  SmartDuck — makes room for a voice, only where and when it needs it
        // =====================================================================

        /// Listens to a voice and to the band around it, and turns the band down only in the frequencies where it covers
        /// the voice, only while the voice sings. Bass and kick (below about 200 Hz) are left alone.
        ///
        /// This is not an Effect (it needs two inputs, so it can't sit in a Chain). Use Mixer::smart_duck() in a mix,
        /// or process() on whole buffers.
        class SmartDuck {
        public:
            static constexpr int kBands = 16;

            double amount = 0.5;     ///< 0..1: how far the band may dip. 0 = off, 0.5 = up to 6 dB, 1 = up to 12 dB

            /// How much each frequency band dips over time, in dB (0 = untouched); one row per kStep samples.
            struct Dips {
                std::vector<std::array<float, kBands>> rows;
                /// The deepest dip anywhere, in dB.
                double deepest() const {
                    float d = 0.0f;
                    for (const auto& row : rows) d = std::max(d, *std::max_element(row.begin(), row.end()));
                    return d;
                }
            };
            static constexpr size_t kStep = 64;

            /// Centre frequency of a band in Hz.
            static double band_hz(int b) { return 250.0 * std::pow(2.0, b / 3.0); }

            /// Works out the dips for a voice and everything else, both at the level they have in the mix and starting together.
            Dips listen(const StereoBuffer& voice, const StereoBuffer& band, int sr = 0) const {
                sr = rate(sr);
                Dips out;
                const double depth = std::clamp(amount, 0.0, 1.0);
                const size_t n = band.size();
                if (depth <= 0.0 || n == 0 || voice.size() == 0) return out;
                out.rows.assign(n / kStep + 2, {});

                ScopedFlushDenormals ftz_guard;
                const Bank bank(sr);
                Ear vl, vr, bl, br;
                std::array<double, kBands> voice_env{}, band_env{}, dip{}, a, b;
                const double voice_follow = 1.0 - time_coef(kVoiceMs, sr), band_follow = 1.0 - time_coef(kBandMs, sr);
                const double step_sr = static_cast<double>(sr) / kStep;
                const double attack = 1.0 - time_coef(kAttackMs, step_sr), release = 1.0 - time_coef(kReleaseMs, step_sr);
                const double fall = std::exp(-static_cast<double>(kStep) / (kTopSeconds * sr));
                const size_t ahead = static_cast<size_t>(kAheadMs * 0.001 * sr);     // the band moves just before the word starts
                double top = 0.0;

                // Both inputs are read `ahead` samples early, so the first rows are worked out before the music starts.
                for (size_t i = 0; i < n + ahead + kStep; ++i) {
                    const auto follow = [&](const StereoBuffer& x, Ear& l, Ear& r, std::array<double, kBands>& env, double speed) {
                        const bool in = i < x.size();
                        bank.filter(l.first, in ? x.L[i] : 0.0, a); bank.filter(l.second, a, a);
                        bank.filter(r.first, in ? x.R[i] : 0.0, b); bank.filter(r.second, b, b);
                        for (int k = 0; k < kBands; ++k) env[k] += speed * (a[k] * a[k] + b[k] * b[k] - env[k]);
                    };
                    follow(voice, vl, vr, voice_env, voice_follow);
                    follow(band,  bl, br, band_env,  band_follow);
                    if (i % kStep != 0) continue;

                    top = std::max(top * fall, *std::max_element(voice_env.begin(), voice_env.end()));
                    for (int k = 0; k < kBands; ++k) {
                        double want = 0.0;
                        if (voice_env[k] > kSilence && band_env[k] > kSilence) {
                            const double heard   = std::clamp((10.0 * std::log10(voice_env[k] / top) + kUnheardDb) / kHeardSlopeDb, 0.0, 1.0);
                            const double over    = 10.0 * std::log10(band_env[k] / voice_env[k]);       // band above voice
                            const double covered = std::clamp(over + kClearDb, 0.0, kMaxDb);
                            const double in_reach = std::clamp((kLostDb - over) / kLostSlopeDb, 0.0, 1.0);
                            want = depth * bank.weight[k] * heard * in_reach * covered;
                        }
                        dip[k] += (want > dip[k] ? attack : release) * (want - dip[k]);
                        if (want == 0.0 && dip[k] < 0.01) dip[k] = 0.0;
                    }
                    if (i < ahead) continue;
                    const size_t row = (i - ahead) / kStep;
                    if (row >= out.rows.size()) break;
                    for (int k = 0; k < kBands; ++k) out.rows[row][k] = static_cast<float>(dip[k]);
                }
                return out;
            }

            /// Applies the dips to one part of the band that starts `offset` samples into them. Where nothing dips, the
            /// audio is unchanged to the last bit.
            static void apply(StereoBuffer& part, const Dips& dips, int sr = 0, size_t offset = 0) {
                if (part.empty() || dips.rows.empty()) return;
                ScopedFlushDenormals ftz_guard;
                const Bank bank(rate(sr));
                State left, right;
                std::array<double, kBands> a, b, cut{}, slope{};
                const auto cuts = [&](size_t row) {
                    std::array<double, kBands> c{};
                    if (row < dips.rows.size())
                        for (int k = 0; k < kBands; ++k) c[k] = dips.rows[row][k] > 0.0f ? (1.0 - db_to_lin(-dips.rows[row][k])) / kOverlap : 0.0;
                    return c;
                };
                for (size_t i = 0; i < part.size(); ++i) {
                    const size_t at = offset + i, within = at % kStep;
                    if (i == 0 || within == 0) {
                        const auto from = cuts(at / kStep), to = cuts(at / kStep + 1);
                        for (int k = 0; k < kBands; ++k) {
                            slope[k] = (to[k] - from[k]) / kStep;
                            cut[k]   = from[k] + slope[k] * static_cast<double>(within);
                        }
                    }
                    bank.filter(left,  part.L[i], a);
                    bank.filter(right, part.R[i], b);
                    double l = 0.0, r = 0.0;
                    for (int k = 0; k < kBands; ++k) { l += cut[k] * a[k]; r += cut[k] * b[k]; cut[k] += slope[k]; }
                    part.L[i] = static_cast<float>(part.L[i] - l);
                    part.R[i] = static_cast<float>(part.R[i] - r);
                }
                part.sub_flags = static_cast<uint8_t>(part.sub_flags | SUB_FX);
            }

            /// `band` makes room for `voice`; both start together and are at the level they have in the mix.
            void process(StereoBuffer& band, const StereoBuffer& voice, int sr = 0) const { apply(band, listen(voice, band, sr), sr); }

        private:
            static constexpr double kMaxDb        = 12.0;    // deepest dip at amount 1
            static constexpr double kClearDb      = 4.0;     // a voice this far above the band in a frequency band is clear enough
            static constexpr double kLostDb       = 26.0;    // buried deeper than this, a dip would only thin out the band
            static constexpr double kLostSlopeDb  = 14.0;
            static constexpr double kUnheardDb    = 32.0;    // this far below the voice's loudest band there is nothing worth uncovering
            static constexpr double kHeardSlopeDb = 10.0;
            static constexpr double kSilence      = 1e-9;    // -90 dB
            static constexpr double kVoiceMs      = 15.0;
            static constexpr double kBandMs       = 60.0;
            static constexpr double kAttackMs     = 15.0;
            static constexpr double kReleaseMs    = 200.0;   // long enough to stay down between syllables
            static constexpr double kAheadMs      = 25.0;
            static constexpr double kTopSeconds   = 4.0;
            static constexpr double kQ            = 4.5;
            static constexpr double kOverlap      = 1.51;    // neighbouring bands overlap: together they add up to this

            static int rate(int sr) { return sr > 0 ? sr : global_config().sample_rate; }

            struct State { std::array<double, kBands> z1{}, z2{}; };
            struct Ear   { State first, second; };            // filtered twice, so that one strong band isn't heard in its neighbours

            struct Bank {
                std::array<double, kBands> b0{}, a1{}, a2{}, weight{};
                explicit Bank(int sr) {
                    for (int k = 0; k < kBands; ++k) {
                        const double f = band_hz(k);
                        if (f > 0.45 * sr) continue;                       // stays silent
                        const BiquadCoef c = design_biquad(FilterType::BandPass, sr, f, kQ);
                        b0[k] = c.b0; a1[k] = c.a1; a2[k] = c.a2;
                        // Words live between 500 Hz and 5 kHz; below that is the warmth of the band.
                        weight[k] = f < 450.0 ? 0.5 : f < 5500.0 ? 1.0 : 0.7;
                    }
                }
                void filter(State& s, double x, std::array<double, kBands>& out) const noexcept { out.fill(x); filter(s, out, out); }
                void filter(State& s, const std::array<double, kBands>& x, std::array<double, kBands>& out) const noexcept {
                    for (int k = 0; k < kBands; ++k) {
                        const double in = b0[k] * x[k], y = in + s.z1[k];
                        s.z1[k] = s.z2[k] - a1[k] * y;
                        s.z2[k] = -in - a2[k] * y;
                        out[k] = y;
                    }
                }
            };
        };
    }
}
