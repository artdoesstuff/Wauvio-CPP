#pragma once
#include "natural_helpers.hpp"

namespace wauvio {
    namespace sfx {
        namespace presets {
            inline void register_foley(Registry& R) {
                Def d{R, Category::Foley};

                d("Footstep Wood", OneShot(), "A single step on a wooden floor: a dull thud with a short, hollow knock on top.",
                  {"footstep", "wood", "floor", "step"}, {"duration=0.3", "pitch=48", "intensity=0.6", "brightness=0.5"},
                  [](Rc r, Cc c) {
                      const double p = c.p("pitch") - 48.0, i = c.p("intensity"), b = c.p("brightness"); r.punch = 1.4; room(r, 6, 0.35, 0.12, 0.5);
                      r.add("board").hit(tuned(objects::floor(), p, 1.0, 2.0 * b - 1.0), { 0.0, 0.42 }).hit_levels({ 1.0, 0.35 }).vary(0.6).strike(1.0).len(0.28).gain(0.9);
                      r.add("heel").hit(tuned(objects::sole(), p, 1.0, 3.0 * b - 1.0), { 0.0, 0.44 }).hit_levels({ 1.0, 0.4 }).vary(0.6).strike(0.8).len(0.2).gain(0.3 + 0.7 * i);
                      r.add("creak").particles(ParticleKind::Crackle, Traj(60).to(1.0, 130), 350, 1300).events(3, 9, 1.6, 0.2).through(objects::hinge(), 1.0).shape(Traj(0.02).to(0.4, 1.0, Interp::Smooth).to(1.0, 0.02, Interp::Exp)).at(0.05).len(0.2).gain(0.05);
                      r.add("scuff").particles(ParticleKind::Crackle, Traj(5000).to(1.0, 300), 600, c.lg(b, 2200, 6000)).events(0.5, 3, 1.3, 0.1).shape(Traj(0.2).to(0.15, 1.0).to(1.0, 0.01, Interp::Exp)).len(0.16).gain(0.12).place(0, 0.2);
                  });

                d("Footsteps Walking", Evolving(), "A short walk: steady steps alternating left and right on a hard floor, slightly uneven.",
                  {"footsteps", "walk", "floor", "steps"}, {"duration=4", "steps=6", "pitch=46", "brightness=0.5", "width=0.6"},
                  [](Rc r, Cc c) {
                      const int n = static_cast<int>(c.p("steps")); Rng g = c.rng(1); const double gap = c.duration / n, w = c.p("width"); r.punch = 1.4; room(r, 14, 0.45, 0.09, 0.6);
                      for (int i = 0; i < n; ++i) step(r, std::to_string(i), std::max(0.0, gap * i + g.range(-0.02, 0.02)), g.range(0.75, 1.0), c.p("pitch") + 2.0 + (i % 2 ? 0.7 : 0.0), c.p("brightness"), (i % 2 ? 0.3 : -0.3) * w, false, g);
                  });

                d("Footstep Gravel", OneShot(), "One step on loose stones: a crunch of many tiny grains that settles quickly.",
                  {"footstep", "gravel", "crunch", "step"}, {"duration=0.4", "density=0.6", "brightness=0.6"},
                  [](Rc r, Cc c) {
                      const double b = c.p("brightness"), d = c.p("density"); r.punch = 2.0; room(r, 20, 0.3, 0.05, 0.6);
                      r.add("press").particles(ParticleKind::Crackle, Traj(700.0 + 1500.0 * d).to(0.3, 500.0 + 900.0 * d).to(1.0, 60), 900, c.lg(b, 3600, 8000)).events(1.5, 9, 1.8, 0.3).shape(Traj(0.3).to(0.06, 1.0).to(0.35, 0.45).to(0.5, 0.7, Interp::Smooth).to(1.0, 0.01, Interp::Exp)).drive(1.8).gain(1.0).place(0, 0.5).fade(0.3, 30); r.layers.back().src.event_q = 2.2;
                      r.add("stones").hit(tuned(objects::stone(), 3, 1.0, b), c.scattered(8 + static_cast<int>(12.0 * d), 5, 0.0, 0.85)).hit_levels({ 0.9, 0.4, 0.7, 0.3, 0.55 }).hit_notes({ 0, 6, -4, 9, 3, -7 }).hit_jitter(0.0, 0.5).vary(1.0).shape(Traj(1.0).to(1.0, 0.25)).gain(0.6).place(0, 0.6);
                      r.add("sand").particles(ParticleKind::Crackle, Traj(6000).to(1.0, 500), 1500, 9000).events(0.4, 2, 1.6, 0.1).shape(Traj(0.2).to(0.1, 1.0).to(0.45, 0.4).to(1.0, 0.01, Interp::Exp)).gain(0.25).place(0, 0.6);
                      r.add("weight").hit(objects::sole(), { 0.0, 0.4 }).hit_levels({ 1.0, 0.4 }).strike(3.0).gain(0.45);
                  });

                d("Door Knock", OneShot(), "Three knocks on a wooden door: solid, slightly uneven raps with a hollow ring.",
                  {"knock", "door", "wood", "rap"}, {"duration=1", "pitch=52", "intensity=0.6"},
                  [](Rc r, Cc c) {
                      const double p = c.p("pitch") - 52.0, i = c.p("intensity"); r.punch = 1.4; room(r, 6, 0.45, 0.15, 0.5);
                      const Hits t { 0.0, 0.2, 0.4 }; const Hits lv { 0.85, 0.78, 1.0 };
                      r.add("door").hit(tuned(objects::door(), p), t).hit_levels(lv).hit_jitter(0.008, 0.1).vary(0.6).strike(1.4 - i).gain(0.9);
                      r.add("knuckles").hit(tuned(objects::knuckles(), 0.5 * p), t).hit_levels(lv).hit_jitter(0.004, 0.15).vary(1.0).gain(0.2 + 0.5 * i);
                      r.add("latch").hit(objects::latch(), { 0.008, 0.208, 0.408, 0.425 }).hit_levels({ 0.7, 0.5, 1.0, 0.5 }).vary(1.0).gain(0.06).place(0.25, 0.0);
                  });

                d("Door Creak", OneShot(), "An old hinge: a slow, groaning sweep with a nasal, rasping edge.",
                  {"creak", "door", "hinge", "horror"}, {"duration=2.5", "pitch=58", "intensity=0.6", "tail=0.5"},
                  [](Rc r, Cc c) {
                      const double p = c.p("pitch") - 58.0, i = c.p("intensity"), k = semis_to_ratio(p); r.punch = 1.3; room(r, 8, 0.35 + 0.7 * c.p("tail"), 0.2, 0.5, c.p("tail"));
                      const Traj arc = Traj(0.03).to(0.12, 0.8, Interp::Smooth).to(0.3, 1.0).to(0.42, 0.25, Interp::Smooth).to(0.55, 0.9, Interp::Smooth).to(0.8, 0.8).to(1.0, 0.003, Interp::Exp);
                      creak(r, "groan", Traj(16.0 * k).to(0.2, 60.0 * k, Interp::Smooth).to(0.4, 22.0 * k, Interp::Smooth).to(0.65, 95.0 * k, Interp::Smooth).to(1.0, 30.0 * k, Interp::Smooth), p).shape(arc).gain(0.9).fade(5, 80);
                      r.add("squeal").osc(Wave::Saw, Traj(66 + p).to(0.25, 71 + p, Interp::Smooth).to(0.42, 65 + p, Interp::Smooth).to(0.7, 74 + p, Interp::Smooth).to(1.0, 68 + p, Interp::Smooth)).wander(1.8, 16).pulses(Traj(32).to(0.65, 70).to(1.0, 40), 18, 0.55, 0.25).through(tuned(objects::hinge(), p + 9), 0.8).flutter(20, 9).shape(arc).gain(0.12 + 0.35 * i).fade(10, 80);
                      r.add("rub").noise(NoiseColor::Pink).bp(1300, 0.8).flutter(24, 9).shape(arc).gain(0.05);
                      r.add("frame").hit(objects::door(), { 0.02, 0.97 }).hit_levels({ 0.4, 1.0 }).strike(3.0).gain(0.1);
                  });

                d("Glass Clink", OneShot(), "Two glasses touching: a bright, short, high ring that fades quickly.",
                  {"glass", "clink", "toast", "drink"}, {"duration=0.8", "tail=0.5", "pitch=92", "decay=0.5"},
                  [](Rc r, Cc c) {
                      const double p = c.p("pitch"), d = 0.35 + 0.9 * c.p("decay"); room(r, 7, 0.5, 0.16, 0.4, c.p("tail"));
                      r.add("glass_1").modal(modes_wine_glass(), p + 1.2, { 0.0, 0.028 }).hit_notes({ 0, 0.03 }).hit_jitter(0.0, 0.5).vary(0.6, 9).decay_scale(d).strike(0.4).ring(c.p("tail")).gain(0.65).place(-0.25, 0.0).fade(0.2, 120);
                      r.add("glass_2").modal(modes_wine_glass(), p + 4.7, { 0.002, 0.03 }).hit_jitter(0.0, 0.5).vary(0.6, 11).decay_scale(0.85 * d).strike(0.4).ring(c.p("tail")).gain(0.55).place(0.25, 0.0).fade(0.2, 120);
                      r.add("rims").hit(objects::shard(), { 0.0, 0.03, 0.05 }).hit_levels({ 1.0, 0.5, 0.25 }).vary(0.9).len(0.3).gain(0.3);
                      r.add("liquid").particles(ParticleKind::Bubble, Traj(0).to(0.15, 30).to(0.5, 12).to(1.0, 2), 500, 2000).events(15, 50, 1.8, 0.4).gain(0.05).place(0, 0.6);
                  });

                d("Glass Break", OneShot(), "A pane shattering: a sharp crash of noise followed by a scatter of small falling glass tinkles.",
                  {"glass", "break", "shatter", "crash"}, {"duration=1.4", "tail=0.6", "intensity=0.7", "pitch=92"},
                  [](Rc r, Cc c) {
                      const double p = c.p("pitch") - 92.0, i = c.p("intensity"); Rng g = c.rng(3); r.punch = 1.8; room(r, 9, 0.25 + 0.42 * c.p("tail"), 0.14, 0.4, c.p("tail"));
                      r.add("strike").hit(tuned(objects::pane(), p), { 0.0, 0.05, 0.13 }).hit_levels({ 1.0, 0.7, 0.45 }).vary(1.0).len(0.25).gain(0.9).place(0, 0.3);
                      r.add("burst").particles(ParticleKind::Crackle, Traj(9000).to(0.2, 3500, Interp::Exp).to(1.0, 60, Interp::Exp), 1800, 12000).events(0.8, 7, 1.5, 0.3).shape(Traj(0.6).to(0.05, 1.0).to(0.3, 0.3, Interp::Exp).to(1.0, 0.01, Interp::Exp)).len(0.6).gain(0.35 + 0.4 * i).place(0, 0.8).fade(0.05, 40); r.layers.back().src.event_q = 5.0;
                      r.add("splinters").particles(ParticleKind::Ping, Traj(500).to(0.3, 160, Interp::Exp).to(1.0, 6, Interp::Exp), 2600, 9500).events(12, 90, 1.8, 0.4).shape(Traj(0.7).to(0.1, 1.0).to(1.0, 0.1, Interp::Exp)).at(0.01).ring(0.2).gain(0.4).place(0, 1.0);
                      clatter(r, "shards", objects::shard(), 26 + static_cast<int>(30.0 * i), 0.12, 0.95, p, 0.0, c.duration, 0.75, 1.0, g);
                      r.add("floor").hit(tuned(objects::pane(), p - 5), { 0.18, 0.23, 0.3, 0.41 }).hit_levels({ 1.0, 0.6, 0.7, 0.3 }).vary(1.0).gain(0.45).place(0.1, 0.4);
                      r.add("frame").hit(objects::floor(), { 0.0 }).strike(1.5).len(0.25).gain(0.3);
                  });

                d("Metal Clang", OneShot(), "A heavy metal object struck once: a loud inharmonic clang with a long, slowly beating ring.",
                  {"metal", "clang", "hit", "impact"}, {"duration=1.6", "tail=1", "pitch=60", "decay=0.5"},
                  [](Rc r, Cc c) {
                      const double p = c.p("pitch") - 60.0, d = c.p("decay"); r.punch = 1.5; room(r, 18, 0.8, 0.18, 0.5, c.p("tail"));
                      r.add("plate").hit(tuned(objects::plate(), p, 0.6 + 2.4 * d, 1.0), { 0.0, 0.012 }).hit_levels({ 1.0, 0.3 }).vary(0.6).ring(c.p("tail")).gain(1.0).place(0, 0.15).fade(0.1, 300);
                      r.add("tone").modal({ {1,1.1,1}, {1.38,0.9,0.8}, {1.87,0.75,0.8}, {2.51,0.55,0.7}, {3.23,0.4,0.6}, {4.4,0.28,0.45}, {6.1,0.16,0.35} }, c.p("pitch") + 6, { 0.0 }).vary(0.7, 11).decay_scale(0.4 + 1.2 * d).strike(1.2).ring(c.p("tail")).gain(0.4).place(0.1, 0.0).fade(0.1, 300);
                      r.add("edge").hit(tuned(objects::blade(), p, 0.5), { 0.0 }).vary(0.6).len(0.5).gain(0.3);
                      r.add("weight").hit(objects::stone(), { 0.0 }).strike(0.4).len(0.15).gain(0.5);
                  });

                d("Wood Hit", OneShot(), "A single strike on wood: a short, hollow, dry knock with very little ring.",
                  {"wood", "hit", "knock", "block"}, {"duration=0.4", "pitch=64", "decay=0.4"},
                  [](Rc r, Cc c) {
                      const double p = c.p("pitch") - 64.0, d = c.p("decay"); r.punch = 1.4; room(r, 6, 0.35, 0.1, 0.5);
                      r.add("block").hit(tuned(objects::block(), p, 0.5 + 1.25 * d)).vary(0.4).strike(0.4).gain(1.0);
                      r.add("grain").hit(tuned(objects::door(), p + 7, 0.4 + 0.8 * d)).vary(0.6).strike(0.5).gain(0.45);
                      r.add("contact").hit(objects::knuckles()).vary(0.5).len(0.1).gain(0.25);
                  });

                d("Paper Rustle", OneShot(), "Paper being crumpled or turned: a soft, dry burst of irregular crinkling noise.",
                  {"paper", "rustle", "crumple", "page"}, {"duration=1.2", "density=0.6", "brightness=0.6"},
                  [](Rc r, Cc c) {
                      const double b = c.p("brightness"), d = c.p("density"); r.punch = 2.0; room(r, 5, 0.3, 0.08, 0.5);
                      const Hits folds = c.scattered(4 + static_cast<int>(5.0 * d), 3, 0.0, 0.8);
                      r.add("crinkle").particles(ParticleKind::Crackle, Traj(500.0 + 1900.0 * d), 1600, c.lg(b, 6500, 12000)).events(0.6, 4, 2.2, 0.5).pulses_at(folds, 520, 45, 0.8).flutter(16, 8).shape(env_bell(0.4, 0.3)).gain(1.0).place(0, 0.5).fade(5, 30);
                      r.add("snap").particles(ParticleKind::Crackle, Traj(30.0 + 90.0 * d), 900, 5000).events(1, 6, 2.0, 0.6).pulses_at(folds, 380, 20, 0.7).shape(env_bell(0.4, 0.3)).gain(0.6).place(0, 0.6); r.layers.back().src.event_q = 1.6;
                      r.add("sheet").noise(NoiseColor::White).bp(c.lg(b, 1700, 3200), 0.6).pulses_at(folds, 420, 60, 0.9).flutter(32, 9).shape(env_bell(0.4, 0.3)).gain(0.3).place(0, 0.4);
                  });

                d("Clap", OneShot(), "One hand-clap: a few tight bursts of noise a fraction of a second apart, with a short room.",
                  {"clap", "hands", "hit", "applause"}, {"duration=0.4", "brightness=0.6", "width=0.5"},
                  [](Rc r, Cc c) {
                      const double b = c.p("brightness"), w = c.p("width"); r.punch = 1.6; room(r, 9, 0.45, 0.26, 0.35);
                      r.add("palms").hit(tuned({ { {250,-20,22}, {520,-10,20}, {950,-2,18}, {1500,0,16}, {2600,-1,12}, {5200,-5,9}, {11000,-13,6} }, 8, 0.75 }, 5.0 * (b - 0.6), 1.0, 3.0 * (b - 0.6)), { 0.0, 0.012 }).hit_levels({ 1.0, 0.45 }).vary(0.7).gain(1.0).place(0, 0.15 * w);
                      r.add("fingers").hit(tuned(objects::skin(), -2), { 0.004, 0.022 }).hit_levels({ 1.0, 0.5 }).vary(0.9).gain(0.7).place(0, 0.3 * w);
                      r.add("air").noise(NoiseColor::Pink).bp(1400, 0.5).shape(env_hit(0.05, 0.001)).len(0.07).gain(0.35);
                  });

                d("Finger Snap", OneShot(), "A crisp snap of the fingers: a very short, bright pop with a tiny hollow resonance.",
                  {"snap", "finger", "click", "hit"}, {"duration=0.25", "pitch=84", "brightness=0.7"},
                  [](Rc r, Cc c) {
                      const double p = c.p("pitch") - 84.0, b = c.p("brightness"); r.punch = 1.5; room(r, 7, 0.45, 0.14, 0.4);
                      r.add("rub").noise(NoiseColor::White).bp(Traj::exp(2500, 5000), 0.8).flutter(90, 9).shape(Traj(0.02).to(0.9, 1.0, Interp::Exp).to(1.0, 0.05)).len(0.02).gain(0.04);
                      r.add("snap").hit(tuned(objects::skin(), p, 1.0, 3.0 * (b - 0.7)), { 0.0, 0.05 }).hit_levels({ 1.0, 0.35 }).vary(0.5).at(0.012).len(0.15).gain(1.0);
                      r.add("palm").hit(tuned({ { {180,-4,22}, {400,0,20}, {900,-3,13}, {1800,-12,8} }, 6, 0.5 }, p)).at(0.013).len(0.12).gain(0.22);
                  });

                d("Camera Shutter", OneShot(), "An SLR shutter: two quick, dry mechanical clicks close together.",
                  {"camera", "shutter", "click", "photo"}, {"duration=0.3", "brightness=0.6"},
                  [](Rc r, Cc c) {
                      const double b = 5.0 * (c.p("brightness") - 0.6); r.punch = 1.2; room(r, 5, 0.25, 0.14, 0.4);
                      const std::vector<Mode> up { {1,0.022,1}, {1.63,0.018,0.9}, {2.52,0.014,0.8}, {3.9,0.01,0.6}, {5.8,0.007,0.4} }, down { {1,0.03,1}, {1.55,0.024,0.9}, {2.4,0.018,0.8}, {3.7,0.012,0.6}, {5.5,0.008,0.4} };
                      r.add("mirror_up").modal(up, 78 + b, { 0.0 }).vary(0.5).strike(4).len(0.06).gain(0.8);
                      r.add("slap_up").noise(NoiseColor::White).bp(c.lg(c.p("brightness"), 2300, 4900), 0.5).shape(env_hit(0.03, 0.001)).len(0.03).gain(0.6);
                      r.add("blades").particles(ParticleKind::Crackle, Traj(2600), 4000, 13000).events(0.4, 1.8, 1.4, 0.0).shape(Traj(0.2).to(0.3, 1.0, Interp::Smooth).to(1.0, 0.05, Interp::Exp)).at(0.022).len(0.04).gain(0.4);
                      r.add("curtain").modal({ {1,0.012,1}, {1.8,0.009,0.8}, {3.1,0.006,0.5} }, 93 + b, { 0.0, 0.42 }).vary(0.8).strike(0.8).at(0.035).len(0.04).gain(0.45);
                      r.add("mirror_down").modal(down, 74 + b, { 0.0 }).vary(0.5).strike(4).at(0.07).len(0.09).gain(1.0);
                      r.add("slap_down").noise(NoiseColor::White).bp(c.lg(c.p("brightness"), 1800, 3800), 0.5).shape(env_hit(0.03, 0.001)).at(0.07).len(0.045).gain(0.75);
                      r.add("body").hit(objects::plastic(), { 0.0, 0.35 }).hit_levels({ 0.6, 1.0 }).strike(0.6).len(0.2).gain(0.4);
                      r.add("spring").modal({ {1,0.1,1}, {1.27,0.09,0.8}, {1.71,0.07,0.6} }, 100, { 0.0 }).vary(0.6).strike(0).at(0.073).len(0.12).gain(0.07);
                  });

                d("Typing Keys", Evolving(), "A keyboard being typed on: many short, hard clicks at an uneven rhythm with the odd bigger key.",
                  {"typing", "keyboard", "keys", "office"}, {"duration=3", "density=0.6", "brightness=0.6", "width=0.5"},
                  [](Rc r, Cc c) {
                      Rng g = c.rng(2); const double b = 6.0 * (c.p("brightness") - 0.6), w = c.p("width"); const int n = std::min(400, static_cast<int>(c.duration * (3.0 + 8.0 * c.p("density"))) + 1); r.punch = 1.8; room(r, 4, 0.3, 0.14, 0.5);
                      Hits t, up, lv, note, bar; double at = 0.0; for (int i = 0; i < n && (i == 0 || at < c.duration - 0.12); ++i) { t.push_back(at / c.duration); up.push_back(std::min(1.0, (at + g.range(0.06, 0.1)) / c.duration)); const bool big = g.uniform() < 0.1; if (big) bar.push_back(at / c.duration); lv.push_back(big ? 1.0 : g.range(0.4, 0.8)); note.push_back(big ? -7.0 : g.range(-3.0, 5.0)); at += g.range(0.35, 1.65) / (3.0 + 6.5 * c.p("density")); }
                      r.add("bottom").modal({ {1,0.03,1}, {1.9,0.022,0.8}, {3.3,0.016,0.6}, {5.7,0.01,0.4} }, 62 + b, t).shape(held(t, lv)).hit_notes(note).vary(1.0).strike(2.2).drive(1.8).gain(1.0).place(0, 0.15 * w);
                      r.add("click").hit(tuned(objects::plastic(), 9 + b, 0.8, 2), t).hit_levels(lv).hit_notes(note).vary(1.0).gain(0.7).place(0.15 * w, 0.1 * w);
                      r.add("release").hit(tuned(objects::plastic(), 14 + b, 0.6, 2), up).hit_levels(lv).hit_notes(note).vary(1.0).gain(0.2).place(0.15 * w, 0.1 * w);
                      r.add("desk").modal({ {1,0.09,1}, {1.7,0.07,0.6} }, 38, t).shape(held(t, lv)).vary(0.6).strike(0).gain(0.2);
                      if (!bar.empty()) r.add("bar").modal({ {1,0.05,1}, {1.35,0.04,0.8}, {2.6,0.03,0.5} }, 72 + b, bar).vary(0.5).strike(1).gain(0.2);
                  });

                d("Clock Tick", Sustained(), "A wall clock: a steady tick-tock, with a short dry click and a slightly lower second tick.",
                  {"clock", "tick", "tock", "time"}, {"duration=6", "rate=2", "pitch=80", "brightness=0.5"},
                  [](Rc r, Cc c) {
                      const double p = c.p("pitch") - 80.0, b = 4.0 * (c.p("brightness") - 0.5), beat = 1.0 / c.p("rate"); Rng g = c.rng(1); r.punch = 1.2; room(r, 5, 0.5, 0.26, 0.45);
                      const Hits tick = regular(c.duration, 2.0 * beat, 0.0, g, 0.0), tock = regular(c.duration, 2.0 * beat, 0.0, g, beat), all = regular(c.duration, beat, 0.0, g, 0.004), late = regular(c.duration, beat, 0.0006, g, 0.017);
                      r.add("tick").modal({ {1,0.03,1}, {1.47,0.025,0.8}, {2.31,0.018,0.7}, {3.6,0.012,0.5} }, 92 + p + b, tick).vary(0.3).strike(0.7).hit_jitter(0.0, 0.1).gain(0.8).fade(0.3, 20);
                      if (!tock.empty()) r.add("tock").modal({ {1,0.035,1}, {1.52,0.028,0.8}, {2.4,0.02,0.6}, {3.5,0.012,0.4} }, 87.5 + p + b, tock).vary(0.3).strike(0.7).hit_jitter(0.0, 0.1).gain(0.75).fade(0.3, 20);
                      r.add("drop").modal({ {1,0.015,1}, {1.8,0.01,0.7} }, 99 + p + b, all).vary(0.8).strike(0.5).hit_jitter(0.0, 0.4).gain(0.4).fade(0.3, 20);
                      r.add("lock").modal({ {1,0.012,1}, {2.1,0.008,0.6} }, 94 + p + b, late).vary(0.8).strike(0.5).hit_jitter(0.0, 0.4).gain(0.28).fade(0.3, 20);
                      r.add("case").modal({ {1,0.09,1}, {1.8,0.06,0.6}, {3.1,0.04,0.35} }, 59 + p, all).hit_notes({ 0, -1.5 }).vary(0.4).strike(1).gain(0.38).fade(0.3, 20);
                  });

                d("Water Drop", OneShot(), "A single drop landing in water: a quick rising bloop with a small ripple of ring behind it.",
                  {"water", "drop", "plink", "bloop"}, {"duration=0.4", "tail=0.5", "pitch=80", "brightness=0.6"},
                  [](Rc r, Cc c) {
                      const double p = c.p("pitch") - 80.0, b = c.p("brightness"), t = c.p("tail"); room(r, 11, 0.45 + 0.9 * t, 0.35, 0.35, t);
                      r.add("tick").particles(ParticleKind::Crackle, Traj(500), c.lg(b, 1600, 3400), c.lg(b, 6000, 11500)).events(0.6, 2, 1.0, 0.0).len(0.012).gain(0.22);
                      r.add("drop").osc(Wave::Sine, Traj(75 + p).to(0.25, 79 + p, Interp::Smooth).to(1.0, 99 + p, Interp::Exp)).shape(Traj(0.05).to(0.05, 1.0).to(0.5, 0.35, Interp::Exp).to(1.0, 0.001, Interp::Exp)).at(0.012).len(0.11).gain(1.0);
                      r.add("body").osc(Wave::Sine, Traj(68 + p).to(1.0, 73 + p, Interp::Exp)).shape(env_hit(0.08, 0.001)).at(0.01).len(0.06).gain(0.35);
                      r.add("splash").particles(ParticleKind::Bubble, Traj(60), 1400, c.lg(b, 3500, 8500)).events(5, 22, 2.0, 0.2).shape(Traj::decay(0.02)).at(0.03).len(0.16).gain(0.25).place(0, 0.5);
                      r.add("after").osc(Wave::Sine, Traj(83 + p).to(0.25, 86 + p, Interp::Smooth).to(1.0, 102 + p, Interp::Exp)).shape(Traj(0.05).to(0.05, 1.0).to(1.0, 0.001, Interp::Exp)).at(c.duration * 0.6).len(0.07).gain(0.16).place(0.3, 0.0).room_send(1.8);
                  });

                d("Bubble Pop", OneShot(), "A bubble bursting: a short rising blip that ends with a tiny snap.",
                  {"bubble", "pop", "burst", "water"}, {"duration=0.2", "pitch=76"},
                  [](Rc r, Cc c) {
                      const double p = c.p("pitch"); r.punch = 1.4; room(r, 4, 0.25, 0.14, 0.5); const double t = c.duration * 0.55;
                      r.add("swell").osc(Wave::Sine, Traj(p - 7).to(0.4, p - 5, Interp::Smooth).to(1.0, p + 7, Interp::Exp)).shape(Traj(0.02).to(0.12, 0.5, Interp::Smooth).to(0.8, 1.0).to(1.0, 0.01, Interp::Exp)).len(t).gain(0.8).fade(1, 3);
                      r.add("film").noise(NoiseColor::White).lp(Traj::exp(14000, 2500)).hp(900).shape(env_hit(0.01, 0.001)).at(t - 0.004).len(0.016).gain(0.5).fade(0.05, 2);
                      r.add("cavity").osc(Wave::Sine, Traj(p + 9).to(1.0, p + 3, Interp::Exp)).shape(env_hit(0.06, 0.001)).at(t - 0.004).len(0.03).gain(0.45);
                      r.add("spray").particles(ParticleKind::Crackle, Traj(900).to(1.0, 60), 2500, 9000).events(0.4, 2, 1.8, 0.2).shape(Traj::decay(0.02)).at(t).len(0.06).gain(0.1).place(0, 0.4);
                  });

                d("Cork Pop", OneShot(), "A bottle being opened: a hollow, low 'pop' with a quick resonance and a small hiss.",
                  {"cork", "pop", "bottle", "champagne"}, {"duration=0.5", "pitch=52", "intensity=0.6"},
                  [](Rc r, Cc c) {
                      const double p = c.p("pitch") - 52.0, i = c.p("intensity"); r.punch = 2.2; room(r, 8, 0.55, 0.2, 0.45);
                      r.add("pop").osc(Wave::Sine, Traj(55 + p).to(0.35, 63 + p, Interp::Smooth).to(1.0, 67 + p, Interp::Smooth)).shape(env_hit(0.06, 0.001)).len(0.085).gain(0.9);
                      r.add("neck").modal({ {1,0.05,1}, {2.1,0.03,0.6}, {3.4,0.02,0.4} }, 70 + p, { 0.0 }).strike(1.5).len(0.08).gain(0.4);
                      r.add("snap").noise(NoiseColor::White).bp(2100, 0.5).shape(env_hit(0.01, 0.001)).len(0.03).gain(0.3 + 0.5 * i).fade(0.05, 3);
                      r.add("gush").noise(NoiseColor::White).bp(Traj(3200).to(1.0, 5500), 0.5).flutter(20, 6).shape(Traj(0.02).to(0.1, 1.0, Interp::Smooth).to(0.4, 0.35, Interp::Exp).to(1.0, 0.003, Interp::Exp)).at(0.03).gain(0.08 + 0.2 * i).place(0, 0.4);
                      r.add("fizz").particles(ParticleKind::Crackle, Traj(600).to(0.15, 5500).to(1.0, 900), 3500, 13000).events(0.4, 1.8, 1.8, 0.0).shape(Traj(0.05).to(0.12, 1.0, Interp::Smooth).to(0.5, 0.45).to(1.0, 0.01, Interp::Exp)).at(0.03).gain(0.1 + 0.3 * i).place(0, 0.7);
                      r.add("foam").particles(ParticleKind::Bubble, Traj(20).to(0.2, 140).to(1.0, 40), 900, 4500).events(4, 16, 1.8, 0.3).shape(Traj(0.05).to(0.2, 1.0, Interp::Smooth).to(1.0, 0.03, Interp::Exp)).at(0.05).gain(0.16).place(0, 0.6);
                  });

                d("Switch Click", OneShot(), "A light switch or button: a small, crisp mechanical click with a hint of body.",
                  {"switch", "click", "button", "light"}, {"duration=0.15", "brightness=0.6", "pitch=72"},
                  [](Rc r, Cc c) {
                      const double p = c.p("pitch") - 72.0, b = c.p("brightness"); r.punch = 1.0; room(r, 4, 0.22, 0.12, 0.45);
                      r.add("snap").hit(tuned(objects::plastic(), 8 + p, 0.9, 3.0 * b), { 0.0, 0.12 }).hit_levels({ 0.45, 1.0 }).vary(0.9).gain(1.0);
                      r.add("contact").hit(tuned(objects::latch(), 14 + p, 0.4), { 0.125 }).vary(0.8).gain(0.4);
                      r.add("spring").modal({ {1,0.05,1}, {1.31,0.045,0.8}, {1.77,0.035,0.6} }, 101 + 0.5 * p, { 0.125 }).vary(0.6).strike(0).gain(0.06);
                      r.add("wall").hit(tuned(objects::door(), p + 2, 0.5), { 0.0, 0.125 }).hit_levels({ 0.3, 1.0 }).strike(1.0).gain(0.3);
                  });

                d("Match Strike", OneShot(), "A match being struck: a short scratchy rasp that bursts into a soft flare and settles to a flicker.",
                  {"match", "strike", "fire", "lighter"}, {"duration=1.4", "intensity=0.6", "brightness=0.6"},
                  [](Rc r, Cc c) {
                      const double i = c.p("intensity"), b = c.p("brightness"); r.punch = 1.5; room(r, 5, 0.3, 0.08, 0.5);
                      r.add("scratch").particles(ParticleKind::Crackle, Traj(2500).to(0.6, 6000).to(1.0, 3000), 1500, c.lg(b, 6000, 12000)).events(0.4, 2.5, 1.8, 0.4).flutter(45, 9).shape(Traj(0.05).to(0.2, 0.6, Interp::Smooth).to(0.85, 1.0).to(1.0, 0.05, Interp::Exp)).len(0.15 * c.duration).gain(0.7).place(0, 0.15);
                      r.add("box").particles(ParticleKind::Crackle, Traj(900), 400, 2500).events(1, 5, 2.0, 0.3).through(objects::plastic(), 0.8).shape(Traj(0.1).to(0.85, 1.0).to(1.0, 0.05, Interp::Exp)).len(0.15 * c.duration).gain(0.25);
                      r.add("flare").noise(NoiseColor::White).bp(Traj(1500).to(0.12, c.lg(b, 2600, 4800), Interp::Exp).to(0.5, 1400, Interp::Exp).to(1.0, 700, Interp::Exp), 0.4).flutter(24, 8).shape(Traj(0.02).to(0.1, 1.0, Interp::Smooth).to(0.3, 0.45, Interp::Exp).to(1.0, 0.004, Interp::Exp)).at(0.13 * c.duration).gain(0.35 + 0.5 * i).place(0, 0.25).fade(1, 60);
                      r.add("whoomp").noise(NoiseColor::Brown).bp(240, 0.5).flutter(12, 8).shape(Traj(0.02).to(0.14, 1.0, Interp::Smooth).to(0.5, 0.35, Interp::Exp).to(1.0, 0.01, Interp::Exp)).at(0.14 * c.duration).gain(0.2 + 0.4 * i).fade(1, 60);
                      r.add("spit").particles(ParticleKind::Crackle, Traj(500).to(0.25, 160).to(1.0, 14), 1800, 9000).events(0.5, 4, 2.4, 0.6).shape(Traj(0.3).to(0.1, 1.0).to(1.0, 0.1, Interp::Exp)).at(0.13 * c.duration).gain(0.4).place(0, 0.4);
                  });

                d("Coin Drop", OneShot(), "A coin dropped on a hard surface: a ringing clink that bounces and rattles to a stop.",
                  {"coin", "drop", "metal", "bounce"}, {"duration=1.2", "tail=0.5", "pitch=86", "decay=0.5"},
                  [](Rc r, Cc c) {
                      const double p = c.p("pitch") - 86.0, d = 0.5 + 1.2 * c.p("decay"); r.punch = 1.5; room(r, 7, 0.45, 0.12, 0.4, c.p("tail"));
                      const Hits t { 0.0, 0.16, 0.29, 0.39, 0.47, 0.53, 0.575, 0.61, 0.638, 0.66, 0.678, 0.693, 0.706, 0.718, 0.729, 0.739, 0.748, 0.756 }, lv { 1.0, 0.75, 0.6, 0.48, 0.4, 0.34, 0.3, 0.26, 0.24, 0.22, 0.2, 0.18, 0.17, 0.16, 0.14, 0.12, 0.1, 0.08 };
                      r.add("coin").hit(tuned(objects::coin(), p - 5, d, -1.5), t).hit_levels(lv).hit_jitter(0.002, 0.2).vary(0.9).ring(c.p("tail")).gain(1.0).place(0, 0.1).fade(0.1, 150);
                      r.add("rim").modal({ {1,0.35,1}, {1.62,0.26,0.7}, {2.37,0.18,0.6}, {3.4,0.1,0.35} }, 99 + p, t).shape(held(t, lv)).vary(0.8, 9).decay_scale(d).strike(0.3).ring(c.p("tail")).gain(0.7).fade(0.1, 150);
                      r.add("table").hit(tuned(objects::door(), 5, 0.5), t).hit_levels(lv).vary(0.6).strike(0.4).gain(0.3);
                      r.add("whirr").particles(ParticleKind::Crackle, Traj(300).to(1.0, 900), 2500, 9000).events(0.4, 2, 1.4, 0.2).through(tuned(objects::coin(), p, 0.5), 0.9).shape(Traj(0.1).to(0.4, 1.0, Interp::Smooth).to(1.0, 0.02, Interp::Exp)).at(0.55 * c.duration).len(0.28 * c.duration).gain(0.12);
                  });

                d("Keys Jingle", OneShot(), "A bunch of keys shaken: many small metallic clinks at once, bright and busy.",
                  {"keys", "jingle", "metal", "rattle"}, {"duration=1.2", "density=0.6", "pitch=90", "brightness=0.7"},
                  [](Rc r, Cc c) {
                      const double p = c.p("pitch") - 90.0, b = 4.0 * (c.p("brightness") - 0.7); Rng g = c.rng(9); r.punch = 0.0; room(r, 5, 0.35, 0.1, 0.4);
                      const int n = 18 + static_cast<int>(66.0 * c.p("density")); const Hits shakes { 0.02, 0.3, 0.6 };
                      for (int key = 0; key < 4; ++key) {
                          Hits t, lv, nt; for (int i = key; i < n; i += 4) { const double at = shakes[static_cast<size_t>(g.index(3))] + 0.2 * std::pow(g.uniform(), 1.8); t.push_back(std::min(at, 0.93)); lv.push_back(std::pow(g.uniform(), 1.3) + 0.05); nt.push_back(p + g.range(-0.4, 0.4)); }
                          BodyShape k = tuned(objects::key(), 0.0, 1.0, b); k.dense = 6.0 + key; r.add("key" + std::to_string(key)).hit(k, t).hit_levels(lv).hit_notes(nt).vary(1.0).ring(0.25).gain(1.0 - 0.12 * key).place(-0.3 + 0.2 * key, 0.0).fade(0.3, 250);
                      }
                      r.add("ring").hit(tuned({ { {1500,-12,40}, {2800,0,120}, {5200,-4,90}, {9000,-10,50} }, 2.5, 0.1 }, p), { 0.02, 0.31, 0.45, 0.63 }).vary(1.0).ring(0.2).gain(0.25);
                      r.add("hand").noise(NoiseColor::Pink).bp(900, 0.7).flutter(35, 9).pulses_at(shakes, 130, 25).gain(0.07);
                  });

                d("Zipper", OneShot(), "A zip pulled quickly: a rising, ratcheting buzz of tiny teeth that speeds up to the end.",
                  {"zipper", "zip", "pull", "cloth"}, {"duration=0.7", "brightness=0.6", "intensity=0.6"},
                  [](Rc r, Cc c) {
                      const double b = c.p("brightness"), i = c.p("intensity"); r.punch = 0.0; room(r, 3, 0.25, 0.12, 0.4);
                      const Traj pull = Traj(0.05).to(0.12, 0.7, Interp::Smooth).to(0.85, 1.0).to(1.0, 0.02, Interp::Exp); const double len = 0.92 * c.duration;
                      r.add("zip").noise(NoiseColor::White).bp(Traj::exp(c.lg(b, 1600, 2900), c.lg(b, 4000, 7200)), 1.3).pulses(Traj(70).to(0.3, 170, Interp::Smooth).to(0.85, 320).to(1.0, 250), 8, 0.95, 0.12).shape(pull).len(len).gain(0.85).place(0, 0.15).fade(2, 8);
                      r.add("teeth").particles(ParticleKind::Crackle, Traj(900).to(1.0, 2300), 3200, c.lg(b, 7000, 11500)).events(0.8, 3, 1.0, 0.0).shape(pull).len(len).gain(0.2 + 0.35 * i).place(0, 0.2); r.layers.back().src.event_q = 6.0;
                      r.add("cloth").noise(NoiseColor::Pink).bp(Traj::exp(500, 900), 0.8).flutter(30, 6).shape(pull).len(len).gain(0.22);
                      r.add("stop").hit(tuned(objects::key(), -6, 0.4), { 0.0 }).vary(0.6).at(len - 0.01).len(0.09).gain(0.4);
                  });

                d("Applause", Sustained(), "A crowd clapping: a dense, rolling roar of overlapping claps with the odd louder one on top.",
                  {"applause", "crowd", "clapping", "audience"}, {"duration=6", "density=0.7", "brightness=0.6", "width=1"},
                  [](Rc r, Cc c) {
                      const double d = c.p("density"), b = c.p("brightness"), w = c.p("width"), k = 0.4 + 0.86 * d; room(r, 22, 1.1, 0.4, 0.45);
                      r.add("crowd").particles(ParticleKind::Crackle, Traj(300 * k).to(0.12, 620 * k).to(0.8, 560 * k).to(1.0, 200 * k), 850, c.lg(b, 2700, 4000)).events(6, 17, 1.2, 0.0).gain(0.8).place(0, w).fade(400, 700); r.layers.back().src.event_q = 1.3;
                      r.add("near").particles(ParticleKind::Crackle, Traj(48 * k), 900, c.lg(b, 2300, 3300)).events(7, 18, 0.8, 0.0).flutter(1.2, 3).gain(0.7).place(0, 0.9 * w).room_send(0.6).fade(400, 700); r.layers.back().src.event_q = 1.6;
                      r.add("cupped").particles(ParticleKind::Crackle, Traj(26 * k), 420, 1100).events(9, 22, 1.0, 0.0).gain(0.4).place(0, 0.8 * w).fade(400, 700); r.layers.back().src.event_q = 1.8;
                      Rng g = c.rng(4); for (int i = 0; i < 4; ++i) { Hits t = regular(c.duration, g.range(0.21, 0.27), 0.012, g, g.range(0.0, 0.2)); const Hits lv = levels(t.size(), 0.5, 1.0, g); r.add("person" + std::to_string(i)).hit({ { {300,-12,20}, {600,-4,18}, {1000,0,15}, {1700,-2,12}, {3000,-7,9}, {7000,-15,5} }, 8, 0.75 }, t).hit_levels(lv).hit_notes({ g.range(-4.0, 5.0) }).vary(1.0).gain(0.3 + 0.12 * d).place(g.range(-0.9, 0.9) * w, 0.0).room_send(0.7).fade(500, 700); }
                      r.add("wash").noise(NoiseColor::Pink).bp(1900, 0.5).flutter(3, 3).gain(0.1).place(0, w).fade(500, 800);
                  });
            }
        }
    }
}
