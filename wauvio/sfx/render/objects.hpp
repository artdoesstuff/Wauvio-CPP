#pragma once
#include "sources.hpp"

// How a real object answers when it is hit, scraped or shaken. A table of modes (`modal`) has a handful of clean partials,
// which the ear takes for a bell or a synth. A door, a blade or a hand has hundreds of them, close together, and the high
// ones die first. So a body is described by how loud and how long each part of the spectrum rings, and the partials are drawn from that.
namespace wauvio {
    namespace sfx {
        namespace detail {
            /// Level (dB per octave band) and time to fall by 20 dB (ms) at `hz`, read between the points of the body.
            inline void body_at(const std::vector<BodyBand>& b, double hz, double& db, double& ms) noexcept {
                size_t i = 1; while (i + 1 < b.size() && hz > b[i].hz) ++i;
                if (b.size() < 2) { db = b[0].db; ms = b[0].ms; return; }
                const double u = clampd(std::log(hz / b[i - 1].hz) / std::max(1e-6, std::log(b[i].hz / b[i - 1].hz)), 0.0, 1.0);
                db = lerp(b[i - 1].db, b[i].db, u); ms = b[i - 1].ms * std::pow(b[i].ms / b[i - 1].ms, u);
            }

            struct BodyMode { double hz, amp, ms, phase; };
            struct Body {
                std::vector<BodyMode> modes; std::vector<BodyMode> bands;     ///< the partials, and octave bands of noise for all that is too dense to tell apart
                double tonal = 1.0, rush = 0.0;
            };

            inline Body make_body(const BodyShape& s, uint64_t seed) {
                Body o; if (s.bands.empty()) return o;
                Rng rng(seed); const double lo = std::max(20.0, s.bands.front().hz), hi = std::max(lo * 1.01, std::min(20000.0, s.bands.back().hz));
                const double noise = clampd(s.noise, 0.0, 1.0), dense = clampd(s.dense, 0.5, 60.0); o.tonal = std::sqrt(1.0 - noise); o.rush = std::sqrt(noise);
                for (double f = lo; f < hi;) {
                    const double step = 1.0 / (dense * clampd(std::sqrt(f / 1000.0), 0.35, 2.0));                                   // octaves to the next one: the higher, the closer together
                    double db, ms; const double hz = std::min(hi, f * std::exp2(step * rng.uniform())); body_at(s.bands, hz, db, ms);
                    o.modes.push_back({ hz, db_to_lin(db + 5.0 * rng.gaussian() - 2.0) * std::sqrt(step), std::max(0.5, ms * std::exp2(0.35 * rng.gaussian())), rng.uniform() });
                    f *= std::exp2(step);
                }
                for (double f = lo * std::sqrt(2.0); f < hi * 1.4; f *= 2.0) { double db, ms; body_at(s.bands, std::min(f, hi), db, ms); o.bands.push_back({ std::min(f, hi), db_to_lin(db), std::max(0.5, ms), 0.0 }); }
                return o;
            }

            /// Adds one blow. `ratio` moves the pitch of the object, `vary` is how different the struck spot is.
            inline void strike_body(Buffer& out, size_t n0, const Body& o, double vel, double ratio, double vary, double sr, Rng& rng) {
                const size_t N = out.size(); if (n0 >= N) return;
                const double nyq = 0.47 * sr, in = 1.0 / std::max(1.0, 0.0003 * sr);
                auto fall = [&](double ms) { return std::pow(10.0, -1000.0 / (ms * sr)); };
                if (o.tonal > 0.0) for (const BodyMode& m : o.modes) {
                    const double f = m.hz * ratio * (1.0 + 0.004 * vary * rng.bipolar()), amp = vel * o.tonal * m.amp * db_to_lin(6.0 * vary * rng.gaussian()), ms = m.ms * std::exp2(0.3 * vary * rng.bipolar());
                    if (f >= nyq) continue;
                    const double w = TWO_PI * f / sr, d = fall(ms), turn = 2.0 * d * std::cos(w), ph = TWO_PI * (m.phase + 0.3 * vary * rng.uniform());
                    double y0 = amp * std::sin(ph), y1 = amp * d * std::sin(ph + w);                                                // a decaying sine from its last two samples
                    const size_t end = std::min(N, n0 + static_cast<size_t>(ms * 0.0035 * sr) + 32);
                    for (size_t i = n0, k = 0; i < end; ++i, ++k) { out[i] += static_cast<float>(k * in < 1.0 ? y0 * k * in : y0); const double y = turn * y1 - d * d * y0; y0 = y1; y1 = y; }
                }
                if (o.rush > 0.0) for (const BodyMode& b : o.bands) {
                    const double f = std::min(nyq * 0.9, b.hz * ratio), q = 1.2, g = std::tan(PI * f / sr), d = fall(b.ms * std::exp2(0.3 * vary * rng.bipolar()));
                    double a = vel * o.rush * b.amp * db_to_lin(2.0 * vary * rng.gaussian()) * std::sqrt(1.5 * 0.5 * sr * q / (0.785 * f)), lp, x, hp; Svf one, two;
                    const size_t end = std::min(N, n0 + static_cast<size_t>(b.ms * 0.004 * sr + 6.0 * sr / f));
                    for (size_t i = n0, k = 0; i < end; ++i, ++k) { one.tick(a * rng.bipolar() * std::min(1.0, k * in), g, 1.0 / q, lp, x, hp); two.tick(x / q, g, 1.0 / q, lp, x, hp); out[i] += static_cast<float>(x / q); a *= d; }
                }
            }

            /// A soft hammer stays in contact for a moment, and everything faster than that is lost.
            inline void soften(Buffer& b, double ms, double sr) {
                const size_t n = static_cast<size_t>(ms * 0.0005 * sr); if (n < 2) return;
                for (int pass = 0; pass < 2; ++pass) { double sum = 0.0; std::vector<float> line(n, 0.0f); for (size_t i = 0; i < b.size(); ++i) { sum += b[i] - line[i % n]; line[i % n] = b[i]; b[i] = static_cast<float>(sum / static_cast<double>(n)); } }
            }

            inline Buffer gen_hit(const Source& s, size_t N, size_t Nlen, double sr, uint64_t seed) {
                Buffer out(N, 0.0f); if (!N || s.body.bands.empty()) return out;
                const Body o = make_body(s.body, mix_seed(seed, 0xB0D)); Rng rng(seed);
                for (size_t k = 0; k < s.hits.size(); ++k) {
                    const double t = clampd(s.hits[k] + s.hit_jitter * rng.bipolar(), 0.0, 1.0), vel = (s.hit_levels.empty() ? 1.0 : s.hit_levels[k % s.hit_levels.size()]) * (1.0 - s.velocity_var * rng.uniform());
                    strike_body(out, static_cast<size_t>(t * static_cast<double>(Nlen)), o, vel, s.hit_notes.empty() ? 1.0 : semis_to_ratio(s.hit_notes[k % s.hit_notes.size()]), s.vary, sr, rng);
                }
                soften(out, clampd(s.strike_ms, 0.0, 50.0), sr);
                return out;
            }
        }
    }
}
