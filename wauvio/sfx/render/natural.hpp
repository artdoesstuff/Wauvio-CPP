#pragma once
#include "objects.hpp"

// Sources for sounds from nature and everyday life. They are built from many small events that all differ a little,
// because that is what separates a recording of rain, a fire or an animal from one steady wave with an envelope.
namespace wauvio {
    namespace sfx {
        namespace detail {
            /// Smooth random movement around 0, about -1..1: a slow part plus a smaller faster one.
            inline double wander_at(double t, double rate, uint64_t seed) noexcept { return 0.7 * value_noise(t * rate, seed) + 0.3 * value_noise(t * rate * 2.7 + 17.0, mix_seed(seed, 3)); }

            /// Bubbles, crackle, pings: `density` small events per second, each with its own frequency, length, level and place.
            /// With `right`, both channels get the same events at different levels; `width` is how far apart they land.
            inline void gen_particles(const Source& s, size_t N, size_t Nlen, double sr, uint64_t seed, double width, Buffer& left, Buffer* right) {
                left.assign(N, 0.0f); if (right) right->assign(N, 0.0f);
                Rng rng(seed); const double nyq = 0.45 * sr;
                const double lo = clampd(std::min(s.freq_lo, s.freq_hi), 20.0, nyq), hi = clampd(std::max(s.freq_lo, s.freq_hi), 20.0, nyq);
                const double len_lo = clampd(s.event_ms_lo, 0.2, 2000.0), len_hi = std::max(len_lo, clampd(s.event_ms_hi, 0.2, 2000.0));
                const double clump = clampd(s.clump, 0.0, 0.95), top = static_cast<double>(std::max<size_t>(Nlen, 1));
                double t = 0.0; size_t events = 0;
                while (events++ < 400000) {
                    if (clump > 0.0 && rng.chance(clump)) t += sr * 0.012 * -std::log(1.0 - rng.uniform());          // a burst goes on
                    else {
                        // Time to the next event at a density that moves: walk in small steps where nothing happens.
                        double need = -std::log(1.0 - rng.uniform());
                        while (t < top) {
                            const double rate = clampd(s.density.at(clampd(t / top, 0.0, 1.0)), 0.0, 20000.0) * (1.0 - clump) / sr, step = sr * 0.005;
                            if (rate * step >= need) { t += need / rate; break; }
                            need -= rate * step; t += step;
                        }
                    }
                    if (t >= top) break;
                    const size_t n0 = static_cast<size_t>(t);
                    const double size = rng.uniform();                                                                // 0 small and high .. 1 big and low
                    const double f = hi * std::pow(lo / hi, clampd(size + 0.15 * rng.bipolar(), 0.0, 1.0)), amp = std::pow(std::max(1e-3, rng.uniform()), std::max(0.0, s.contrast));
                    const double ms = len_lo * std::pow(len_hi / len_lo, clampd(0.6 * size + 0.4 * rng.uniform(), 0.0, 1.0)), pan = rng.bipolar() * width;
                    const double th = (pan + 1.0) * PI / 4.0, gl = right ? amp * std::cos(th) * 1.4142 : amp, gr = amp * std::sin(th) * 1.4142;
                    const double tau = ms * 0.001 * sr / 6.9; const size_t life = std::min(N - n0, static_cast<size_t>(ms * 0.0012 * sr) + 8);
                    const double decay = std::exp(-1.0 / std::max(1.0, tau)); double a = 1.0;
                    auto put = [&](size_t i, double v) { left[n0 + i] += static_cast<float>(v * gl); if (right) (*right)[n0 + i] += static_cast<float>(v * gr); };
                    if (s.particle == ParticleKind::Bubble) {
                        // A bubble rings like a tiny bell, and the pitch climbs as it nears the surface.
                        const double climb = s.rise * (0.3 + 1.4 * rng.uniform()) / std::max(1.0, tau * 6.9), in = std::max(4.0, sr / f * 0.5); double ph = 0.0;
                        for (size_t i = 0; i < life; ++i) { ph += std::min(nyq, f * std::exp2(climb * static_cast<double>(i))) / sr; const double x = static_cast<double>(i); put(i, a * std::min(1.0, x / in) * std::sin(TWO_PI * ph)); a *= decay; }
                    } else if (s.particle == ParticleKind::Ping) {
                        const double r2 = 2.1 + 0.9 * rng.uniform(), r3 = 4.0 + 1.8 * rng.uniform(); double p1 = rng.uniform(), p2 = rng.uniform(), p3 = rng.uniform();
                        for (size_t i = 0; i < life; ++i) {
                            double v = std::sin(TWO_PI * p1); if (f * r2 < nyq) v += 0.5 * a * std::sin(TWO_PI * p2); if (f * r3 < nyq) v += 0.35 * a * a * std::sin(TWO_PI * p3);
                            p1 += f / sr; p2 += f * r2 / sr; p3 += f * r3 / sr; put(i, a * v * std::min(1.0, static_cast<double>(i) / 6.0)); a *= decay;
                        }
                    } else {
                        Svf filter; const double g = std::tan(PI * f / sr), k = 1.0 / clampd(s.event_q, 0.5, 30.0); double lp, bp, hp;
                        for (size_t i = 0; i < life; ++i) { filter.tick(a * rng.bipolar(), g, k, lp, bp, hp); put(i, bp * k * 1.6); a *= decay; }
                    }
                }
            }

            /// An animal voice: vocal folds that are never quite regular, breath, and a throat with its own resonances.
            inline Buffer gen_voice(const Source& s, size_t N, size_t Nlen, double sr, uint64_t seed) {
                Buffer out(N, 0.0f); if (!N || (s.tract.empty() && s.say.empty())) return out;
                Rng rng(seed); const double nyq = 0.45 * sr; size_t K = s.tract.size(); for (const auto& m : s.say) K = std::max(K, m.tract.size()); K = std::min<size_t>(K, 10);
                std::vector<Svf> f(K); std::vector<double> g(K), k(K), amp(K);
                double ph = rng.uniform(), jit = 0.0, shim = 1.0, lp1 = 0.0, tilt = 0.5, f0 = 200.0, breath = 0.0, rough = 0.0, growl = 0.0, hold = 0.0; uint64_t cycle = 0;
                const uint64_t ws = mix_seed(seed, 0x3A);
                double loose = 0.0, swell = 1.0; const double slack = 1.0 - std::exp(-TWO_PI * 45.0 * 16.0 / sr);           // folds that slip move at about 45 Hz
                auto mouth = [&](size_t j, double u, double open) {
                    if (s.say.empty()) {
                        Formant a = s.tract[j];
                        if (j < s.tract_closed.size()) { const Formant& b = s.tract_closed[j]; a.hz = b.hz * std::pow(a.hz / b.hz, open); a.width = lerp(b.width, a.width, open); a.amp = lerp(b.amp, a.amp, open); }
                        return a;
                    }
                    size_t i = 0; while (i + 1 < s.say.size() && s.say[i + 1].at <= u) ++i;
                    const TractKey &p = s.say[i], &q = s.say[std::min(i + 1, s.say.size() - 1)];
                    Formant a = j < p.tract.size() ? p.tract[j] : j < q.tract.size() ? q.tract[j] : Formant{ 1000.0, 200.0, 0.0 }, b = j < q.tract.size() ? q.tract[j] : a;
                    if (j >= p.tract.size()) a.amp = 0.0;
                    if (j >= q.tract.size()) b.amp = 0.0;
                    double v = q.at > p.at ? clampd((u - p.at) / (q.at - p.at), 0.0, 1.0) : 0.0; v = v * v * (3.0 - 2.0 * v);
                    return Formant{ a.hz * std::pow(b.hz / a.hz, v), lerp(a.width, b.width, v), lerp(a.amp, b.amp, v) };
                };
                auto flow = [&](double p) { p = wrap01(p) / clampd(s.pulse, 0.2, 0.95); return p >= 1.0 ? 0.0 : p < 0.67 ? 0.5 - 0.5 * std::cos(PI * p / 0.67) : std::cos(0.5 * PI * (p - 0.67) / 0.33); };
                for (size_t i = 0; i < N; ++i) {
                    if ((i & 15u) == 0u) {
                        const double u = unit_pos(i, Nlen), t = static_cast<double>(i) / sr;
                        f0 = clampd(midi_to_hz(s.pitch.at(u) + s.wander * wander_at(t, s.wander_rate, ws)), 8.0, nyq);
                        breath = clampd(s.breath_curve.at(u), 0.0, 1.0); rough = clampd(s.rough.at(u), 0.0, 1.0); growl = clampd(s.growl.at(u), 0.0, 1.0);
                        if (const double h = clampd(s.harsh.at(u), 0.0, 1.0); h > 0.0) { loose += slack * (rng.gaussian() - loose); f0 *= std::exp2(h * 1.1 * loose); swell = std::max(0.1, 1.0 + 1.5 * h * loose); } else swell = 1.0;
                        const double open = clampd(s.open.at(u), 0.0, 1.0), sh = semis_to_ratio(s.formant_shift.at(u));
                        tilt = 1.0 - std::exp(-TWO_PI * clampd(s.bright.at(u), 100.0, nyq) / sr);
                        for (size_t j = 0; j < K; ++j) {
                            const Formant a = mouth(j, u, open);
                            const double fc = clampd(a.hz * sh, 40.0, nyq); g[j] = std::tan(PI * fc / sr); k[j] = clampd(a.width / fc, 0.01, 2.0); amp[j] = a.hz * sh < nyq ? a.amp * ((j & 1u) ? -1.0 : 1.0) : 0.0;
                        }
                    }
                    const double dt = std::min(0.45, f0 * (1.0 + jit) / sr); ph += dt;
                    if (ph >= 1.0) {                                                                                 // a new cycle of the folds
                        ph -= 1.0; ++cycle; jit = rough * 0.09 * rng.gaussian(); hold = 0.6 * hold + 0.4 * rng.gaussian();
                        shim = std::max(0.05, (1.0 + rough * 0.5 * hold) * (1.0 - growl * ((cycle & 1u) ? 0.75 : 0.0)) * (1.0 - 0.4 * growl * ((cycle % 3u) == 0u ? 1.0 : 0.0)));
                    }
                    const double pulse = (s.pulse > 0.0 ? 0.25 * s.pulse * (flow(ph) - flow(ph - dt)) / dt : wave_sample(Wave::Saw, wrap01(ph), dt, 0.5)) * shim * swell; lp1 += tilt * (pulse - lp1);
                    const double air = rng.bipolar() * (0.35 + 0.9 * wrap01(ph) * shim), exc = (1.0 - breath) * lp1 + breath * air;
                    double acc = 0.0, lp, bp, hp;
                    for (size_t j = 0; j < K; ++j) if (amp[j] != 0.0) { f[j].tick(exc, g[j], k[j], lp, bp, hp); acc += amp[j] * bp * k[j]; }
                    out[i] = static_cast<float>(acc);
                }
                return out;
            }

            /// A motor: one burst of gas per firing, each cylinder a little different. `pitch` is the firing rate.
            inline Buffer gen_motor(const Source& s, size_t N, size_t Nlen, double sr, uint64_t seed) {
                Buffer out(N, 0.0f); Rng rng(seed); const size_t C = static_cast<size_t>(std::max(1, std::min(s.cylinders, 16)));
                std::vector<double> own(C); for (auto& v : own) v = 1.0 - s.uneven * rng.uniform();
                double ph = 0.0, rate = 50.0, jit = 0.0, a = 0.0, b = 0.0, air = 0.0, da = 0.0, db = 0.0, gate = 1.0; size_t c = 0; const uint64_t ws = mix_seed(seed, 0x4D);
                for (size_t i = 0; i < N; ++i) {
                    if ((i & 15u) == 0u) {
                        const double u = unit_pos(i, Nlen); rate = clampd(s.density.at(u) * std::exp2(s.wander / 12.0 * wander_at(static_cast<double>(i) / sr, s.wander_rate, ws)), 0.5, 2000.0);
                        gate = clampd(s.breath_curve.at(u), 0.0, 1.0); const double len = clampd(sr / rate, 8.0, 0.09 * sr); da = std::exp(-1.0 / (0.16 * len)); db = std::exp(-1.0 / (0.42 * len));
                    }
                    ph += rate * (1.0 + jit) / sr;
                    if (ph >= 1.0) { ph -= 1.0; c = (c + 1) % C; const double v = own[c] * (1.0 - 0.25 * s.uneven * rng.uniform()); a += v; b += v; air = v; jit = 0.05 * s.uneven * rng.gaussian(); }
                    a *= da; b *= db; air *= db;                                                                     // the push and the slower fall of the pressure
                    out[i] = static_cast<float>((a - 0.62 * b) * (1.0 - gate) * 1.6 + gate * air * rng.bipolar());
                }
                return out;
            }

            inline Buffer generate_source(const Source& s, size_t N, size_t Nlen, double sr, uint64_t seed) {
                switch (s.kind) {
                    case SourceKind::Osc:      return gen_osc(s, N, Nlen, sr, seed);
                    case SourceKind::Noise:    return gen_noise(s, N, Nlen, sr, seed);
                    case SourceKind::Additive: return gen_additive(s, N, Nlen, sr, seed);
                    case SourceKind::Modal:    return gen_modal(s, N, Nlen, sr, seed);
                    case SourceKind::Formant:  return gen_formant(s, N, Nlen, sr, seed);
                    case SourceKind::Grain:    return gen_grain(s, N, Nlen, sr, seed);
                    case SourceKind::Pluck:    return gen_pluck(s, N, Nlen, sr, seed);
                    case SourceKind::Chaos:    return gen_chaos(s, N, Nlen, sr, seed);
                    case SourceKind::Particles: { Buffer b; gen_particles(s, N, Nlen, sr, seed, 0.0, b, nullptr); return b; }
                    case SourceKind::Voice:    return gen_voice(s, N, Nlen, sr, seed);
                    case SourceKind::Motor:    return gen_motor(s, N, Nlen, sr, seed);
                    case SourceKind::Hit:      return gen_hit(s, N, Nlen, sr, seed);
                    case SourceKind::None:     break;
                }
                throw Error("layer has no source");
            }
        }
    }
}
