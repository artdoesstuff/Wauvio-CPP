#pragma once
#include "natural_helpers.hpp"

namespace wauvio {
    namespace sfx {
        namespace presets {
            inline void register_cartoon(Registry& R) {
                Def d{R, Category::Cartoon};

                d("Boing", OneShot(), "A springy bounce: a note that bobs up and down in pitch with shrinking swings.",
                  {"boing", "spring", "bounce", "cartoon"}, {"duration=0.9", "pitch=60", "range=18"},
                  [](Rc r, Cc c) {
                      const double p = c.p("pitch"), g = c.p("range"); r.punch = 1.3; room(r, 7, 0.4, 0.12, 0.45);
                      const Traj wob = wobbling(p, 0.55 * g, 6.0 * c.duration + 2.0, 3.0), env = Traj(1.0).to(0.4, 0.45, Interp::Exp).to(1.0, 0.002, Interp::Exp);
                      r.add("strip").additive(wob, { 0.0 }, 14, 0.9).inharmonic(0.0015).lp(Traj::exp(5200, 900)).trem(Traj(26).to(1.0, 17), 0.35).shape(env).gain(1.0).fade(0.5, 30);
                      r.add("coil").modal({ {1,0.5,1}, {2.72,0.35,0.7}, {5.1,0.22,0.5}, {8.3,0.12,0.3} }, p + 9, { 0.0 }).vary(0.6, 12).strike(0.8).trem(Traj(26).to(1.0, 17), 0.6).gain(0.3);
                      r.add("twang").hit(tuned(objects::block(), p - 60)).vary(0.5).strike(0.4).len(0.2).gain(0.45);
                      r.add("rattle").particles(ParticleKind::Crackle, Traj(300).to(1.0, 30), 1500, 6000).events(0.6, 3, 1.4, 0.2).pulses(Traj(26).to(1.0, 17), 18, 0.9, 0.1).through(tuned(objects::plate(), 14, 0.3), 0.7).shape(env).gain(0.16);
                  });

                d("Slide Whistle Up", OneShot(), "A rising slide whistle: a pure, slightly breathy tone that swoops upward.",
                  {"slide whistle", "rise", "cartoon", "whistle"}, {"duration=0.8", "pitch=70", "range=30"},
                  [](Rc r, Cc c) {
                      r.add("whistle").osc(Wave::Sine, Traj::linear(c.p("pitch"), c.p("pitch") + c.p("range"))).shape(Traj(0.0).to(0.1, 1.0).to(0.9, 0.9).to(1.0, 0.0)).trem(Traj(6.0), Traj(0.1)).gain(0.9);
                      r.add("breath").noise(NoiseColor::White).bp(Traj::exp(c.lg(0.0, 1800, 1800), 4500), 4.0).shape(Traj(0.0).to(0.1, 1.0).to(0.9, 0.9).to(1.0, 0.0)).gain(0.08);
                  });

                d("Slide Whistle Down", OneShot(), "A falling slide whistle: the same pure tone swooping downward, as if something fell.",
                  {"slide whistle", "fall", "cartoon", "whistle"}, {"duration=0.9", "pitch=96", "range=30"},
                  [](Rc r, Cc c) {
                      r.add("whistle").osc(Wave::Sine, Traj::linear(c.p("pitch"), c.p("pitch") - c.p("range"))).shape(Traj(0.0).to(0.08, 1.0).to(0.9, 0.9).to(1.0, 0.0)).trem(Traj(6.0), Traj(0.1)).gain(0.9);
                      r.add("breath").noise(NoiseColor::White).bp(Traj::exp(4500, 1800), 4.0).shape(Traj(0.0).to(0.08, 1.0).to(0.9, 0.9).to(1.0, 0.0)).gain(0.08);
                  });

                d("Bonk", OneShot(), "A hit on the head: a hollow wooden knock with a quick, downward-bending boom.",
                  {"bonk", "hit", "head", "cartoon"}, {"duration=0.5", "pitch=55", "intensity=0.7"},
                  [](Rc r, Cc c) {
                      const double p = c.p("pitch") - 55.0, i = c.p("intensity"); r.punch = 1.5 + 0.6 * i; room(r, 7, 0.35, 0.12, 0.5);
                      r.add("mallet").hit(tuned(objects::block(), p - 5, 1.6)).vary(0.3).strike(0.5).gain(1.0);
                      r.add("skull").osc(Wave::Sine, Traj(c.p("pitch") + 11).to(0.12, c.p("pitch") + 5, Interp::Exp).to(1.0, c.p("pitch") + 2, Interp::Exp)).shape(env_hit(0.02, 0.001)).len(0.2).gain(0.25 + 0.4 * i).fade(0.3, 15);
                      r.add("hollow").hit(tuned(objects::door(), p + 6, 1.1)).vary(0.4).strike(0.8).gain(0.5);
                      r.add("contact").hit(objects::knuckles()).len(0.08).gain(0.12 + 0.25 * i);
                  });

                d("Splat", OneShot(), "A wet impact: a squelchy burst of low noise and a dropping blob of tone.",
                  {"splat", "wet", "squish", "cartoon"}, {"duration=0.6", "intensity=0.7", "brightness=0.4"},
                  [](Rc r, Cc c) {
                      const double b = c.p("brightness"), i = c.p("intensity"); r.punch = 1.8; room(r, 7, 0.3, 0.1, 0.5);
                      r.add("slap").hit(tuned(objects::flesh(), 4, 0.8, 1.0), { 0.0, 0.03 }).hit_levels({ 1.0, 0.5 }).vary(0.7).strike(0.5).len(0.3).gain(0.4 + 0.5 * i);
                      r.add("squelch").particles(ParticleKind::Bubble, Traj(700).to(0.2, 260, Interp::Exp).to(1.0, 12, Interp::Exp), 180, c.lg(b, 1300, 3200)).events(7, 38, 1.5, 0.5).shape(Traj(0.4).to(0.08, 1.0).to(0.4, 0.4).to(1.0, 0.02, Interp::Exp)).gain(0.8).place(0, 0.4);
                      r.add("spray").particles(ParticleKind::Crackle, Traj(5500).to(0.2, 900, Interp::Exp).to(1.0, 20, Interp::Exp), 700, c.lg(b, 3200, 8000)).events(0.8, 5, 1.8, 0.3).shape(Traj(0.4).to(0.05, 1.0).to(0.3, 0.3, Interp::Exp).to(1.0, 0.01, Interp::Exp)).gain(0.45).place(0, 0.7);
                      r.add("suck").noise(NoiseColor::Pink).bp(Traj(500).to(0.3, 1100, Interp::Exp).to(1.0, 380, Interp::Exp), 2.5).flutter(38, 12).shape(Traj(0.02).to(0.15, 1.0, Interp::Smooth).to(1.0, 0.004, Interp::Exp)).at(0.03).len(0.3).gain(0.22);
                      r.add("drips").particles(ParticleKind::Crackle, Traj(0).to(0.3, 18).to(1.0, 8), 400, 1800).events(6, 20, 1.2, 0.2).at(0.15).gain(0.16).place(0, 0.8);
                  });

                d("Pop", OneShot(), "A cartoon pop: a sharp little burst with a quick upward chirp, light and cheeky.",
                  {"pop", "cartoon", "bubble", "burst"}, {"duration=0.15", "pitch=84"},
                  [](Rc r, Cc c) {
                      const double p = c.p("pitch") - 84.0; r.punch = 2.2; room(r, 5, 0.25, 0.16, 0.4);
                      r.add("lips").osc(Wave::Sine, Traj(70 + p).to(0.35, 79 + p, Interp::Smooth).to(1.0, 86 + p, Interp::Exp)).shape(env_hit(0.05, 0.001)).len(0.05).gain(0.95).fade(0.3, 4);
                      r.add("cheek").modal({ {1,0.035,1}, {2.3,0.02,0.45}, {3.8,0.012,0.25} }, 83 + p, { 0.0 }).vary(0.4).strike(0.6).len(0.07).gain(0.45);
                      r.add("snap").noise(NoiseColor::White).lp(Traj::exp(15000, 1800)).shape(env_hit(0.01, 0.001)).len(0.014).gain(0.5).fade(0.05, 3);
                      r.add("puff").noise(NoiseColor::Pink).bp(900, 0.7).shape(env_hit(0.15, 0.002)).at(0.006).len(0.06).gain(0.12);
                  });

                d("Squeak", OneShot(), "A rubber squeak: a short, high pitch that bends up then down with a plasticky edge.",
                  {"squeak", "rubber", "toy", "cartoon"}, {"duration=0.25", "pitch=90", "intensity=0.6"},
                  [](Rc r, Cc c) {
                      const double p = c.p("pitch") - 90.0, i = c.p("intensity"); r.punch = 1.2; room(r, 4, 0.25, 0.12, 0.45);
                      r.add("reed").voice({ {1700,300,0.7}, {3100,400,1}, {5200,700,0.6}, {8200,1200,0.25} }, Traj(84 + p).to(0.18, 92 + p, Interp::Smooth).to(0.45, 94 + p, Interp::Smooth).to(1.0, 87 + p, Interp::Smooth)).folds(0.06, 0.05, 0.08 + 0.1 * i, 14000).pulse(0.4).wander(0.5, 26).drive(1.0 + i).shape(Traj(0.02).to(0.12, 0.9, Interp::Smooth).to(0.5, 1.0).to(1.0, 0.004, Interp::Exp)).len(0.72 * c.duration).gain(0.9);
                      r.add("air").noise(NoiseColor::White).bp(Traj(2800).to(1.0, 4200), 1.4).flutter(40, 7).shape(env_bell(0.4, 0.25)).gain(0.05 + 0.1 * i);
                      r.add("rubber").particles(ParticleKind::Crackle, Traj(700).to(1.0, 200), 500, 3000).events(0.8, 4, 1.4, 0.3).through(objects::plastic(), 0.8).shape(env_bell(0.3, 0.2)).gain(0.14);
                      r.add("refill").noise(NoiseColor::Pink).bp(2100, 2.2).flutter(45, 9).shape(env_bell(0.5, 0.25)).at(0.72 * c.duration).gain(0.06);
                  });

                d("Spring", OneShot(), "A coiled spring let go: a metallic, buzzing wobble that shakes itself out.",
                  {"spring", "sproing", "wobble", "cartoon"}, {"duration=1.2", "pitch=62", "intensity=0.6"},
                  [](Rc r, Cc c) {
                      const double p = c.p("pitch") - 62.0, i = c.p("intensity"); r.punch = 1.3; room(r, 8, 0.6, 0.16, 0.4);
                      const Traj rate = Traj(30).to(0.3, 21, Interp::Exp).to(1.0, 13, Interp::Exp), env = Traj(1.0).to(0.3, 0.45, Interp::Exp).to(1.0, 0.003, Interp::Exp);
                      BodyShape coil { { {180,-10,160}, {420,-3,260}, {900,0,320}, {1900,-1,280}, {3800,-5,180}, {7500,-12,90}, {13000,-22,40} }, 13, 0.06 }; coil = tuned(coil, p);
                      r.add("coil").hit(coil, { 0.0, 0.01 }).hit_levels({ 1.0, 0.5 }).vary(0.6).trem(rate, 0.65).gain(1.0).place(0, 0.15).fade(0.3, 150);
                      r.add("twang").additive(wobbling(56 + p, 5.0, 9.0, 3.2), { 0.0 }, 18, 0.7).inharmonic(0.004).lp(Traj::exp(5000, 1000)).trem(rate, 0.5).shape(env).gain(0.55);
                      r.add("chirp").osc(Wave::Sine, Traj(104 + p).to(0.3, 74 + p, Interp::Exp).to(1.0, 58 + p, Interp::Exp)).shape(env_hit(0.05, 0.002)).len(0.14).gain(0.12);
                      r.add("buzz").particles(ParticleKind::Crackle, Traj(1500).to(1.0, 200), 1600, 8000).events(0.4, 2.5, 1.6, 0.2).pulses(rate, 32, 0.9, 0.08).through(coil, 0.6).shape(env).gain(0.05 + 0.3 * i).place(0, 0.2);
                  });

                d("Wobble", Sustained(), "A woozy, wobbling tone: a pitch that sways slowly, like a dizzy character.",
                  {"wobble", "dizzy", "woozy", "cartoon"}, {"duration=2", "pitch=64", "rate=4", "depth=0.7"},
                  [](Rc r, Cc c) {
                      r.add("wob").osc(Wave::Triangle, Traj(c.p("pitch"))).fm(Traj(6.0 * c.p("depth")), 1.0).trem(Traj(c.p("rate")), Traj(0.3)).gain(0.8).fade(40, 80);
                  });

                d("Zip", OneShot(), "A fast zip across the screen: a quick, rising whoosh with a pitched sweep inside it.",
                  {"zip", "swoosh", "fast", "cartoon"}, {"duration=0.35", "pitch=60", "range=36"},
                  [](Rc r, Cc c) {
                      const double p = c.p("pitch"), g = c.p("range"); r.punch = 1.2; room(r, 8, 0.3, 0.08, 0.5);
                      swish(r, "air", 0.0, c.duration, 420, 2600 * semis_to_ratio(0.25 * (g - 36)), 0.45, 0.9).gain(0.9).place(0, 0.4);
                      swish(r, "edge", 0.0, c.duration, 1100, 5200, 0.5, 1.6).gain(0.35).place(0.1, 0.4);
                      r.add("whistle").osc(Wave::Sine, Traj(p + 12).to(1.0, p + 12 + g, Interp::Smooth)).wander(0.5, 30).flutter(30, 6).shape(Traj(0.02).to(0.35, 1.0, Interp::Smooth).to(1.0, 0.003, Interp::Exp)).gain(0.22).fade(2, 20);
                      r.add("cloth").particles(ParticleKind::Crackle, Traj(2600), 500, 4500).events(0.5, 3, 1.8, 0.3).flutter(38, 9).shape(env_bell(0.45, 0.2)).gain(0.14).place(0, 0.4);
                  });

                d("Scurry", OneShot(), "Scampering feet: a very fast run of soft, light taps that rises in pitch as it goes.",
                  {"scurry", "run", "feet", "cartoon"}, {"duration=0.9", "steps=12", "pitch=76"},
                  [](Rc r, Cc c) {
                      const int n = static_cast<int>(c.p("steps")); const double gap = c.duration / n, p = c.p("pitch") - 76.0; Rng g = c.rng(1); r.punch = 1.4; room(r, 5, 0.3, 0.1, 0.5);
                      for (int foot = 0; foot < 2; ++foot) { Hits t, nt, lv, claw; for (int k = foot; k < n; k += 2) { t.push_back(gap * k / c.duration); claw.push_back(std::min(1.0, (gap * k + 0.012) / c.duration)); nt.push_back(p + 0.4 * k + g.range(-1.0, 1.0)); lv.push_back(g.range(0.6, 1.0)); }
                          const std::string s = foot ? "_right" : "_left"; const double pan = foot ? 0.3 : -0.3; r.add("pad" + s).hit(tuned(objects::floor(), 17, 0.6), t).hit_notes(nt).hit_levels(lv).hit_jitter(0.004, 0.2).vary(0.8).strike(0.6).gain(1.0).place(pan, 0.0);
                          r.add("claws" + s).hit(tuned(objects::plastic(), 16, 0.5, 1.0), claw).hit_notes(nt).hit_levels(lv).hit_jitter(0.005, 0.4).vary(1.0).gain(0.4).place(pan, 0.0); }
                      r.add("scuff").particles(ParticleKind::Crackle, Traj(1400), 900, 5000).events(0.5, 3, 1.6, 0.2).pulses(n / c.duration, 45, 0.9, 0.05).gain(0.12).place(0, 0.4);
                  });

                d("Sad Trombone", OneShot(), "The failure sting: four falling, wah-wah trombone notes, the last one sagging in pitch.",
                  {"trombone", "fail", "sad", "wah"}, {"duration=3", "pitch=58", "tail=0.5"},
                  [](Rc r, Cc c) {
                      const double ns[] = {0.0, -1.0, -2.0, -3.0}; const double starts[] = {0.0, 0.6, 1.2, 1.8}; const double lens[] = {0.55, 0.55, 0.55, 1.2};
                      for (int i = 0; i < 4; ++i) {
                          const double p = c.p("pitch") + ns[i];
                          r.add("note" + std::to_string(i)).osc(Wave::Saw, i == 3 ? Traj(p).to(0.4, p).to(1.0, p - 2.0, Interp::Smooth) : Traj(p)).lp(Traj(700).to(0.3, 1900, Interp::Smooth).to(1.0, 800, Interp::Smooth), 2.0, 4).trem(Traj(5.0), Traj(0.08))
                              .shape(Traj(0.0).to(0.1, 1.0).to(0.85, 0.85).to(1.0, 0.0)).at(starts[i]).len(lens[i]).gain(0.7).fade(2, 30).ring(i == 3 ? c.p("tail") : 0.0);
                      }
                  });

                d("Duck Quack", OneShot(), "A single quack: a nasal, buzzing burst that bends downward as it fades.",
                  {"duck", "quack", "animal", "cartoon"}, {"duration=0.4", "pitch=58", "intensity=0.6"},
                  [](Rc r, Cc c) {
                      const double p = c.p("pitch") - 58.0, i = c.p("intensity"); r.punch = 1.2; room(r, 20, 0.45, 0.12, 0.65);
                      r.add("quack").voice({ {940,220,0.7}, {1340,100,1}, {1750,160,0.9}, {2250,380,0.65}, {3000,360,0.4}, {3600,280,0.16}, {4180,240,0.09} }, Traj(58 + p).to(0.15, 61.5 + p, Interp::Smooth).to(0.6, 60.5 + p).to(1.0, 55 + p, Interp::Smooth))
                          .mouth({ {700,200,1}, {1200,200,0.4}, {1700,250,0.15}, {2300,400,0.05} }, Traj(0.1).to(0.2, 1.0, Interp::Smooth).to(0.65, 0.9).to(1.0, 0.1)).folds(0.12 + 0.2 * i, 0.12 + 0.3 * i, 0.12, 9000).drive(1.2 + 0.7 * i).shape(Traj(0.02).to(0.1, 1.0, Interp::Smooth).to(0.6, 0.75).to(1.0, 0.001, Interp::Exp)).len(0.8 * c.duration).gain(0.95);
                      r.add("air").noise(NoiseColor::Pink).bp(1500, 0.8).flutter(40, 8).shape(env_bell(0.35, 0.2)).gain(0.05);
                  });

                d("Cuckoo", OneShot(), "A cuckoo clock call: two soft, hollow whistled notes, the second lower.",
                  {"cuckoo", "clock", "bird", "whistle"}, {"duration=1", "pitch=84"},
                  [](Rc r, Cc c) {
                      const double p = c.p("pitch") - 84.0; r.punch = 1.1; room(r, 7, 0.6, 0.18, 0.45);
                      auto pipe = [&](const std::string& n, double m, double at, double len) {
                          r.add(n).additive(Traj(m - 0.7).to(0.12, m, Interp::Smooth).to(0.85, m - 0.05).to(1.0, m - 0.6, Interp::Smooth), { 0.0 }, 5, 2.3).wander(0.08, 9).flutter(15, 2).shape(Traj(0.02).to(0.12, 1.0, Interp::Smooth).to(0.75, 0.85).to(1.0, 0.002, Interp::Exp)).at(at).len(len).gain(0.8);
                          r.add(n + "_wind").noise(NoiseColor::Pink).bp(midi_to_hz(m) * 1.9, 2.5).flutter(26, 5).shape(Traj(0.05).to(0.08, 1.0, Interp::Smooth).to(0.25, 0.4).to(0.8, 0.35).to(1.0, 0.003, Interp::Exp)).at(at).len(len).gain(0.1);
                      };
                      pipe("cu", 84 + p, 0.0, 0.26); pipe("koo", 80 + p, 0.38, 0.42);
                      r.add("bellows").hit(tuned(objects::plastic(), -5), { 0.0, 0.26 / c.duration, 0.38 / c.duration, std::min(1.0, 0.8 / c.duration) }).hit_levels({ 1.0, 0.5, 0.9, 0.7 }).vary(0.9).gain(0.14);
                      r.add("door").hit(tuned(objects::door(), 13, 0.5), { 0.0, std::min(1.0, 0.86 / c.duration) }).hit_levels({ 0.6, 1.0 }).vary(0.7).gain(0.14);
                  });
            }
        }
    }
}
