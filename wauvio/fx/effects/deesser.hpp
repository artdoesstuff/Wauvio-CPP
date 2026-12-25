#pragma once
#include "../core/fx_effect.hpp"

namespace wauvio {
    namespace fx {
        // ----------------------------------------------------------------------------
        //  DeEsser - turns the highs down only while a voice says a sharp s, sh or ts.
        //  It compares those highs with the voice's own loudness, so it needs no setting up
        //  for quiet or loud vocals. Everything between the sharp sounds passes unchanged.
        // ----------------------------------------------------------------------------
        class DeEsser : public Effect {
        public:
            double amount_db    = 8.0;      ///< deepest cut
            double freq_hz      = 5000.0;   ///< where the sharp sounds begin; for a soft sh, use 3500 with threshold_db -18
            double threshold_db = -12.0;    ///< highs louder than this, compared with the voice, are cut. Lower = catches more
            double attack_ms    = 1.0;
            double release_ms   = 40.0;
            bool   listen       = false;    ///< play only what is taken away, to find freq_hz and threshold_db

            std::string name() const override { return "DeEsser"; }
            /// Deepest cut (dB, >= 0) during the last process() call.
            double gain_reduction_db() const noexcept { return max_cut_; }

            void reset() override {
                for (int c = 0; c < 2; ++c) { hp_[c][0].reset(); hp_[c][1].reset(); s1_[c] = s2_[c] = 0.0; }
                high_ = now_ = voice_ = cut_ = max_cut_ = 0.0;
            }

            using Effect::process;
            void process(float* L, float* R, size_t n) override {
                const double f0 = std::clamp(freq_hz, 500.0, 0.4 * sr_), most = std::clamp(amount_db, 0.0, 40.0);
                const BiquadCoef c0 = design_biquad(FilterType::HighPass, sr_, f0, 0.5412), c1 = design_biquad(FilterType::HighPass, sr_, f0, 1.3066);
                for (auto& f : hp_) { f[0].set(c0); f[1].set(c1); }
                const double fast = 1.0 - time_coef(3.0, sr_), rise = 1.0 - time_coef(30.0, sr_), fall = 1.0 - time_coef(1500.0, sr_);
                const double att = 1.0 - time_coef(attack_ms, sr_), rel = 1.0 - time_coef(release_ms, sr_);
                const double tan0 = std::tan(PI * std::min(f0 * 0.8, 0.45 * sr_) / sr_), k = 1.4142;
                float* ch[2] = { L, R };
                double worst = 0.0;
                ScopedFlushDenormals ftz_guard;
                for (size_t i = 0; i < n; ++i) {
                    double high = 0.0, all = 0.0;
                    for (int c = 0; c < 2; ++c) {
                        const double x = ch[c][i], h = hp_[c][1].tick(hp_[c][0].tick(ch[c][i]));
                        high += h * h; all += x * x;
                    }
                    high_  += fast * (high - high_);
                    now_   += fast * (all - now_);
                    voice_ += (all > voice_ ? rise : fall) * (all - voice_);      // remembers how loud the voice was before the s
                    double want = 0.0;
                    if (high_ > 1e-10) want = std::clamp(10.0 * std::log10(high_ / std::max({ voice_, now_, 1e-12 })) - threshold_db, 0.0, most);
                    cut_ += (want > cut_ ? att : rel) * (want - cut_);
                    if (cut_ < 1e-4) cut_ = 0.0;
                    worst = std::max(worst, cut_);

                    // High shelf whose depth can change at every sample; at 0 dB it returns the input exactly.
                    const double a = cut_ > 0.0 ? std::pow(10.0, -cut_ / 40.0) : 1.0, g = tan0 * std::sqrt(a);
                    const double a1 = 1.0 / (1.0 + g * (g + k)), a2 = g * a1, a3 = g * a2;
                    for (int c = 0; c < 2; ++c) {
                        const double x = ch[c][i], v3 = x - s2_[c];
                        const double v1 = a1 * s1_[c] + a2 * v3, v2 = s2_[c] + a2 * s1_[c] + a3 * v3;
                        s1_[c] = 2.0 * v1 - s1_[c]; s2_[c] = 2.0 * v2 - s2_[c];
                        const double y = cut_ > 0.0 ? a * a * x + k * (1.0 - a) * a * v1 + (1.0 - a * a) * v2 : x;
                        ch[c][i] = static_cast<float>(listen ? x - y : y);
                    }
                }
                max_cut_ = worst;
            }

        private:
            Biquad hp_[2][2];
            double s1_[2] = { 0, 0 }, s2_[2] = { 0, 0 };
            double high_ = 0.0, now_ = 0.0, voice_ = 0.0, cut_ = 0.0, max_cut_ = 0.0;
        };
    }
}
