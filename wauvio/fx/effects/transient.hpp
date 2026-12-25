#pragma once
#include "../core/fx_effect.hpp"

namespace wauvio {
    namespace fx {
        // ----------------------------------------------------------------------------
        //  TransientShaper - makes the start of each hit harder or softer, and what rings
        //  after it longer or shorter. It follows the shape of the sound, not its level, so
        //  quiet hits are treated like loud ones and there is no threshold.
        // ----------------------------------------------------------------------------
        class TransientShaper : public Effect {
        public:
            double attack_db  = 6.0;     ///< -24..24: more = punchier, less = softer
            double sustain_db = 0.0;     ///< -24..24: more = more room and ring, less = tighter
            double speed_ms   = 20.0;    ///< how long the "start" of a hit lasts: 8 for hats, 40 for a big kick
            double mix        = 1.0;
            double output_db  = 0.0;

            std::string name() const override { return "TransientShaper"; }
            void reset() override { hold_ = 0; peak_ = slow_ = held_ = body_ = gain_ = 0.0; }

            using Effect::process;
            void process(float* L, float* R, size_t n) override {
                const double drop = time_coef(25.0, sr_), up = 1.0 - time_coef(std::clamp(speed_ms, 1.0, 200.0), sr_);
                const double keep = time_coef(450.0, sr_), smooth = 1.0 - time_coef(0.7, sr_), settle = 1.0 - time_coef(12.0, sr_);
                const double at = std::clamp(attack_db, -24.0, 24.0), su = std::clamp(sustain_db, -24.0, 24.0);
                const double wet = std::clamp(mix, 0.0, 1.0), out = db_to_lin(output_db);
                const int hold = static_cast<int>(0.014 * sr_);
                constexpr double DB_TO_LN = 0.11512925464970229;      // ln(10)/20
                ScopedFlushDenormals ftz_guard;
                for (size_t i = 0; i < n; ++i) {
                    const double x = std::max(std::fabs(static_cast<double>(L[i])), std::fabs(static_cast<double>(R[i])));
                    if (x >= peak_) { peak_ = x; hold_ = hold; }              // follows the sound at once, and holds between the
                    else if (hold_ > 0) --hold_;                              // waves of a low note so that they don't count as hits
                    else peak_ *= drop;
                    slow_ = peak_ > slow_ ? slow_ + up * (peak_ - slow_) : peak_;   // lags behind at the start of a hit
                    body_ += settle * (peak_ - body_);
                    held_ = std::max(body_, held_ * keep);                    // stays up while the hit rings out
                    double want = 0.0;
                    if (peak_ > kFloor) {
                        const double start = std::min(1.0, 20.0 * std::log10(peak_ / std::max(slow_, 1e-9)) / 12.0);
                        const double ring  = std::clamp(20.0 * std::log10(held_ / std::max(body_, 1e-9)) / 12.0, 0.0, 1.0);
                        want = at * start + su * ring * (1.0 - start);
                        if (want > 0.0) want *= std::min(1.0, 20.0 * std::log10(peak_ / kFloor) / 20.0);   // don't lift the noise floor
                    }
                    gain_ += smooth * (want - gain_);
                    const double g = (1.0 - wet) + wet * out * std::exp(gain_ * DB_TO_LN);
                    L[i] = static_cast<float>(L[i] * g); R[i] = static_cast<float>(R[i] * g);
                }
            }

        private:
            static constexpr double kFloor = 3e-4;      // -70 dB
            double peak_ = 0.0, slow_ = 0.0, held_ = 0.0, body_ = 0.0, gain_ = 0.0;
            int hold_ = 0;
        };
    }
}
