#pragma once
#include "natural_helpers.hpp"

namespace wauvio {
    namespace sfx {
        namespace presets {
            inline void register_magic(Registry& R) {
                Def d{R, Category::Magic};

                d("Spell Cast", OneShot(), "A spell leaving the hands: a bright rising sweep that bursts into a shimmering chord.",
                  {"spell", "cast", "magic", "fantasy"}, {"duration=1.6", "tail=1.2", "pitch=64", "chord=0", "brightness=0.7"},
                  [](Rc r, Cc c) {
                      const double p = c.p("pitch"), b = c.p("brightness"), t = c.p("tail"), at = c.duration * 0.45; const auto ch = c.chord_notes(); r.punch = 1.2; room(r, 22, 1.0 + 0.5 * t, 0.32, 0.25, t);
                      swish(r, "sweep", 0.0, at + 0.03, 350, c.lg(b, 2200, 6000), 0.93, 1.2).gain(0.55).place(0, 0.6);
                      Hits rt, rn; for (int k = 0; k < 9; ++k) { rt.push_back(std::pow(k / 9.0, 0.75)); rn.push_back(ch[static_cast<size_t>(k) % ch.size()] + 12.0 * (k / static_cast<int>(ch.size()))); }
                      r.add("rise").modal(modes_glass_chime(), p + 12, rt).hit_notes(rn).vary(0.4, 6).hit_jitter(0.006, 0.3).decay_scale(0.35).strike(0.3).shape(Traj(0.3).to(1.0, 1.0)).len(at).ring(0.3).gain(0.4).place(0, 0.4);
                      Hits together; for (size_t k = 0; k < ch.size(); ++k) together.push_back(0.004 * static_cast<double>(k));
                      r.add("burst").modal(modes_chime_bar(), p + 12, together).hit_notes(ch).vary(0.5, 7).decay_scale(0.8).strike(0.4).at(at).len(c.duration - at).ring(t).gain(0.75).place(0, 0.4).fade(0.2, 300);
                      r.add("flash").particles(ParticleKind::Crackle, Traj(5000).to(1.0, 100, Interp::Exp), 1800, c.lg(b, 7000, 13000)).events(0.4, 2.5, 1.8, 0.2).shape(Traj(1.0).to(1.0, 0.01, Interp::Exp)).at(at).len(0.5).gain(0.35).place(0, 0.8);
                      r.add("push").noise(NoiseColor::Brown).lp(Traj::exp(700, 120)).flutter(14, 5).shape(env_hit(0.02, 0.002)).at(at).len(0.5).gain(0.45).place(0, 0.4);
                      r.add("glints").particles(ParticleKind::Ping, Traj(80).to(1.0, 5, Interp::Exp), 2800, c.lg(b, 7000, 12500)).events(35, 260, 1.7, 0.3).at(at).len(c.duration - at).ring(0.4).gain(0.35).place(0, 1.0);
                  });

                d("Magic Sparkle", OneShot(), "A glitter of tiny, high bells: a rapid scatter of bright pings that thins out.",
                  {"sparkle", "glitter", "magic", "shimmer"}, {"duration=1.4", "tail=1", "pitch=96", "density=0.6", "width=1"},
                  [](Rc r, Cc c) {
                      const double p = c.p("pitch") - 96.0, d = c.p("density"), w = c.p("width"), t = c.p("tail"), k = semis_to_ratio(p); room(r, 12, 1.0 + 0.4 * t, 0.32, 0.15, t);
                      r.add("glitter").particles(ParticleKind::Ping, Traj(20.0 + 90.0 * d).to(0.2, 40.0 + 140.0 * d).to(1.0, 5), 2600 * k, 9500 * k).events(50, 380, 1.6, 0.25).ring(0.4).gain(0.7).place(0, w);
                      r.add("tune").modal(modes_glass_chime(), 93 + p, c.scattered(4 + static_cast<int>(8.0 * d), 4, 0.0, 0.8)).hit_notes({ 0, 4, 7, 12, -5, 9, 16 }).vary(0.4, 5).hit_jitter(0.0, 0.5).decay_scale(0.8).strike(0.2).ring(t).gain(0.5).place(0, 0.4 * w).fade(0.2, 200);
                      r.add("dust").particles(ParticleKind::Crackle, Traj(200).to(0.3, 900).to(1.0, 60), 6000, 14000).events(0.6, 3, 1.8, 0.0).shape(Traj(0.1).to(0.3, 1.0, Interp::Smooth).to(1.0, 0.01, Interp::Exp)).gain(0.09).place(0, w); r.layers.back().src.event_q = 8.0;
                  });

                d("Magic Chime", OneShot(), "A single magical chime: a pure bell strike with a soft, glassy shimmer in the ring.",
                  {"chime", "bell", "magic", "tone"}, {"duration=2", "tail=2", "pitch=88", "decay=0.6"},
                  [](Rc r, Cc c) {
                      const double p = c.p("pitch"), d = c.p("decay"), t = c.p("tail"); room(r, 24, 1.2 + 0.5 * t, 0.34, 0.25, t);
                      r.add("bell").modal(modes_hand_bell(), p, { 0.0 }).decay_scale(0.7 + 1.3 * d).vary(0.4, 5).strike(0.5).ring(t).gain(0.85).place(0, 0.1).fade(0.2, 600);
                      r.add("octave").modal(modes_chime_bar(), p + 12, { 0.018 }).decay_scale(0.5 + d).vary(0.4, 7).strike(0.3).ring(t).gain(0.22).place(0.25, 0.0).fade(0.2, 600);
                      r.add("clapper").hit(tuned(objects::shard(), -5, 0.4)).vary(0.6).len(0.15).gain(0.14);
                      r.add("shimmer").particles(ParticleKind::Ping, Traj(8).to(0.2, 26).to(1.0, 3), 3200, 9500).events(70, 420, 1.8, 0.2).shape(Traj(0.1).to(0.2, 1.0, Interp::Smooth).to(1.0, 0.05, Interp::Exp)).ring(0.4).gain(0.12).place(0, 1.0);
                  });

                d("Healing Spell", OneShot(), "A warm restoring wash: a soft, rising swell of sustained notes with a golden shimmer on top.",
                  {"heal", "spell", "restore", "magic"}, {"duration=2.5", "tail=1.5", "pitch=60", "chord=0", "brightness=0.6"},
                  [](Rc r, Cc c) {
                      const double p = c.p("pitch"), b = c.p("brightness"), t = c.p("tail"); Rng g = c.rng(1); const auto ch = c.chord_notes(); room(r, 28, 1.3 + 0.5 * t, 0.42, 0.3, t);
                      const Traj env = Traj(0.01).to(0.5, 1.0, Interp::Smooth).to(0.7, 0.8).to(1.0, 0.004, Interp::Exp);
                      for (size_t k = 0; k < ch.size() && k < 5; ++k) { singers(r, "voice" + std::to_string(k), p + ch[k], 2, 4, 3, env, 0.3, 0.8, g); r.add("glass" + std::to_string(k)).modal({ {1,3,1}, {2.32,1.4,0.14}, {4.25,0.7,0.06} }, p + 12 + ch[k], regular(c.duration, 0.045, 0.012, g)).hit_jitter(0.0, 0.7).vary(0.5, 6).strike(8).shape(env).ring(t).gain(0.2).place(-0.5 + 0.25 * static_cast<double>(k), 0.2).fade(50, 500); }
                      r.add("breeze").noise(NoiseColor::Pink).bp(Traj(500).to(0.55, c.lg(b, 1200, 2800), Interp::Smooth).to(1.0, 600), 0.7).flutter(4, 5).shape(env).gain(0.09).place(0, 0.9);
                      r.add("chimes").modal(modes_glass_chime(), p + 24, c.scattered(7, 5, 0.12, 0.8)).hit_notes({ 0, 7, 12, 4, 16, 19 }).hit_jitter(0.0, 0.6).vary(0.6, 7).decay_scale(0.9).strike(0.3).ring(t).gain(0.16).place(0, 0.8).fade(1, 400);
                      r.add("glints").particles(ParticleKind::Ping, Traj(4).to(0.5, 40).to(1.0, 5), 2800, c.lg(b, 6000, 11500)).events(50, 330, 1.8, 0.2).shape(env).ring(0.4).gain(0.13).place(0, 1.0);
                  });

                d("Fireball", OneShot(), "A flaming projectile: a rising roar that streaks past and bursts into a crackling blast.",
                  {"fireball", "fire", "spell", "projectile"}, {"duration=2.2", "tail=1.2", "intensity=0.7", "brightness=0.6"},
                  [](Rc r, Cc c) {
                      const double b = c.p("brightness"), i = c.p("intensity"), t = c.p("tail"), at = c.duration * 0.55; r.punch = 1.6; room(r, 45, 0.7 + 0.35 * t, 0.2, 0.6, t);
                      r.add("flight").noise(NoiseColor::Pink).bp(Traj(220).to(0.92, c.lg(b, 800, 1900), Interp::Exp).to(1.0, 700), 0.5).flutter(17, 9).shape(Traj(0.03).to(0.92, 1.0, Interp::Exp).to(1.0, 0.1)).len(at + 0.02).gain(0.7).place(-0.35, 0.5).fade(10, 10);
                      r.add("flame").noise(NoiseColor::Brown).bp(230, 0.5).flutter(12, 10).shape(Traj(0.05).to(0.95, 1.0, Interp::Exp).to(1.0, 0.2)).len(at + 0.02).gain(0.5).place(-0.3, 0.5).fade(10, 10);
                      r.add("sparks").particles(ParticleKind::Crackle, Traj(60).to(1.0, 700), 1000, c.lg(b, 5000, 11000)).events(0.8, 6, 2.6, 0.6).shape(Traj(0.1).to(1.0, 1.0, Interp::Exp)).len(at).gain(0.35).place(-0.3, 0.6);
                      blast(r, at, c.duration - at + 0.3 * t, 0.35 + 0.6 * i, b, 36, 0.0);
                      r.add("burning").particles(ParticleKind::Crackle, Traj(160).to(0.4, 60).to(1.0, 8), 900, c.lg(b, 5000, 10000)).events(1, 8, 2.8, 0.7).drive(2.0).shape(Traj(0.2).to(0.15, 1.0).to(1.0, 0.05, Interp::Exp)).at(at + 0.06).len(c.duration - at + 0.4 * t).gain(0.5).place(0, 0.9).fade(5, 100);
                      r.add("flames").noise(NoiseColor::Pink).bp(600, 0.4).flutter(10, 9).shape(Traj(0.05).to(0.12, 1.0, Interp::Smooth).to(1.0, 0.004, Interp::Exp)).at(at + 0.05).len(c.duration - at + 0.3 * t).gain(0.3 * i + 0.05).place(0, 0.8);
                  });

                d("Ice Crystal", OneShot(), "Ice forming: a sharp glassy crackle that rises into a cold, ringing crystalline chord.",
                  {"ice", "crystal", "frost", "spell"}, {"duration=1.8", "tail=1.5", "pitch=88", "brightness=0.7"},
                  [](Rc r, Cc c) {
                      const double p = c.p("pitch"), b = c.p("brightness"), t = c.p("tail"); r.punch = 1.3; room(r, 20, 1.2 + 0.4 * t, 0.3, 0.3, t);
                      r.add("split").particles(ParticleKind::Crackle, Traj(700).to(0.12, 120).to(0.4, 260).to(1.0, 15, Interp::Exp), 1200, c.lg(b, 5000, 11000)).events(1.5, 9, 2.2, 0.6).drive(2.5).shape(Traj(1.0).to(0.15, 0.5).to(0.4, 0.7).to(1.0, 0.03, Interp::Exp)).gain(0.6).place(0, 0.7); r.layers.back().src.event_q = 3.0;
                      r.add("ring").modal({ {1,0.5,1}, {1.71,0.4,0.6}, {2.63,0.3,0.5}, {3.89,0.2,0.4}, {5.4,0.12,0.3} }, p, { 0.0, 0.1, 0.22, 0.42, 0.66 }).hit_notes({ 0, 7, 12, 8, 3 }).vary(0.9, 9).hit_jitter(0.01, 0.6).decay_scale(1.4).strike(0.4).ring(t).gain(0.6).place(0, 0.5).fade(0.2, 400);
                      r.add("crystals").particles(ParticleKind::Ping, Traj(50).to(0.4, 32).to(1.0, 8), 3000, c.lg(b, 7000, 12000)).events(40, 260, 2.0, 0.4).ring(0.4).gain(0.32).place(0, 1.0);
                      r.add("creak").osc(Wave::Saw, Traj(40).to(0.4, 47, Interp::Smooth).to(1.0, 35, Interp::Smooth)).wander(3, 14).bp(Traj(900).to(0.4, 1700, Interp::Smooth).to(1.0, 700), 3).flutter(25, 12).shape(Traj(0.02).to(0.3, 1.0, Interp::Smooth).to(1.0, 0.003, Interp::Exp)).at(0.1).len(0.6 * c.duration).gain(0.15);
                      r.add("frost").particles(ParticleKind::Crackle, Traj(300).to(0.4, 2600).to(1.0, 200), 4500, 14000).events(0.3, 1.5, 2.0, 0.3).shape(env_bell(0.4, 0.25)).gain(0.12).place(0, 1.0);
                  });

                d("Dark Curse", OneShot(), "A sinister hex: a low, groaning cluster with a rasping whisper and a descending, dissonant slide.",
                  {"curse", "dark", "hex", "spell"}, {"duration=3", "tail=2", "pitch=46", "intensity=0.7"},
                  [](Rc r, Cc c) {
                      const double p = c.p("pitch"), i = c.p("intensity"), t = c.p("tail"); Rng g = c.rng(1); r.punch = 1.3; room(r, 40, 1.5 + 0.5 * t, 0.4, 0.5, t);
                      const Traj env = Traj(0.05).to(0.25, 1.0, Interp::Smooth).to(0.6, 0.7).to(1.0, 0.003, Interp::Exp);
                      auto groan = [&](const std::string& n, double m, double size, double level, double pan, uint64_t v) { r.add(n).voice({}, Traj(m + 3).to(0.3, m + 2, Interp::Smooth).to(1.0, m - 5, Interp::Smooth)).say(0.0, vowel(4, size)).say(0.35, vowel(3, size)).say(0.7, vowel(0, size)).say(1.0, vowel(4, size)).pulse(0.4).folds(0.25, Traj(0.3).to(1.0, 0.7), 0.12, 3500).harsh(0.1 + 0.25 * i).wander(0.5, 4).drive(1.2 + 1.5 * i).shape(env).gain(level).place(pan, 0.1).fade(40, 200).variation(v); };
                      groan("throat", p - 10, 0.85, 0.7, -0.2, 0); groan("second", p - 4, 0.92, 0.45, 0.35, 1); groan("third", p - 9, 0.8, 0.4, -0.6, 2);
                      r.add("under").noise(NoiseColor::Brown).lp(Traj(500).to(1.0, 90, Interp::Exp)).flutter(5, 8).shape(env).gain(0.4 + 0.3 * i).place(0, 0.7);
                      r.add("wind").noise(NoiseColor::Pink).bp(Traj(900).to(0.4, 620, Interp::Smooth).to(1.0, 240, Interp::Exp), 7, 4).flutter(6, 9).shape(env).gain(0.25).place(0, 0.6);
                      talker(r, "whisper", c.duration * 0.8, 50, 1.0, 0.25, g).hp(600).len(c.duration * 0.8).at(0.1 * c.duration).gain(0.2).place(0.5, 0.3).room_send(2.0).fade(100, 300);
                  });

                d("Summoning", Evolving(), "A ritual reaching its peak: a rising choir-like swell, a rumbling drone and a final deep impact.",
                  {"summon", "ritual", "magic", "epic"}, {"duration=5", "tail=2.5", "pitch=48", "chord=0", "intensity=0.8"},
                  [](Rc r, Cc c) {
                      const double p = c.p("pitch"), i = c.p("intensity"), t = c.p("tail"), at = c.duration * 0.85; Rng g = c.rng(1); const auto ch = c.chord_notes(); r.punch = 1.3; room(r, 60, 1.6 + 0.5 * t, 0.42, 0.55, t);
                      const Traj env = Traj(0.03).to(0.5, 0.25, Interp::Smooth).to(0.96, 1.0, Interp::Exp).to(1.0, 0.3);
                      auto until = [&](size_t from) { for (size_t k = from; k < r.layers.size(); ++k) r.layers[k].len(at); };
                      size_t from = r.layers.size(); singers(r, "monks", p - 12, 5, 4, 3, env, 0.65, 0.7, g); for (size_t k = 0; k < ch.size() && k < 4; ++k) singers(r, "choir" + std::to_string(k), p + 12 + ch[k], 2, 4, 0, env, 0.28, 1.0, g); until(from);
                      r.add("ground").noise(NoiseColor::Brown).lp(Traj::exp(70, 260)).flutter(7, 7).shape(env).len(at).gain(0.6).place(0, 0.8).fade(50, 20);
                      r.add("wind").noise(NoiseColor::Pink).bp(Traj::exp(260, 1500), 1.2).flutter(9, 7).shape(env).len(at).gain(0.25).place(0, 1.0).fade(50, 20);
                      r.add("drums").hit({ { {50,0,170}, {95,-1,150}, {190,-4,90}, {420,-9,50}, {1200,-16,22}, {4000,-26,9} }, 6, 0.4 }, { 0.02, 0.22, 0.4, 0.55, 0.67, 0.77, 0.85, 0.91, 0.955 }).hit_levels({ 0.3, 0.35, 0.42, 0.5, 0.6, 0.7, 0.8, 0.9, 1.0 }).vary(0.4).strike(2.5).len(at).ring(0.3).gain(0.45).fade(0.3, 100);
                      slam(r, at, 30, c.duration - at + 0.9, 0.2 + 0.8 * i, 0.2 + 0.8 * i, 0.4, 0.5); aftermath(r, at, c.duration - at + 0.5 * t, 0.5, 0.6);
                  });

                d("Portal", Evolving(), "A dimensional gateway: a low resonance that turns and climbs inside a swirling rush of wind and crackling energy.",
                  {"portal", "gateway", "magic", "swirl"}, {"duration=4", "pitch=57", "rate=6", "width=1"},
                  [](Rc r, Cc c) {
                      const double p = c.p("pitch"), rate = c.p("rate"), w = c.p("width"); room(r, 30, 1.6, 0.32, 0.45); const Traj env = Traj(0.06).to(0.8, 1.0, Interp::Smooth).to(1.0, 0.004, Interp::Exp);
                      r.add("wind").noise(NoiseColor::Pink).bp(Traj(420).to(0.6, 1500, Interp::Smooth).to(1.0, 800, Interp::Smooth), 1.6, 4).filter_lfo(lfo(Mod::Shape::Sine, 0.35 * rate, 0.7)).flutter(8, 5).shape(env).gain(0.7).place(-0.4 * w, 0.5 * w).fade(50, 150);
                      r.add("back").noise(NoiseColor::Pink).bp(Traj(300).to(0.6, 1100, Interp::Smooth).to(1.0, 600, Interp::Smooth), 1.6, 4).filter_lfo(lfo(Mod::Shape::Sine, 0.35 * rate, 0.7, 0.5)).flutter(8, 5).shape(env).gain(0.7).place(0.4 * w, 0.5 * w).fade(50, 150);
                      BodyShape bowl { { {200,-8,300}, {420,0,420}, {900,-2,360}, {1900,-6,240}, {4200,-13,120}, {9000,-24,50} }, 5, 0.05 };
                      r.add("rim").particles(ParticleKind::Crackle, Traj(1100), 300, 5000).events(0.6, 4, 1.2, 0.1).through(tuned(bowl, p - 57), 1.0).flutter(rate * 0.7, 7).shape(env).ring(0.3).gain(0.45).place(0, 0.4 * w).fade(50, 300);
                      r.add("tone").additive(Traj(p).to(1.0, p + 19, Interp::Exp), { 0.0, 7.02 }, 6, 1.5).wander(0.5, 3).trem(rate, 0.55).shape(env).gain(0.25).place(0, 0.5 * w).fade(80, 200);
                      r.add("arcs").particles(ParticleKind::Crackle, Traj(40).to(0.8, 420).to(1.0, 60), 1200, 9500).events(0.5, 4, 2.4, 0.75).drive(1.8).shape(env).gain(0.25).place(0, w);
                      r.add("depth").noise(NoiseColor::Brown).bp(Traj(60).to(0.8, 110), 1.0).trem(rate * 0.5, 0.4).flutter(5, 5).shape(env).gain(0.55).place(0, 0.4 * w);
                  });

                d("Fairy Dust", Evolving(), "A drifting glitter: soft, high, bell-like grains scattered randomly across the stereo field.",
                  {"fairy", "dust", "sparkle", "magic"}, {"duration=4", "density=0.6", "pitch=90", "width=1", "tail=1"},
                  [](Rc r, Cc c) {
                      const double d = c.p("density"), w = c.p("width"), t = c.p("tail"), p = c.p("pitch") - 90.0, k = semis_to_ratio(p); room(r, 14, 1.3 + 0.3 * t, 0.34, 0.15, t); const Traj env = env_bell(0.45, 0.35, 24, 0.02);
                      r.add("dust").particles(ParticleKind::Ping, Traj(20.0 + 90.0 * d), 2400 * k, 9500 * k).events(70, 480, 1.9, 0.25).flutter(1.2, 6).shape(env).ring(0.5).gain(0.7).place(0, w).fade(50, 300);
                      r.add("chimes").modal(modes_glass_chime(), 96 + p, c.scattered(4 + static_cast<int>(12.0 * d), 5, 0.02, 0.92)).hit_notes({ 0, 7, 4, 12, 9, 16, 2 }).vary(0.6, 7).hit_jitter(0.0, 0.7).strike(0.3).shape(env).ring(t).gain(0.4).place(0, 0.8 * w).fade(1, 400);
                      r.add("sand").particles(ParticleKind::Crackle, Traj(500.0 + 1100.0 * d), 5500, 14000).events(0.4, 2, 2.0, 0.1).flutter(1.6, 9).shape(env).gain(0.09).place(0, w); r.layers.back().src.event_q = 5.0;
                      r.add("air").noise(NoiseColor::Pink).bp(1900, 0.6).flutter(1.0, 8).shape(env).gain(0.03).place(0, w);
                  });

                d("Enchant", OneShot(), "An item being imbued: a quick upward arpeggio of glassy plucks ending in a held, glowing note.",
                  {"enchant", "imbue", "arpeggio", "magic"}, {"duration=1.6", "tail=1", "pitch=72", "steps=6", "scale=1"},
                  [](Rc r, Cc c) {
                      const int n = static_cast<int>(c.p("steps")); const auto walk = c.scale_walk(n, 0, 2); const double p = c.p("pitch"), t = c.p("tail"), top = std::min(p + walk.back(), 118.0), at = n * 0.08; room(r, 18, 1.0 + 0.5 * t, 0.32, 0.25, t);
                      for (int k = 0; k < n; ++k) { const double m = p + walk[static_cast<size_t>(k)], pan = -0.6 + 1.2 * k / std::max(1, n - 1); r.add("string" + std::to_string(k)).pluck(m, { 0.0 }, 0.25).at(k * 0.08).len(0.9).gain(0.32).place(pan, 0.1).fade(0.3, 150); if (k < 30 && m < 116) r.add("glass" + std::to_string(k)).modal(modes_glass_chime(), m + 12, { 0.0 }).decay_scale(0.45).vary(0.5, 6).strike(0.3).at(k * 0.08).len(0.8).gain(0.14).place(pan, 0.1).fade(0.2, 150); }
                      if (at < c.duration - 0.05) {
                          r.add("glow").modal(modes_hand_bell(), top, { 0.0 }).vary(0.4, 5).decay_scale(1.0).strike(0.6).at(at).len(c.duration - at).ring(t).gain(0.85).place(0, 0.1).fade(0.3, 400);
                          r.add("shimmer").particles(ParticleKind::Ping, Traj(90).to(1.0, 6, Interp::Exp), 2800, 10500).events(50, 330, 1.8, 0.2).at(at).len(c.duration - at).ring(0.4).gain(0.25).place(0, 1.0);
                      }
                  });

                d("Lightning Bolt", OneShot(), "A magical lightning strike: a hard electric crack with crackling arcs and a thunderous low boom.",
                  {"lightning", "bolt", "electric", "spell"}, {"duration=1.8", "tail=1.2", "intensity=0.8", "brightness=0.8"},
                  [](Rc r, Cc c) {
                      const double b = c.p("brightness"), i = c.p("intensity"), t = c.p("tail"); r.punch = 1.6; room(r, 60, 0.9 + 0.5 * t, 0.28, 0.6, t);
                      r.add("arc").particles(ParticleKind::Crackle, Traj(3000).to(0.3, 900).to(0.45, 2600).to(1.0, 60, Interp::Exp), 1500, c.lg(b, 5500, 12500)).events(0.6, 3.5, 2.0, 0.5).shape(Traj(1.0).to(0.3, 0.35).to(0.42, 0.8).to(1.0, 0.02, Interp::Exp)).len(0.55 * c.duration).gain(0.35 + 0.55 * i).place(0, 0.7);
                      r.add("hum").osc(Wave::Saw, 43).wander(0.5, 20).hp(500).drive(5.0, DriveP::Hard).bp(2600, 0.4).flutter(55, 14).shape(Traj(0.6).to(0.12, 1.0).to(0.35, 0.25).to(0.45, 0.6).to(1.0, 0.002, Interp::Exp)).len(0.5 * c.duration).gain(0.08 + 0.32 * i);
                      r.add("crack").noise(NoiseColor::White).lp(Traj::exp(c.lg(b, 7000, 15500), 900)).drive(2.0).shape(env_hit(0.004, 0.001)).len(0.17).gain(1.0).place(0, 0.3).fade(0.05, 15);
                      r.add("claps").particles(ParticleKind::Crackle, Traj(30).to(0.4, 14).to(1.0, 4), 50, 460).events(70, 300, 1.4, 0.4).shape(Traj(0.6).to(0.05, 1.0).to(0.4, 0.4).to(1.0, 0.02, Interp::Exp)).drive(1.8).at(0.02).len(c.duration).gain(0.6).place(0, 0.7).fade(1, 100);
                      r.add("boom").noise(NoiseColor::Brown).lp(Traj::exp(520, 85)).flutter(9, 7).shape(env_hit(0.03, 0.001)).at(0.02).len(c.duration).gain(0.8).place(0, 0.5).fade(1, 100);
                  });

                d("Wand Flick", OneShot(), "A quick flourish with a wand: a thin whoosh with a bright little ping at the end.",
                  {"wand", "flick", "whoosh", "magic"}, {"duration=0.5", "pitch=92", "brightness=0.7"},
                  [](Rc r, Cc c) {
                      const double p = c.p("pitch"), b = c.p("brightness"), at = c.duration * 0.55; room(r, 14, 1.0, 0.26, 0.2);
                      swish(r, "flick", 0.0, c.duration * 0.66, 700, c.lg(b, 2400, 5600), 0.75, 1.3).gain(0.6).place(-0.3, 0.3);
                      r.add("ping").modal(modes_glass_chime(), p, { 0.0, 0.05 }).hit_notes({ 0, 7 }).vary(0.4, 6).decay_scale(0.55).strike(0.3).at(at).len(0.6 * c.duration).ring(0.4).gain(0.6).place(0.15, 0.1).fade(0.2, 200);
                      r.add("sparks").particles(ParticleKind::Ping, Traj(170).to(1.0, 10, Interp::Exp), 2800, c.lg(b, 7000, 12500)).events(25, 180, 1.6, 0.3).at(at).len(0.6 * c.duration).ring(0.2).gain(0.4).place(0.1, 0.8);
                      r.add("fizz").particles(ParticleKind::Crackle, Traj(2600).to(1.0, 60, Interp::Exp), 5000, 14000).events(0.4, 2, 2.0, 0.2).shape(Traj::decay(0.02)).at(at).len(0.3).gain(0.13).place(0, 0.7);
                  });

                d("Holy Swell", Evolving(), "A radiant, angelic rise: a choir-like chord building slowly with a high, glowing shimmer.",
                  {"holy", "angelic", "swell", "choir"}, {"duration=5", "tail=3", "pitch=60", "chord=0", "brightness=0.7"},
                  [](Rc r, Cc c) {
                      const double p = c.p("pitch"), b = c.p("brightness"), t = c.p("tail"); Rng g = c.rng(1); const auto ch = c.chord_notes(); room(r, 70, 2.2 + 0.5 * t, 0.55, 0.4, t);
                      const Traj env = Traj(0.004).to(0.4, 0.2, Interp::Smooth).to(0.8, 1.0, Interp::Smooth).to(0.93, 0.8).to(1.0, 0.004, Interp::Exp);
                      singers(r, "altos", p, 4, 4, 0, env, 0.45, 0.9, g); singers(r, "fifths", p + 7, 4, 4, 0, env, 0.4, 0.9, g);
                      for (size_t k = 0; k < ch.size() && k < 5; ++k) singers(r, "sopranos" + std::to_string(k), p + 12 + ch[k], 3, 4, 0, env, 0.3, 1.0, g);
                      r.add("glass").modal({ {1,3,1}, {2.32,1.4,0.14}, {4.25,0.7,0.06} }, p + 24, regular(c.duration, 0.03, 0.01, g)).hit_notes(ch).hit_jitter(0.0, 0.7).vary(0.5, 6).strike(7).lp(c.lg(b, 3500, 10000)).shape(env).ring(t).gain(0.08 + 0.12 * b).place(0, 0.8).fade(100, 500);
                      r.add("glints").particles(ParticleKind::Ping, Traj(1).to(0.8, 34).to(1.0, 8), 3200, 10500).events(80, 460, 1.8, 0.2).shape(env).ring(0.4).gain(0.1).place(0, 1.0);
                  });

                d("Treasure Chest", OneShot(), "A chest being opened: a creaking lid, a burst of jingling coins and a bright, rewarding sparkle.",
                  {"treasure", "chest", "loot", "reward"}, {"duration=2.2", "tail=1.2", "pitch=88", "density=0.6"},
                  [](Rc r, Cc c) {
                      const double p = c.p("pitch") - 88.0, d = c.p("density"), t = c.p("tail"); Rng g = c.rng(6); r.punch = 1.4; room(r, 14, 0.9 + 0.4 * t, 0.2, 0.4, t);
                      r.add("latch").hit(objects::latch(), { 0.0, 0.025 }).hit_levels({ 0.7, 1.0 }).vary(0.8).len(0.3).gain(0.5);
                      const Traj arc = Traj(0.04).to(0.3, 1.0, Interp::Smooth).to(0.7, 0.8).to(1.0, 0.01, Interp::Exp); creak(r, "creak", Traj(22).to(0.4, 72, Interp::Smooth).to(0.65, 46, Interp::Smooth).to(1.0, 115), -3).shape(arc).at(0.07).len(0.6).gain(0.55);
                      r.add("hinge").osc(Wave::Saw, Traj(66).to(0.5, 72, Interp::Smooth).to(1.0, 77, Interp::Smooth)).wander(1.8, 16).pulses(Traj(32).to(1.0, 80), 18, 0.55, 0.25).through(tuned(objects::hinge(), 8), 0.8).flutter(20, 9).shape(arc).at(0.07).len(0.6).gain(0.13);
                      r.add("lid").hit(tuned(objects::door(), -2)).strike(1.5).at(0.66).len(0.35).gain(0.45);
                      clatter(r, "coins", tuned(objects::coin(), p - 5, 1.0, -2.0), 20 + static_cast<int>(60.0 * d), 0.0, 0.85, 0.0, 0.64, c.duration - 0.64, 0.6, 1.0, g);
                      clatter(r, "pile", tuned(objects::key(), p - 7, 0.6, -2.0), 12 + static_cast<int>(30.0 * d), 0.0, 0.7, 0.0, 0.64, c.duration - 0.64, 0.3, 0.8, g);
                      r.add("sparkle").modal(modes_glass_chime(), 100 + p, { 0.0, 0.1, 0.2, 0.32 }).hit_notes({ 0, 4, 7, 12 }).vary(0.4, 5).decay_scale(0.8).strike(0.3).at(0.7).len(c.duration - 0.7).ring(t).gain(0.3).place(0, 0.5).fade(0.2, 300);
                      r.add("glints").particles(ParticleKind::Ping, Traj(60).to(1.0, 6), 3000, 10000).events(40, 300, 1.7, 0.3).at(0.7).len(c.duration - 0.7).ring(0.4).gain(0.2).place(0, 1.0);
                  });

                d("Level Shimmer", OneShot(), "A short, bright upward glissando of tiny harps and bells with a satisfying shimmer at the top.",
                  {"shimmer", "glissando", "harp", "reward"}, {"duration=1.4", "tail=1", "pitch=72", "steps=10", "scale=1"},
                  [](Rc r, Cc c) {
                      const int n = static_cast<int>(c.p("steps")); const auto walk = c.scale_walk(n); const double p = c.p("pitch"), t = c.p("tail"), at = n * 0.05; room(r, 18, 1.0 + 0.4 * t, 0.3, 0.25, t); Hits ht, hv;
                      for (int k = 0; k < n; ++k) { r.add("harp" + std::to_string(k)).pluck(p + walk[static_cast<size_t>(k)], { 0.0 }, 0.3).at(k * 0.05).len(1.1).gain(0.35 + 0.2 * k / n).place(-0.5 + k * 1.0 / std::max(1, n - 1), 0.1).fade(0.3, 250); ht.push_back(k * 0.05); hv.push_back(0.5 + 0.5 * k / n); }
                      Hits u; for (double x : ht) u.push_back(clampd(x / c.duration, 0.0, 1.0)); r.add("bells").modal(modes_glass_chime(), p + 12, u).hit_notes(walk).shape(held(u, hv)).vary(0.4, 5).decay_scale(0.4).strike(0.3).gain(0.25).place(0, 0.5).fade(0.2, 200);
                      if (at < c.duration - 0.05) { r.add("top").modal(modes_hand_bell(), std::min(p + walk.back() + 12, 116.0), { 0.0 }).vary(0.4, 5).decay_scale(0.8).strike(0.4).at(at).len(c.duration - at).ring(t).gain(0.5).place(0.1, 0.1).fade(0.2, 300);
                          r.add("shimmer").particles(ParticleKind::Ping, Traj(110).to(1.0, 6, Interp::Exp), 3000, 11000).events(45, 320, 1.7, 0.25).at(at).len(c.duration - at).ring(0.4).gain(0.28).place(0, 1.0); }
                  });
            }
        }
    }
}
