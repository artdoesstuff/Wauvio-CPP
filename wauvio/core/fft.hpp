#pragma once

#include "common.hpp"

#include <cmath>
#include <complex>
#include <stdexcept>
#include <utility>
#include <vector>

namespace wauvio {
    namespace detail {

        /// In-place radix-2 FFT. The size must be a power of two; the inverse is scaled by 1/N.
        /// For windowed spectra and analysis see wauvio::analyze.
        inline void fft(std::vector<std::complex<double>>& a, bool inverse = false) {
            using C = std::complex<double>;
            const size_t n = a.size();
            if (n == 0 || (n & (n - 1)) != 0) throw std::invalid_argument("fft: size must be a power of two");

            for (size_t i = 1, j = 0; i < n; ++i) {
                size_t bit = n >> 1;
                for (; j & bit; bit >>= 1) j ^= bit;
                j ^= bit;
                if (i < j) std::swap(a[i], a[j]);
            }

            // Written out, because the std::complex operator checks every product for NaN.
            const auto mul = [](const C& x, const C& y) {
                return C(x.real() * y.real() - x.imag() * y.imag(), x.real() * y.imag() + x.imag() * y.real());
            };
            for (size_t len = 2; len <= n; len <<= 1) {
                const double ang = TWO_PI / static_cast<double>(len) * (inverse ? 1.0 : -1.0);
                const C step(std::cos(ang), std::sin(ang));
                for (size_t i = 0; i < n; i += len) {
                    C w(1.0, 0.0);
                    for (size_t k = 0; k < len / 2; ++k) {
                        const C u = a[i + k], v = mul(a[i + k + len / 2], w);
                        a[i + k]           = u + v;
                        a[i + k + len / 2] = u - v;
                        w = mul(w, step);
                    }
                }
            }
            if (inverse) for (auto& x : a) x /= static_cast<double>(n);
        }

    } // namespace detail
} // namespace wauvio
