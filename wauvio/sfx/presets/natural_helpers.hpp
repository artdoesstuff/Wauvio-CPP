#pragma once
#include "extra_helpers.hpp"

// Building blocks for the presets that stand for something real: how objects ring, how throats are shaped, and
// the parts that several of them share (a shot, a blast, a step, a singer). They follow the emoji and scene sounds,
// so a preset and an emoji of the same thing belong to the same world.
namespace wauvio {
    namespace sfx {
        namespace presets {
            using Hits = std::vector<double>;

            /// How things answer when they are struck (Hz, dB, ms).
            namespace objects {
                inline BodyShape door()     { return { { {90,-15,70}, {160,-4,80}, {280,0,66}, {520,-1,48}, {1000,-4,32}, {2000,-9,20}, {4000,-17,12}, {9000,-28,7} }, 9, 0.25 }; }
                inline BodyShape floor()    { return { { {60,-8,60}, {115,0,66}, {220,-1,50}, {430,-4,34}, {900,-9,20}, {2000,-16,11}, {5000,-26,6} }, 8, 0.4 }; }
                inline BodyShape block()    { return { { {300,-20,30}, {560,-6,42}, {900,0,40}, {1700,-3,26}, {3200,-7,15}, {6500,-15,8}, {11000,-26,5} }, 6, 0.15 }; }
                inline BodyShape knuckles() { return { { {400,-8,16}, {900,0,15}, {1800,-1,11}, {3500,-6,8}, {7000,-14,6}, {12000,-24,4} }, 9, 0.6 }; }
                inline BodyShape sole()     { return { { {70,-10,26}, {130,-3,28}, {260,0,22}, {520,-3,15}, {1100,-9,9}, {2500,-16,6} }, 12, 1.0 }; }
                inline BodyShape flesh()    { return { { {45,-6,80}, {85,0,85}, {160,-2,62}, {320,-6,44}, {650,-8,32}, {1300,-8,25}, {2600,-11,19}, {5500,-17,13}, {11000,-26,8} }, 6, 0.75 }; }
                inline BodyShape blade()    { return { { {220,-24,120}, {500,-11,210}, {1000,-4,300}, {2000,0,330}, {3800,-2,290}, {7000,-7,190}, {11000,-14,110}, {16000,-24,60} }, 16, 0.2 }; }
                inline BodyShape plate()    { return { { {90,-9,260}, {180,-2,340}, {380,0,360}, {800,-2,300}, {1700,-5,210}, {3600,-10,130}, {8000,-19,70}, {14000,-30,35} }, 15, 0.2 }; }
                inline BodyShape latch()    { return { { {130,-10,45}, {280,-2,50}, {600,0,48}, {1200,-2,40}, {2400,-4,32}, {4500,-9,22}, {9000,-18,13}, {14000,-28,8} }, 13, 0.35 }; }
                inline BodyShape key()      { return { { {1100,-26,25}, {2200,-9,60}, {3500,-1,95}, {5500,0,95}, {8500,-3,65}, {12000,-9,40}, {17000,-18,22} }, 7, 0.12 }; }
                inline BodyShape coin()     { return { { {2200,-26,60}, {4200,-8,190}, {6200,0,240}, {9500,-3,170}, {13000,-9,100}, {18000,-20,50} }, 5, 0.06 }; }
                inline BodyShape pane()     { return { { {300,-14,16}, {800,-5,22}, {1800,-1,30}, {3600,0,38}, {6500,-2,36}, {10000,-6,26}, {16000,-14,15} }, 14, 0.4 }; }
                inline BodyShape shard()    { return { { {1500,-24,35}, {2800,-8,70}, {4500,0,95}, {7500,-1,85}, {11000,-5,55}, {17000,-14,28} }, 6, 0.08 }; }
                inline BodyShape plastic()  { return { { {200,-10,16}, {500,-3,18}, {1100,0,15}, {2300,-2,11}, {4600,-6,7}, {9000,-14,4} }, 9, 0.5 }; }
                inline BodyShape stone()    { return { { {150,-6,20}, {400,0,17}, {1000,-1,12}, {2500,-3,8}, {6000,-8,5}, {11000,-16,3} }, 9, 0.8 }; }
                inline BodyShape rail()     { return { { {70,-3,90}, {150,0,100}, {320,-2,80}, {750,-6,55}, {1800,-9,36}, {4200,-14,22}, {9000,-24,12} }, 9, 0.5 }; }
                inline BodyShape fiddle()   { return { { {180,-10,14}, {280,0,20}, {460,-1,18}, {700,-5,14}, {1200,-6,10}, {2400,-1,8}, {3400,-4,6}, {6000,-15,4}, {11000,-30,3} }, 10, 0.1 }; }
                inline BodyShape hinge()    { return { { {240,0,40}, {520,-2,34}, {930,-5,24}, {1700,-10,14} }, 10, 0.2 }; }
                inline BodyShape skin()     { return { { {250,-26,16}, {600,-17,13}, {1200,-8,11}, {2000,0,11}, {3200,-4,10}, {5500,-9,8}, {9000,-12,7}, {15000,-18,5} }, 9, 0.5 }; }
                inline BodyShape cymbal()   { return { { {250,-24,500}, {500,-13,900}, {1100,-8,1100}, {2600,-3,1000}, {5000,0,800}, {8500,-1,560}, {13000,-6,360}, {18000,-14,200} }, 26, 0.55 }; }
            }

            /// The same object `semis` higher or lower, ringing `ring` times as long, `tilt` dB per octave brighter.
            inline BodyShape tuned(BodyShape b, double semis, double ring = 1.0, double tilt = 0.0) {
                for (auto& p : b.bands) { p.hz = clampd(p.hz * semis_to_ratio(semis), 20.0, 20000.0); p.ms *= ring; p.db += tilt * std::log2(p.hz / 1000.0); }
                return b;
            }

            /// Partials of real bells, bars and glasses. Unlike the plain tables, the high ones are gone long before the hum.
            inline std::vector<Mode> modes_hand_bell()   { return { {1,1.5,1}, {2.003,1.2,0.7}, {2.76,0.8,0.5}, {4.02,0.55,0.35}, {5.4,0.4,0.35}, {6.8,0.25,0.25}, {8.93,0.16,0.2}, {11.3,0.1,0.12} }; }
            inline std::vector<Mode> modes_desk_bell()   { return { {1,1.5,1}, {1.52,1.0,0.25}, {2.71,0.8,0.55}, {4.3,0.45,0.25}, {5.15,0.35,0.4}, {8.2,0.15,0.2} }; }
            inline std::vector<Mode> modes_chime_bar()   { return { {1,1.8,1}, {2.756,0.9,0.4}, {5.404,0.4,0.25}, {8.933,0.18,0.12} }; }
            inline std::vector<Mode> modes_wine_glass()  { return { {1,1.2,1}, {2.32,0.7,0.55}, {4.25,0.35,0.4}, {6.63,0.18,0.25}, {9.38,0.1,0.12} }; }
            inline std::vector<Mode> modes_glass_chime() { return { {1,1.1,1}, {2.42,0.6,0.4}, {4.6,0.3,0.3}, {6.9,0.15,0.15} }; }
            inline std::vector<Mode> modes_comb_tooth()  { return { {1,1.1,1}, {2.0,0.35,0.18}, {6.27,0.12,0.22}, {9.1,0.05,0.1} }; }

            /// Throat shapes: a grown-up's a, e, i, o, u and a neutral vowel.
            inline std::vector<Formant> vowel(int v, double size = 1.0) {
                static const double hz[6][5] = { {730,1090,2440,3400,4300}, {530,1840,2480,3450,4300}, {290,2250,2950,3500,4300}, {500,880,2410,3300,4200}, {320,800,2250,3250,4200}, {500,1450,2500,3350,4250} };
                static const double amp[6][5] = { {1,0.75,0.35,0.22,0.1}, {1,0.6,0.4,0.22,0.1}, {1,0.4,0.35,0.22,0.1}, {1,0.6,0.16,0.1,0.05}, {1,0.35,0.1,0.07,0.03}, {1,0.55,0.3,0.18,0.08} };
                const size_t k = static_cast<size_t>(std::max(0, std::min(v, 5))); std::vector<Formant> t;
                for (size_t j = 0; j < 5; ++j) t.push_back({ hz[k][j] * size, 80.0 + 0.05 * hz[k][j], amp[k][j] });
                return t;
            }
            /// Air through a mouth: an open one (0) down to nearly closed lips (1).
            inline std::vector<Formant> breath_tract(double closed) {
                auto m = [&](double a, double b) { return a * std::pow(b / a, clampd(closed, 0.0, 1.0)); };
                return { { m(620,380), 220, 0.7 }, { m(1450,1750), 260, 1.0 }, { m(2550,2450), 320, 0.95 }, { m(3700,3300), 500, 0.6 }, { m(5600,4900), 1100, 0.4 } };
            }

            /// Puts the effect in a room. The room takes over the preset's `tail`, so the length stays what `tail` promises.
            inline void room(Recipe& r, double size, double t60, double mix, double damp = 0.5, double tail = 0.0) {
                r.room.size = size; r.room.t60 = t60; r.room.mix = mix; r.room.damping = damp; r.tail = std::max(1e-4, tail - std::min(t60, 4.0));
            }

            /// Normalised times of events `every` seconds apart, each up to `loose` seconds early or late.
            inline Hits regular(double length, double every, double loose, Rng& g, double from = 0.0) {
                Hits h; for (double t = from; t < length - 0.03 && h.size() < 4000; t += every) h.push_back(clampd((t + loose * g.bipolar()) / length, 0.0, 1.0)); return h;
            }
            inline Hits levels(size_t n, double lo, double hi, Rng& g) { Hits v; for (size_t i = 0; i < n; ++i) v.push_back(g.range(lo, hi)); return v; }

            /// A shot. `size` 0 is a pistol, 1 a cannon: bigger ones are lower and longer. The report overloads the air, so all of it is driven.
            inline void shot(Recipe& r, double at, double size, double body, double level = 1.0) {
                const double len = 0.16 + 0.5 * size, low = BuildCtx::lg(size, 72, 26);
                r.add("crack").noise(NoiseColor::White).lp(Traj::exp(BuildCtx::lg(size, 16000, 8000), BuildCtx::lg(size, 1300, 500))).drive(4.0).shape(env_hit(0.003, 0.001)).at(at).len(0.09 + 0.16 * size).gain(0.95 * level).place(0, 0.3).fade(0.03, 10);
                r.add("blast").noise(NoiseColor::Pink).lp(Traj::exp(BuildCtx::lg(size, 6500, 3000), 200)).flutter(22, 6).shape(Traj(0.3).to(0.02, 1.0).to(0.25, 0.35, Interp::Exp).to(1.0, 0.002, Interp::Exp)).drive(2.5).at(at).len(len * 2.2).gain(0.75 * level).place(0, 0.6).fade(0.05, 40);
                r.add("boom").osc(Wave::Sine, Traj::pitch_hz(low * 3.2, low, Interp::Exp)).drive(2.5).shape(env_hit(0.015, 0.001)).at(at).len(len * 1.3).gain((0.25 + 0.55 * body) * level).fade(0.2, 25);
                r.add("fire").particles(ParticleKind::Crackle, Traj(2600).to(0.5, 500, Interp::Exp).to(1.0, 40, Interp::Exp), 250, 3800).events(2, 14, 1.6, 0.4).shape(Traj(1.0).to(1.0, 0.02, Interp::Exp)).at(at + 0.006).len(len * 1.6).gain(0.35 * level).place(0, 0.8);
            }

            /// A blast: a crack, a push of low air, fire that tears and tumbles, and what comes down afterwards.
            inline void blast(Recipe& r, double at, double length, double force, double bright, double low_hz, double debris) {
                r.add("crack").noise(NoiseColor::White).lp(Traj::exp(BuildCtx::lg(bright, 5000, 15000), 600)).shape(env_hit(0.003, 0.001)).drive(3.0).at(at).len(0.22).gain(0.8).place(0, 0.4).fade(0.05, 20);
                r.add("boom").osc(Wave::Sine, Traj::pitch_hz(low_hz * 3.3, low_hz, Interp::Exp)).drive(1.5 + 1.5 * force).shape(env_hit(0.02, 0.001)).at(at).len(std::min(1.0 + 0.2 * length, length)).gain(0.6).fade(0.3, 50);
                r.add("blast").noise(NoiseColor::Pink).lp(Traj::exp(BuildCtx::lg(bright, 1800, 5000), 150)).flutter(14, 7).shape(Traj(0.05).to(0.03, 1.0).to(0.3, 0.45, Interp::Exp).to(1.0, 0.002, Interp::Exp)).drive(1.2 + force).at(at).len(length).gain(0.85).place(0, 0.7).fade(0.3, 60);
                r.add("tumble").particles(ParticleKind::Crackle, Traj(26).to(0.4, 12).to(1.0, 3), 45, 420).events(80, 320, 1.4, 0.4).shape(Traj(0.6).to(0.06, 1.0).to(0.5, 0.4).to(1.0, 0.02, Interp::Exp)).drive(1.6).at(at + 0.05).len(length).gain(0.6 * force + 0.1).place(0, 0.8).fade(1, 60);
                r.add("fire").particles(ParticleKind::Crackle, Traj(1400).to(0.4, 500).to(1.0, 20, Interp::Exp), 200, 2400).events(4, 26, 1.5, 0.5).shape(Traj(0.4).to(0.1, 1.0).to(1.0, 0.02, Interp::Exp)).at(at + 0.03).len(length * 0.7).gain(0.5).place(0, 0.9);
                if (debris > 0.0) {
                    r.add("debris").particles(ParticleKind::Crackle, Traj(0).to(0.25, 90).to(0.6, 70).to(1.0, 5), 600, 5200).events(4, 24, 1.8, 0.6).at(at + 0.3).len(length).gain(0.4 * debris).place(0, 1.0).fade(5, 60);
                    r.add("rocks").hit(objects::stone(), { 0.22, 0.3, 0.37, 0.41, 0.52, 0.58, 0.71, 0.86 }).hit_levels({ 0.6, 1.0, 0.5, 0.8, 0.4, 0.55, 0.3, 0.2 }).hit_notes({ -5, 0, 4, -8, 2, 7, -3, 5 }).hit_jitter(0.03, 0.4).vary(1.0).at(at + 0.2).len(length).gain(0.3 * debris).place(0.1, 0.6);
                    r.add("dust").noise(NoiseColor::Pink).bp(2200, 0.4).flutter(6, 6).shape(Traj(0.01).to(0.2, 1.0, Interp::Smooth).to(1.0, 0.003, Interp::Exp)).at(at + 0.2).len(length).gain(0.05 * debris).place(0, 1.0).fade(5, 80);
                }
            }

            /// Something heavy lands: a body with weight in it, the ground it lands on and the air it pushes away.
            inline void slam(Recipe& r, double at, double low_hz, double length, double sub, double body, double click, double bright) {
                r.add("ground").osc(Wave::Sine, Traj::pitch_hz(low_hz * 2.8, low_hz, Interp::Exp)).drive(2.0).shape(env_hit(0.01, 0.001)).at(at).len(std::min(length, 1.6)).gain(0.62 * sub).fade(0.3, 40);
                r.add("mass").hit(tuned(objects::floor(), 12.0 * std::log2(low_hz / 45.0), 2.2)).strike(1.5).drive(1.8).at(at).len(std::min(length, 1.2)).gain(0.9 * body).place(0, 0.2);
                r.add("skin").noise(NoiseColor::Brown).lp(Traj::exp(3200, 160)).flutter(16, 5).shape(env_hit(0.01, 0.001)).drive(2.0).at(at).len(length * 0.7).gain(0.8 * body).place(0, 0.5).fade(0.3, 40);
                r.add("contact").hit(tuned(objects::stone(), 0.0, 1.6, 3.0 * bright - 1.0), { 0.0, 0.045 }).hit_levels({ 1.0, 0.4 }).vary(0.8).at(at).len(0.25).gain(0.75 * click).place(0, 0.3);
            }
            /// Loudness steps for a layer whose hits are not equally loud: from each hit on, its own level.
            inline Traj held(const Hits& at, const std::vector<double>& levels) {
                Traj t(levels.empty() ? 1.0 : levels[0]);
                for (size_t k = 1; k < at.size() && k < levels.size(); ++k) if (at[k] > at[k - 1] + 0.0005 && at[k] < 1.0) t.to(at[k] - 0.0003, levels[k - 1]).to(at[k], levels[k]);
                return t;
            }
            /// The dust and air after an impact: it rolls on unevenly instead of fading as one smooth wash.
            inline void aftermath(Recipe& r, double at, double length, double bright, double level) {
                r.add("air").noise(NoiseColor::Pink).lp(Traj::exp(BuildCtx::lg(bright, 1800, 7000), 220)).flutter(9, 6).shape(env_hit(0.01, 0.002)).at(at).len(length).gain(0.8 * level).place(0, 1.0).fade(1, 60);
                r.add("grit").particles(ParticleKind::Crackle, Traj(900).to(0.3, 180, Interp::Exp).to(1.0, 8, Interp::Exp), 500, BuildCtx::lg(bright, 3500, 9000)).events(2, 14, 2.0, 0.5).shape(Traj(1.0).to(1.0, 0.02, Interp::Exp)).at(at + 0.01).len(length * 0.8).gain(0.22 * level).place(0, 1.0);
            }

            /// Moving air around a fast object. `top` is the pitch of the air at the closest point.
            inline LayerSpec& swish(Recipe& r, const std::string& name, double at, double len, double low, double top, double peak = 0.55, double q = 1.1) {
                return r.add(name).noise(NoiseColor::Pink).bp(Traj(low).to(peak, top, Interp::Exp).to(1.0, low * 1.3, Interp::Exp), q).flutter(42, 5)
                    .shape(Traj(0.01).to(peak, 1.0, Interp::Exp).to(1.0, 0.004, Interp::Exp)).at(at).len(len).place(0, 0.3).fade(2, 15);
            }

            /// Singers holding one note. Everyone has their own vibrato, breath and entrance, which is what makes a choir out of voices.
            inline void singers(Recipe& r, const std::string& name, double midi, int count, int vowel_from, int vowel_to, const Traj& env, double level, double width, Rng& g) {
                for (int i = 0; i < count; ++i) {
                    const double size = midi > 62 ? g.range(1.08, 1.2) : g.range(0.95, 1.05), off = g.range(-0.1, 0.1); Traj p(midi - 0.5 * g.uniform()); p.to(0.04 + 0.05 * g.uniform(), midi + off, Interp::Smooth).to(1.0, midi + off);
                    r.add(name + std::to_string(i)).voice({}, p).say(0.0, vowel(vowel_from, size)).say(0.75, vowel(vowel_to, size)).pulse(0.62).folds(0.05, 0.0, g.range(0.05, 0.12), 3200)
                        .wander(g.range(0.16, 0.28), g.range(4.4, 5.8)).shape(env).flutter(3.0, 2.5).gain(level / std::sqrt(static_cast<double>(count))).place(g.range(-1.0, 1.0) * width, 0.15).fade(30, 120).variation(static_cast<uint64_t>(i));
                }
            }

            /// Someone talking, without words: syllables with their own vowel, stress and length, in phrases with pauses between them.
            inline LayerSpec& talker(Recipe& r, const std::string& name, double length, double midi, double breath, double pause, Rng& g) {
                const double size = midi > 54 ? 1.15 : 1.0; std::vector<TractKey> say; Traj pitch(midi), env(0.0); double t = g.range(0.0, pause * 0.5), last = 0.0;
                while (t < length - 0.4 && say.size() < 220) {
                    const int n = 3 + g.index(9); const double fall = g.range(2.0, 5.0);
                    env.to(clampd(std::max(last, t / length), 0.0, 1.0), 0.0);
                    for (int k = 0; k < n && t < length - 0.3; ++k) {
                        const double d = g.range(0.11, 0.24), a = t / length, b = (t + d * 0.45) / length, e = (t + d) / length, stress = g.range(0.45, 1.0);
                        say.push_back({ a, vowel(5, size * 0.92) }); say.push_back({ b, vowel(g.index(6), size) });
                        pitch.to(b, midi + 2.0 - fall * k / n + 3.0 * (stress - 0.7) + g.range(-0.8, 0.8), Interp::Smooth);
                        env.to(b, stress, Interp::Smooth).to(e, k + 1 == n ? 0.0 : g.range(0.05, 0.4), Interp::Smooth); t += d; last = e;
                    }
                    t += pause * g.range(0.4, 1.6);
                }
                if (say.empty()) say.push_back({ 0.0, vowel(5, size) });
                LayerSpec& l = r.add(name).voice({}, pitch).folds(0.12, 0.03, breath, 4500).pulse(0.55).wander(0.25, 5.0).shape(env); l.src.say = std::move(say); return l;
            }

            /// Bowed strings: several players per note, each a little early, late, sharp or flat, through the wood of their instruments.
            inline void bowed(Recipe& r, const std::string& name, const Traj& pitch, int players, const Traj& env, double trem_hz, double trem, double grit, double level, double pan, double width, uint64_t take) {
                std::vector<double> ratios; Rng g(mix_seed(take, 0xB0)); for (int i = 0; i < players; ++i) ratios.push_back(semis_to_ratio(g.range(-0.13, 0.13)));
                LayerSpec& l = r.add(name).osc(Wave::Saw, pitch).stack(ratios).wander(0.16, 6.0).shape(env).through(objects::fiddle(), 0.75).flutter(18, 2.0 + 3.0 * grit);
                if (trem > 0.0) l.trem(trem_hz, trem);
                l.lp(7500).gain(level).place(pan, width).fade(4, 60).variation(take);
                LayerSpec& b = r.add(name + "_bow").noise(NoiseColor::White).bp(3600, 0.6).shape(env).flutter(35, 7);
                if (trem > 0.0) b.trem(trem_hz, trem);
                b.gain(level * (0.05 + 0.25 * grit)).place(pan, width).fade(2, 60).variation(take);
            }

            /// Brass players on one note: the tone opens up with the breath, and the lips buzz in just before it.
            inline void brass(Recipe& r, const std::string& name, double midi, int players, double at, double length, const Traj& env, double open_hz, double push, double level, double width) {
                for (int i = 0; i < players; ++i) {
                    Rng g(mix_seed(static_cast<uint64_t>(i) + 11, static_cast<uint64_t>(midi * 16))); const double off = g.range(-0.08, 0.08);
                    r.add(name + std::to_string(i)).additive(Traj(midi - g.range(0.3, 0.7)).to(0.05, midi + off, Interp::Smooth).to(1.0, midi + off), { 0.0 }, 30, 0.45).wander(0.09, 6.0 + i)
                        .lp(Traj(open_hz * 0.15).to(0.12, open_hz, Interp::Exp).to(0.6, open_hz * 0.7, Interp::Exp).to(1.0, open_hz * 0.18, Interp::Exp), 0.8).flutter(12, 1.5).shape(env).drive(push).at(at + 0.012 * i).len(length).gain(level / std::sqrt(static_cast<double>(players)))
                        .place(players > 1 ? width * (2.0 * i / (players - 1) - 1.0) * 0.7 : 0.0, 0.1).fade(3, 40).variation(static_cast<uint64_t>(i));
                }
            }

            /// Small ringing things thrown together: coins, keys, shards. `n` hits between `from` and `to`, in clusters.
            inline void clatter(Recipe& r, const std::string& name, const BodyShape& body, int n, double from, double to, double pitch, double at, double length, double level, double width, Rng& g) {
                for (int part = 0; part < 3; ++part) {
                    Hits t, v, p; for (int i = part; i < n; i += 3) { const double u = std::pow(g.uniform(), 1.4); t.push_back(from + (to - from) * u); v.push_back(std::pow(g.uniform(), 1.6) * (1.1 - 0.7 * u) + 0.05); p.push_back(pitch + g.range(-3.0, 3.0)); }
                    if (t.empty()) continue;
                    BodyShape b = body; b.dense *= 0.85 + 0.2 * part;
                    r.add(name + std::to_string(part)).hit(b, t).hit_levels(v).hit_notes(p).vary(1.0).at(at).len(length).ring(0.25).gain(level * (1.0 - 0.15 * part)).place((part - 1) * 0.6 * width, 0.0).fade(0.3, 150);
                }
            }

            /// Wood or a hinge that sticks and slips: hundreds of tiny jumps, whose rate is the pitch of the creak.
            inline LayerSpec& creak(Recipe& r, const std::string& name, const Traj& slips, double semis) {
                return r.add(name).particles(ParticleKind::Crackle, slips, 300, 1100).events(4, 11, 0.8, 0.05).through(tuned(objects::hinge(), semis), 1.0).flutter(14, 7);
            }

            /// One step: the heel, the sole rolling off after it, and the dirt under the shoe.
            inline void step(Recipe& r, const std::string& id, double at, double level, double pitch, double bright, double pan, bool wood, Rng& g) {
                const double semis = pitch - 48.0 + g.range(-0.8, 0.8);
                r.add("heel" + id).hit(tuned(wood ? objects::floor() : objects::sole(), semis + (wood ? 6 : 0), 1.0, 2.0 * bright - 1.0), { 0.0, wood ? 0.42 : 0.5 }).hit_levels({ 1.0, g.range(0.25, 0.4) }).hit_jitter(0.03, 0.1).vary(0.6).strike(1.0).at(at).len(0.2).gain(level).place(pan, 0.0);
                r.add("grit" + id).particles(ParticleKind::Crackle, Traj(5000).to(0.4, 1800).to(1.0, 300), 500, BuildCtx::lg(bright, 2600, 6000)).events(0.5, 3, 1.3, 0.1).shape(Traj(0.2).to(0.12, 1.0).to(0.5, 0.35).to(1.0, 0.01, Interp::Exp)).at(at).len(0.16).gain((wood ? 0.1 : 0.2) * level).place(pan, 0.15);
            }

            /// A falling drop: the tick of the surface, then the bubble it traps, which rings and climbs.
            inline void drop(Recipe& r, const std::string& id, double at, double midi, double level, double pan, double send = 1.0) {
                r.add("plink" + id).osc(Wave::Sine, Traj(midi - 5).to(0.25, midi - 2, Interp::Smooth).to(1.0, midi + 15, Interp::Exp)).shape(Traj(0.05).to(0.05, 1.0).to(0.5, 0.35, Interp::Exp).to(1.0, 0.001, Interp::Exp)).at(at + 0.012).len(0.1).gain(level).place(pan, 0.0).room_send(send);
                r.add("tick" + id).particles(ParticleKind::Crackle, Traj(500), 2500, 9000).events(0.5, 2, 1.0, 0.0).at(at).len(0.014).gain(0.2 * level).place(pan, 0.0).room_send(send);
            }

            /// One bird call. `kind` picks a chirp, a rise, a whistle, a twitter or a trill.
            inline LayerSpec& bird(Recipe& r, const std::string& name, int kind, double midi, Rng& g) {
                LayerSpec& l = r.add(name); const double m = midi, w = g.range(-0.8, 0.8);
                switch (kind) {
                    case 0: l.osc(Wave::Sine, Traj(m).to(0.5, m + 5 + w, Interp::Smooth).to(1.0, m - 3, Interp::Smooth)).wander(0.6, 30).shape(env_hit(0.25, 0.002)).len(g.range(0.08, 0.12)); break;
                    case 1: l.osc(Wave::Sine, Traj(m - 4).to(0.3, m - 2, Interp::Smooth).to(1.0, m + 5 + w, Interp::Smooth)).wander(0.4, 22).shape(Traj(0.02).to(0.3, 0.7, Interp::Smooth).to(0.8, 1.0, Interp::Smooth).to(1.0, 0.003, Interp::Exp)).len(g.range(0.13, 0.19)); break;
                    case 2: l.osc(Wave::Sine, Traj(m - 6).to(0.15, m - 3.5, Interp::Smooth).to(0.7, m - 3 + w * 0.3, Interp::Linear).to(1.0, m - 5.5, Interp::Smooth)).fm(0.12, 2).wander(0.35, 9).flutter(14, 3).shape(Traj(0.02).to(0.15, 1.0, Interp::Smooth).to(0.75, 0.8).to(1.0, 0.002, Interp::Exp)).len(g.range(0.24, 0.36)); break;
                    case 3: { Traj p(m + 4); for (int k = 1; k <= 9; ++k) p.to(k / 9.0, m + (k % 2 ? -g.range(1.0, 3.0) : g.range(4.0, 7.0)), Interp::Smooth); l.osc(Wave::Sine, p).fm(0.4, 0.5).wander(0.8, 25).trem(27.0, 0.7).shape(Traj(0.05).to(0.1, 1.0, Interp::Smooth).to(0.8, 0.8).to(1.0, 0.003, Interp::Exp)).len(g.range(0.28, 0.4)); break; }
                    default: { Traj p(m + 1); for (int k = 0; k < 6; ++k) p.to((k + 0.9) / 7.0, m + 6 - 0.4 * k).to((k + 1.0) / 7.0, m + 1 - 0.4 * k, Interp::Step); l.osc(Wave::Sine, p.to(1.0, m - 5, Interp::Smooth)).wander(0.4, 12).trem(20.0, 0.8).shape(Traj(0.1).to(0.2, 1.0, Interp::Smooth).to(1.0, 0.003, Interp::Exp)).len(g.range(0.42, 0.56)); break; }
                }
                return l;
            }

            /// A cricket: a chirp is a few wing strokes, and it chirps at `rate` per second.
            inline void cricket(Recipe& r, const std::string& name, double midi, double rate, double strokes_hz, double level, double pan, double send, uint64_t take) {
                const double step = 0.04; std::vector<double> pat; const int on = 3 + static_cast<int>(take % 2), all = std::max(on + 2, static_cast<int>(std::lround(1.0 / (std::max(0.05, rate) * step))));
                for (int i = 0; i < std::min(all, 400); ++i) pat.push_back(i < on ? 1.0 : 0.0);
                LayerSpec& l = r.add(name).osc(Wave::Sine, midi).fm(0.28, 2).wander(0.12, 20); PulsesP p; p.rate = strokes_hz; p.decay_ms = 30; p.attack_ms = 7; p.jitter = 0.04; l.chain.push_back(p);
                l.gate_sec(pat, step * (1.0 + 0.03 * static_cast<double>(take)), 1.0, 2.5).flutter(5, 2).fade(200, 400).gain(level).place(pan, 0.0).room_send(send).variation(take);
            }

            /// A real spring or doorstop: it hums at a pitch that settles, and rattles against its holder.
            inline Traj wobbling(double midi, double range, double cycles, double settle) {
                Traj t(midi + range); const int n = std::max(4, static_cast<int>(cycles * 2.0));
                for (int k = 1; k <= n; ++k) { const double u = static_cast<double>(k) / n; t.to(u, midi + (k % 2 ? -1.0 : 1.0) * range * std::exp(-settle * u), Interp::Smooth); }
                return t;
            }
        }
    }
}
