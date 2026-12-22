#pragma once
// Measurements shared by the probe_* tools.
#include "../../core/fft.hpp"
#include "../../ext.hpp"
#include "instrument_catalog.hpp"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <complex>
#include <cstdio>
#include <fstream>
#include <memory>
#include <string>
#include <vector>
using namespace wauvio;

namespace {
    inline std::string lower(std::string s) { for (auto& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c))); return s; }
    inline std::vector<double> power_spectrum(const std::vector<float>& x, size_t from, size_t len, size_t N) {
        std::vector<std::complex<double>> a(N, 0.0);
        for (size_t i = 0; i < len && from + i < x.size(); ++i) a[i] = x[from + i] * (0.5 - 0.5 * std::cos(2.0 * M_PI * static_cast<double>(i) / static_cast<double>(len - 1)));
        wauvio::detail::fft(a); std::vector<double> p(N / 2); for (size_t k = 0; k < N / 2; ++k) p[k] = std::norm(a[k]); return p;
    }
    inline double centroid(const std::vector<float>& x, size_t from, size_t len, int sr) {
        size_t N = 16384; while (N < len) N <<= 1; auto p = power_spectrum(x, from, len, N); double num = 0, den = 0;
        for (size_t k = 1; k < p.size(); ++k) { const double m = std::sqrt(p[k]); num += m * (static_cast<double>(k) * sr / N); den += m; }
        return den > 1e-12 ? num / den : NAN;
    }
    inline std::vector<float> mono(const StereoBuffer& b) { std::vector<float> m(b.L.size()); for (size_t i = 0; i < m.size(); ++i) m[i] = 0.5f * (b.L[i] + b.R[i]); return m; }
    inline double attack_ms(const std::vector<float>& x, int sr) {
        const size_t hop = static_cast<size_t>(0.001 * sr), win = static_cast<size_t>(0.002 * sr), lim = std::min(x.size(), static_cast<size_t>(0.3 * sr));
        std::vector<double> env; for (size_t i = 0; i + win < lim; i += hop) { double s = 0; for (size_t k = 0; k < win; ++k) s += static_cast<double>(x[i + k]) * x[i + k]; env.push_back(std::sqrt(s / win)); }
        double ref = 0; for (double e : env) ref = std::max(ref, e);
        double t10 = -1, t90 = -1; for (size_t i = 0; i < env.size(); ++i) { if (t10 < 0 && env[i] >= 0.1 * ref) t10 = static_cast<double>(i); if (t90 < 0 && env[i] >= 0.9 * ref) { t90 = static_cast<double>(i); break; } }
        return (t10 >= 0 && t90 >= 0) ? (t90 - t10) * hop * 1000.0 / sr : NAN;
    }
    // centroid of the harmonic peaks only (amplitude-weighted), so breath noise does not inflate it
    inline double harm_centroid(const std::vector<float>& x, size_t from, size_t len, double f0, int sr) {
        const size_t N = 65536; auto P = power_spectrum(x, from, len, N); const double bin = static_cast<double>(sr) / N; double num = 0, den = 0;
        for (int h = 1; h <= 60; ++h) { const double fc = h * f0; if (fc > 0.45 * sr) break;
            const size_t lo = static_cast<size_t>(std::max(1.0, (fc - 0.12 * f0) / bin)), hi = static_cast<size_t>((fc + 0.12 * f0) / bin) + 1; double pk = 0;
            for (size_t k = lo; k <= hi && k < P.size(); ++k) pk = std::max(pk, P[k]);
            num += fc * std::sqrt(pk); den += std::sqrt(pk); }
        return den > 0 ? num / den : NAN;
    }
    inline double rms_db_of(const std::vector<float>& x) { double s = 0; for (float v : x) s += static_cast<double>(v) * v; return 10.0 * std::log10(std::max(1e-20, s / std::max<size_t>(1, x.size()))); }
    inline std::string num(double v, int p = 0) { char b[32]; if (std::isnan(v)) return ""; std::snprintf(b, sizeof b, "%.*f", p, v); return b; }
    inline double db(double x) { return 10.0 * std::log10(std::max(1e-30, x)); }
}
