#pragma once

#include "common.hpp"
#include "filter.hpp"
#include "fx_effect.hpp"

namespace wauvio {
    namespace fx {
        namespace basic {
            // =============================================================================
            //  §16  DISTORTION
            // =============================================================================

            namespace distortion {
                /// Soft clip via hyperbolic tangent.  drive > 1 = more distortion.
                inline float soft_clip(float x, float drive = 2.0f) noexcept {
                    if (std::abs(drive) < 1e-6f) return x;
                    return std::tanh(x * drive) / std::tanh(drive);
                }

                /// Limiter curve: linear up to 80 % of `threshold`, then a smooth knee that never
                /// goes above `threshold`.
                inline float soft_limit(float x, float threshold) noexcept {
                    const float th   = std::max(0.05f, threshold);
                    const float knee = 0.8f * th;
                    const float a    = std::abs(x);
                    if (a <= knee) return x;
                    return std::copysign(knee + (th - knee) * std::tanh((a - knee) / (th - knee)), x);
                }
                inline void soft_limit(StereoBuffer& buf, float threshold) noexcept {
                    for (auto& s : buf.L) s = soft_limit(s, threshold);
                    for (auto& s : buf.R) s = soft_limit(s, threshold);
                }

                /// Hard clip at ±threshold.
                inline float hard_clip(float x, float threshold = 0.5f) noexcept {
                    if (threshold <= 1e-6f) return 0.0f;
                    return std::max(-threshold, std::min(threshold, x)) / threshold;
                }

                /// Asymmetric waveshaper: polynomial with tunable knee.
                ///   knee = 0.0 → linear; knee = 1.0 → maximum curvature
                inline float waveshaper(float x, float knee = 0.7f) noexcept {
                    // Cubic soft saturation with asymmetric bias
                    const float k     = knee * 3.0f;
                    const float abs_x = std::abs(x);
                    if (abs_x >= 1.0f) return (x > 0) ? 1.0f : -1.0f;
                    return x * (1.0f + k * (1.0f - abs_x));
                }

                /// Process a buffer in place with a chosen distortion function.
                inline void apply_soft_clip(Buffer& buf, float drive = 2.0f) {
                    if (drive <= 0.0f) return;
                    const float inv = 1.0f / std::tanh(drive);
                    for (auto& s : buf) s = std::tanh(s * drive) * inv;
                }

                inline void apply_hard_clip(Buffer& buf, float threshold = 0.5f) {
                    for (auto& s : buf) s = hard_clip(s, threshold);
                }

                inline void apply_waveshaper(Buffer& buf, float knee = 0.7f) {
                    for (auto& s : buf) s = waveshaper(s, knee);
                }
            }

            /// Unified Effect wrapper for core basic distortion modes (plugs into fx::Chain).
            class Distortion : public wauvio::fx::Effect {
            public:
                enum class Mode { SoftClip, HardClip, Waveshaper };
                Mode  mode  = Mode::SoftClip;
                float drive = 2.0f;   ///< drive (SoftClip), threshold (HardClip), or knee (Waveshaper)
                float mix   = 1.0f;

                std::string name() const override { return "BasicDistortion"; }
                void reset() override {}

                float tick(float x) const noexcept {
                    float y = x;
                    switch (mode) {
                        case Mode::SoftClip:   y = distortion::soft_clip(x, drive); break;
                        case Mode::HardClip:   y = distortion::hard_clip(x, drive); break;
                        case Mode::Waveshaper: y = distortion::waveshaper(x, drive); break;
                    }
                    const float m = std::clamp(mix, 0.0f, 1.0f);
                    return x * (1.0f - m) + y * m;
                }

                void process(float* L, float* R, size_t n) override {
                    for (size_t i = 0; i < n; ++i) {
                        L[i] = tick(L[i]);
                        R[i] = tick(R[i]);
                    }
                }
                void process(StereoBuffer& b, int sr = 0) { Effect::process(b, sr); }
                void process(Buffer& m, int sr = 0) { (void)sr; for (auto& s : m) s = tick(s); }
            };

            /// Unified Effect wrapper for core ParametricEQ (plugs into fx::Chain).
            class ParametricEQEffect : public wauvio::fx::Effect {
            public:
                wauvio::filter::ParametricEQ eq;

                ParametricEQEffect() = default;
                explicit ParametricEQEffect(wauvio::filter::ParametricEQ p) : eq(std::move(p)) {}

                std::string name() const override { return "ParametricEQ"; }
                void reset() override {
                    eq.reset();
                    eq_r_.reset();
                }

                void process(float* L, float* R, size_t n) override {
                    const int sr = sr_ > 0 ? sr_ : global_config().sample_rate;
                    eq.low_shelf.update_coeffs(sr);
                    eq.peak.update_coeffs(sr);
                    eq.high_shelf.update_coeffs(sr);
                    auto sync = [&](wauvio::filter::BiquadEQ& d, const wauvio::filter::BiquadEQ& s) {
                        d.type = s.type; d.freq_hz = s.freq_hz; d.gain_db = s.gain_db; d.Q = s.Q;
                        d.update_coeffs(sr);
                    };
                    sync(eq_r_.low_shelf, eq.low_shelf);
                    sync(eq_r_.peak, eq.peak);
                    sync(eq_r_.high_shelf, eq.high_shelf);
                    for (size_t i = 0; i < n; ++i) {
                        L[i] = eq.tick(L[i], sr);
                        R[i] = eq_r_.tick(R[i], sr);
                    }
                }
                void process(StereoBuffer& b, int sr = 0) { Effect::process(b, sr); }
                void process(Buffer& m, int sr = 0) { eq.process(m, sr); }

            private:
                wauvio::filter::ParametricEQ eq_r_;
            };

            // =============================================================================
            //  §17  DELAY LINE
            //  Feedback digital delay.  Supports tempo-synced delays (pass time_ms).
            // =============================================================================

            class DelayLine : public wauvio::fx::Effect {
            public:
                double time_ms  = 250.0;  ///< Delay time in milliseconds
                float  feedback = 0.4f;   ///< Feedback amount [0,1)
                float  wet      = 0.5f;   ///< Wet level
                float  dry      = 1.0f;   ///< Dry level

                std::string name() const override { return "BasicDelay"; }
                double tail_seconds() const override {
                    const double fb = std::clamp(static_cast<double>(std::fabs(feedback)), 0.0, 0.98);
                    if (fb < 1e-4) return time_ms * 0.001;
                    const double repeats = std::log(0.001) / std::log(fb);
                    return std::min(10.0, std::max(0.0, time_ms * 0.001 * repeats));
                }

                void init(int sample_rate = 0) {
                    if (sample_rate <= 0) sample_rate = global_config().sample_rate;
                    sr_   = sample_rate;
                    size_ = static_cast<size_t>(std::max(0.0, time_ms) * 0.001 * sample_rate) + 1;
                    buf_.assign(size_, 0.0f);
                    buf_r_.assign(size_, 0.0f);
                    head_   = 0;
                    head_r_ = 0;
                    prepared_ = true;
                }

                float tick(float x) noexcept {
                    if (buf_.empty() || size_ == 0) return x;
                    const float delayed = buf_[head_];
                    buf_[head_] = x + delayed * feedback;
                    head_ = (head_ + 1) % size_;
                    return x * dry + delayed * wet;
                }

                void process(float* L, float* R, size_t n) override {
                    const size_t want = static_cast<size_t>(std::max(0.0, time_ms) * 0.001 * sr_) + 1;
                    if (buf_.empty() || buf_r_.size() != want) init(sr_);
                    for (size_t i = 0; i < n; ++i) {
                        L[i] = tick(L[i]);
                        const float dr = buf_r_[head_r_];
                        buf_r_[head_r_] = R[i] + dr * feedback;
                        head_r_ = (head_r_ + 1) % size_;
                        R[i] = R[i] * dry + dr * wet;
                    }
                }

                void process(StereoBuffer& b, int sr = 0) { Effect::process(b, sr); }

                void process(Buffer& buf, int sample_rate = 0) {
                    if (buf_.empty() || (sample_rate > 0 && sample_rate != sr_)) init(sample_rate > 0 ? sample_rate : sr_);
                    for (auto& s : buf) s = tick(s);
                }

                void reset() noexcept override {
                    std::fill(buf_.begin(), buf_.end(), 0.0f);
                    std::fill(buf_r_.begin(), buf_r_.end(), 0.0f);
                    head_   = 0;
                    head_r_ = 0;
                }

            protected:
                void on_prepare() override { init(sr_); }

            private:
                std::vector<float> buf_;
                std::vector<float> buf_r_;
                size_t             head_   = 0;
                size_t             head_r_ = 0;
                size_t             size_   = 1;
            };

            // =============================================================================
            //  §18  REVERB  - Schroeder structure
            //  4 parallel feedback comb filters → 2 series allpass filters.
            //  Classic digital reverb suitable for atmospheric tails.
            // =============================================================================

            class Reverb : public wauvio::fx::Effect {
            public:
                float room_size = 0.8f;   ///< [0,1] - longer = larger room
                float damping   = 0.5f;   ///< [0,1] - higher = duller high frequencies
                float wet       = 0.3f;
                float dry       = 1.0f;

                std::string name() const override { return "BasicReverb"; }
                double tail_seconds() const override {
                    const double r = std::clamp(static_cast<double>(room_size), 0.0, 0.99);
                    return std::min(8.0, 0.4 + r * 3.2);
                }

                void init(int sample_rate = 0) {
                    if (sample_rate <= 0) sample_rate = global_config().sample_rate;
                    sr_ = sample_rate;
                    init_channel(ch_[0], sample_rate, 0);
                    init_channel(ch_[1], sample_rate, 23); // slight stereo decorrelation for R
                    prepared_ = true;
                }

                float tick(float x) noexcept {
                    return tick_channel(ch_[0], x);
                }

                void process(float* L, float* R, size_t n) override {
                    if (ch_[0].comb_buf[0].empty()) init(sr_);
                    for (size_t i = 0; i < n; ++i) {
                        L[i] = tick_channel(ch_[0], L[i]);
                        R[i] = tick_channel(ch_[1], R[i]);
                    }
                }

                void process(StereoBuffer& b, int sr = 0) { Effect::process(b, sr); }

                void process(Buffer& buf, int sample_rate = 0) {
                    if (ch_[0].comb_buf[0].empty() || (sample_rate > 0 && sample_rate != sr_))
                        init(sample_rate > 0 ? sample_rate : sr_);
                    for (auto& s : buf) s = tick(s);
                }

                void reset() noexcept override {
                    for (int c = 0; c < 2; ++c) {
                        for (int i = 0; i < 4; ++i) {
                            std::fill(ch_[c].comb_buf[i].begin(), ch_[c].comb_buf[i].end(), 0.0f);
                            ch_[c].comb_fb[i] = 0.0f;
                            ch_[c].comb_head[i] = 0;
                        }
                        for (int i = 0; i < 2; ++i) {
                            std::fill(ch_[c].ap_buf[i].begin(), ch_[c].ap_buf[i].end(), 0.0f);
                            ch_[c].ap_head[i] = 0;
                        }
                    }
                }

            protected:
                void on_prepare() override { init(sr_); }

            private:
                struct ChannelState {
                    std::vector<float> comb_buf[4];
                    int                comb_head[4] = {};
                    float              comb_fb[4]   = {};
                    std::vector<float> ap_buf[2];
                    int                ap_head[2]   = {};
                };

                static void init_channel(ChannelState& st, int sample_rate, int stereo_spread) {
                    static const int comb_ms[] = { 29, 37, 41, 43 };
                    for (int i = 0; i < 4; ++i) {
                        const int len = std::max(1, comb_ms[i] * sample_rate / 1000 + stereo_spread);
                        st.comb_buf[i].assign(static_cast<size_t>(len), 0.0f);
                        st.comb_head[i] = 0;
                        st.comb_fb[i]   = 0.0f;
                    }
                    static const int ap_ms[] = { 5, 13 };
                    for (int i = 0; i < 2; ++i) {
                        const int len = std::max(1, ap_ms[i] * sample_rate / 1000 + stereo_spread / 2);
                        st.ap_buf[i].assign(static_cast<size_t>(len), 0.0f);
                        st.ap_head[i] = 0;
                    }
                }

                float tick_channel(ChannelState& st, float x) const noexcept {
                    if (st.comb_buf[0].empty()) return x;
                    float comb_out = 0.0f;
                    const float damp = std::clamp(damping, 0.0f, 1.0f);
                    const float room = std::clamp(room_size, 0.0f, 0.999f);
                    for (int i = 0; i < 4; ++i) {
                        auto& cb = st.comb_buf[i];
                        const float delayed  = cb[static_cast<size_t>(st.comb_head[i])];
                        const float dampened = st.comb_fb[i] * damp + delayed * (1.0f - damp);
                        st.comb_fb[i]        = dampened;
                        cb[static_cast<size_t>(st.comb_head[i])] = x + dampened * room;
                        st.comb_head[i]      = (st.comb_head[i] + 1) % static_cast<int>(cb.size());
                        comb_out            += delayed;
                    }
                    comb_out *= 0.25f;

                    float ap_in = comb_out;
                    for (int i = 0; i < 2; ++i) {
                        auto& ab = st.ap_buf[i];
                        const float v   = ab[static_cast<size_t>(st.ap_head[i])];
                        const float out = -ap_in + v;
                        ab[static_cast<size_t>(st.ap_head[i])] = ap_in + v * 0.5f;
                        st.ap_head[i]   = (st.ap_head[i] + 1) % static_cast<int>(ab.size());
                        ap_in           = out;
                    }
                    return x * dry + ap_in * wet;
                }

                mutable ChannelState ch_[2];
            };

            // =============================================================================
            //  §19  CHORUS
            //  Modulated delay line that creates pitch/timbre widening.
            //  Uses an LFO to vary delay time, detuning copies of the signal slightly.
            // =============================================================================

            class Chorus : public wauvio::fx::Effect {
            public:
                double rate_hz    = 0.5;    ///< LFO rate
                double depth_ms   = 1.5;    ///< Modulation depth in ms
                double delay_ms   = 8.0;    ///< Centre delay time in ms
                float  wet        = 0.5f;
                float  dry        = 1.0f;

                std::string name() const override { return "BasicChorus"; }

                void init(int sample_rate = 0) {
                    if (sample_rate <= 0) sample_rate = global_config().sample_rate;
                    sr_        = sample_rate;
                    max_delay_ = static_cast<size_t>((delay_ms + depth_ms * 2.0) * 0.001 * sr_) + 2;
                    buf_.assign(max_delay_, 0.0f);
                    buf_r_.assign(max_delay_, 0.0f);
                    head_        = 0;
                    head_r_      = 0;
                    lfo_phase_   = 0.0;
                    lfo_phase_r_ = PI * 0.5; // quadrature stereo spread
                    prepared_    = true;
                }

                float tick(float x) noexcept {
                    return tick_chan(buf_, head_, lfo_phase_, x);
                }

                void process(float* L, float* R, size_t n) override {
                    if (buf_.empty()) init(sr_);
                    for (size_t i = 0; i < n; ++i) {
                        L[i] = tick_chan(buf_, head_, lfo_phase_, L[i]);
                        R[i] = tick_chan(buf_r_, head_r_, lfo_phase_r_, R[i]);
                    }
                }

                void process(StereoBuffer& b, int sr = 0) { Effect::process(b, sr); }

                void process(Buffer& buf, int sample_rate = 0) {
                    if (buf_.empty() || (sample_rate > 0 && sample_rate != sr_)) init(sample_rate > 0 ? sample_rate : sr_);
                    for (auto& s : buf) s = tick(s);
                }

                void reset() noexcept override {
                    std::fill(buf_.begin(), buf_.end(), 0.0f);
                    std::fill(buf_r_.begin(), buf_r_.end(), 0.0f);
                    head_        = 0;
                    head_r_      = 0;
                    lfo_phase_   = 0.0;
                    lfo_phase_r_ = PI * 0.5;
                }

            protected:
                void on_prepare() override { init(sr_); }

            private:
                float tick_chan(std::vector<float>& b, size_t& hd, double& ph, float x) noexcept {
                    if (b.size() < 2 || max_delay_ < 2) return x;
                    b[hd] = x;

                    ph += TWO_PI * rate_hz / sr_;
                    if (ph >= TWO_PI) ph -= TWO_PI;

                    const double mod    = depth_ms * 0.001 * sr_ * std::sin(ph);
                    const double delay  = std::clamp(delay_ms * 0.001 * sr_ + mod, 0.0, static_cast<double>(max_delay_ - 2));
                    const size_t d_int  = static_cast<size_t>(delay);
                    const float  frac   = static_cast<float>(delay - static_cast<double>(d_int));

                    const size_t i0 = (hd + max_delay_ - d_int)     % max_delay_;
                    const size_t i1 = (hd + max_delay_ - d_int - 1) % max_delay_;
                    const float  delayed = b[i0] * (1.0f - frac) + b[i1] * frac;

                    hd = (hd + 1) % max_delay_;
                    return x * dry + delayed * wet;
                }

                std::vector<float> buf_;
                std::vector<float> buf_r_;
                size_t             head_        = 0;
                size_t             head_r_      = 0;
                size_t             max_delay_   = 1;
                double             lfo_phase_   = 0.0;
                double             lfo_phase_r_ = PI * 0.5;
            };

            // =============================================================================
            //  §19b  FLANGER
            //  Short modulated delay (0.1–10 ms) mixed with the dry signal, creating
            //  comb-filter notches that sweep with the LFO.  Feedback intensifies the
            //  metallic/jet-plane sweep.
            // =============================================================================

            class Flanger : public wauvio::fx::Effect {
            public:
                double rate_hz   = 0.25;   ///< LFO rate
                double depth_ms  = 2.0;    ///< Modulation depth in ms
                double delay_ms  = 3.0;    ///< Centre delay time in ms (keep < 10 ms)
                float  feedback  = 0.5f;   ///< Feedback amount [-1, 1]; negative = through-zero
                float  wet       = 0.5f;
                float  dry       = 1.0f;

                std::string name() const override { return "BasicFlanger"; }

                void init(int sample_rate = 0) {
                    if (sample_rate <= 0) sample_rate = global_config().sample_rate;
                    sr_ = sample_rate;
                    max_delay_ = static_cast<size_t>((delay_ms + depth_ms) * 0.001 * sr_) + 2;
                    buf_.assign(max_delay_, 0.0f);
                    buf_r_.assign(max_delay_, 0.0f);
                    head_        = 0;
                    head_r_      = 0;
                    lfo_phase_   = 0.0;
                    lfo_phase_r_ = PI * 0.5;
                    prepared_    = true;
                }

                float tick(float x) noexcept {
                    return tick_chan(buf_, head_, lfo_phase_, x);
                }

                void process(float* L, float* R, size_t n) override {
                    if (buf_.empty()) init(sr_);
                    for (size_t i = 0; i < n; ++i) {
                        L[i] = tick_chan(buf_, head_, lfo_phase_, L[i]);
                        R[i] = tick_chan(buf_r_, head_r_, lfo_phase_r_, R[i]);
                    }
                }

                void process(StereoBuffer& b, int sr = 0) { Effect::process(b, sr); }

                void process(Buffer& buf, int sample_rate = 0) {
                    if (buf_.empty() || (sample_rate > 0 && sample_rate != sr_)) init(sample_rate > 0 ? sample_rate : sr_);
                    for (auto& s : buf) s = tick(s);
                }

                void reset() noexcept override {
                    std::fill(buf_.begin(), buf_.end(), 0.0f);
                    std::fill(buf_r_.begin(), buf_r_.end(), 0.0f);
                    head_        = 0;
                    head_r_      = 0;
                    lfo_phase_   = 0.0;
                    lfo_phase_r_ = PI * 0.5;
                }

            protected:
                void on_prepare() override { init(sr_); }

            private:
                float tick_chan(std::vector<float>& b, size_t& hd, double& ph, float x) noexcept {
                    if (b.size() < 2 || max_delay_ < 2) return x;
                    ph += TWO_PI * rate_hz / sr_;
                    if (ph >= TWO_PI) ph -= TWO_PI;

                    const double mod   = depth_ms * 0.001 * sr_ * std::sin(ph);
                    const double delay = std::clamp(delay_ms * 0.001 * sr_ + mod, 0.0, static_cast<double>(max_delay_ - 2));
                    const size_t d_int = static_cast<size_t>(delay);
                    const float  frac  = static_cast<float>(delay - static_cast<double>(d_int));

                    const size_t i0 = (hd + max_delay_ - d_int)     % max_delay_;
                    const size_t i1 = (hd + max_delay_ - d_int - 1) % max_delay_;
                    const float  delayed = b[i0] * (1.0f - frac) + b[i1] * frac;

                    b[hd] = x + delayed * feedback;
                    hd = (hd + 1) % max_delay_;

                    return x * dry + delayed * wet;
                }

                std::vector<float> buf_;
                std::vector<float> buf_r_;
                size_t             head_        = 0;
                size_t             head_r_      = 0;
                size_t             max_delay_   = 1;
                double             lfo_phase_   = 0.0;
                double             lfo_phase_r_ = PI * 0.5;
            };

            // =============================================================================
            //  §19c  PHASER
            //  N all-pass stages whose centre frequency is modulated by an LFO.
            //  The phase-shifted signal is mixed with dry, creating notches that sweep
            //  through the spectrum — smoother and more musical than flanging.
            //  Default: 4 stages (classic phaser); 8 stages = richer sweep.
            // =============================================================================

            class Phaser : public wauvio::fx::Effect {
            public:
                int    stages   = 4;       ///< Number of all-pass stages (2, 4, 6, 8 …)
                double rate_hz  = 0.5;     ///< LFO rate
                double depth    = 0.9;     ///< LFO depth [0, 1]
                double base_hz  = 400.0;   ///< Lowest sweep frequency
                double range_hz = 1600.0;  ///< Frequency range of the sweep
                float  feedback = 0.4f;    ///< Feedback amount [0, 1)
                float  wet      = 0.5f;
                float  dry      = 1.0f;

                std::string name() const override { return "BasicPhaser"; }

                void init(int sample_rate = 0) {
                    if (sample_rate <= 0) sample_rate = global_config().sample_rate;
                    sr_ = sample_rate;
                    const size_t ns = static_cast<size_t>(std::max(0, stages));
                    a_.assign(ns, 0.0f);
                    z_.assign(ns, 0.0f);
                    z_r_.assign(ns, 0.0f);
                    lfo_phase_   = 0.0;
                    lfo_phase_r_ = PI * 0.5;
                    fb_sample_   = 0.0f;
                    fb_sample_r_ = 0.0f;
                    prepared_    = true;
                }

                float tick(float x) noexcept {
                    return tick_chan(z_, fb_sample_, lfo_phase_, x);
                }

                void process(float* L, float* R, size_t n) override {
                    if (a_.empty()) init(sr_);
                    for (size_t i = 0; i < n; ++i) {
                        L[i] = tick_chan(z_, fb_sample_, lfo_phase_, L[i]);
                        R[i] = tick_chan(z_r_, fb_sample_r_, lfo_phase_r_, R[i]);
                    }
                }

                void process(StereoBuffer& b, int sr = 0) { Effect::process(b, sr); }

                void process(Buffer& buf, int sample_rate = 0) {
                    if (a_.empty() || (sample_rate > 0 && sample_rate != sr_)) init(sample_rate > 0 ? sample_rate : sr_);
                    for (auto& s : buf) s = tick(s);
                }

                void reset() noexcept override {
                    std::fill(z_.begin(), z_.end(), 0.0f);
                    std::fill(z_r_.begin(), z_r_.end(), 0.0f);
                    fb_sample_   = 0.0f;
                    fb_sample_r_ = 0.0f;
                    lfo_phase_   = 0.0;
                    lfo_phase_r_ = PI * 0.5;
                }

            protected:
                void on_prepare() override { init(sr_); }

            private:
                float tick_chan(std::vector<float>& z, float& fb, double& ph, float x) noexcept {
                    ph += TWO_PI * rate_hz / sr_;
                    if (ph >= TWO_PI) ph -= TWO_PI;

                    // Sweep: map LFO [-1,1] → [base_hz, base_hz + range_hz]
                    const double lfo = 0.5 * (1.0 + std::sin(ph));
                    const double fc  = std::clamp(base_hz + depth * range_hz * lfo, 1.0, 0.49 * static_cast<double>(sr_));
                    // First-order all-pass coefficient
                    const double t   = std::tan(PI * fc / sr_);
                    const float  kf  = static_cast<float>((t - 1.0) / (t + 1.0));

                    const int n_stages = static_cast<int>(std::min<size_t>(
                        static_cast<size_t>(std::max(0, stages)), std::min(a_.size(), z.size())));
                    if (n_stages == 0) return x;

                    float s = x + fb * feedback;
                    for (int i = 0; i < n_stages; ++i) {
                        float out = kf * s + z[static_cast<size_t>(i)];
                        z[static_cast<size_t>(i)] = s - kf * out;
                        s = out;
                    }
                    fb = s;
                    return x * dry + s * wet;
                }

                std::vector<float> a_;
                std::vector<float> z_;
                std::vector<float> z_r_;
                float              fb_sample_   = 0.0f;
                float              fb_sample_r_ = 0.0f;
                double             lfo_phase_   = 0.0;
                double             lfo_phase_r_ = PI * 0.5;
            };

            // =============================================================================
            //  §21  SIDECHAIN COMPRESSOR
            //  Ducker: attenuates `target` buffer based on an envelope follower applied
            //  to the `trigger` buffer.  Classic pumping / sidechaining effect.
            // =============================================================================

            class SidechainCompressor {
            public:
                float attack_ms   = 1.0f;    ///< Envelope follower attack  (ms)
                float release_ms  = 100.0f;  ///< Envelope follower release (ms)
                float strength    = 0.9f;    ///< Duck depth [0=no effect, 1=full silence]
                float threshold   = 0.05f;   ///< RMS level above which ducking begins

                /// Apply sidechain ducking: modulate `target` using envelope of `trigger`.
                /// Both buffers must have the same length.
                void apply(Buffer& target, const Buffer& trigger, int sample_rate = 0) const {
                    if (sample_rate <= 0) sample_rate = global_config().sample_rate;
                    const float att_coef = std::exp(-1.0f / (std::max(attack_ms,  0.01f) * 0.001f * sample_rate));
                    const float rel_coef = std::exp(-1.0f / (std::max(release_ms, 0.01f) * 0.001f * sample_rate));
                    const float thr = std::min(threshold, 0.9999f);
                    const float inv_span = 1.0f / (1.0f - thr);

                    const size_t n = std::min(target.size(), trigger.size());
                    float env = 0.0f;
                    for (size_t i = 0; i < n; ++i) {
                        const float level = std::abs(trigger[i]);
                        env = (level > env) ? att_coef * env + (1.0f - att_coef) * level
                                            : rel_coef * env + (1.0f - rel_coef) * level;
                        const float duck = (env > thr)
                            ? 1.0f - strength * std::min(1.0f, (env - thr) * inv_span)
                            : 1.0f;
                        target[i] *= duck;
                    }
                }

                /// Stereo version - applies same gain reduction to both channels.
                void apply(StereoBuffer& target, const Buffer& trigger, int sample_rate = 0) const {
                    if (sample_rate <= 0) sample_rate = global_config().sample_rate;
                    const float att_coef = std::exp(-1.0f / (std::max(attack_ms,  0.01f) * 0.001f * sample_rate));
                    const float rel_coef = std::exp(-1.0f / (std::max(release_ms, 0.01f) * 0.001f * sample_rate));
                    const float thr = std::min(threshold, 0.9999f);
                    const float inv_span = 1.0f / (1.0f - thr);
                    const size_t n = std::min({target.L.size(), target.R.size(), trigger.size()});
                    float env = 0.0f;
                    for (size_t i = 0; i < n; ++i) {
                        const float level = std::abs(trigger[i]);
                        env = (level > env) ? att_coef * env + (1.0f - att_coef) * level
                                            : rel_coef * env + (1.0f - rel_coef) * level;
                        const float duck = (env > thr)
                            ? 1.0f - strength * std::min(1.0f, (env - thr) * inv_span)
                            : 1.0f;
                        target.L[i] *= duck;
                        target.R[i] *= duck;
                    }
                }
            };
        } // namespace basic

        // Unified aliases so basic effects are first-class citizens directly in wauvio::fx
        using BasicDistortion   = basic::Distortion;
        using BasicParametricEQ = basic::ParametricEQEffect;
        using BasicDelay        = basic::DelayLine;
        using BasicReverb       = basic::Reverb;
        using BasicChorus       = basic::Chorus;
        using BasicFlanger      = basic::Flanger;
        using BasicPhaser       = basic::Phaser;
    } // namespace fx
} // namespace wauvio
