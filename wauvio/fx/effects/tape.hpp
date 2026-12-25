#pragma once
#include "modulation.hpp"
#include "saturation.hpp"

#include <array>

namespace wauvio {
    namespace fx {
        namespace tape_detail {
            /// The uneven speed of a tape or a record: a few slow sines that never line up. next() returns the delay
            /// (in samples) that bends the pitch by at most the given cents.
            class Drift {
            public:
                static constexpr int N = 6;
                void set(int i, double hz, double cents, double sr) noexcept {
                    const double w = TWO_PI * hz / sr;
                    amp_[i] = (std::pow(2.0, std::max(0.0, cents) / 1200.0) - 1.0) / w;
                    ds_[i] = std::sin(w); dc_[i] = std::cos(w);
                }
                /// The largest delay next() can return, in either direction.
                double reach() const noexcept { double r = 0.0; for (double a : amp_) r += a; return r; }
                void reset() noexcept { for (int i = 0; i < N; ++i) { s_[i] = std::sin(1.7 * i); c_[i] = std::cos(1.7 * i); } }
                double next() noexcept {
                    double d = 0.0;
                    for (int i = 0; i < N; ++i) {
                        d += amp_[i] * s_[i];
                        const double s = s_[i] * dc_[i] + c_[i] * ds_[i];
                        c_[i] = c_[i] * dc_[i] - s_[i] * ds_[i];
                        s_[i] = s;
                    }
                    return d;
                }
            private:
                double amp_[N] = {}, s_[N] = {}, c_[N] = {}, ds_[N] = {}, dc_[N] = {};
            };

            /// What tape and vinyl share: play the sound back at an uneven speed through a soft, dark medium.
            /// Everything runs at twice the sample rate, so the wobble doesn't dull the highs and the drive doesn't alias.
            class Medium {
            public:
                Drift drift;

                static double level_match(double drive) noexcept { return drive > 1e-9 ? kLevel / std::tanh(kLevel * drive) : 1.0; }

                void reset() {
                    for (int c = 0; c < 2; ++c) {
                        os_[c].prepare(2);
                        line_[c].init(2 * static_cast<size_t>(centre_ + drift.reach()) + 16);
                        dry_[c].init(latency() + 8);
                        for (auto& f : filter_[c]) f.reset();
                    }
                    drift.reset();
                }
                /// Call after drift.set(): the delay has to be long enough for the wobble.
                size_t latency() const noexcept { return static_cast<size_t>(centre_) + Oversampler1::latency_for(2); }
                void measure() noexcept { centre_ = std::ceil(drift.reach()) + 3.0; }

                /// `filters` run on the oversampled signal: [0] before the drive, the others after it.
                template <size_t F>
                void process(float* L, float* R, size_t n, double drive, const std::array<BiquadCoef, F>& filters) {
                    static_assert(F >= 1 && F <= 4, "Medium: 1..4 filters");
                    wobble_.resize(n + 1);
                    if (n > 0) wobble_[0] = last_;
                    for (size_t i = 0; i < n; ++i) wobble_[i + 1] = drift.next();
                    const double makeup = level_match(drive);
                    float* ch[2] = { L, R };
                    for (int c = 0; c < 2; ++c) {
                        for (size_t f = 0; f < F; ++f) filter_[c][f].set(filters[f]);
                        dry_out_[c].resize(n);
                        const size_t lat = latency();
                        for (size_t i = 0; i < n; ++i) { dry_[c].push(ch[c][i]); dry_out_[c][i] = dry_[c].read_int(lat + 1); }
                        size_t at = 0;      // position in this block, in oversampled samples
                        os_[c].process(ch[c], ch[c], n, [&](float* hi, size_t m) {
                            for (size_t j = 0; j < m; ++j, ++at) {
                                const double w0 = wobble_[at / 2], w1 = wobble_[at / 2 + 1];
                                line_[c].push(hi[j]);
                                double x = line_[c].read(1.0 + 2.0 * centre_ + (at & 1 ? w0 + w1 : 2.0 * w0));
                                x = filter_[c][0].tick(static_cast<float>(x));
                                if (drive > 1e-9) x = std::tanh(x * drive) * makeup;
                                for (size_t f = 1; f < F; ++f) x = filter_[c][f].tick(static_cast<float>(x));
                                hi[j] = static_cast<float>(x);
                            }
                        });
                    }
                    if (n > 0) last_ = wobble_[n];
                }
                float dry(int c, size_t i) const noexcept { return dry_out_[c][i]; }
                void start() noexcept { last_ = drift.next(); }

            private:
                static constexpr double kLevel = 0.25;      // a signal around this level keeps its loudness at any drive
                Oversampler1 os_[2];
                FracDelay line_[2], dry_[2];
                Biquad filter_[2][4];
                std::vector<double> wobble_;
                std::vector<float> dry_out_[2];
                double centre_ = 3.0, last_ = 0.0;
            };
        }

        // ----------------------------------------------------------------------------
        //  Tape - a cassette or an old reel: the pitch drifts, loud and bright sounds get
        //  soft and round, the bass thickens, and there is a little hiss.
        // ----------------------------------------------------------------------------
        class Tape : public Effect {
        public:
            double wow_cents     = 7.0;      ///< slow pitch drift, up to this many cents: 3 = subtle, 7 = lo-fi, 25 = broken. 0 = off
            double flutter_cents = 2.5;      ///< fast pitch shiver. 0 = off
            double drive_db      = 8.0;      ///< how hard the tape is hit; the loudness stays about the same. -60 or less = no saturation
            double bump_db       = 2.0;      ///< bass lift around 80 Hz
            double tone_hz       = 11000.0;  ///< the tape loses the highs above this
            double hiss_db       = -62.0;    ///< level of the hiss. -120 or less = off
            double dropouts      = 0.0;      ///< 0..1: how often worn spots make the sound dip for a moment
            double mix           = 1.0;      ///< below 1, the dry sound is blended in; with wow, that sounds like a chorus
            double output_db     = 0.0;
            uint64_t seed        = 1;        ///< for the hiss and the dropouts

            std::string name() const override { return "Tape"; }
            bool   keeps_watermark() const override { return false; }
            size_t latency_samples() const override { tape_detail::Medium m; set_drift(m); return m.latency(); }

            void reset() override {
                set_drift(medium_);
                medium_.reset(); medium_.start();
                wow_ = wow_cents; flutter_ = flutter_cents;
                hiss_rng_.reseed(seed); drop_rng_.reseed(seed ^ 0xD20Full);
                for (int c = 0; c < 2; ++c) { hiss_[c].reset(); dull_[c] = 0.0f; }
                wait_ = -1; dip_ = len_ = 0;
            }

            using Effect::process;
            void process(float* L, float* R, size_t n) override {
                if (n == 0) return;
                if (wow_cents != wow_ || flutter_cents != flutter_) reset();
                ScopedFlushDenormals ftz_guard;
                const double hi = 2.0 * sr_, tone = tone_hz > 0.0 ? std::min(tone_hz, 0.45 * sr_) : 0.45 * sr_;
                const double drive = drive_db > -60.0 ? db_to_lin(drive_db) : 0.0;
                // Highs are lifted into the drive and lowered again after it, so they saturate first, as on tape.
                const std::array<BiquadCoef, 4> filters = {
                    design_biquad(FilterType::HighShelf, hi, 4000.0, 0.7071, 6.0), design_biquad(FilterType::HighShelf, hi, 4000.0, 0.7071, -6.0),
                    design_biquad(FilterType::Peak, hi, 80.0, 0.8, bump_db),       design_biquad(FilterType::LowPass, hi, tone, 0.62) };
                medium_.process(L, R, n, drive, filters);

                const BiquadCoef hc = design_biquad(FilterType::HighPass, sr_, 1200.0, 0.5);
                hiss_[0].set(hc); hiss_[1].set(hc);
                const double hiss = hiss_db > -120.0 ? db_to_lin(hiss_db) : 0.0;
                const double worn = std::clamp(dropouts, 0.0, 1.0), wet = std::clamp(mix, 0.0, 1.0), out = db_to_lin(output_db);
                const float dull = static_cast<float>(1.0 - std::exp(-TWO_PI * 1800.0 / sr_));
                float* ch[2] = { L, R };
                for (size_t i = 0; i < n; ++i) {
                    const double dip = worn > 0.0 ? dropout(worn) : 0.0;
                    for (int c = 0; c < 2; ++c) {
                        double x = ch[c][i];
                        dull_[c] += dull * (static_cast<float>(x) - dull_[c]);
                        if (dip > 0.0) x = (x + dip * (dull_[c] - x)) * (1.0 - 0.6 * dip);
                        if (hiss > 0.0) x += hiss * hiss_[c].tick(static_cast<float>(hiss_rng_.gaussian()));
                        ch[c][i] = static_cast<float>((1.0 - wet) * medium_.dry(c, i) + wet * out * x);
                    }
                }
            }

        private:
            void set_drift(tape_detail::Medium& m) const {
                static constexpr double hz[6]    = { 0.43, 0.71, 1.27, 6.3, 8.9, 12.1 };
                static constexpr double share[6] = { 0.5, 0.3, 0.2, 0.45, 0.35, 0.2 };
                for (int i = 0; i < 6; ++i) m.drift.set(i, hz[i], share[i] * std::clamp(i < 3 ? wow_cents : flutter_cents, 0.0, 200.0), sr_);
                m.measure();
            }
            /// Depth (0..1) of the current dip.
            double dropout(double worn) {
                if (dip_ < len_) return deep_ * 0.5 * (1.0 - std::cos(TWO_PI * static_cast<double>(dip_++) / static_cast<double>(len_)));
                if (wait_ < 0) wait_ = static_cast<long long>(-std::log(std::max(1e-9, 1.0 - drop_rng_.uniform())) * sr_ / (0.2 + 2.3 * worn));
                if (wait_-- > 0) return 0.0;
                dip_ = 0; len_ = static_cast<long long>((0.05 + 0.2 * drop_rng_.uniform()) * sr_);
                deep_ = (0.35 + 0.65 * drop_rng_.uniform()) * (0.5 + 0.5 * worn);
                return 0.0;
            }

            tape_detail::Medium medium_;
            double wow_ = 0.0, flutter_ = 0.0, deep_ = 0.0;
            Rng    hiss_rng_, drop_rng_;
            Biquad hiss_[2];
            float  dull_[2] = { 0, 0 };
            long long wait_ = -1, dip_ = 0, len_ = 0;
        };

        // ----------------------------------------------------------------------------
        //  Vinyl - an old record: crackle, dust pops, surface noise, rumble, and a slight
        //  pitch swing once per turn.
        // ----------------------------------------------------------------------------
        class Vinyl : public Effect {
        public:
            double crackle    = 0.4;       ///< 0..1: how much it crackles
            double pops       = 0.3;       ///< 0..1: how often there is a louder pop
            double scratch    = 0.0;       ///< 0..1: level of a scratch that ticks once per turn
            double noise_db   = -54.0;     ///< surface noise. -120 or less = off
            double rumble_db  = -60.0;     ///< low rumble of the turntable. -120 or less = off
            double warp_cents = 4.0;       ///< pitch swing of a bent record, once per turn. 0 = off
            double drive_db   = 4.0;       ///< soft distortion of the needle; the loudness stays about the same. -60 or less = none
            double lowcut_hz  = 40.0;      ///< 0 = off
            double tone_hz    = 9000.0;    ///< the record loses the highs above this
            double width      = 0.7;       ///< stereo width of the music: 0 = an old mono record, 1 = unchanged
            double rpm        = 33.333;    ///< 33.333, 45 or 78
            double mix        = 1.0;       ///< below 1, the dry sound is blended in; lower it only with warp_cents = 0
            double output_db  = 0.0;
            uint64_t seed     = 1;         ///< another seed is another record

            std::string name() const override { return "Vinyl"; }
            bool   keeps_watermark() const override { return false; }
            size_t latency_samples() const override { tape_detail::Medium m; set_drift(m); return m.latency(); }

            void reset() override {
                set_drift(medium_);
                medium_.reset(); medium_.start();
                warp_ = warp_cents; rpm_ = rpm;
                noise_rng_.reseed(seed); click_rng_.reseed(seed ^ 0xC11Cull);
                for (int c = 0; c < 2; ++c) { hiss_[c].reset(); cut_[c].reset(); }
                rumble_[0].reset(); rumble_[1].reset();
                for (Click& k : clicks_) k.left = 0;
                turn_ = 0.35;
            }

            using Effect::process;
            void process(float* L, float* R, size_t n) override {
                if (n == 0) return;
                if (warp_cents != warp_ || rpm != rpm_) reset();
                ScopedFlushDenormals ftz_guard;
                const double hi = 2.0 * sr_, tone = tone_hz > 0.0 ? std::min(tone_hz, 0.45 * sr_) : 0.45 * sr_;
                const double drive = drive_db > -60.0 ? db_to_lin(drive_db) : 0.0;
                const std::array<BiquadCoef, 2> filters = { BiquadCoef{}, design_biquad(FilterType::LowPass, hi, tone, 0.62) };
                medium_.process(L, R, n, drive, filters);

                const bool use_cut = lowcut_hz > 1.0;
                for (int c = 0; c < 2; ++c) {
                    if (use_cut) cut_[c].set(design_biquad(FilterType::HighPass, sr_, lowcut_hz, 0.7071));
                    hiss_[c].set(design_biquad(FilterType::BandPass, sr_, 2500.0, 0.35));
                }
                rumble_[0].set(design_biquad(FilterType::LowPass, sr_, 45.0, 0.9)); rumble_[1].set(design_biquad(FilterType::HighPass, sr_, 22.0, 0.7071));
                const double hiss   = noise_db  > -120.0 ? db_to_lin(noise_db) * 1.4 : 0.0;
                const double rumble = rumble_db > -120.0 ? db_to_lin(rumble_db) * std::sqrt(sr_ / 60.0) : 0.0;   // back to its level after the narrow filter
                const double dust = std::clamp(crackle, 0.0, 1.0), pop = std::clamp(pops, 0.0, 1.0), tick = std::clamp(scratch, 0.0, 1.0);
                const double dust_chance = (dust > 0.0 ? 3.0 + 45.0 * dust * dust : 0.0) / sr_, pop_chance = 0.9 * pop / sr_;
                const double turn = std::clamp(rpm, 1.0, 200.0) / 60.0 / sr_, side = std::max(0.0, width);
                const double wet = std::clamp(mix, 0.0, 1.0), out = db_to_lin(output_db);
                for (size_t i = 0; i < n; ++i) {
                    double l = L[i], r = R[i];
                    if (use_cut) { l = cut_[0].tick(static_cast<float>(l)); r = cut_[1].tick(static_cast<float>(r)); }
                    const double m = 0.5 * (l + r), s = 0.5 * (l - r) * side;
                    l = m + s; r = m - s;
                    if (hiss > 0.0) { l += hiss * hiss_[0].tick(static_cast<float>(noise_rng_.gaussian())); r += hiss * hiss_[1].tick(static_cast<float>(noise_rng_.gaussian())); }
                    if (rumble > 0.0) { const double low = rumble * rumble_[1].tick(rumble_[0].tick(static_cast<float>(noise_rng_.gaussian()))); l += low; r += low; }

                    if (dust_chance > 0.0 && click_rng_.uniform() < dust_chance) {      // most specks are faint, a few stand out
                        const double u = click_rng_.uniform();
                        click((0.009 + 0.11 * u * u * u * u) * (0.5 + 0.8 * dust), 1800.0 + 5200.0 * click_rng_.uniform(), 0.08 + 0.25 * click_rng_.uniform());
                    }
                    if (pop_chance > 0.0 && click_rng_.uniform() < pop_chance)
                        click(0.07 + 0.11 * click_rng_.uniform(), 500.0 + 900.0 * click_rng_.uniform(), 0.6 + 0.9 * click_rng_.uniform());
                    turn_ += turn;
                    if (turn_ >= 1.0) { turn_ -= 1.0; if (tick > 0.0) click(0.16 * tick, 1300.0, 0.5); }
                    for (Click& k : clicks_) {
                        if (k.left == 0) continue;
                        --k.left;
                        const double v = k.level * k.s;
                        l += v * k.gl; r += v * k.gr;
                        const double ns = (k.s * k.dc + k.c * k.ds) * k.fall;
                        k.c = (k.c * k.dc - k.s * k.ds) * k.fall; k.s = ns;
                    }
                    L[i] = static_cast<float>((1.0 - wet) * medium_.dry(0, i) + wet * out * l);
                    R[i] = static_cast<float>((1.0 - wet) * medium_.dry(1, i) + wet * out * r);
                }
            }

        private:
            /// One speck of dust: a very short ringing tick somewhere between left and right.
            struct Click { double level = 0, s = 0, c = 0, ds = 0, dc = 0, fall = 0, gl = 0, gr = 0; int left = 0; };

            void click(double level, double hz, double ms) {
                Click* k = &clicks_[0];
                for (Click& other : clicks_) if (other.left < k->left) k = &other;      // a free slot, or the one closest to its end
                const double w = TWO_PI * std::min(hz, 0.4 * sr_) / sr_, side = 0.6 * click_rng_.bipolar();
                k->level = click_rng_.uniform() < 0.5 ? -level : level;
                k->s = 0.0; k->c = 1.0; k->ds = std::sin(w); k->dc = std::cos(w);
                k->fall = std::exp(-1000.0 / (ms * sr_));
                k->gl = std::min(1.0, 1.0 - side); k->gr = std::min(1.0, 1.0 + side);
                k->left = std::max(1, static_cast<int>(ms * 0.009 * sr_));              // about -78 dB
            }
            void set_drift(tape_detail::Medium& m) const {
                const double turn = std::clamp(rpm, 1.0, 200.0) / 60.0, cents = std::clamp(warp_cents, 0.0, 200.0);
                m.drift.set(0, turn, 0.8 * cents, sr_); m.drift.set(1, 2.0 * turn, 0.2 * cents, sr_);
                for (int i = 2; i < tape_detail::Drift::N; ++i) m.drift.set(i, 1.0, 0.0, sr_);
                m.measure();
            }

            tape_detail::Medium medium_;
            double warp_ = 0.0, rpm_ = 0.0, turn_ = 0.0;
            Rng    noise_rng_, click_rng_;
            Biquad hiss_[2], cut_[2], rumble_[2];
            std::array<Click, 24> clicks_;
        };
    }
}
