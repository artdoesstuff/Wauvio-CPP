#pragma once

#include "../core/fx_common.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>

namespace wauvio {
    namespace fx {

        // =====================================================================
        //  Vocoder — makes an instrument "say" what a voice sings
        // =====================================================================

        /// Splits the voice and the instrument into frequency bands and gives each band of the instrument the
        /// loudness the voice has there. You hear the instrument's notes and the voice's words.
        ///
        /// This is not an Effect (it needs two inputs, so it can't sit in a Chain). Use process() on whole buffers,
        /// or Mixer::vocode() in a mix.
        ///
        /// Clearest words: let the voice sing on one low note (around A3) and leave the melody to the instrument.
        class Vocoder {
        public:
            static constexpr int kMaxBands = 64;

            int    bands     = 40;       ///< 8..64: more = clearer vowels, fewer = more robotic
            double low_hz    = 110.0;    ///< centre of the lowest band
            double high_hz   = 11500.0;  ///< centre of the highest band
            double follow_hz = 45.0;     ///< how fast the instrument follows the voice; lower = smoother, words blur
            double even      = 1.0;      ///< 0..1: evens out the instrument's own tone, so dark instruments can speak too. 0 = keep its tone
            double breath    = 1.0;      ///< noise for s, sh, t, k, which instruments can't play. 0 = off
            double gain_db   = 0.0;      ///< level of the result; at 0 dB (and even = 1) it is about as loud as the voice
            double mix       = 1.0;      ///< 0..1: below 1, the plain instrument is blended in

            void prepare(int sr) { sr_ = sr > 0 ? sr : global_config().sample_rate; design(); reset(); }
            int  sample_rate() const noexcept { return sr_; }

            /// Clears the internal state (keeps the parameters).
            void reset() {
                for (auto* s : { &voice_, &left_, &right_, &noise_ }) *s = BandState{};
                for (auto* a : { &voice_a_, &voice_env_, &inst_a_, &inst_env_ }) a->fill(0.0);
                top_ = hiss_a_ = hiss_ = 0.0;
                rng_.reseed(kSeed);
            }

            /// Streaming, in place on the instrument; call prepare() first. Only audio is passed here, so the caller has
            /// to copy sub_flags and singers from the voice to the output. The overload below does it for you.
            void process(float* L, float* R, const float* voiceL, const float* voiceR, size_t n) {
                if (!L || !R || !voiceL || n == 0) return;
                if (!voiceR) voiceR = voiceL;
                if (sr_ <= 0) prepare(0);
                else if (bands != set_bands_ || low_hz != set_low_ || high_hz != set_high_) { design(); reset(); }

                ScopedFlushDenormals ftz_guard;
                const double follow = 1.0 - std::exp(-TWO_PI * std::clamp(follow_hz, 1.0, 1000.0) / sr_);
                const double level  = 1.0 - std::exp(-TWO_PI * kLevelHz / sr_);
                const double hiss   = 1.0 - std::exp(-TWO_PI * kHissHz / sr_);
                const double fall   = std::exp(-1.0 / (kTopSeconds * sr_));
                const double ev = std::clamp(even, 0.0, 1.0), br = std::max(0.0, breath);
                const double wet = std::clamp(mix, 0.0, 1.0), wet_gain = wet * db_to_lin(gain_db);

                std::array<double, kMaxBands> v, l, r, z;
                for (size_t i = 0; i < n; ++i) {
                    filter(voice_, 0.5 * (static_cast<double>(voiceL[i]) + voiceR[i]), v);
                    filter(left_,  L[i], l);
                    filter(right_, R[i], r);
                    filter(noise_, rng_.gaussian(), z);

                    double low = 0.0, high = 0.0;
                    top_ *= fall;
                    for (int b = 0; b < n_; ++b) {
                        voice_a_[b]   += follow * (std::fabs(v[b]) - voice_a_[b]);
                        voice_env_[b] += follow * (voice_a_[b] - voice_env_[b]);
                        inst_a_[b]    += level * (0.5 * (std::fabs(l[b]) + std::fabs(r[b])) - inst_a_[b]);
                        inst_env_[b]  += level * (inst_a_[b] - inst_env_[b]);
                        (b < first_high_ ? low : high) += voice_env_[b] * voice_env_[b];
                        top_ = std::max(top_, inst_env_[b]);
                    }
                    // s, sh and t have most of their energy up high, vowels don't
                    const double all = low + high;
                    const double noisy = all > 1e-12 ? std::clamp((high / all - 0.35) / 0.35, 0.0, 1.0) : 0.0;
                    hiss_a_ += hiss * (noisy - hiss_a_);
                    hiss_   += hiss * (hiss_a_ - hiss_);

                    // Bands far below the instrument's loudest one are not lifted all the way: they hold only noise.
                    const double top = std::max(top_, kSilence), floor = top * kFloor, tone = 1.0 - std::min(1.0, br) * hiss_;
                    double outL = 0.0, outR = 0.0;
                    for (int b = 0; b < n_; ++b) {
                        const double flat = tone / (inst_env_[b] + floor);
                        const double g = voice_env_[b] * (ev >= 1.0 ? flat : ev * flat + (1.0 - ev) * tone / top);
                        const double s = b >= first_hiss_ ? voice_env_[b] * br * hiss_ * noise_gain_[b] * z[b] : 0.0;
                        outL += g * l[b] + s;
                        outR += g * r[b] + s;
                    }
                    L[i] = static_cast<float>((1.0 - wet) * L[i] + wet_gain * outL);
                    R[i] = static_cast<float>((1.0 - wet) * R[i] + wet_gain * outR);
                }
            }

            /// Whole buffers, from a clean state: `instrument` becomes the result and keeps its length. The singers and
            /// flags of the voice are carried over, so a Yune line stays marked as Yune. Render the voice with
            /// render_stereo(); a mono Buffer doesn't know who is singing.
            void process(StereoBuffer& instrument, const StereoBuffer& voice, int sr = 0) {
                prepare(sr);
                const size_t n = instrument.size(), m = std::min(n, voice.size());
                process(instrument.L.data(), instrument.R.data(), voice.L.data(), voice.R.data(), m);
                if (m < n) {      // the voice has ended
                    const Buffer silence(n - m, 0.0f);
                    process(instrument.L.data() + m, instrument.R.data() + m, silence.data(), silence.data(), n - m);
                }
                instrument.provenance = static_cast<uint8_t>(instrument.provenance | voice.provenance);
                instrument.sub_flags  = static_cast<uint8_t>(instrument.sub_flags | voice.sub_flags | SUB_FX);
                merge_singers(instrument.singers, voice.singers);
                instrument.watermarked = false;      // a mark in either input doesn't survive this; a new one is written on export
            }

        private:
            static constexpr uint64_t kSeed = 0x56'0C'0D'E5;
            static constexpr double kLevelHz    = 25.0;     // how fast the instrument's own level is evened out
            static constexpr double kHissHz     = 30.0;
            static constexpr double kTopSeconds = 4.0;
            static constexpr double kFloor      = 0.0126;   // -38 dB
            static constexpr double kSilence    = 1e-4;

            // Two band-pass biquads in a row per band; all bands share the loop, so compilers can vectorise it.
            struct BandState { std::array<double, kMaxBands> a1{}, a2{}, b1{}, b2{}; };

            void filter(BandState& s, double x, std::array<double, kMaxBands>& out) const noexcept {
                for (int b = 0; b < n_; ++b) {
                    const double in = b0_[b] * x, y = in + s.a1[b];
                    s.a1[b] = s.a2[b] - a1_[b] * y;
                    s.a2[b] = -in - a2_[b] * y;
                    const double in2 = b0_[b] * y, y2 = in2 + s.b1[b];
                    s.b1[b] = s.b2[b] - a1_[b] * y2;
                    s.b2[b] = -in2 - a2_[b] * y2;
                    out[b] = y2;
                }
            }

            void design() {
                set_bands_ = bands; set_low_ = low_hz; set_high_ = high_hz;
                n_ = std::clamp(bands, 8, kMaxBands);
                const double lo = std::clamp(low_hz, 20.0, 0.2 * sr_), hi = std::clamp(high_hz, 2.0 * lo, 0.45 * sr_);
                const double step = std::pow(hi / lo, 1.0 / (n_ - 1)), q = 0.8 / (std::sqrt(step) - 1.0 / std::sqrt(step));
                first_high_ = first_hiss_ = n_;
                for (int b = n_ - 1; b >= 0; --b) {
                    const double f = lo * std::pow(step, b);
                    const BiquadCoef c = design_biquad(FilterType::BandPass, sr_, f, q);
                    b0_[b] = c.b0; a1_[b] = c.a1; a2_[b] = c.a2;
                    if (f > 3000.0) first_high_ = b;
                    if (f > 1500.0) first_hiss_ = b;
                }
                // How loud white noise comes out of each band, from the energy of its impulse response.
                std::array<double, kMaxBands> energy{}, out{};
                BandState s;
                const int len = static_cast<int>(0.1 * sr_);
                for (int i = 0; i < len; ++i) {
                    filter(s, i == 0 ? 1.0 : 0.0, out);
                    for (int b = first_hiss_; b < n_; ++b) energy[b] += out[b] * out[b];
                }
                for (int b = 0; b < n_; ++b) noise_gain_[b] = energy[b] > 0.0 ? 1.0 / std::sqrt(energy[b]) : 0.0;
            }

            int    sr_ = 0, n_ = 0, first_high_ = 0, first_hiss_ = 0;
            int    set_bands_ = 0;
            double set_low_ = 0.0, set_high_ = 0.0;
            std::array<double, kMaxBands> b0_{}, a1_{}, a2_{}, noise_gain_{};
            BandState voice_, left_, right_, noise_;
            std::array<double, kMaxBands> voice_a_{}, voice_env_{}, inst_a_{}, inst_env_{};
            double top_ = 0.0, hiss_a_ = 0.0, hiss_ = 0.0;
            Rng    rng_{ kSeed };
        };
    }
}
