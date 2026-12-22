#pragma once

#include "../core/common.hpp"
#include "fft.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace wauvio {
    namespace analyze {

        // =====================================================================
        //  Metering & ITU-R BS.1770 Loudness (Real-Time + Offline)
        // =====================================================================

        namespace detail {
            inline double amp_to_db(double a) noexcept {
                return (a > 1e-6) ? (20.0 * std::log10(a)) : -120.0;
            }

            inline double mean_sq_to_lufs(double z) noexcept {
                return (z > 1e-12) ? (-0.691 + 10.0 * std::log10(z)) : -120.0;
            }

            struct BiquadDF2T {
                double b0 = 1.0, b1 = 0.0, b2 = 0.0, a1 = 0.0, a2 = 0.0;
                double z1 = 0.0, z2 = 0.0;

                void reset() noexcept { z1 = 0.0; z2 = 0.0; }
                double tick(double x) noexcept {
                    const double y = b0 * x + z1;
                    z1 = b1 * x - a1 * y + z2;
                    z2 = b2 * x - a2 * y;
                    return y;
                }
            };

            /// Standalone ITU-R BS.1770 K-weighting filter (no dependency on wauvio/fx/).
            class KWeightFilter {
            public:
                void prepare(double sr) noexcept {
                    if (sr <= 0.0) return;
                    // Stage 1: +4 dB high-shelf @ 1681.97 Hz
                    {
                        const double f0 = 1681.974450955533;
                        const double G  = 3.999843853973347;
                        const double Q  = 0.7071752369554196;
                        const double K  = std::tan(PI * f0 / sr);
                        const double Vh = std::pow(10.0, G / 20.0);
                        const double Vb = std::pow(Vh, 0.4996667741545416);
                        const double a0 = 1.0 + K / Q + K * K;
                        s1_.b0 = (Vh + Vb * K / Q + K * K) / a0;
                        s1_.b1 = 2.0 * (K * K - Vh) / a0;
                        s1_.b2 = (Vh - Vb * K / Q + K * K) / a0;
                        s1_.a1 = 2.0 * (K * K - 1.0) / a0;
                        s1_.a2 = (1.0 - K / Q + K * K) / a0;
                    }
                    // Stage 2: RLB high-pass @ 38.14 Hz
                    {
                        const double f0 = 38.13547087602444;
                        const double Q  = 0.5003270373238773;
                        const double K  = std::tan(PI * f0 / sr);
                        const double a0 = 1.0 + K / Q + K * K;
                        s2_.b0 = 1.0;
                        s2_.b1 = -2.0;
                        s2_.b2 = 1.0;
                        s2_.a1 = 2.0 * (K * K - 1.0) / a0;
                        s2_.a2 = (1.0 - K / Q + K * K) / a0;
                    }
                    reset();
                }

                void reset() noexcept { s1_.reset(); s2_.reset(); }
                double tick(double x) noexcept { return s2_.tick(s1_.tick(x)); }

            private:
                BiquadDF2T s1_, s2_;
            };

            /// 4x cubic Catmull-Rom inter-sample true-peak tracker (zero allocation).
            struct TruePeakTracker {
                double x0 = 0.0, x1 = 0.0, x2 = 0.0;

                void reset() noexcept { x0 = x1 = x2 = 0.0; }

                double tick(double x3) noexcept {
                    double pk = std::fabs(x3);
                    // Evaluate cubic Hermite/Catmull-Rom at t = 0.25, 0.50, 0.75 between x1 and x2
                    const double a0 = -0.5 * x0 + 1.5 * x1 - 1.5 * x2 + 0.5 * x3;
                    const double a1 =        x0 - 2.5 * x1 + 2.0 * x2 - 0.5 * x3;
                    const double a2 = -0.5 * x0            + 0.5 * x2;
                    const double a3 =        x1;
                    for (int k = 1; k <= 3; ++k) {
                        const double t  = 0.25 * static_cast<double>(k);
                        const double y  = ((a0 * t + a1) * t + a2) * t + a3;
                        const double ay = std::fabs(y);
                        if (ay > pk) pk = ay;
                    }
                    x0 = x1; x1 = x2; x2 = x3;
                    return pk;
                }
            };
        } // namespace detail

        struct MeterSnapshot {
            double peak_l_db         = -120.0;
            double peak_r_db         = -120.0;
            double peak_db           = -120.0;
            double peak_hold_db      = -120.0;
            double true_peak_l_db    = -120.0;
            double true_peak_r_db    = -120.0;
            double true_peak_db      = -120.0;
            double rms_l_db          = -120.0;
            double rms_r_db          = -120.0;
            double rms_db            = -120.0;
            double crest_factor_db   = 0.0;
            double phase_correlation = 1.0;    ///< -1 (inverted) .. +1 (in-phase / mono)
            double stereo_balance    = 0.0;    ///< -1 (full L) .. +1 (full R)
            double momentary_lufs    = -120.0; ///< 400 ms BS.1770 sliding window
            double short_term_lufs   = -120.0; ///< 3 s BS.1770 sliding window
            double integrated_lufs   = -120.0; ///< Running BS.1770 gated integrated loudness
            bool   clipped           = false;  ///< True if any sample >= 1.0 since last reset
            size_t clip_count        = 0;
        };

        /// Streaming block-by-block meter suitable for real-time DAW playback & mixer taps.
        /// Steady-state `process_block()` performs zero heap allocations.
        class RealTimeMeter {
        public:
            void prepare(int sr = 0, int spectrum_bands = 32, size_t spectrum_fft_size = 2048) {
                if (sr <= 0) sr = global_config().sample_rate;
                sr_ = sr;
                kl_.prepare(sr_);
                kr_.prepare(sr_);
                sub_len_ = std::max<size_t>(1, static_cast<size_t>(std::llround(sr_ * 0.1))); // 100 ms
                spectrum_bands_ = std::max(0, spectrum_bands);
                fft_size_ = next_pow2(std::max<size_t>(spectrum_fft_size, 256));
                ring_.assign(fft_size_, 0.0f);
                ring_linear_.assign(fft_size_, 0.0f);
                spectrum_.assign(static_cast<size_t>(spectrum_bands_), -120.0f);
                fft_window_ = make_window(fft_size_, WindowType::Hann);
                fft_work_.assign(fft_size_, Complex{0.0, 0.0});
                fft_mags_.assign(fft_size_ / 2 + 1, 0.0f);

                // Pre-allocate integrated loudness histogram (0.1 LU resolution from -70 to +10 LUFS)
                hist_bins_.assign(800, 0u);
                hist_energy_.assign(800, 0.0);
                reset();
            }

            void reset() noexcept {
                kl_.reset();
                kr_.reset();
                tp_l_.reset();
                tp_r_.reset();
                sub_ring_.fill(0.0);
                sub_idx_ = 0;
                sub_filled_ = 0;
                sub_accum_ = 0.0;
                sub_count_ = 0;
                ring_pos_ = 0;
                std::fill(ring_.begin(), ring_.end(), 0.0f);
                std::fill(spectrum_.begin(), spectrum_.end(), -120.0f);
                std::fill(hist_bins_.begin(), hist_bins_.end(), 0u);
                std::fill(hist_energy_.begin(), hist_energy_.end(), 0.0);
                total_abs_blocks_ = 0;
                total_abs_energy_ = 0.0;
                peak_hold_lin_ = 0.0;
                peak_hold_timer_ = 0.0;
                smooth_rms_l_ = 0.0;
                smooth_rms_r_ = 0.0;
                smooth_corr_ = 1.0;
                snap_ = MeterSnapshot{};
            }

            void reset_clip() noexcept {
                snap_.clipped = false;
                snap_.clip_count = 0;
            }

            /// Process an interleaved or planar stereo block. If `R == nullptr`, treats `L` as mono.
            void process_block(const float* L, const float* R, size_t frames) noexcept {
                if (!L || frames == 0) return;
                if (sr_ <= 0) prepare(global_config().sample_rate);
                const float* chR = R ? R : L;

                double pk_l = 0.0, pk_r = 0.0;
                double tp_l = 0.0, tp_r = 0.0;
                double sum_ll = 0.0, sum_rr = 0.0, sum_lr = 0.0;

                for (size_t i = 0; i < frames; ++i) {
                    const double l = static_cast<double>(L[i]);
                    const double r = static_cast<double>(chR[i]);
                    const double al = std::fabs(l);
                    const double ar = std::fabs(r);
                    if (al > pk_l) pk_l = al;
                    if (ar > pk_r) pk_r = ar;
                    if (al >= 1.0 || ar >= 1.0) {
                        snap_.clipped = true;
                        snap_.clip_count++;
                    }

                    const double tpl = tp_l_.tick(l);
                    const double tpr = tp_r_.tick(r);
                    if (tpl > tp_l) tp_l = tpl;
                    if (tpr > tp_r) tp_r = tpr;

                    sum_ll += l * l;
                    sum_rr += r * r;
                    sum_lr += l * r;

                    // K-weighted 100 ms sub-block accumulation
                    const double kl = kl_.tick(l);
                    const double kr = kr_.tick(r);
                    sub_accum_ += kl * kl + kr * kr;
                    if (++sub_count_ >= sub_len_) {
                        const double ms = sub_accum_ / static_cast<double>(sub_len_);
                        sub_ring_[sub_idx_] = ms;
                        sub_idx_ = (sub_idx_ + 1) % 30;
                        if (sub_filled_ < 30) ++sub_filled_;
                        sub_accum_ = 0.0;
                        sub_count_ = 0;

                        // Momentary (400 ms = 4 x 100 ms)
                        if (sub_filled_ >= 4) {
                            double m4 = 0.0;
                            for (size_t k = 0; k < 4; ++k) {
                                m4 += sub_ring_[(sub_idx_ + 30 - 1 - k) % 30];
                            }
                            m4 *= 0.25;
                            snap_.momentary_lufs = detail::mean_sq_to_lufs(m4);

                            // Feed BS.1770 absolute + relative gated integrated histogram
                            if (snap_.momentary_lufs > -70.0) {
                                total_abs_blocks_++;
                                total_abs_energy_ += m4;
                                const int bin = std::clamp(
                                    static_cast<int>(std::floor((snap_.momentary_lufs + 70.0) * 10.0)),
                                    0, static_cast<int>(hist_bins_.size()) - 1);
                                hist_bins_[static_cast<size_t>(bin)]++;
                                hist_energy_[static_cast<size_t>(bin)] += m4;
                                update_integrated_lufs();
                            }
                        }

                        // Short-term (3 s = 30 x 100 ms)
                        if (sub_filled_ >= 30) {
                            double m30 = 0.0;
                            for (size_t k = 0; k < 30; ++k) m30 += sub_ring_[k];
                            snap_.short_term_lufs = detail::mean_sq_to_lufs(m30 / 30.0);
                        }
                    }

                    // Mono ring buffer for spectrum analyzer
                    if (spectrum_bands_ > 0 && !ring_.empty()) {
                        ring_[ring_pos_] = static_cast<float>(0.5 * (l + r));
                        ring_pos_ = (ring_pos_ + 1) % fft_size_;
                    }
                }

                const double block_sec = static_cast<double>(frames) / static_cast<double>(sr_);
                const double inv_n = 1.0 / static_cast<double>(frames);
                const double rms_l = std::sqrt(sum_ll * inv_n);
                const double rms_r = std::sqrt(sum_rr * inv_n);
                const double rms_m = std::sqrt(0.5 * (sum_ll + sum_rr) * inv_n);

                // Smooth ballistic RMS (~150 ms time constant)
                const double alpha = 1.0 - std::exp(-block_sec / 0.15);
                smooth_rms_l_ += alpha * (rms_l - smooth_rms_l_);
                smooth_rms_r_ += alpha * (rms_r - smooth_rms_r_);

                const double pk = std::max(pk_l, pk_r);
                const double tp = std::max(std::max(tp_l, tp_r), pk);

                // Peak hold with 1.5 s hold and 18 dB/s falloff
                if (pk >= peak_hold_lin_) {
                    peak_hold_lin_ = pk;
                    peak_hold_timer_ = 1.5;
                } else if (peak_hold_timer_ > 0.0) {
                    peak_hold_timer_ -= block_sec;
                } else {
                    peak_hold_lin_ *= std::pow(10.0, -18.0 * block_sec / 20.0);
                    if (peak_hold_lin_ < pk) peak_hold_lin_ = pk;
                }

                // Stereo phase correlation
                const double denom = std::sqrt(sum_ll * sum_rr);
                const double corr = (denom > 1e-12) ? std::clamp(sum_lr / denom, -1.0, 1.0) : 1.0;
                smooth_corr_ += alpha * (corr - smooth_corr_);

                // Stereo balance (-1 L .. +1 R)
                const double lr_sum = rms_l + rms_r;
                const double bal = (lr_sum > 1e-9) ? std::clamp((rms_r - rms_l) / lr_sum, -1.0, 1.0) : 0.0;

                snap_.peak_l_db         = detail::amp_to_db(pk_l);
                snap_.peak_r_db         = detail::amp_to_db(pk_r);
                snap_.peak_db           = detail::amp_to_db(pk);
                snap_.peak_hold_db      = detail::amp_to_db(peak_hold_lin_);
                snap_.true_peak_l_db    = detail::amp_to_db(std::max(tp_l, pk_l));
                snap_.true_peak_r_db    = detail::amp_to_db(std::max(tp_r, pk_r));
                snap_.true_peak_db      = detail::amp_to_db(tp);
                snap_.rms_l_db          = detail::amp_to_db(rms_l);
                snap_.rms_r_db          = detail::amp_to_db(rms_r);
                snap_.rms_db            = detail::amp_to_db(rms_m);
                snap_.crest_factor_db   = std::max(0.0, snap_.peak_db - snap_.rms_db);
                snap_.phase_correlation = smooth_corr_;
                snap_.stereo_balance    = bal;
            }

            void process_block(const float* mono, size_t frames) noexcept {
                process_block(mono, nullptr, frames);
            }

            void process(const StereoBuffer& buf) noexcept {
                process_block(buf.L.data(), buf.R.data(), buf.size());
            }

            void process(const Buffer& buf) noexcept {
                process_block(buf.data(), nullptr, buf.size());
            }

            /// Recompute the log-spaced spectrum bands from the current ring buffer (call on UI/poll thread).
            const std::vector<float>& update_spectrum(double min_hz = 20.0, double max_hz = 20000.0) {
                if (spectrum_bands_ <= 0 || ring_.empty()) return spectrum_;
                for (size_t i = 0; i < fft_size_; ++i) {
                    const float s = ring_[(ring_pos_ + i) % fft_size_];
                    fft_work_[i].re = static_cast<double>(s) * static_cast<double>(fft_window_[i]);
                    fft_work_[i].im = 0.0;
                }
                fft_inplace(fft_work_, false);
                const size_t bins = fft_size_ / 2 + 1;
                const double scale = 2.0 / static_cast<double>(fft_size_);
                for (size_t k = 0; k < bins; ++k) {
                    double m = fft_work_[k].mag() * scale;
                    if (k == 0 || k + 1 == bins) m *= 0.5;
                    fft_mags_[k] = static_cast<float>(m);
                }

                const double nyq = 0.5 * static_cast<double>(sr_);
                const double f_lo = std::clamp(min_hz, 1.0, nyq * 0.5);
                const double f_hi = std::clamp(max_hz, f_lo * 1.1, nyq);
                const double ratio = std::pow(f_hi / f_lo, 1.0 / static_cast<double>(spectrum_bands_));
                const double bin_hz = static_cast<double>(sr_) / static_cast<double>(fft_size_);

                for (int b = 0; b < spectrum_bands_; ++b) {
                    const double lo_f = f_lo * std::pow(ratio, static_cast<double>(b));
                    const double hi_f = lo_f * ratio;
                    size_t k0 = static_cast<size_t>(std::floor(lo_f / bin_hz));
                    size_t k1 = static_cast<size_t>(std::ceil(hi_f / bin_hz));
                    k0 = std::clamp<size_t>(k0, 1, bins - 1);
                    k1 = std::clamp<size_t>(std::max(k1, k0 + 1), k0 + 1, bins);
                    double e = 0.0;
                    for (size_t k = k0; k < k1; ++k) {
                        const double m = static_cast<double>(fft_mags_[k]);
                        e += m * m;
                    }
                    const double rms_b = std::sqrt(e / static_cast<double>(k1 - k0));
                    spectrum_[static_cast<size_t>(b)] = static_cast<float>(detail::amp_to_db(rms_b));
                }
                return spectrum_;
            }

            const MeterSnapshot&      snapshot() const noexcept { return snap_; }
            const std::vector<float>& spectrum_db() const noexcept { return spectrum_; }

        private:
            void update_integrated_lufs() noexcept {
                if (total_abs_blocks_ == 0) return;
                const double abs_lufs = detail::mean_sq_to_lufs(total_abs_energy_ / static_cast<double>(total_abs_blocks_));
                const double rel_thr  = abs_lufs - 10.0;
                const int start_bin = std::clamp(
                    static_cast<int>(std::floor((rel_thr + 70.0) * 10.0)),
                    0, static_cast<int>(hist_bins_.size()) - 1);
                uint64_t cnt = 0;
                double e = 0.0;
                for (size_t b = static_cast<size_t>(start_bin); b < hist_bins_.size(); ++b) {
                    cnt += hist_bins_[b];
                    e   += hist_energy_[b];
                }
                if (cnt > 0) {
                    snap_.integrated_lufs = detail::mean_sq_to_lufs(e / static_cast<double>(cnt));
                }
            }

            int sr_ = 0;
            detail::KWeightFilter   kl_, kr_;
            detail::TruePeakTracker tp_l_, tp_r_;
            size_t sub_len_ = 4410;
            std::array<double, 30> sub_ring_{};
            size_t sub_idx_ = 0;
            size_t sub_filled_ = 0;
            double sub_accum_ = 0.0;
            size_t sub_count_ = 0;

            std::vector<uint64_t> hist_bins_;
            std::vector<double>   hist_energy_;
            uint64_t total_abs_blocks_ = 0;
            double   total_abs_energy_ = 0.0;

            double peak_hold_lin_ = 0.0;
            double peak_hold_timer_ = 0.0;
            double smooth_rms_l_ = 0.0;
            double smooth_rms_r_ = 0.0;
            double smooth_corr_ = 1.0;

            int spectrum_bands_ = 32;
            size_t fft_size_ = 2048;
            std::vector<float>   ring_;
            std::vector<float>   ring_linear_;
            size_t               ring_pos_ = 0;
            std::vector<float>   fft_window_;
            std::vector<Complex> fft_work_;
            std::vector<float>   fft_mags_;
            std::vector<float>   spectrum_;

            MeterSnapshot snap_;
        };

        // =====================================================================
        //  Offline Full-Buffer Metering & Loudness Report
        // =====================================================================

        struct LoudnessMeterReport {
            bool   valid              = false;
            double duration_sec       = 0.0;
            double sample_peak_db     = -120.0;
            double true_peak_db       = -120.0;
            double rms_db             = -120.0;
            double crest_factor_db    = 0.0;
            double phase_correlation  = 1.0;
            double stereo_balance     = 0.0;
            double integrated_lufs    = -120.0;
            double momentary_max_lufs = -120.0;
            double short_term_max_lufs = -120.0;
            double loudness_range_lu  = 0.0;
            size_t clip_count         = 0;
        };

        inline LoudnessMeterReport measure_audio(const StereoBuffer& buf, int sr = 0) {
            if (sr <= 0) sr = global_config().sample_rate;
            LoudnessMeterReport r;
            const size_t n = buf.size();
            if (n == 0) return r;
            r.duration_sec = static_cast<double>(n) / static_cast<double>(sr);

            double pk = 0.0, tp = 0.0;
            double sum_ll = 0.0, sum_rr = 0.0, sum_lr = 0.0;
            detail::TruePeakTracker tpl, tpr;

            for (size_t i = 0; i < n; ++i) {
                const double l = static_cast<double>(buf.L[i]);
                const double r_s = static_cast<double>(buf.R[i]);
                const double al = std::fabs(l), ar = std::fabs(r_s);
                if (al > pk) pk = al;
                if (ar > pk) pk = ar;
                if (al >= 1.0 || ar >= 1.0) r.clip_count++;
                tp = std::max(tp, std::max(tpl.tick(l), tpr.tick(r_s)));
                sum_ll += l * l;
                sum_rr += r_s * r_s;
                sum_lr += l * r_s;
            }
            const double rms_l = std::sqrt(sum_ll / static_cast<double>(n));
            const double rms_r = std::sqrt(sum_rr / static_cast<double>(n));
            const double rms_m = std::sqrt(0.5 * (sum_ll + sum_rr) / static_cast<double>(n));

            r.sample_peak_db    = detail::amp_to_db(pk);
            r.true_peak_db      = detail::amp_to_db(std::max(tp, pk));
            r.rms_db            = detail::amp_to_db(rms_m);
            r.crest_factor_db   = std::max(0.0, r.sample_peak_db - r.rms_db);
            const double denom  = std::sqrt(sum_ll * sum_rr);
            r.phase_correlation = (denom > 1e-12) ? std::clamp(sum_lr / denom, -1.0, 1.0) : 1.0;
            const double lrs    = rms_l + rms_r;
            r.stereo_balance    = (lrs > 1e-9) ? std::clamp((rms_r - rms_l) / lrs, -1.0, 1.0) : 0.0;

            // BS.1770 100 ms sub-blocks
            const size_t hop = std::max<size_t>(1, static_cast<size_t>(std::llround(sr * 0.1)));
            const size_t nsub = n / hop;
            if (nsub < 4) return r;

            detail::KWeightFilter kl, kr;
            kl.prepare(sr);
            kr.prepare(sr);
            std::vector<double> sub(nsub, 0.0);
            for (size_t j = 0; j < nsub; ++j) {
                double e = 0.0;
                for (size_t i = j * hop; i < (j + 1) * hop; ++i) {
                    const double a = kl.tick(buf.L[i]);
                    const double b = kr.tick(buf.R[i]);
                    e += a * a + b * b;
                }
                sub[j] = e / static_cast<double>(hop);
            }

            std::vector<double> blocks;
            blocks.reserve(nsub - 3);
            for (size_t j = 0; j + 4 <= nsub; ++j) {
                const double z = 0.25 * (sub[j] + sub[j + 1] + sub[j + 2] + sub[j + 3]);
                blocks.push_back(z);
                r.momentary_max_lufs = std::max(r.momentary_max_lufs, detail::mean_sq_to_lufs(z));
            }

            auto gated_mean = [&](double thr, size_t& cnt) {
                double s = 0.0; cnt = 0;
                for (double z : blocks) {
                    if (detail::mean_sq_to_lufs(z) > thr) { s += z; cnt++; }
                }
                return cnt > 0 ? (s / static_cast<double>(cnt)) : 0.0;
            };
            size_t cnt = 0;
            const double m_abs = gated_mean(-70.0, cnt);
            if (cnt == 0) return r;
            const double rel = detail::mean_sq_to_lufs(m_abs) - 10.0;
            const double m_rel = gated_mean(rel, cnt);
            if (cnt == 0) return r;
            r.integrated_lufs = detail::mean_sq_to_lufs(m_rel);
            r.valid = true;

            if (nsub >= 30) {
                std::vector<double> st;
                st.reserve(nsub - 29);
                double run = 0.0;
                for (size_t j = 0; j < 30; ++j) run += sub[j];
                st.push_back(run / 30.0);
                for (size_t j = 30; j < nsub; ++j) {
                    run += sub[j] - sub[j - 30];
                    st.push_back(run / 30.0);
                }
                std::vector<double> above;
                double s = 0.0;
                for (double z : st) {
                    const double lu = detail::mean_sq_to_lufs(z);
                    r.short_term_max_lufs = std::max(r.short_term_max_lufs, lu);
                    if (lu > -70.0) { above.push_back(z); s += z; }
                }
                if (!above.empty()) {
                    const double rel_lra = detail::mean_sq_to_lufs(s / static_cast<double>(above.size())) - 20.0;
                    std::vector<double> keep;
                    for (double z : above) {
                        const double lu = detail::mean_sq_to_lufs(z);
                        if (lu > rel_lra) keep.push_back(lu);
                    }
                    if (keep.size() > 1) {
                        std::sort(keep.begin(), keep.end());
                        auto pct = [&](double p) {
                            const double pos = p * static_cast<double>(keep.size() - 1);
                            const size_t i0 = static_cast<size_t>(pos);
                            const size_t i1 = std::min(keep.size() - 1, i0 + 1);
                            return keep[i0] + (keep[i1] - keep[i0]) * (pos - static_cast<double>(i0));
                        };
                        r.loudness_range_lu = pct(0.95) - pct(0.10);
                    }
                }
            }
            return r;
        }

        inline LoudnessMeterReport measure_audio(const Buffer& buf, int sr = 0) {
            StereoBuffer sb;
            sb.L = buf;
            sb.R = buf;
            return measure_audio(sb, sr);
        }

    } // namespace analyze
} // namespace wauvio
