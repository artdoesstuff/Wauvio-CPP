#pragma once

#include "../core/common.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace wauvio {
    namespace analyze {

        // =====================================================================
        //  Lightweight Complex Type & Radix-2 FFT / STFT
        // =====================================================================

        struct Complex {
            double re = 0.0;
            double im = 0.0;

            constexpr Complex() noexcept = default;
            constexpr Complex(double r, double i = 0.0) noexcept : re(r), im(i) {}

            constexpr Complex operator+(const Complex& o) const noexcept { return {re + o.re, im + o.im}; }
            constexpr Complex operator-(const Complex& o) const noexcept { return {re - o.re, im - o.im}; }
            constexpr Complex operator*(const Complex& o) const noexcept {
                return {re * o.re - im * o.im, re * o.im + im * o.re};
            }
            constexpr Complex operator*(double s) const noexcept { return {re * s, im * s}; }
            constexpr Complex conj() const noexcept { return {re, -im}; }
            constexpr double  mag_sq() const noexcept { return re * re + im * im; }
            double            mag() const noexcept { return std::sqrt(re * re + im * im); }
            double            phase() const noexcept { return std::atan2(im, re); }
        };

        enum class WindowType {
            Rectangular,
            Hann,
            Hamming,
            Blackman,
            BlackmanHarris
        };

        inline size_t next_pow2(size_t n) noexcept {
            if (n <= 1) return 1;
            size_t p = 1;
            while (p < n) p <<= 1;
            return p;
        }

        inline bool is_pow2(size_t n) noexcept {
            return n > 0 && (n & (n - 1)) == 0;
        }

        inline std::vector<float> make_window(size_t n, WindowType type = WindowType::Hann) {
            std::vector<float> w(n, 1.0f);
            if (n <= 1 || type == WindowType::Rectangular) return w;
            const double inv = 1.0 / static_cast<double>(n - 1);
            for (size_t i = 0; i < n; ++i) {
                const double x = TWO_PI * static_cast<double>(i) * inv;
                switch (type) {
                    case WindowType::Hann:
                        w[i] = static_cast<float>(0.5 * (1.0 - std::cos(x)));
                        break;
                    case WindowType::Hamming:
                        w[i] = static_cast<float>(0.54 - 0.46 * std::cos(x));
                        break;
                    case WindowType::Blackman:
                        w[i] = static_cast<float>(0.42 - 0.5 * std::cos(x) + 0.08 * std::cos(2.0 * x));
                        break;
                    case WindowType::BlackmanHarris:
                        w[i] = static_cast<float>(0.35875 - 0.48829 * std::cos(x)
                                                  + 0.14128 * std::cos(2.0 * x)
                                                  - 0.01168 * std::cos(3.0 * x));
                        break;
                    case WindowType::Rectangular:
                    default:
                        w[i] = 1.0f;
                        break;
                }
            }
            return w;
        }

        /// In-place iterative radix-2 Cooley-Tukey FFT. Size of `buf` must be a power of 2.
        inline void fft_inplace(std::vector<Complex>& buf, bool inverse = false) {
            const size_t n = buf.size();
            if (n <= 1) return;
            if (!is_pow2(n)) {
                buf.resize(next_pow2(n), Complex{0.0, 0.0});
            }
            const size_t N = buf.size();

            // Bit-reversal permutation
            for (size_t i = 1, j = 0; i < N; ++i) {
                size_t bit = N >> 1;
                for (; j & bit; bit >>= 1) j ^= bit;
                j ^= bit;
                if (i < j) std::swap(buf[i], buf[j]);
            }

            const double sign = inverse ? 1.0 : -1.0;
            for (size_t len = 2; len <= N; len <<= 1) {
                const double ang = sign * TWO_PI / static_cast<double>(len);
                const Complex wlen(std::cos(ang), std::sin(ang));
                const size_t half = len >> 1;
                for (size_t i = 0; i < N; i += len) {
                    Complex w(1.0, 0.0);
                    for (size_t j = 0; j < half; ++j) {
                        const Complex u = buf[i + j];
                        const Complex v = buf[i + j + half] * w;
                        buf[i + j]        = u + v;
                        buf[i + j + half] = u - v;
                        w = w * wlen;
                    }
                }
            }

            if (inverse) {
                const double inv_n = 1.0 / static_cast<double>(N);
                for (auto& c : buf) {
                    c.re *= inv_n;
                    c.im *= inv_n;
                }
            }
        }

        /// Real-input FFT returning the non-redundant spectrum [0 .. fft_size/2].
        inline std::vector<Complex> rfft(const float* data, size_t n,
                                         size_t fft_size = 0,
                                         WindowType win = WindowType::Hann) {
            if (fft_size == 0) fft_size = next_pow2(std::max<size_t>(n, 2));
            else fft_size = next_pow2(fft_size);

            const size_t copy_n = std::min(n, fft_size);
            const auto window = make_window(copy_n, win);

            std::vector<Complex> buf(fft_size, Complex{0.0, 0.0});
            for (size_t i = 0; i < copy_n; ++i) {
                buf[i].re = static_cast<double>(data[i]) * static_cast<double>(window[i]);
            }
            fft_inplace(buf, false);
            buf.resize(fft_size / 2 + 1);
            return buf;
        }

        inline std::vector<float> magnitude_spectrum(const float* data, size_t n,
                                                     size_t fft_size = 0,
                                                     WindowType win = WindowType::Hann,
                                                     bool normalize = true) {
            auto spec = rfft(data, n, fft_size, win);
            const size_t actual_fft = (spec.size() - 1) * 2;
            const double scale = (normalize && actual_fft > 0) ? (2.0 / static_cast<double>(actual_fft)) : 1.0;
            std::vector<float> out(spec.size());
            for (size_t i = 0; i < spec.size(); ++i) {
                double m = spec[i].mag() * scale;
                if (normalize && (i == 0 || i + 1 == spec.size())) m *= 0.5;
                out[i] = static_cast<float>(m);
            }
            return out;
        }

        inline std::vector<float> power_spectrum(const float* data, size_t n,
                                                 size_t fft_size = 0,
                                                 WindowType win = WindowType::Hann) {
            auto spec = rfft(data, n, fft_size, win);
            const size_t actual_fft = (spec.size() - 1) * 2;
            const double scale = (actual_fft > 0) ? (1.0 / static_cast<double>(actual_fft)) : 1.0;
            std::vector<float> out(spec.size());
            for (size_t i = 0; i < spec.size(); ++i) {
                out[i] = static_cast<float>(spec[i].mag_sq() * scale);
            }
            return out;
        }

        // =====================================================================
        //  STFT & Spectral Features
        // =====================================================================

        struct SpectralFrame {
            double             time_sec    = 0.0;
            std::vector<float> mag;                  ///< Magnitude spectrum [0 .. fft_size/2]
            double             rms         = 0.0;    ///< Time-domain RMS of the frame
            double             centroid_hz = 0.0;    ///< Spectral center of mass (Hz)
            double             flatness    = 0.0;    ///< Wiener entropy [0 = tonal, 1 = white noise]
            double             rolloff_hz  = 0.0;    ///< 85% spectral energy rolloff frequency (Hz)
            double             flux        = 0.0;    ///< Half-wave rectified spectral flux vs previous frame
        };

        struct StftResult {
            int                        sample_rate = 44100;
            size_t                     fft_size    = 2048;
            size_t                     hop_size    = 512;
            std::vector<SpectralFrame> frames;

            size_t num_bins() const noexcept { return fft_size / 2 + 1; }
            double bin_hz(size_t k) const noexcept {
                return (fft_size > 0) ? (static_cast<double>(k) * sample_rate / static_cast<double>(fft_size)) : 0.0;
            }
        };

        inline StftResult compute_stft(const float* data, size_t n, int sr = 0,
                                       size_t fft_size = 2048, size_t hop_size = 512,
                                       WindowType win = WindowType::Hann) {
            if (sr <= 0) sr = global_config().sample_rate;
            fft_size = next_pow2(std::max<size_t>(fft_size, 64));
            if (hop_size == 0) hop_size = fft_size / 4;

            StftResult res;
            res.sample_rate = sr;
            res.fft_size    = fft_size;
            res.hop_size    = hop_size;
            if (!data || n == 0) return res;

            const auto window = make_window(fft_size, win);
            const size_t bins = fft_size / 2 + 1;
            const double bin_width = static_cast<double>(sr) / static_cast<double>(fft_size);

            // Pad start/end implicitly by reading zeros out of range when n < fft_size
            const size_t num_frames = (n <= fft_size) ? 1 : (1 + (n - fft_size) / hop_size);
            res.frames.reserve(num_frames);

            std::vector<Complex> work(fft_size);
            std::vector<float> prev_mag(bins, 0.0f);

            for (size_t f = 0; f < num_frames; ++f) {
                const size_t start = f * hop_size;
                double sum_sq = 0.0;
                for (size_t i = 0; i < fft_size; ++i) {
                    const float s = (start + i < n) ? data[start + i] : 0.0f;
                    sum_sq += static_cast<double>(s) * static_cast<double>(s);
                    work[i].re = static_cast<double>(s) * static_cast<double>(window[i]);
                    work[i].im = 0.0;
                }
                fft_inplace(work, false);

                SpectralFrame sf;
                sf.time_sec = (static_cast<double>(start) + 0.5 * static_cast<double>(fft_size)) / static_cast<double>(sr);
                sf.rms      = std::sqrt(sum_sq / static_cast<double>(fft_size));
                sf.mag.resize(bins);

                double mag_sum = 0.0;
                double weighted_freq = 0.0;
                double log_sum = 0.0;
                double power_sum = 0.0;
                double flux = 0.0;

                for (size_t k = 0; k < bins; ++k) {
                    const double m = work[k].mag();
                    sf.mag[k] = static_cast<float>(m);
                    mag_sum += m;
                    weighted_freq += m * (static_cast<double>(k) * bin_width);
                    power_sum += m * m;
                    log_sum += std::log(std::max(m, 1e-12));
                    if (f > 0) {
                        const double diff = m - static_cast<double>(prev_mag[k]);
                        if (diff > 0.0) flux += diff;
                    }
                    prev_mag[k] = static_cast<float>(m);
                }

                sf.centroid_hz = (mag_sum > 1e-12) ? (weighted_freq / mag_sum) : 0.0;
                const double arith_mean = mag_sum / static_cast<double>(bins);
                const double geom_mean  = std::exp(log_sum / static_cast<double>(bins));
                sf.flatness = (arith_mean > 1e-12) ? std::clamp(geom_mean / arith_mean, 0.0, 1.0) : 0.0;
                sf.flux = flux;

                // 85% rolloff
                const double target_p = 0.85 * power_sum;
                double acc_p = 0.0;
                sf.rolloff_hz = 0.0;
                for (size_t k = 0; k < bins; ++k) {
                    acc_p += static_cast<double>(sf.mag[k]) * static_cast<double>(sf.mag[k]);
                    if (acc_p >= target_p) {
                        sf.rolloff_hz = static_cast<double>(k) * bin_width;
                        break;
                    }
                }

                res.frames.push_back(std::move(sf));
            }
            return res;
        }

        inline StftResult compute_stft(const Buffer& buf, int sr = 0,
                                       size_t fft_size = 2048, size_t hop_size = 512,
                                       WindowType win = WindowType::Hann) {
            return compute_stft(buf.data(), buf.size(), sr, fft_size, hop_size, win);
        }

        inline StftResult compute_stft(const StereoBuffer& buf, int sr = 0,
                                       size_t fft_size = 2048, size_t hop_size = 512,
                                       WindowType win = WindowType::Hann) {
            const Buffer mono = buf.to_mono();
            return compute_stft(mono.data(), mono.size(), sr, fft_size, hop_size, win);
        }

        /// Compute logarithmically spaced spectrum bands (dBFS) suitable for real-time DAW visualizers.
        inline std::vector<float> compute_spectrum_bands(const float* data, size_t n, int sr = 0,
                                                         int num_bands = 32,
                                                         double min_hz = 20.0, double max_hz = 20000.0,
                                                         size_t fft_size = 2048) {
            if (sr <= 0) sr = global_config().sample_rate;
            if (num_bands <= 0) return {};
            std::vector<float> bands(static_cast<size_t>(num_bands), -120.0f);
            if (!data || n == 0) return bands;

            fft_size = next_pow2(std::max<size_t>(fft_size, 256));
            const size_t use_n = std::min(n, fft_size);
            const auto mags = magnitude_spectrum(data + (n - use_n), use_n, fft_size, WindowType::Hann, true);
            const double nyq = 0.5 * static_cast<double>(sr);
            const double f_lo = std::clamp(min_hz, 1.0, nyq * 0.5);
            const double f_hi = std::clamp(max_hz, f_lo * 1.1, nyq);
            const double ratio = std::pow(f_hi / f_lo, 1.0 / static_cast<double>(num_bands));
            const double bin_hz = static_cast<double>(sr) / static_cast<double>(fft_size);

            for (int b = 0; b < num_bands; ++b) {
                const double lo_f = f_lo * std::pow(ratio, static_cast<double>(b));
                const double hi_f = lo_f * ratio;
                size_t k0 = static_cast<size_t>(std::floor(lo_f / bin_hz));
                size_t k1 = static_cast<size_t>(std::ceil(hi_f / bin_hz));
                k0 = std::clamp<size_t>(k0, 1, mags.size() - 1);
                k1 = std::clamp<size_t>(std::max(k1, k0 + 1), k0 + 1, mags.size());

                double e = 0.0;
                for (size_t k = k0; k < k1; ++k) {
                    const double m = static_cast<double>(mags[k]);
                    e += m * m;
                }
                const double rms_band = std::sqrt(e / static_cast<double>(k1 - k0));
                bands[static_cast<size_t>(b)] = (rms_band > 1e-6)
                    ? static_cast<float>(20.0 * std::log10(rms_band))
                    : -120.0f;
            }
            return bands;
        }

    } // namespace analyze
} // namespace wauvio
