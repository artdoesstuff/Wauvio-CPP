#pragma once
#include "sources.hpp"

// Where a whole effect takes place: a room around it, and a source that moves past the listener.
namespace wauvio {
    namespace sfx {
        namespace detail {
            /// The sound of driving or flying past: pitch, level, brightness and side all follow from the same path.
            inline void apply_pass(Buffer& L, Buffer& R, const PassP& p, double sr) {
                const size_t N = L.size(); if (!N) return;
                const double c = 343.0, v = clampd(p.speed, 0.0, 300.0), d = clampd(p.distance, 0.5, 5000.0), t0 = p.at; Buffer sl = L, sr_ = R;
                auto dist = [&](double t) { const double x = v * (t - t0); return std::sqrt(d * d + x * x); };
                double te = 0.0, zl = 0.0, zr = 0.0, a = 1.0;
                for (size_t i = 0; i < N; ++i) {
                    const double t = static_cast<double>(i) / sr;                                                    // heard at t, sent at te: te + (r - d) / c = t
                    for (int k = 0; k < (i == 0 ? 40 : 3); ++k) { const double r = dist(te), x = v * (te - t0); te -= (te + (r - d) / c - t) / (1.0 + v * x / (r * c)); }
                    const double r = dist(te), x = v * (te - t0), pos = te * sr;
                    double l = 0.0, rr = 0.0;
                    if (pos >= 0.0 && pos + 1.0 < static_cast<double>(N)) {
                        const size_t n = static_cast<size_t>(pos); const double fr = pos - static_cast<double>(n);
                        auto tap = [&](const Buffer& b) {                                                            // cubic, so the shifted copy stays clean
                            const double y0 = n > 0 ? b[n - 1] : b[n], y1 = b[n], y2 = b[n + 1], y3 = n + 2 < N ? b[n + 2] : y2;
                            return y1 + 0.5 * fr * (y2 - y0 + fr * (2.0 * y0 - 5.0 * y1 + 4.0 * y2 - y3 + fr * (3.0 * (y1 - y2) + y3 - y0)));
                        };
                        l = tap(sl); rr = tap(sr_);
                    }
                    if ((i & 15u) == 0u) a = 1.0 - std::exp(-TWO_PI * clampd(18000.0 / (1.0 + (r - d) * p.air / 40.0), 300.0, 0.45 * sr) / sr);
                    zl += a * (l - zl); zr += a * (rr - zr);
                    const double g = std::pow(d / r, clampd(p.fall, 0.0, 2.0)), pan = clampd(x / r * p.width, -1.0, 1.0), th = (pan + 1.0) * PI / 4.0, mid = 0.5 * (zl + zr), side = 0.5 * (zl - zr);
                    L[i] = static_cast<float>(g * (mid * std::cos(th) * 1.4142 + side)); R[i] = static_cast<float>(g * (mid * std::sin(th) * 1.4142 - side));
                }
            }

            /// First reflections off the walls, then a tail that spreads out in stereo and darkens as it fades.
            /// `wl` / `wr` hold what goes into the room; the result is added to L / R so that the room carries `mix` times its level.
            inline void apply_room(Buffer& L, Buffer& R, const Buffer& wl, const Buffer& wr, const RoomP& p, double sr, uint64_t seed) {
                const size_t N = L.size(); if (!N || p.mix <= 0.0) return;
                const double size = clampd(p.size, 1.0, 200.0), t60 = clampd(p.t60, 0.05, 12.0), damp = clampd(p.damping, 0.0, 0.95); Rng rng(seed);
                Buffer outl(N, 0.0f), outr(N, 0.0f), inl(N, 0.0f), inr(N, 0.0f);
                { double a = 0, b = 0; const double k = 1.0 - 0.6 * damp; for (size_t i = 0; i < N; ++i) { a += k * (wl[i] - a); b += k * (wr[i] - b); inl[i] = static_cast<float>(a); inr[i] = static_cast<float>(b); } }
                for (int k = 0; k < 14; ++k) {                                                                       // each wall answers once on each side
                    const double path = size * (0.35 + 1.9 * rng.uniform()), g = 0.8 * size / (size + path * 1.4) * std::pow(10.0, -3.0 * path / 343.0 / t60) * (rng.chance(0.5) ? 1.0 : -1.0);
                    const size_t dl = static_cast<size_t>((path / 343.0 + 0.0006 * rng.uniform()) * sr) + 1, dr = static_cast<size_t>((path / 343.0 + 0.0006 * rng.uniform()) * sr) + 1; const double side = rng.bipolar() * 0.6;
                    for (size_t i = dl; i < N; ++i) outl[i] += static_cast<float>(g * (1.0 - side) * (0.7 * inl[i - dl] + 0.3 * inr[i - dl]));
                    for (size_t i = dr; i < N; ++i) outr[i] += static_cast<float>(g * (1.0 + side) * (0.7 * inr[i - dr] + 0.3 * inl[i - dr]));
                }
                constexpr size_t D = 8; std::vector<float> line[D]; size_t at[D] = {}; double z[D] = {}, fb[D];
                static const double shape[D] = { 1.0, 1.127, 1.283, 1.411, 1.597, 1.733, 1.901, 2.113 };
                const double base = clampd(size * 1.1 / 343.0, 0.011, 0.075);
                for (size_t k = 0; k < D; ++k) { const double s = base * shape[k] * (1.0 + 0.02 * rng.uniform()); line[k].assign(static_cast<size_t>(s * sr) + 2, 0.0f); fb[k] = std::pow(10.0, -3.0 * s / t60); }
                std::vector<float> dif[4]; size_t da[4] = {}; for (int k = 0; k < 4; ++k) dif[k].assign(static_cast<size_t>((0.0023 + 0.0031 * k + 0.0009 * rng.uniform()) * sr) + 2, 0.0f);
                for (size_t i = 0; i < N; ++i) {
                    double in[2] = { inl[i], inr[i] };
                    for (int k = 0; k < 4; ++k) { double& x = in[k & 1]; const double y = dif[k][da[k]], w = x - 0.62 * y; dif[k][da[k]] = static_cast<float>(w); da[k] = (da[k] + 1) % dif[k].size(); x = y + 0.62 * w; }
                    double y[D], sum = 0.0;
                    for (size_t k = 0; k < D; ++k) { y[k] = line[k][at[k]]; z[k] = y[k] * (1.0 - damp * 0.7) + z[k] * damp * 0.7; y[k] = z[k] * fb[k]; sum += y[k]; }
                    for (size_t k = 0; k < D; ++k) { line[k][at[k]] = static_cast<float>(y[k] - sum * (2.0 / D) + ((k & 1u) ? in[1] : in[0]) * 0.5); at[k] = (at[k] + 1) % line[k].size(); }
                    outl[i] += static_cast<float>(0.55 * (y[0] + y[2] - y[4] + y[6])); outr[i] += static_cast<float>(0.55 * (y[1] - y[3] + y[5] + y[7]));
                }
                double dry = 0.0, wet = 0.0; for (size_t i = 0; i < N; ++i) { dry += double(wl[i]) * wl[i] + double(wr[i]) * wr[i]; wet += double(outl[i]) * outl[i] + double(outr[i]) * outr[i]; }
                const double g = wet > 1e-18 ? p.mix * std::sqrt(dry / wet) : 0.0;
                for (size_t i = 0; i < N; ++i) { L[i] += static_cast<float>(g * outl[i]); R[i] += static_cast<float>(g * outr[i]); }
            }
        }
    }
}
