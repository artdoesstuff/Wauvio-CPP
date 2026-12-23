#pragma once

#include "scene_words.hpp"

#include "../../fx.hpp"
#include "../../sfx.hpp"

#include <future>
#include <thread>

// Plays a scene for as long as it is needed. Nothing is looped: beds are rendered in stretches that each get a new seed and
// fade into each other, and every bird call, car and footstep is made for the moment it is heard.
namespace wauvio {
    namespace sfx {
        namespace scenes {
            namespace detail {
                inline constexpr double kMaxSeconds = 3600.0;

                /// The preset behind a sound's name: a scene sound, an emoji sound, a built-in or custom preset, or a .wsfx file.
                class Sounds {
                public:
                    const Preset& get(const std::string& name) {
                        const auto known = ready_.find(name);
                        if (known != ready_.end()) return known->second;
                        const auto from_text = [&](const char* text) {
                            wsfx::WsfxPreset wp; std::string err;
                            if (!wsfx::parse(text, wp, &err)) throw Error(name + ": " + err);
                            return wsfx::to_preset(wp, &builtin_registry());
                        };
                        for (const PackSound& s : kSounds) if (name == s.id) return keep(name, from_text(s.text));
                        for (const auto& s : emoji_sounds::kPack) if (name == s.id) return keep(name, from_text(s.text));
                        if (wsfx::is_wsfx_path(name)) {
                            wsfx::WsfxPreset wp; std::string err;
                            if (!wsfx::load(name, wp, &err)) throw Error("'" + name + "': " + err);
                            return keep(name, wsfx::to_preset(wp, &builtin_registry()));
                        }
                        if (const Preset* p = wsfx::custom_registry().find(name)) return keep(name, *p);
                        if (const Preset* p = builtin_registry().find(name)) return keep(name, *p);
                        throw Error("scene: unknown sound '" + name + "'");
                    }
                private:
                    const Preset& keep(const std::string& name, Preset p) { return ready_.emplace(name, std::move(p)).first->second; }
                    std::map<std::string, Preset> ready_;
                };

                inline StereoBuffer take(const Preset& p, uint64_t seed, double seconds, int sr) {
                    Effect fx(p); fx.seed(seed);
                    if (seconds > 0.0) { const ParamSpec* d = p.find_param("duration"); fx.set("duration", clampd(seconds, d->min, d->max)); }
                    RenderSettings rs; rs.sample_rate = sr;
                    return fx.render(rs).to_stereo();
                }

                /// Plays `b` faster or slower, which moves its pitch along.
                inline StereoBuffer repitch(const StereoBuffer& b, double semis) {
                    if (std::fabs(semis) < 0.01 || b.size() < 4) return b;
                    const double step = semis_to_ratio(semis); const size_t n = static_cast<size_t>(static_cast<double>(b.size() - 3) / step);
                    StereoBuffer out; out.L.resize(n); out.R.resize(n);
                    const auto at = [&](const Buffer& x, double pos) {
                        const size_t i = static_cast<size_t>(pos); const double f = pos - static_cast<double>(i);
                        const double y0 = i ? x[i - 1] : x[0], y1 = x[i], y2 = x[i + 1], y3 = x[i + 2];
                        return static_cast<float>(y1 + 0.5 * f * (y2 - y0 + f * (2.0 * y0 - 5.0 * y1 + 4.0 * y2 - y3 + f * (3.0 * (y1 - y2) + y3 - y0))));
                    };
                    for (size_t i = 0; i < n; ++i) { const double pos = static_cast<double>(i) * step; out.L[i] = at(b.L, pos); out.R[i] = at(b.R, pos); }
                    return out;
                }

                /// Calls make(i) on a few threads and use(i, result) in order on this one, so the result never depends on timing.
                template <class Make, class Use>
                inline void in_order(size_t n, const Make& make, const Use& use) {
                    const size_t at_once = std::clamp<size_t>(std::thread::hardware_concurrency(), 1, 8);
                    for (size_t i = 0; i < n; i += at_once) {
                        std::vector<std::future<StereoBuffer>> batch;
                        for (size_t k = i; k < std::min(n, i + at_once); ++k) batch.push_back(std::async(std::launch::async, make, k));
                        for (size_t k = 0; k < batch.size(); ++k) use(i + k, batch[k].get());
                    }
                }

                /// Gain that brings a sound to `lufs`: the average for beds, the loudest 400 ms for events.
                inline double gain_to(const StereoBuffer& b, double lufs, bool moment, int sr) {
                    StereoBuffer padded = b;                                     // the meter needs at least 400 ms
                    const size_t least = b.size() + static_cast<size_t>(sr / 2);
                    if (moment) { padded.L.resize(least, 0.0f); padded.R.resize(least, 0.0f); }
                    const auto m = wauvio::fx::measure_loudness(padded, sr);
                    const double have = moment ? m.momentary_max_lufs : m.integrated_lufs;
                    if (have < -90.0) return 0.0;
                    const double gain = db_to_lin(lufs - have);
                    if (!moment) return gain;
                    float peak = 1e-9f;                                          // a click is short, so its loudness says little: hold its peak too
                    for (size_t i = 0; i < b.size(); ++i) peak = std::max({ peak, std::fabs(b.L[i]), std::fabs(b.R[i]) });
                    return std::min(gain, db_to_lin(lufs + 16.0) / peak);
                }

                /// Strength of the wind, 0..1, with calm spells between the gusts.
                inline double gust_at(double t, uint64_t seed) {
                    const double x = 0.5 + 0.5 * (0.6 * value_noise(t / 9.0, seed) + 0.3 * value_noise(t / 3.7, mix_seed(seed, 1)) + 0.35 * value_noise(t / 31.0, mix_seed(seed, 2)));
                    return clampd(x, 0.0, 1.0);
                }

                struct Mix {
                    StereoBuffer dry, wet;                                       ///< straight to the ear, and into the surroundings
                    explicit Mix(size_t n) { for (Buffer* b : { &dry.L, &dry.R, &wet.L, &wet.R }) b->assign(n, 0.0f); }
                };

                inline void add_bed(Mix& mix, const Element& e, Sounds& sounds, uint64_t seed, uint64_t wind, int sr) {
                    const size_t N = mix.dry.size(); const double total = static_cast<double>(N) / sr, cross = 3.0;
                    Rng rng(seed);
                    StereoBuffer bed; bed.L.assign(N, 0.0f); bed.R.assign(N, 0.0f);
                    struct Stretch { const Preset* sound; uint64_t seed; double at, len; };
                    std::vector<Stretch> plan;
                    for (double t = 0.0; t < total; t += plan.back().len - cross) {
                        const Preset& p = sounds.get(e.sounds[static_cast<size_t>(rng.index(static_cast<int>(e.sounds.size())))]);
                        const uint64_t take_seed = rng.next();
                        plan.push_back({ &p, take_seed, t, rng.range(11.0, 17.0) });
                    }
                    in_order(plan.size(), [&](size_t k) {
                        StereoBuffer b = take(*plan[k].sound, plan[k].seed, plan[k].len, sr);
                        const double g = gain_to(b, e.level, false, sr), top = db_to_lin(e.level + 17.0);   // a loud snap of the fire must not stick out of the song
                        for (Buffer* ch : { &b.L, &b.R }) for (float& v : *ch) v = static_cast<float>(top * std::tanh(g * v / top));
                        return b;
                    }, [&](size_t k, const StereoBuffer& b) {
                        const size_t from = static_cast<size_t>(plan[k].at * sr), n = std::min(b.size(), static_cast<size_t>(plan[k].len * sr));
                        const double nc = cross * sr;
                        for (size_t i = 0; i < n && from + i < N; ++i) {
                            double w = 1.0;                                      // equal power, as the stretches have nothing in common
                            if (k > 0 && static_cast<double>(i) < nc) w = std::sin(0.5 * PI * static_cast<double>(i) / nc);
                            if (const double left = static_cast<double>(n - i); left < nc) w *= std::sin(0.5 * PI * left / nc);
                            bed.L[from + i] += static_cast<float>(w * b.L[i]);
                            bed.R[from + i] += static_cast<float>(w * b.R[i]);
                        }
                    });
                    for (Buffer* ch : { &bed.L, &bed.R }) {                      // the deepest rumble would only cloud the music
                        const auto c = wauvio::fx::design_biquad(wauvio::fx::FilterType::HighPass, sr, 90.0, 0.7071);
                        wauvio::fx::Biquad f; f.set(c);
                        for (float& v : *ch) v = static_cast<float>(f.tick(v));
                    }
                    const uint64_t drift = rng.next(); double l1 = 0, l2 = 0, r1 = 0, r2 = 0, a = 1.0, g = 1.0, g_to = 1.0;
                    for (size_t i = 0; i < N; ++i) {
                        if ((i & 63u) == 0u) {
                            const double t = static_cast<double>(i) / sr, blow = gust_at(t, wind);
                            g_to = db_to_lin(e.swell * (0.75 * value_noise(t / e.slow, drift) + 0.25 * value_noise(t / (0.31 * e.slow), mix_seed(drift, 5))) + e.gust * (blow - 0.6));
                            if (i == 0) g = g_to;
                            if (e.gust > 0.0) a = 1.0 - std::exp(-TWO_PI * std::min(0.45 * sr, 700.0 * std::pow(16.0, blow)) / sr);   // stronger wind is brighter
                        }
                        g += 0.002 * (g_to - g);
                        double l = bed.L[i], r = bed.R[i];
                        if (e.gust > 0.0) { l1 += a * (l - l1); l2 += a * (l1 - l2); r1 += a * (r - r1); r2 += a * (r1 - r2); l = l2; r = r2; }
                        const double mid = 0.5 * (l + r), side = 0.5 * (l - r) * e.width;
                        mix.dry.L[i] += static_cast<float>(g * (mid + side)); mix.dry.R[i] += static_cast<float>(g * (mid - side));
                    }
                }

                /// Places one sound at `t`: further away it is quieter, duller and more lost in the surroundings.
                inline void place(Mix& mix, const StereoBuffer& b, const Element& e, double t, double pan, double dist, bool flip, int sr) {
                    const size_t N = mix.dry.size(); if (t < 0.0) return;
                    const size_t from = static_cast<size_t>(t * sr);
                    const double near = e.dist.lo, fall = std::pow(near / std::max(near, dist), 0.9);
                    const double a = 1.0 - std::exp(-TWO_PI * clampd(18000.0 / (1.0 + dist / 45.0), 500.0, 0.45 * sr) / sr);
                    const double dry = fall, wet = std::sqrt(fall) * clampd(0.05 + dist / 90.0, 0.0, 0.6);
                    const double th = (clampd(pan, -1.0, 1.0) + 1.0) * PI / 4.0, gl = std::cos(th) * 1.4142, gr = std::sin(th) * 1.4142;
                    const double spread = e.moves ? 1.0 : e.width * clampd(12.0 / dist, 0.1, 1.0);           // far things are small
                    double zl = 0.0, zr = 0.0;
                    for (size_t i = 0; i < b.size() && from + i < N; ++i) {
                        zl += a * ((flip ? b.R[i] : b.L[i]) - zl); zr += a * ((flip ? b.L[i] : b.R[i]) - zr);
                        const double mid = 0.5 * (zl + zr), side = 0.5 * (zl - zr) * spread, l = mid * gl + side, r = mid * gr - side;
                        mix.dry.L[from + i] += static_cast<float>(dry * l); mix.dry.R[from + i] += static_cast<float>(dry * r);
                        mix.wet.L[from + i] += static_cast<float>(wet * l); mix.wet.R[from + i] += static_cast<float>(wet * r);
                    }
                }

                inline void add_event(Mix& mix, const Element& e, Sounds& sounds, double busy, uint64_t seed, int sr) {
                    const double total = static_cast<double>(mix.dry.size()) / sr, rate = e.rate * busy;
                    if (rate <= 0.0) return;
                    const double every = 60.0 * e.voices / rate;
                    struct Moment { const Preset* sound; uint64_t seed; double dur, pitch, level, at, pan, dist; bool flip; };
                    std::vector<Moment> plan;
                    for (int v = 0; v < e.voices; ++v) {
                        Rng rng(mix_seed(seed, static_cast<uint64_t>(v) + 1));
                        // What stays the same about this bird, dog or passer-by.
                        double pitch = e.pitch * rng.bipolar(), pace = rng.range(e.gap.lo, e.gap.hi);
                        double pan = rng.range(e.pan.lo, e.pan.hi), dist = e.dist.lo * std::pow(e.dist.hi / e.dist.lo, rng.uniform());
                        struct Syllable { int sound; double pitch, gap; };
                        std::vector<Syllable> song;                              // its own tune, which it returns to with small changes
                        for (int i = 0; i < 4; ++i) song.push_back({ rng.index(static_cast<int>(e.sounds.size())), 0.25 * e.pitch * rng.bipolar(), rng.range(0.85, 1.2) });
                        double t = rng.uniform() * std::min(every, 25.0) + 0.3;
                        while (t < total) {
                            if (e.moves || e.walk > 0.0 || rng.chance(0.2)) {    // someone else, or it has moved
                                pan = rng.range(e.pan.lo, e.pan.hi); dist = e.dist.lo * std::pow(e.dist.hi / e.dist.lo, rng.uniform());
                                if (e.moves || e.walk > 0.0) { pitch = e.pitch * rng.bipolar(); pace = rng.range(e.gap.lo, e.gap.hi); }
                            }
                            const int count = static_cast<int>(std::lround(rng.range(e.count.lo, e.count.hi)));
                            const double side = rng.chance(0.5) ? 1.0 : -1.0, loud = 2.0 * rng.bipolar(), half = 0.5 * count * pace;
                            double at = t;
                            for (int i = 0; i < count && at < total; ++i) {
                                const Syllable& s = song[static_cast<size_t>(i) % song.size()];
                                const int which = rng.chance(0.15) ? rng.index(static_cast<int>(e.sounds.size())) : s.sound;
                                const Preset& sound = sounds.get(e.sounds[static_cast<size_t>(which)]);
                                Moment m{ &sound, rng.next(), 0.0, pitch + s.pitch, e.level + loud, at, e.moves ? 0.0 : pan, dist, side < 0.0 };
                                m.pitch += 0.04 * e.pitch * rng.bipolar(); m.level += 1.5 * rng.bipolar();
                                if (e.dur.hi > 0.0) m.dur = rng.range(e.dur.lo, e.dur.hi);
                                if (e.walk > 0.0) { const double x = side * e.walk * (at - t - half); m.dist = std::hypot(dist, x); m.pan = 0.9 * x / m.dist; }
                                plan.push_back(m);
                                at += pace * (e.walk > 0.0 ? 1.0 : s.gap) * (1.0 + 0.04 * rng.gaussian()) * (e.loose > 0.0 ? lerp(1.0, -std::log(1.0 - rng.uniform()), e.loose) : 1.0);
                            }
                            t = at + every * clampd(0.35 - 0.65 * std::log(1.0 - rng.uniform()), 0.35, 3.0);
                        }
                    }
                    in_order(plan.size(), [&](size_t k) {
                        const Moment& m = plan[k];
                        StereoBuffer b = repitch(take(*m.sound, m.seed, m.dur, sr), m.pitch);
                        apply_gain(b, static_cast<float>(gain_to(b, m.level, true, sr)));
                        return b;
                    }, [&](size_t k, const StereoBuffer& b) { place(mix, b, e, plan[k].at, plan[k].pan, plan[k].dist, plan[k].flip, sr); });
                }
            }

            /// `seconds` of a scene. The same text and seed give the same audio; another seed is another evening in the same place.
            inline StereoBuffer render(const Scene& sc, double seconds, int sr = 44100, uint64_t seed = 1) {
                using namespace sfx::detail;
                if (!std::isfinite(seconds) || seconds <= 0.0) return {};
                if (seconds > detail::kMaxSeconds) throw Error("a scene can last an hour at most");
                const size_t N = static_cast<size_t>(seconds * sr);
                uint64_t base = seed; for (const auto& t : sc.tags) for (char c : t) base = mix_seed(base, static_cast<unsigned char>(c));
                const uint64_t wind = mix_seed(base, 0x77);
                detail::Sounds sounds;
                detail::Mix here(N), outside(N); bool any_outside = false;
                std::map<std::string, int> seen;
                for (const Element& e : sc.elements) {
                    uint64_t es = base; for (char c : e.name) es = mix_seed(es, static_cast<unsigned char>(c));
                    es = mix_seed(es, static_cast<uint64_t>(seen[e.name]++));    // adding a word leaves the other elements as they were
                    detail::Mix& mix = e.outside ? outside : here;
                    any_outside = any_outside || e.outside;
                    if (e.event) detail::add_event(mix, e, sounds, sc.rate, es, sr);
                    else detail::add_bed(mix, e, sounds, es, wind, sr);
                }
                const auto surround = [&](detail::Mix& m, double size, double t60, double damp) {
                    RoomP room; room.size = size; room.t60 = t60; room.damping = damp; room.mix = 1.0;
                    apply_room(m.dry.L, m.dry.R, m.wet.L, m.wet.R, room, sr, mix_seed(base, 0x4007));
                };
                if (any_outside) {                                               // walls let the low part through and a little of the rest
                    surround(outside, 60.0, 1.0, 0.7);
                    const double a = 1.0 - std::exp(-TWO_PI * 420.0 / sr);
                    for (auto [in, out] : { std::pair<Buffer*, Buffer*>{ &outside.dry.L, &here.dry.L }, { &outside.dry.R, &here.dry.R } }) {
                        double z1 = 0.0, z2 = 0.0;
                        for (size_t i = 0; i < N; ++i) { z1 += a * ((*in)[i] - z1); z2 += a * (z1 - z2); (*out)[i] += static_cast<float>(1.1 * z2 + 0.12 * (*in)[i]); }
                    }
                }
                surround(here, sc.space_size, sc.space_t60, sc.space_damp);
                here.dry.sub_flags = SUB_SFX;
                return std::move(here.dry);
            }

            /// `scenes::render("rainy street at night", 60.0)`
            inline StereoBuffer render(const std::string& text, double seconds, int sr = 44100, uint64_t seed = 1, int version = 1) {
                const Scene sc = read(text, {}, version);
                if (sc.elements.empty()) throw Error("scene '" + text + "' has nothing in it; words to use: " + known_words());
                return render(sc, seconds, sr, seed);
            }
        }
    }
}
