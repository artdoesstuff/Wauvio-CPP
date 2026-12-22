#pragma once
// Minimal test helper: CHECK() counts and prints failures, and finish() returns the exit code.
#include "wauvio/core/common.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <string>

inline int& check_count()   { static int n = 0; return n; }
inline int& failure_count() { static int n = 0; return n; }

#define CHECK(condition)                                                              \
    do {                                                                              \
        ++check_count();                                                              \
        if (!(condition)) {                                                           \
            ++failure_count();                                                        \
            std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #condition);          \
        }                                                                             \
    } while (0)

inline int finish() {
    std::printf("%d checks, %d failed\n", check_count(), failure_count());
    return failure_count() == 0 ? 0 : 1;
}

inline bool near(double a, double b, double tolerance = 1e-6) { return std::fabs(a - b) <= tolerance; }

inline double peak(const wauvio::Buffer& b) {
    double p = 0.0;
    for (float x : b) p = std::max(p, static_cast<double>(std::fabs(x)));
    return p;
}

/// Amplitude of the sine at `hz` in `b`.
inline double tone_level(const wauvio::Buffer& b, double hz, int sr) {
    double s = 0.0, c = 0.0;
    for (size_t i = 0; i < b.size(); ++i) {
        const double x = wauvio::TWO_PI * hz * static_cast<double>(i) / sr;
        s += b[i] * std::sin(x);
        c += b[i] * std::cos(x);
    }
    return b.empty() ? 0.0 : 2.0 * std::sqrt(s * s + c * c) / static_cast<double>(b.size());
}

inline wauvio::StereoBuffer sine(double hz, double seconds, int sr, float level = 0.4f) {
    wauvio::StereoBuffer b(static_cast<size_t>(seconds * sr));
    for (size_t i = 0; i < b.size(); ++i)
        b.L[i] = b.R[i] = level * static_cast<float>(std::sin(wauvio::TWO_PI * hz * static_cast<double>(i) / sr));
    return b;
}

inline std::string temp_file(const std::string& name) {
    return (std::filesystem::temp_directory_path() / ("wauvio_test_" + name)).string();
}
