#pragma once
#include "natural_helpers.hpp"

namespace wauvio {
    namespace sfx {
        namespace presets {
            inline void register_cinematic(Registry& R) {
                Def d{R, Category::Cinematic};

                d("Braam", OneShot(), "The big trailer horn blast: a wall of low brass that swells in, tears at the edges and rings out in a huge hall.",
                  {"braam", "trailer", "brass", "horn", "cinematic"}, {"duration=3", "tail=3", "pitch=34", "intensity=0.8", "brightness=0.5"},
                  [](Rc r, Cc c) {
                      const double p = c.p("pitch"), i = c.p("intensity"), b = c.p("brightness"), t = c.p("tail"); r.punch = 0.4 + 0.8 * i; room(r, 60, 1.6 + 0.55 * t, 0.4, 0.55, t);
                      const Traj env = Traj(0.02).to(0.06, 1.0, Interp::Smooth).to(0.45, 0.8).to(0.8, 0.25, Interp::Exp).to(1.0, 0.002, Interp::Exp); const double open = c.lg(b, 900, 3800);
                      brass(r, "tuba", p, 3, 0.0, c.duration, env, open * 0.8, 2.0 + 2.5 * i, 0.8, 0.8);
                      brass(r, "trombone", p + 12, 3, 0.02, c.duration, env, open * 1.2, 2.0 + 3.0 * i, 0.5, 1.0);
                      brass(r, "horn", p + 7, 2, 0.03, c.duration, env, open * 0.8, 1.6 + 1.5 * i, 0.3, 0.7);
                      r.add("blat").noise(NoiseColor::Pink).bp(open * 0.8, 0.6).trem(midi_to_hz(p), 0.7).flutter(18, 5).shape(env).gain(0.05 + 0.12 * i).place(0, 0.7);
                      slam(r, 0.0, midi_to_hz(p - 12) * 1.1, std::min(1.4, c.duration), 0.55, 0.3, 0.08, b);
                      r.add("sub").additive(p - 12, { 0.0 }, 3, 1.6).wander(0.05, 4).shape(env).gain(0.4).fade(10, 60);
                  });

                d("Horror Stinger", OneShot(), "A sudden shock chord: harsh, screeching strings in a dissonant cluster that cuts off into silence.",
                  {"stinger", "horror", "shock", "scare"}, {"duration=1.4", "tail=1.2", "pitch=82", "intensity=0.8"},
                  [](Rc r, Cc c) {
                      const double p = c.p("pitch"), i = c.p("intensity"), t = c.p("tail"), len = 0.75 * c.duration; r.punch = 1.6; room(r, 30, 1.0 + 0.6 * t, 0.32, 0.45, t);
                      const Traj env = Traj(0.05).to(0.025, 1.0).to(0.3, 0.7).to(0.8, 0.6).to(1.0, 0.004, Interp::Exp); const double ns[] = { 0.0, 1.0, 6.0, 7.0, 13.0 };
                      for (int k = 0; k < 5; ++k) { bowed(r, "s" + std::to_string(k), Traj(p + ns[k] - 1.2).to(0.08, p + ns[k], Interp::Smooth).to(0.85, p + ns[k] + 0.2).to(1.0, p + ns[k] - 0.5), 4, env, 0.0, 0.0, 0.4 + 0.6 * i, 0.34, -0.8 + 0.4 * k, 0.2, static_cast<uint64_t>(k)); r.layers[r.layers.size() - 2].len(len); r.layers.back().len(len); }
                      r.add("snap").hit(tuned(objects::fiddle(), 0, 3), { 0.0, 0.02, 0.035 }).hit_levels({ 1.0, 0.6, 0.4 }).vary(1.0).len(0.3).gain(0.4).place(0, 0.4);
                      slam(r, 0.0, 34, 0.9, 0.45, 0.7, 0.4, 0.6);
                      r.add("cymbal").hit(objects::cymbal()).vary(0.4).strike(1).shape(Traj(1.0).to(1.0, 0.1)).gain(0.12 + 0.12 * i).place(0, 0.7).fade(0.2, 300);
                  });

                d("Heartbeat", Sustained(), "A heart thumping in the chest: a soft, deep double beat repeating at a steady pulse.",
                  {"heartbeat", "pulse", "tension", "horror"}, {"duration=8", "rate=1.2", "intensity=0.6", "pitch=40"},
                  [](Rc r, Cc c) {
                      const double period = std::max(1.0 / c.p("rate"), c.duration / 30.0), p = c.p("pitch") - 40.0, i = c.p("intensity"); const int beats = std::max(1, static_cast<int>(c.duration / period)); r.punch = 0.0; Rng g = c.rng(1);
                      Hits lub, dub, lv, lv2; for (int k = 0; k < beats; ++k) { const double t = period * k + (k ? g.range(-0.012, 0.012) : 0.0), a = g.range(0.88, 1.0); lub.push_back(t / c.duration); dub.push_back(std::min(1.0, (t + std::min(0.3, period * 0.36)) / c.duration)); lv.push_back(a); lv2.push_back(a * (0.5 + 0.3 * i)); }
                      for (int k = 0; k < beats; ++k) {
                          const std::string n = std::to_string(k); const double a = lub[static_cast<size_t>(k)] * c.duration, b = dub[static_cast<size_t>(k)] * c.duration, v = lv[static_cast<size_t>(k)];
                          r.add("lub" + n).osc(Wave::Sine, Traj(46 + p).to(0.3, 41 + p, Interp::Smooth).to(1.0, 32 + p, Interp::Smooth)).shape(Traj(0.02).to(0.16, 1.0, Interp::Smooth).to(0.4, 0.5).to(1.0, 0.001, Interp::Exp)).drive(1.8).at(a).len(0.19).gain(0.9 * v);
                          if (b < c.duration - 0.05) r.add("dub" + n).osc(Wave::Sine, Traj(51 + p).to(0.3, 46 + p, Interp::Smooth).to(1.0, 38 + p, Interp::Smooth)).shape(Traj(0.02).to(0.14, 1.0, Interp::Smooth).to(1.0, 0.001, Interp::Exp)).drive(1.6).at(b).len(0.13).gain(lv2[static_cast<size_t>(k)]);
                      }
                      const BodyShape valve { { {60,-4,45}, {120,0,42}, {240,-3,32}, {480,-11,20}, {900,-22,12} }, 6, 0.8 };
                      r.add("lub_valve").hit(tuned(valve, p), lub).hit_levels(lv).vary(0.5).strike(6).gain(0.4); r.add("dub_valve").hit(tuned(valve, p + 6), dub).hit_levels(lv2).vary(0.5).strike(4).gain(0.35);
                      r.add("blood").noise(NoiseColor::Brown).bp(130, 0.6).pulses_at(lub, 420, 90).flutter(12, 4).gain(0.06 + 0.14 * i);
                  });

                d("Dark Drone", Sustained(), "A low, oppressive drone: layers of detuned saws and a sub, slowly breathing as the filter moves.",
                  {"drone", "dark", "tension", "cinematic"}, {"duration=14", "pitch=31", "brightness=0.4", "width=0.9"},
                  [](Rc r, Cc c) {
                      r.add("saws").osc(Wave::Saw, Traj(c.p("pitch"))).unison(7, 16).lp(Traj(c.lg(c.p("brightness"), 200, 900)), 1.3, 4).filter_lfo(lfo(Mod::Shape::Sine, 0.07, 0.5)).gain(0.8).place(0, c.p("width")).fade(2500, 3000);
                      r.add("fifth").osc(Wave::Saw, Traj(c.p("pitch") + 7)).unison(4, 12).lp(500, 1.0, 4).filter_lfo(lfo(Mod::Shape::Sine, 0.05, 0.4)).gain(0.3).place(0, c.p("width")).fade(2500, 3000);
                      r.add("sub").osc(Wave::Sine, Traj(c.p("pitch") - 12)).gain(0.5).fade(2500, 3000);
                  });

                d("Creepy Whisper", Evolving(), "Barely audible whispering voices: breathy vowel sounds that drift in and out of focus.",
                  {"whisper", "creepy", "voices", "horror"}, {"duration=6", "density=0.5", "width=1", "tail=1"},
                  [](Rc r, Cc c) {
                      const int voices = 2 + static_cast<int>(4.0 * c.p("density")); const double w = c.p("width"), t = c.p("tail"); room(r, 16, 0.7 + 0.7 * t, 0.32, 0.4, t);
                      for (int k = 0; k < voices; ++k) { Rng g = c.rng(20 + static_cast<uint64_t>(k)); const bool near = k == 0; talker(r, "w" + std::to_string(k), c.duration, 50, 1.0, near ? 0.9 : 0.6, g).hp(near ? 350 : 600).bp(2600, 0.3).flutter(11, 5).gain(near ? 0.8 : g.range(0.3, 0.55)).place(near ? -0.35 * w : g.range(-1.0, 1.0) * w, 0.05).room_send(near ? 0.6 : 2.0).fade(500, 1000).variation(static_cast<uint64_t>(k)); }
                      r.add("hiss").particles(ParticleKind::Crackle, Traj(70), 3500, 9000).events(0.5, 3, 2.4, 0.7).flutter(1.4, 12).gain(0.05).place(-0.3 * w, 0.3);
                      r.add("breath").voice(breath_tract(0.3), 50).folds(0.3, 0.0, 1.0, 5000).shape(Traj(0.001).to(0.55, 0.001).to(0.68, 0.6, Interp::Smooth).to(0.72, 1.0, Interp::Smooth).to(0.92, 0.002, Interp::Exp).to(1.0, 0.001)).flutter(20, 4).gain(0.4).place(0.4 * w, 0.1);
                      r.add("room").noise(NoiseColor::Brown).bp(140, 0.6).flutter(0.6, 4).gain(0.04).place(0, w).fade(800, 1200);
                  });

                d("Ticking Tension", Sustained(), "A nervous, steady tick with a low pad building underneath: a countdown feeling.",
                  {"ticking", "tension", "clock", "suspense"}, {"duration=8", "rate=2", "pitch=70", "intensity=0.6"},
                  [](Rc r, Cc c) {
                      const double p = c.p("pitch") - 70.0, i = c.p("intensity"), beat = 1.0 / c.p("rate"); Rng g = c.rng(1); r.punch = 1.8; room(r, 7, 0.7, 0.26, 0.45);
                      const Hits all = regular(c.duration, beat, 0.0, g), late = regular(c.duration, beat, 0.0005, g, 0.014);
                      r.add("tick").modal({ {1,0.03,1}, {1.47,0.025,0.8}, {2.31,0.018,0.7}, {3.6,0.012,0.5} }, 91 + p, all).hit_notes({ 0, -4.5 }).vary(0.3).strike(0.7).gain(0.9).place(0, 0.1).fade(0.3, 20);
                      r.add("lock").modal({ {1,0.013,1}, {1.9,0.009,0.7} }, 97 + p, late).vary(0.8).strike(0.5).hit_jitter(0.0, 0.4).gain(0.4).fade(0.3, 20);
                      r.add("case").modal({ {1,0.09,1}, {1.8,0.06,0.6}, {3.1,0.04,0.35} }, 58 + p, all).hit_notes({ 0, -1.5 }).vary(0.4).strike(1).gain(0.4).fade(0.3, 20);
                      const Traj rise = Traj(0.04).to(1.0, 1.0, Interp::Exp); bowed(r, "basses", Traj(36 + p), 5, rise, 0.0, 0.0, 0.25, 0.12 + 0.4 * i, -0.3, 0.5, 1); bowed(r, "cellos", Traj(48 + p).to(1.0, 49 + p), 4, rise, 11.0, 0.45, 0.35, 0.04 + 0.22 * i, 0.4, 0.4, 2);
                  });

                d("Deep Rumble", Sustained(), "A sub-bass rumble felt more than heard: low-passed brown noise with a slow, uneven wobble.",
                  {"rumble", "sub", "low", "earthquake"}, {"duration=8", "intensity=0.6", "brightness=0.3", "width=0.8"},
                  [](Rc r, Cc c) {
                      const double b = c.p("brightness"), i = c.p("intensity"), w = c.p("width"); room(r, 60, 1.6, 0.16, 0.85);
                      r.add("ground").noise(NoiseColor::Brown).lp(c.lg(b, 62, 150), 0.8, 4).flutter(1.1, 5 + 6 * i).flutter(6, 2 + 5 * i).gain(1.0).place(0, w).fade(800, 1500);
                      r.add("rock").particles(ParticleKind::Crackle, Traj(5.0 + 12.0 * i), 32, c.lg(b, 110, 300)).events(140, 500, 1.5, 0.4).flutter(0.8, 6).drive(1.4).gain(0.35 + 0.45 * i).place(0, w).fade(800, 1500);
                      r.add("sub").noise(NoiseColor::Brown).bp(33, 2.0).flutter(1.6, 7).gain(0.5 * i).fade(800, 1500);
                      r.add("things").particles(ParticleKind::Crackle, Traj(2.0 + 26.0 * i), 500, 2600).events(2, 10, 2.4, 0.7).through(objects::door(), 0.6).flutter(0.9, 14).gain(0.02 + 0.06 * b).place(0.3, 0.8).fade(1200, 1500);
                  });

                d("Metal Scrape", OneShot(), "Metal dragged over metal: a long, shuddering screech with harsh overtones.",
                  {"scrape", "metal", "screech", "horror"}, {"duration=2.5", "pitch=78", "intensity=0.7", "tail=0.5"},
                  [](Rc r, Cc c) {
                      const double p = c.p("pitch") - 78.0, i = c.p("intensity"), t = c.p("tail"); r.punch = 1.5; room(r, 22, 0.9, 0.24, 0.45, t);
                      const Traj env = Traj(0.02).to(0.12, 0.6, Interp::Smooth).to(0.3, 1.0, Interp::Smooth).to(0.42, 0.4).to(0.55, 0.95, Interp::Smooth).to(0.85, 0.5).to(1.0, 0.004, Interp::Exp);
                      BodyShape sheet = tuned(objects::plate(), 9 + p, 0.8, 2.0); sheet.dense = 9; sheet.noise = 0.1;
                      r.add("scrape").particles(ParticleKind::Crackle, Traj(700).to(0.3, 2600).to(0.45, 1200).to(0.6, 3000).to(1.0, 500), 700, 9000).events(0.4, 3, 1.8, 0.25).through(sheet, 1.0).flutter(26, 10).shape(env).ring(t).gain(0.9).place(-0.1, 0.25).fade(5, 200);
                      r.add("judder").particles(ParticleKind::Crackle, Traj(90).to(0.3, 240, Interp::Smooth).to(0.45, 120).to(0.65, 310, Interp::Smooth).to(1.0, 80), 500, 4500).events(1.5, 5, 0.8, 0.02).through(tuned(objects::plate(), 14 + p, 0.5, 1.0), 1.0).drive(1.5 + i).flutter(17, 8).shape(env).ring(t).gain(0.7).place(0.1, 0.1).fade(5, 200);
                      r.add("screech").osc(Wave::Saw, Traj(c.p("pitch") + 5).to(0.3, c.p("pitch") + 10, Interp::Smooth).to(0.45, c.p("pitch") + 6, Interp::Smooth).to(1.0, c.p("pitch") + 3, Interp::Smooth)).wander(1.7, 20).through(sheet, 0.85).flutter(34, 14).shape(env).gain(0.1 + 0.35 * i).place(0, 0.15).fade(10, 80);
                      r.add("catch").hit(tuned(objects::plate(), p), { 0.04, 0.42, 0.88 }).hit_levels({ 0.5, 1.0, 0.7 }).vary(1.0).strike(1).ring(t).gain(0.3).fade(1, 200);
                  });

                d("Distant Explosion", OneShot(), "A far-off blast: a muffled thump, a low rolling rumble and a long, thin echo in the sky.",
                  {"explosion", "distant", "blast", "war"}, {"duration=3.5", "tail=3", "intensity=0.7", "brightness=0.3"},
                  [](Rc r, Cc c) {
                      const double b = c.p("brightness"), i = c.p("intensity"), t = c.p("tail"); r.punch = 1.2; room(r, 160, 2.0 + 0.5 * t, 0.55, 0.8, t);
                      r.add("thump").osc(Wave::Sine, Traj::pitch_hz(82, 30, Interp::Exp)).drive(1.6).shape(env_hit(0.03, 0.001)).len(1.1).gain(0.65).fade(3, 60);
                      r.add("push").hit({ { {32,-2,260}, {60,0,240}, {120,-3,170}, {260,-10,110}, {600,-20,60} }, 5, 0.8 }, { 0.0, 0.02 }).hit_levels({ 1.0, 0.5 }).strike(8).gain(0.8);
                      r.add("roll").noise(NoiseColor::Brown).lp(Traj::exp(c.lg(b, 260, 700), 62), 0.8, 4).flutter(4, 10).shape(Traj(0.02).to(0.05, 1.0, Interp::Smooth).to(0.2, 0.4, Interp::Exp).to(0.32, 0.6, Interp::Smooth).to(1.0, 0.002, Interp::Exp)).gain(0.25 + 0.7 * i).place(0, 0.9).fade(10, 200);
                      r.add("claps").particles(ParticleKind::Crackle, Traj(14).to(0.3, 9).to(1.0, 2), 45, c.lg(b, 220, 520)).events(110, 420, 1.4, 0.4).shape(Traj(0.3).to(0.06, 1.0).to(0.5, 0.35).to(1.0, 0.01, Interp::Exp)).at(0.05).len(c.duration).gain(0.45 * i + 0.1).place(0, 0.9).fade(20, 200);
                      r.add("crack").noise(NoiseColor::Pink).bp(c.lg(b, 420, 1100), 0.6).shape(env_hit(0.05, 0.001)).len(0.22).gain(0.12 + 0.12 * b).room_send(2.0);
                  });

                d("Choir Swell", Evolving(), "A wordless choir building from nothing: layered, breathy 'ah' voices rising to a big, ringing chord.",
                  {"choir", "swell", "voices", "epic"}, {"duration=5", "tail=2", "pitch=57", "chord=0", "width=1"},
                  [](Rc r, Cc c) {
                      const double p = c.p("pitch"), t = c.p("tail"), w = c.p("width"); Rng g = c.rng(1); const auto notes = c.chord_notes(); room(r, 45, 1.8 + 0.5 * t, 0.5, 0.45, t);
                      const Traj env = Traj(0.004).to(0.45, 0.2, Interp::Smooth).to(0.8, 1.0, Interp::Smooth).to(0.93, 0.8).to(1.0, 0.004, Interp::Exp); const int per = notes.size() > 3 ? 3 : 4;
                      for (size_t k = 0; k < notes.size() && k < 5; ++k) { singers(r, "alto" + std::to_string(k), p + notes[k], per, 4, 0, env, 0.5, w, g); singers(r, "soprano" + std::to_string(k), p + notes[k] + 12, 2, 4, 0, env, 0.24, w, g); }
                      singers(r, "bass", p - 12, 3, 4, 0, env, 0.4, 0.5 * w, g);
                      r.add("air").noise(NoiseColor::Pink).bp(2700, 0.6).flutter(4, 3).shape(env).gain(0.03).place(0, w);
                  });

                d("Brass Blast", OneShot(), "A single huge, low brass note with a slow, rising swell and a violent edge, in the style of epic trailers.",
                  {"brass", "horn", "blast", "trailer"}, {"duration=2.2", "tail=2", "pitch=38", "intensity=0.8"},
                  [](Rc r, Cc c) {
                      const double p = c.p("pitch"), i = c.p("intensity"), t = c.p("tail"); r.punch = 0.6 * i; room(r, 45, 1.3 + 0.5 * t, 0.34, 0.5, t);
                      const Traj env = Traj(0.02).to(0.08, 0.35, Interp::Smooth).to(0.32, 1.0, Interp::Smooth).to(0.8, 0.9).to(0.94, 0.12, Interp::Exp).to(1.0, 0.002, Interp::Exp);
                      brass(r, "trombone", p, 4, 0.0, c.duration, env, 900 + 2600 * i, 2.0 + 3.0 * i, 0.9, 0.8); brass(r, "tuba", p - 12, 2, 0.01, c.duration, env, 900, 2.0, 0.5, 0.3);
                      for (auto& l : r.layers) for (auto& pr : l.chain) if (auto* f = std::get_if<FilterP>(&pr)) f->cutoff = Traj(250).to(0.1, 500, Interp::Exp).to(0.35, 900 + 2600 * i, Interp::Exp).to(0.8, 700 + 2000 * i).to(1.0, 300, Interp::Exp);
                      r.add("blat").noise(NoiseColor::Pink).bp(1700, 0.6).trem(midi_to_hz(p), 0.7).flutter(18, 5).shape(env).gain(0.02 + 0.09 * i).place(0, 0.5);
                  });

                d("Creepy Music Box", Evolving(), "A music box playing a slow, detuned minor tune that winds down and slows to a stop.",
                  {"music box", "creepy", "lullaby", "horror"}, {"duration=8", "pitch=79", "tail=2", "steps=8"},
                  [](Rc r, Cc c) {
                      const double ns[] = { 0, 3, 7, 3, 0, -2, 0, 3 }; const int n = std::min(8, static_cast<int>(c.p("steps"))); double t = 0.0, gap = 0.45; Rng g = c.rng(1); r.punch = 1.2; room(r, 9, 1.3, 0.28, 0.4, c.p("tail"));
                      Hits times; double last = 0.45; for (int k = 0; k < n; ++k) {
                          const double m = c.p("pitch") + ns[k] - 0.3 * k + g.range(-0.08, 0.08), len = std::max(1.6, c.duration - t);
                          r.add("tooth" + std::to_string(k)).modal(modes_comb_tooth(), m, { 0.0 }).decay_scale(1.3).vary(0.4, 3).strike(0.4).at(t).len(len).gain(g.range(0.6, 0.85)).place(0.15 + 0.02 * ns[k], 0.05).fade(0.2, 500);
                          r.add("pin" + std::to_string(k)).hit(tuned(objects::key(), -8, 0.25)).vary(1.0).at(t).len(0.08).gain(0.07).place(0.1, 0.0);
                          times.push_back(t); last = gap; t += gap; gap *= 1.16;
                      }
                      Hits wheel; double at = 0.0, dt = 0.075; while (at < std::min(t + last, c.duration) && wheel.size() < 200) { wheel.push_back(at / c.duration); at += dt; dt *= 1.021; }
                      r.add("clockwork").hit(tuned(objects::plastic(), 10, 0.4), wheel).hit_jitter(0.0, 0.6).vary(1.0).gain(0.035).place(-0.1, 0.0);
                      r.add("box").hit(tuned(objects::door(), 9), times.empty() ? Hits{ 0.0 } : [&] { Hits u; for (double x : times) u.push_back(clampd(x / c.duration, 0.0, 1.0)); return u; }()).vary(0.5).strike(0.8).gain(0.1);
                  });

                d("Ghost Wail", Evolving(), "A thin, mournful voice-like wail that glides up and falls away with a wide, cold echo.",
                  {"ghost", "wail", "eerie", "voice"}, {"duration=4", "pitch=66", "tail=2.5", "width=0.9"},
                  [](Rc r, Cc c) {
                      const double p = c.p("pitch") - 66.0, t = c.p("tail"), w = c.p("width"); room(r, 26, 1.6 + 0.5 * t, 0.46, 0.4, t);
                      const std::vector<Formant> open { {380,90,1}, {820,110,0.6}, {2350,250,0.18}, {3200,350,0.1} }, shut { {300,80,1}, {700,120,0.25}, {2200,250,0.06} };
                      r.add("wail").voice(open, Traj(64 + p).to(0.3, 71 + p, Interp::Smooth).to(0.5, 69.5 + p, Interp::Smooth).to(0.7, 73 + p, Interp::Smooth).to(1.0, 60 + p, Interp::Smooth)).mouth(shut, Traj(0.0).to(0.35, 0.8, Interp::Smooth).to(0.75, 1.0).to(1.0, 0.0)).folds(0.05, 0.0, 0.4, 2800).wander(0.9, 5.2).flutter(6, 5).shape(Traj(0.01).to(0.3, 0.8, Interp::Smooth).to(0.65, 1.0).to(1.0, 0.002, Interp::Exp)).gain(0.8).place(0, 0.15 * w).fade(60, 200);
                      r.add("second").voice({ {350,90,1}, {760,110,0.5}, {2200,250,0.15} }, Traj(59 + p).to(0.4, 65 + p, Interp::Smooth).to(0.8, 66.5 + p, Interp::Smooth).to(1.0, 55 + p, Interp::Smooth)).mouth(shut, Traj(0.0).to(0.4, 0.8, Interp::Smooth).to(1.0, 0.0)).folds(0.05, 0.0, 0.45, 2500).wander(1.1, 4.3).shape(env_bell(0.5, 0.22)).at(0.14 * c.duration).gain(0.3).place(-0.6 * w, 0.2).fade(60, 200);
                      r.add("whisper").voice(breath_tract(0.0), 50).mouth(breath_tract(1.0), Traj(0.0).to(0.2, 1.0, Interp::Smooth).to(0.35, 0.2, Interp::Smooth).to(0.55, 1.0, Interp::Smooth).to(0.7, 0.1, Interp::Smooth).to(0.9, 0.9, Interp::Smooth).to(1.0, 0.0)).folds(0.0, 0.0, 1.0, 6000).flutter(9, 12).shape(Traj(0.01).to(0.4, 1.0, Interp::Smooth).to(1.0, 0.003, Interp::Exp)).gain(0.16).place(0.5 * w, 0.4);
                      r.add("draught").noise(NoiseColor::Pink).bp(Traj(300).to(0.5, 650, Interp::Smooth).to(1.0, 280), 5).flutter(3, 7).gain(0.1).place(0, w).fade(400, 700);
                  });

                d("Sub Hit", OneShot(), "A pure, heavy low hit: a sub-bass thump with a very short click and no tail, for punctuating a cut.",
                  {"sub", "hit", "boom", "punch"}, {"duration=1.2", "pitch=36", "intensity=0.7"},
                  [](Rc r, Cc c) {
                      r.add("sub").osc(Wave::Sine, Traj::linear(c.p("pitch") + 10, c.p("pitch") - 4)).drive(1.0 + 2.0 * c.p("intensity")).shape(Traj(1.0).to(0.2, 0.9).to(1.0, 0.001, Interp::Exp)).gain(1.0).fade(0.4, 30);
                      r.add("click").noise(NoiseColor::White).bp(900, 1.0).shape(env_hit(0.001, 0.001)).len(0.03).gain(0.35).fade(0.05, 4);
                  });

                d("String Screech", OneShot(), "A violent high string stab: a harsh, slightly out-of-tune swoop with a rasping bow noise.",
                  {"strings", "screech", "stab", "horror"}, {"duration=1.2", "pitch=88", "intensity=0.7"},
                  [](Rc r, Cc c) {
                      const double p = c.p("pitch"), i = c.p("intensity"); r.punch = 1.6; room(r, 24, 1.1, 0.24, 0.45);
                      const Traj env = Traj(0.05).to(0.02, 1.0).to(0.25, 0.65).to(0.7, 0.75).to(0.92, 0.3).to(1.0, 0.003, Interp::Exp), up = Traj(p - 6).to(0.12, p - 1, Interp::Smooth).to(0.7, p, Interp::Smooth).to(1.0, p + 0.6);
                      bowed(r, "violins", up, 6, env, 0.0, 0.0, 0.5 + 0.5 * i, 0.8, -0.3, 0.4, 1); bowed(r, "seconds", up.shifted(-0.8), 5, env, 0.0, 0.0, 0.5 + 0.5 * i, 0.6, 0.35, 0.4, 2);
                      r.add("choke").particles(ParticleKind::Crackle, Traj(1200).to(0.2, 500).to(1.0, 700), 1500, 7000).events(0.5, 3, 1.4, 0.2).through(objects::fiddle(), 0.6).flutter(30, 9).shape(env).gain(0.1 + 0.25 * i).place(0, 0.4);
                  });

                d("Tension Strings", Evolving(), "A cluster of high strings rising slowly with a trembling bow: unease building without a release.",
                  {"strings", "tension", "tremolo", "suspense"}, {"duration=8", "pitch=76", "range=7", "intensity=0.6"},
                  [](Rc r, Cc c) {
                      const double p = c.p("pitch"), i = c.p("intensity"), rg = c.p("range"); room(r, 35, 1.8, 0.36, 0.45); const Traj env = Traj(0.02).to(0.15, 0.12, Interp::Smooth).to(0.92, 1.0, Interp::Exp).to(1.0, 0.7);
                      for (int k = 0; k < 3; ++k) bowed(r, "s" + std::to_string(k), Traj(p + k).to(0.2, p + k).to(1.0, p + k + rg, Interp::Smooth), 5, env, 10.5 + 1.1 * k, 0.3 + 0.35 * i, 0.15 + 0.4 * i, 0.4, -0.6 + 0.6 * k, 0.35, static_cast<uint64_t>(k));
                      bowed(r, "low", Traj(p - 24), 4, env, 0.0, 0.0, 0.2, 0.14, 0.3, 0.4, 7);
                      for (auto& l : r.layers) l.fade(900, 350);
                  });

                d("Impact Whoosh Hit", OneShot(), "A short cinematic accent: a sweeping whoosh that lands on a tight, deep impact.",
                  {"whoosh", "hit", "accent", "transition"}, {"duration=1.2", "tail=1.2", "intensity=0.7", "brightness=0.6"},
                  [](Rc r, Cc c) {
                      const double b = c.p("brightness"), i = c.p("intensity"), t = c.p("tail"), at = c.duration * 0.45; r.punch = 1.6; room(r, 40, 0.8 + 0.4 * t, 0.26, 0.6, t);
                      swish(r, "whoosh", 0.0, at + 0.02, 180, c.lg(b, 1300, 3600), 0.94, 0.7).gain(0.6).place(0, 0.8).fade(5, 12);
                      r.add("rush").noise(NoiseColor::Brown).lp(Traj::exp(120, 700)).flutter(14, 6).shape(Traj(0.02).to(0.95, 1.0, Interp::Exp).to(1.0, 0.1)).len(at + 0.01).gain(0.4).place(0, 0.7);
                      slam(r, at, 34, c.duration - at + 0.3, 0.2 + 0.8 * i, 0.3 + 0.7 * i, 0.55, b); aftermath(r, at, c.duration - at + 0.4 * t, b, 0.6);
                  });
            }
        }
    }
}
