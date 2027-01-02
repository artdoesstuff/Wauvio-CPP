#pragma once

#include "../fx/params.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace wauvio {
    namespace stream {

        // =====================================================================
        //  Automation: values that change over the song while it plays
        // =====================================================================

        enum class CurveShape { Linear, Smooth, Hold };

        /// A value at a time. `shape` is the way from here to the next point.
        struct CurvePoint {
            double     sec   = 0.0;
            double     value = 0.0;
            CurveShape shape = CurveShape::Linear;
        };

        /// A line through points. Before the first and after the last point the value stays the same.
        class AutomationCurve {
        public:
            AutomationCurve() = default;
            explicit AutomationCurve(std::vector<CurvePoint> points) : points_(std::move(points)) {
                points_.erase(std::remove_if(points_.begin(), points_.end(),
                                             [](const CurvePoint& p) { return !std::isfinite(p.sec) || !std::isfinite(p.value); }),
                              points_.end());
                std::stable_sort(points_.begin(), points_.end(), [](const CurvePoint& a, const CurvePoint& b) { return a.sec < b.sec; });
            }

            const std::vector<CurvePoint>& points() const noexcept { return points_; }
            bool empty() const noexcept { return points_.empty(); }

            /// The value at `sec`, or `none` for a curve without points.
            double at(double sec, double none = 0.0) const noexcept {
                if (points_.empty()) return none;
                const auto next = std::upper_bound(points_.begin(), points_.end(), sec, [](double t, const CurvePoint& p) { return t < p.sec; });
                if (next == points_.begin()) return points_.front().value;
                const auto& a = *(next - 1);
                if (next == points_.end() || a.shape == CurveShape::Hold) return a.value;
                double u = (sec - a.sec) / std::max(1e-9, next->sec - a.sec);
                if (a.shape == CurveShape::Smooth) u = u * u * (3.0 - 2.0 * u);
                return a.value + (next->value - a.value) * u;
            }

        private:
            std::vector<CurvePoint> points_;
        };

        /// All automation of one track. The values come on top of the track's own settings:
        ///
        ///   gain       factor on the level, 1 = as it is
        ///   pan        added to the track's pan, -1 .. 1
        ///   lowpass    the cutoff of a low-pass filter in Hz
        ///   highpass   the cutoff of a high-pass filter in Hz
        ///
        /// Settings of effects take the place of the effect's own value. gain, pan and the filters work like the lanes of a
        /// .wscore.
        ///
        /// set() and prepare() may allocate; process() doesn't. Values are read every 32 samples, counted from the start of
        /// the song, so the size of the blocks makes no difference.
        class TrackAutomation {
        public:
            static constexpr size_t kStep = 32;

            /// Replaces the curve of `target`; one without points takes it away. False when there is no such target.
            bool set(const std::string& target, AutomationCurve curve) {
                AutomationCurve* mine = target == "gain" || target == "vol" || target == "volume"   ? &gain_
                                      : target == "pan"                                            ? &pan_
                                      : target == "lowpass" || target == "cutoff" || target == "lp" ? &lowpass_
                                      : target == "highpass" || target == "hp"                     ? &highpass_
                                                                                                    : nullptr;
                if (!mine) return false;
                *mine = std::move(curve);
                return true;
            }

            /// Automates a setting of an effect, which has to live as long as this does. See fx::automatable_params().
            bool set(fx::Effect& effect, const std::string& param, AutomationCurve curve) { return set(fx::automatable_param(effect, param), std::move(curve)); }
            /// The same for a setting of an effect of your own.
            bool set(const fx::ParamRef& param, AutomationCurve curve) {
                if (!param.value) return false;
                const auto it = std::find_if(params_.begin(), params_.end(), [&](const Param& p) { return p.ref.value == param.value; });
                if (it != params_.end()) { *param.value = it->before; params_.erase(it); }
                if (!curve.empty()) params_.push_back({param, std::move(curve), *param.value});
                return true;
            }

            void clear() {
                gain_ = pan_ = lowpass_ = highpass_ = AutomationCurve();
                for (const auto& p : params_) *p.ref.value = p.before;
                params_.clear();
            }

            bool empty() const noexcept { return gain_.empty() && pan_.empty() && lowpass_.empty() && highpass_.empty() && params_.empty(); }
            bool pans() const noexcept { return !pan_.empty(); }
            double pan_at(double sec) const noexcept { return pan_.at(sec); }
            double gain_at(double sec) const noexcept { return std::max(0.0, gain_.at(sec, 1.0)); }

            void prepare(int sr) noexcept { sr_ = std::max(1, sr); reset(); }
            /// Call it when playback jumps.
            void reset() noexcept { for (auto& f : low_) f.reset(); for (auto& f : high_) f.reset(); }

            /// Runs `effects(L, R, n)` with their settings where they belong, then the filters and the level. Pan is left to
            /// the fader: read pan_at().
            template <class Effects>
            void process(float* L, float* R, size_t n, uint64_t pos, Effects&& effects) {
                if (empty()) { effects(L, R, n); return; }
                if (params_.empty()) effects(L, R, n);
                for (size_t done = 0; done < n;) {
                    const uint64_t at = pos + done, from = at - at % kStep;
                    const size_t m = std::min(n - done, static_cast<size_t>(from + kStep - at));
                    step(L + done, R + done, m, at, from, effects);
                    done += m;
                }
            }

        private:
            struct Param { fx::ParamRef ref; AutomationCurve curve; double before; };

            template <class Effects>
            void step(float* L, float* R, size_t n, uint64_t at, uint64_t from, Effects&& effects) {
                const double sec = static_cast<double>(from) / sr_;
                if (!params_.empty()) {
                    for (auto& p : params_) *p.ref.value = std::clamp(p.curve.at(sec), p.ref.min, p.ref.max);
                    effects(L, R, n);
                }
                if (!lowpass_.empty())  filter(low_, fx::FilterType::LowPass, std::max(30.0, lowpass_.at(sec)), 0.85, L, R, n);
                if (!highpass_.empty()) filter(high_, fx::FilterType::HighPass, std::max(20.0, highpass_.at(sec)), 0.7071, L, R, n);
                if (!gain_.empty()) {
                    const double a = gain_at(sec), slope = (gain_at(static_cast<double>(from + kStep) / sr_) - a) / static_cast<double>(kStep);
                    for (size_t i = 0; i < n; ++i) {
                        const float g = static_cast<float>(a + slope * static_cast<double>(at - from + i));
                        L[i] *= g;
                        R[i] *= g;
                    }
                }
            }

            void filter(fx::Biquad (&f)[2], fx::FilterType type, double hz, double q, float* L, float* R, size_t n) noexcept {
                const auto c = fx::design_biquad(type, sr_, std::min(hz, sr_ * 0.45), q);
                f[0].set(c);
                f[1].set(c);
                for (size_t i = 0; i < n; ++i) { L[i] = f[0].tick(L[i]); R[i] = f[1].tick(R[i]); }
            }

            int                sr_ = 44100;
            AutomationCurve    gain_, pan_, lowpass_, highpass_;
            std::vector<Param> params_;
            fx::Biquad         low_[2], high_[2];
        };

    } // namespace stream
} // namespace wauvio
