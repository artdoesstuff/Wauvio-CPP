#pragma once
#include "reverb.hpp"

namespace wauvio {
    namespace fx {
        // ----------------------------------------------------------------------------
        //  ShimmerReverb - a long reverb whose tail keeps climbing: part of it is moved up
        //  an octave and fed back in, so every echo of the room is higher than the last.
        // ----------------------------------------------------------------------------
        class ShimmerReverb : public Effect {
        public:
            double shimmer     = 0.5;      ///< 0..1: how much of the tail climbs. 0 = a plain reverb
            int    octaves     = 1;        ///< how far it climbs per round: 1 or 2, or -1 or -2 to sink. 0 = a plain reverb
            double decay_s     = 5.0;      ///< RT60 of the room itself; the shimmer rings longer
            double size        = 1.5;
            double predelay_ms = 25.0;
            double damping_hz  = 7000.0;   ///< the room's highs decay faster above this
            double tone_hz     = 6500.0;   ///< the climbing part is darker above this: lower = softer, higher = glassier
            double lowcut_hz   = 150.0;    ///< keeps the bass out of the reverb. 0 = off
            double width       = 1.0;
            double mix         = 0.35;     ///< 1 on a send bus

            std::string name() const override { return "ShimmerReverb"; }
            bool   keeps_watermark() const override { return mix < 1.0; }
            double tail_seconds() const override {
                const double room = predelay_ms * 0.001 + std::clamp(decay_s, 0.1, 30.0) * 1.1;
                const double extra = (room + 1.5) * std::clamp(shimmer, 0.0, 1.0);
                return std::min(40.0, room + (octaves < 0 ? 2.0 : 1.0) * extra);      // low sounds take longer to fade
            }

            void reset() override {
                room_.prepare(sr_);
                loop_.init(kLoop + 8);
                shift_.reset(sr_);
                for (auto& f : lp_) f.reset();
                hp_.reset();
            }

            using Effect::process;
            void process(float* L, float* R, size_t n) override {
                ScopedFlushDenormals ftz_guard;
                room_.decay_s = decay_s; room_.size = size; room_.predelay_ms = predelay_ms; room_.damping_hz = damping_hz;
                room_.lowcut_hz = lowcut_hz; room_.width = width; room_.highcut_hz = 14000.0; room_.diffusion = 0.7;
                room_.mod_depth_ms = 0.4; room_.mix = 1.0;

                const double ratio = std::pow(2.0, std::clamp(octaves, -2, 2));
                const bool on = shimmer > 0.0 && octaves != 0;
                // Long rooms are louder, so they feed less back.
                const double rt = std::clamp(decay_s, 0.1, 30.0);
                const double back = on ? kMost * std::clamp(shimmer, 0.0, 1.0) * std::sqrt(std::min(1.0, 2.5 / rt)) : 0.0;
                const double top = std::min(std::max(tone_hz, 500.0), 0.45 * sr_ / std::max(1.0, ratio));
                lp_[0].set(design_biquad(FilterType::LowPass, sr_, top, 0.5412)); lp_[1].set(design_biquad(FilterType::LowPass, sr_, top, 1.3066));
                hp_.set(design_biquad(FilterType::HighPass, sr_, 120.0, 0.7071));
                const double add = on ? kMost * std::clamp(shimmer, 0.0, 1.0) : 0.0, blend = std::clamp(mix, 0.0, 1.0);
                const float wet = static_cast<float>(blend * std::sqrt(1.0 - add * add)), dry = static_cast<float>(1.0 - blend);   // the rounds add up, so the whole is turned down

                // The feedback is kLoop samples late, so up to that many samples can go through the room at once.
                for (size_t off = 0; off < n; off += kLoop) {
                    const size_t m = std::min(kLoop, n - off);
                    for (size_t i = 0; i < m; ++i) {
                        const float f = loop_.read_int(kLoop - i);
                        wl_[i] = L[off + i] + f; wr_[i] = R[off + i] + f;
                    }
                    room_.process(wl_, wr_, m);
                    for (size_t i = 0; i < m; ++i) {
                        float up = 0.0f;
                        if (back > 0.0) {
                            // filtered first: what lies above `top` would fold back when it is moved up
                            const float x = lp_[1].tick(lp_[0].tick(hp_.tick(wl_[i])));
                            up = shift_.tick(x, ratio);
                            up = static_cast<float>(std::tanh(back * up));      // almost never does anything; stops a runaway
                        }
                        loop_.push(up);
                        L[off + i] = L[off + i] * dry + wl_[i] * wet;
                        R[off + i] = R[off + i] * dry + wr_[i] * wet;
                    }
                }
            }

        private:
            static constexpr size_t kLoop = 512;
            static constexpr double kMost = 0.8;

            /// Moves a sound up or down in pitch. Each partial is moved as a whole in the spectrum, so held chords stay
            /// clean. The result is about 90 ms late, which only spaces out the rounds here.
            class Shifter {
            public:
                void reset(int sr) {
                    n_ = next_pow2(static_cast<size_t>(std::max(64.0, 0.06 * sr))); hop_ = n_ / 4;
                    in_.assign(n_, 0.0f); out_.assign(n_, 0.0f);
                    x_.assign(n_, {}); y_.assign(n_, {});
                    window_.resize(n_);
                    for (size_t i = 0; i < n_; ++i) window_[i] = static_cast<float>(0.5 - 0.5 * std::cos(TWO_PI * static_cast<double>(i) / static_cast<double>(n_)));
                    mag_.assign(n_ / 2 + 1, 0.0f); old_.assign(n_ / 2 + 1, 0.0);
                    turn_.assign(n_ / 2 + 1, 0.0);
                    next_turn_.assign(n_ / 2 + 1, 0.0);
                    peaks_.clear(); peaks_.reserve(n_ / 2 + 1);
                    pos_ = 0;
                }
                float tick(float x, double ratio) {
                    in_[pos_] = x;
                    const float y = out_[pos_];
                    out_[pos_] = 0.0f;
                    pos_ = (pos_ + 1) % n_;
                    if (pos_ % hop_ == 0) frame(ratio);
                    return y;
                }
            private:
                void frame(double ratio) {
                    const size_t half = n_ / 2;
                    for (size_t i = 0; i < n_; ++i) x_[i] = in_[(pos_ + i) % n_] * window_[i];
                    fft(x_, false);
                    for (size_t k = 0; k <= half; ++k) mag_[k] = std::abs(x_[k]);
                    peaks_.clear();
                    for (size_t k = 2; k + 2 <= half; ++k)
                        if (mag_[k] > 1e-7f && mag_[k] > mag_[k - 1] && mag_[k] >= mag_[k + 1] && mag_[k] > mag_[k - 2] && mag_[k] >= mag_[k + 2]) peaks_.push_back(k);
                    std::fill(y_.begin(), y_.end(), std::complex<float>());
                    const double bin = TWO_PI / static_cast<double>(n_), step = static_cast<double>(hop_);
                    size_t from = 0;
                    for (size_t p = 0; p < peaks_.size(); ++p) {
                        const size_t k = peaks_[p];
                        size_t to = half + 1;                   // up to the quietest bin before the next peak
                        if (p + 1 < peaks_.size()) to = static_cast<size_t>(std::min_element(mag_.begin() + static_cast<std::ptrdiff_t>(k), mag_.begin() + static_cast<std::ptrdiff_t>(peaks_[p + 1])) - mag_.begin()) + 1;
                        // the partial's exact frequency, from how far its phase moved since the last frame
                        const double centre = bin * static_cast<double>(k);
                        double d = std::arg(x_[k]) - old_[k] - centre * step;
                        d -= TWO_PI * std::round(d / TWO_PI);
                        const double w = centre + d / step, move = w * (ratio - 1.0);
                        const long long bins = std::llround(move / bin);
                        const double angle = std::fmod(turn_[k] + move * step, TWO_PI);
                        const std::complex<float> rot = std::polar(1.0f, static_cast<float>(bins % 2 ? angle + PI : angle));
                        for (size_t j = from; j < to; ++j) {
                            next_turn_[j] = angle;
                            const long long t = static_cast<long long>(j) + bins;
                            if (t > 0 && t < static_cast<long long>(half)) y_[static_cast<size_t>(t)] += x_[j] * rot;
                        }
                        from = to;
                    }
                    if (!peaks_.empty()) std::swap(turn_, next_turn_);
                    for (size_t k = 0; k <= half; ++k) old_[k] = std::arg(x_[k]);
                    fft(y_, true);
                    for (size_t i = 0; i < n_; ++i) out_[(pos_ + i) % n_] += 2.0f * y_[i].real() * window_[i] * (1.0f / 1.5f);
                }
                size_t n_ = 0, hop_ = 1, pos_ = 0;
                std::vector<float> in_, out_, window_, mag_;
                std::vector<double> old_, turn_, next_turn_;
                std::vector<size_t> peaks_;
                std::vector<std::complex<float>> x_, y_;
            };

            FdnReverb room_;
            FracDelay loop_;
            Shifter   shift_;
            Biquad    lp_[2], hp_;
            float     wl_[kLoop] = {}, wr_[kLoop] = {};
        };
    }
}
