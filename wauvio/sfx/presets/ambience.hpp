#pragma once
#include "natural_helpers.hpp"

namespace wauvio {
    namespace sfx {
        namespace presets {
            inline void register_ambience(Registry& R) {
                Def d{R, Category::Ambience};

                d("Room Tone", Sustained(), "The sound of a quiet room: a faint wash of air and a barely-there low hum.",
                  {"room", "tone", "quiet", "background"}, {"duration=12", "brightness=0.4", "width=0.5"},
                  [](Rc r, Cc c) {
                      const double b = c.p("brightness"), w = c.p("width");
                      r.add("air").noise(NoiseColor::Pink).lp(c.lg(b, 420, 1700)).hp(45).flutter(0.35, 1.5).gain(0.7).place(0, w).fade(1000, 1000);
                      r.add("walls").noise(NoiseColor::Brown).bp(95, 0.8).flutter(0.5, 3).gain(0.35).place(0, w).fade(1000, 1000);
                      r.add("modes").noise(NoiseColor::Pink).bp(172, 7).flutter(0.4, 3).gain(0.09).place(-0.2, w).fade(1000, 1000);
                      r.add("vent").noise(NoiseColor::Pink).bp(c.lg(b, 900, 2200), 0.4).flutter(0.6, 2).gain(0.08).place(0.4, w).fade(1000, 1000);
                      r.add("mains").additive(Traj(hz_to_midi(50.0)), { 0.0 }, 6, 0.9).wander(0.01, 0.5).gain(0.035).fade(1000, 1000);
                      r.add("settle").particles(ParticleKind::Crackle, Traj(0.35), 250, 1600).events(5, 22, 1.4, 0.3).through(objects::door(), 0.6).gain(0.04).place(0.3, 0.8);
                  });

                d("Office Hum", Sustained(), "Fluorescent lights and ventilation: a mains hum with its harmonics, over a steady air-conditioning wash.",
                  {"office", "hum", "mains", "interior"}, {"duration=12", "brightness=0.5", "intensity=0.4"},
                  [](Rc r, Cc c) {
                      const double b = c.p("brightness"), i = c.p("intensity"); Rng g = c.rng(1); room(r, 14, 0.5, 0.14, 0.5);
                      r.add("vent").noise(NoiseColor::Pink).bp(c.lg(b, 380, 800), 0.4).flutter(0.7, 2).gain(0.6).place(0, 0.8).fade(1000, 1000);
                      r.add("duct").noise(NoiseColor::Brown).bp(130, 0.6).flutter(1.2, 3).gain(0.4).place(0, 0.5).fade(1000, 1000);
                      r.add("tubes").additive(Traj(hz_to_midi(100.0)), { 0.0, 0.03 }, 20, 0.75).wander(0.015, 0.7).bp(c.lg(b, 700, 2600), 0.4).flutter(3, 1.5).gain(0.05 + 0.13 * i).place(0.1, 0.2).fade(1000, 1000);
                      r.add("ballast").particles(ParticleKind::Crackle, Traj(100), 2200, 7000).events(0.4, 1.4, 0.8, 0.0).pulses(100, 4, 0.7).gain(0.01 + 0.03 * i).place(0.3, 0.0).fade(1000, 1000);
                      r.add("computers").noise(NoiseColor::Pink).bp(1150, 1.2).trem(23, 0.12).gain(0.07).place(-0.4, 0.3).fade(1000, 1000);
                      Hits t; double at = c.duration * 0.12; while (at < c.duration * 0.9 && t.size() < 160) { const int n = 5 + g.index(12); for (int k = 0; k < n && at < c.duration * 0.92; ++k) { t.push_back(at / c.duration); at += g.range(0.07, 0.24); } at += g.range(1.2, 3.5); }
                      if (!t.empty()) r.add("typing").hit(tuned(objects::plastic(), 6), t).hit_notes({ 0, 3, -2, 5, 1, -4 }).hit_jitter(0.0, 0.6).vary(1.0).lp(3200).gain(0.05).place(-0.6, 0.1).room_send(2.5);
                  });

                d("Cafe Chatter", Sustained(), "A busy cafe: a crowd of overlapping, whispered voices, with the odd clink of crockery.",
                  {"cafe", "crowd", "murmur", "voices"}, {"duration=14", "density=0.6", "brightness=0.5", "width=1"},
                  [](Rc r, Cc c) {
                      const double b = c.p("brightness"), d = c.p("density"), w = c.p("width"); Rng g = c.rng(10); room(r, 13, 0.7, 0.38, 0.5); const int voices = 5 + static_cast<int>(11.0 * d);
                      for (int i = 0; i < voices; ++i) { const bool near = i < 2; talker(r, "voice" + std::to_string(i), c.duration, i % 2 ? g.range(44.0, 49.0) : g.range(54.0, 59.0), 0.1, near ? 1.6 : 0.9, g).lp(near ? c.lg(b, 1900, 3800) : c.lg(b, 1100, 2200)).hp(170).gain(near ? 0.34 : g.range(0.16, 0.3)).place(g.range(-1.0, 1.0) * w, 0.1).room_send(near ? 1.0 : 2.0).fade(800, 1000).variation(static_cast<uint64_t>(i)); }
                      r.add("murmur").noise(NoiseColor::Pink).bp(c.lg(b, 420, 700), 0.8).flutter(3.5, 5).flutter(0.7, 3).gain(0.16).place(0, w).fade(800, 1000);
                      r.add("high").noise(NoiseColor::Pink).bp(1500, 0.8).flutter(5, 6).gain(0.05).place(0, w).fade(800, 1000);
                      const int clinks = std::max(3, static_cast<int>(c.duration * (0.35 + 0.8 * d)));
                      r.add("cups").hit({ { {900,-14,30}, {1900,-3,70}, {3300,0,85}, {5400,-4,55}, {9000,-12,28} }, 4, 0.12 }, c.scattered(clinks, 3, 0.03, 0.95)).hit_notes({ 0, 3, -2, 5, 1.4, -4 }).hit_jitter(0.0, 0.8).vary(1.0).gain(0.1).place(0.4, 0.5).room_send(2.0);
                      r.add("spoons").hit(tuned(objects::key(), -4, 0.7), c.scattered(clinks, 4, 0.03, 0.95)).hit_notes({ 0, 2, -3, 4 }).hit_jitter(0.0, 0.9).vary(1.0).gain(0.05).place(-0.5, 0.5).room_send(2.0);
                      r.add("chair").hit(objects::floor(), c.scattered(std::max(2, static_cast<int>(c.duration / 4.0)), 6, 0.05, 0.92)).hit_jitter(0.0, 0.7).vary(1.0).strike(2).gain(0.07).place(0.1, 0.5);
                      r.add("machine").noise(NoiseColor::White).bp(3800, 0.6).flutter(12, 5).shape(Traj(0.001).to(0.55, 0.001).to(0.6, 1.0, Interp::Smooth).to(0.78, 0.7).to(0.82, 0.001, Interp::Smooth)).gain(0.045).place(0.8, 0.1).room_send(2.0);
                  });

                d("City Traffic", Sustained(), "Distant city traffic: a low, rolling wash of engines with the occasional pass-by rising and falling.",
                  {"city", "traffic", "street", "urban"}, {"duration=14", "density=0.5", "brightness=0.4", "width=1"},
                  [](Rc r, Cc c) {
                      const double b = c.p("brightness"), d = c.p("density"), w = c.p("width"); Rng g = c.rng(7); room(r, 60, 1.0, 0.2, 0.7);
                      r.add("rumble").noise(NoiseColor::Brown).bp(105, 0.45).flutter(0.5, 5).gain(0.9).place(0, 0.9 * w).fade(1000, 1200);
                      r.add("roads").noise(NoiseColor::Pink).bp(c.lg(b, 320, 640), 0.6).flutter(0.35, 7).gain(0.3).place(0, w).fade(1000, 1200);
                      r.add("far").noise(NoiseColor::Pink).bp(c.lg(b, 750, 1500), 0.6).flutter(0.25, 9).gain(0.09).place(0, w).fade(1000, 1200);
                      const int n = 2 + static_cast<int>(5.0 * d);
                      for (int i = 0; i < n; ++i) {
                          const std::string k = std::to_string(i); const double len = std::min(c.duration, g.range(3.5, 5.5)), at = std::max(0.0, (c.duration - len) * (i + g.range(0.1, 0.9)) / n), lv = g.range(0.5, 1.0), side = g.chance(0.5) ? 0.55 * w : -0.55 * w; const Traj env = env_bell(g.range(0.42, 0.55), g.range(0.13, 0.19));
                          r.add("tyres" + k).noise(NoiseColor::Pink).bp(Traj(520).to(0.5, c.lg(b, 750, 1500), Interp::Smooth).to(1.0, 420, Interp::Smooth), 0.5).flutter(8, 3).shape(env).at(at).len(len).gain(0.42 * lv).place(side, 0.4).fade(100, 200);
                          r.add("engine" + k).motor(Traj(g.range(58.0, 80.0)).to(0.45, g.range(60.0, 76.0)).to(1.0, g.range(48.0, 62.0)), 4, 0.25, 0.2).wander(0.5, 1.1).lp(480).shape(env).at(at).len(len).gain(0.3 * lv).place(side, 0.1).fade(100, 200);
                      }
                      r.add("horn").additive(68.2, { 0.0, 3.9 }, 14, 0.6).wander(0.05, 9).lp(1300).shape(Traj(0.02).to(0.08, 1.0, Interp::Smooth).to(0.85, 0.9).to(1.0, 0.002, Interp::Exp)).at(c.duration * 0.62).len(0.45).gain(0.035).place(0.7 * w, 0.0).room_send(4.0);
                  });

                d("Space Station", Sustained(), "The interior of a spacecraft: a deep machine drone, slow breathing air and distant electrical ticks.",
                  {"space", "station", "drone", "scifi", "interior"}, {"duration=14", "pitch=33", "brightness=0.4", "width=0.9"},
                  [](Rc r, Cc c) {
                      const double p = c.p("pitch"), b = c.p("brightness"), w = c.p("width"); room(r, 18, 1.4, 0.26, 0.5);
                      r.add("reactor").motor(midi_to_hz(p), 7, 0.1, 0.1).wander(0.08, 0.4).comb(midi_to_hz(p + 24), 0.6, 0.3).lp(c.lg(b, 260, 900)).flutter(0.4, 3).gain(0.6).place(0, 0.5 * w).fade(1500, 1500);
                      r.add("hull").noise(NoiseColor::Brown).bp(80, 0.8).flutter(0.7, 4).gain(0.5).place(0, w).fade(1500, 1500);
                      r.add("vents").noise(NoiseColor::Pink).bp(c.lg(b, 380, 850), 0.5).flutter(0.2, 6).gain(0.35).place(0, w).fade(1500, 1500);
                      r.add("duct").noise(NoiseColor::Pink).bp(midi_to_hz(p + 31), 8).flutter(0.5, 5).gain(0.12).place(0.4, 0.4).fade(1500, 1500);
                      r.add("relays").hit(tuned(objects::latch(), 9, 0.7), c.scattered(std::max(3, static_cast<int>(c.duration * 0.6)), 2, 0.05, 0.92)).hit_notes({ 0, 4, -3 }).hit_jitter(0.0, 0.8).vary(1.0).gain(0.1).place(0.6, 0.2).room_send(2.5);
                      r.add("metal").hit(tuned(objects::plate(), -4, 1.6), c.scattered(std::max(2, static_cast<int>(c.duration / 5.0)), 5, 0.1, 0.85)).hit_jitter(0.0, 0.6).vary(0.9).strike(6).gain(0.1).place(-0.5, 0.4).room_send(3.0).fade(1, 800);
                      r.add("whine").osc(Wave::Sine, p + 55).wander(0.05, 0.7).flutter(1.1, 4).gain(0.012).place(-0.3, 0.0).fade(1500, 1500);
                  });

                d("Cave Drips", Sustained(), "Water dripping in a large cave: single drops, each ringing out in a long, dark echo.",
                  {"cave", "drip", "water", "echo"}, {"duration=12", "density=0.4", "pitch=84", "width=0.9", "tail=2"},
                  [](Rc r, Cc c) {
                      const double p = c.p("pitch") - 84.0, w = c.p("width"), t = c.p("tail"); Rng g = c.rng(4); const int n = 3 + static_cast<int>(10.0 * c.p("density")); room(r, 60, 2.2 + 0.6 * t, 0.55, 0.45, t);
                      double spots[4]; for (double& s : spots) s = g.range(-9.0, 9.0);
                      for (int i = 0; i < n; ++i) { const int k = g.index(4); const double at = clampd(c.duration * (i + g.range(0.05, 0.95)) / n, 0.0, std::max(0.0, c.duration - 0.4)); drop(r, std::to_string(i), at, 79 + p + spots[k] + g.range(-1.0, 1.0), g.range(0.35, 1.0), (k - 1.5) * 0.5 * w, k % 2 ? 2.0 : 1.0); if (g.chance(0.35)) drop(r, std::to_string(i) + "b", at + g.range(0.09, 0.2), 86 + p + spots[k], 0.2, (k - 1.5) * 0.5 * w, 1.5); }
                      r.add("air").noise(NoiseColor::Brown).bp(110, 0.6).flutter(0.4, 5).gain(0.1).place(0, w).fade(1000, 1200);
                      r.add("trickle").particles(ParticleKind::Bubble, Traj(10), 900, 3200).events(6, 22, 2.2, 0.5).flutter(0.6, 7).gain(0.06).place(-0.6 * w, 0.3).room_send(3.0).fade(1000, 1200);
                  });

                d("Underwater", Sustained(), "Submerged: a muffled, pressurised hush with soft bubbles drifting upward.",
                  {"underwater", "submerged", "bubbles", "muffled"}, {"duration=12", "density=0.4", "brightness=0.3", "width=0.9"},
                  [](Rc r, Cc c) {
                      const double b = c.p("brightness"), d = c.p("density"), w = c.p("width"); room(r, 25, 1.0, 0.24, 0.8);
                      r.add("pressure").noise(NoiseColor::Brown).lp(c.lg(b, 150, 420), 0.9, 4).flutter(0.35, 6).gain(0.9).place(0, w).fade(1000, 1200);
                      r.add("current").noise(NoiseColor::Pink).bp(c.lg(b, 260, 520), 1.6).filter_lfo(lfo(Mod::Shape::Smooth, 0.3, 0.8)).flutter(0.6, 9).gain(0.3).place(0, w).fade(1000, 1200);
                      r.add("stream").particles(ParticleKind::Bubble, Traj(2.0 + 34.0 * d), 300, c.lg(b, 950, 2200)).events(18, 70, 1.8, 0.75).flutter(0.7, 9).lp(c.lg(b, 1200, 3200)).gain(0.45).place(0, 0.8 * w).fade(1000, 1200);
                      r.add("big").particles(ParticleKind::Bubble, Traj(0.3 + 2.6 * d), 110, 420).events(60, 170, 1.3, 0.5).gain(0.5).place(0, 0.6 * w).fade(1000, 1200);
                      r.add("fizz").particles(ParticleKind::Bubble, Traj(20.0 + 90.0 * d), 1200, 3000).events(5, 16, 2.4, 0.3).lp(c.lg(b, 1200, 3200)).flutter(0.8, 9).gain(0.08).place(0, w).fade(1000, 1200);
                  });

                d("Refrigerator Hum", Sustained(), "A kitchen appliance: a steady low hum with a slight flutter and a faint rattle in its housing.",
                  {"hum", "appliance", "kitchen", "household"}, {"duration=12", "intensity=0.4", "brightness=0.4"},
                  [](Rc r, Cc c) {
                      const double b = c.p("brightness"), i = c.p("intensity"); room(r, 5, 0.35, 0.12, 0.5);
                      r.add("compressor").motor(58.8, 2, 0.12, 0.08).wander(0.03, 0.7).comb(176, 0.6, 0.35).lp(c.lg(b, 350, 1000)).flutter(1.6, 1.5).gain(0.6).fade(800, 900);
                      r.add("mains").additive(Traj(hz_to_midi(60.0)), { 0.0, 0.05 }, 12, 1.1).wander(0.015, 0.5).lp(c.lg(b, 450, 1600)).gain(0.35).fade(800, 900);
                      r.add("fan").noise(NoiseColor::Pink).bp(c.lg(b, 420, 900), 0.5).trem(17, 0.08).flutter(2, 2).gain(0.12).place(0, 0.5).fade(800, 900);
                      r.add("shelf").particles(ParticleKind::Crackle, Traj(118), 1500, 5500).events(1, 4, 1.4, 0.2).through(objects::shard(), 0.7).flutter(0.6, 12).gain(0.01 + 0.07 * i).place(0.2, 0.0).fade(800, 900);
                      r.add("panel").noise(NoiseColor::Brown).bp(240, 3).trem(29.4, 0.6).flutter(1.1, 6).gain(0.05 + 0.2 * i).fade(800, 900);
                      r.add("coolant").particles(ParticleKind::Bubble, Traj(5), 350, 1300).events(9, 34, 2.4, 0.7).flutter(0.4, 12).gain(0.05).place(-0.2, 0.1).fade(800, 900);
                  });

                d("Vinyl Crackle", Sustained(), "A record's surface noise: random clicks and pops over a faint, steady hiss, ready to lay under music.",
                  {"vinyl", "crackle", "lofi", "noise"}, {"duration=12", "density=0.5", "brightness=0.6", "intensity=0.5"},
                  [](Rc r, Cc c) {
                      const double b = c.p("brightness"), d = c.p("density"), i = c.p("intensity"); Rng g = c.rng(1); const double turn = 60.0 / 33.333;
                      r.add("dust").particles(ParticleKind::Crackle, Traj(8.0 + 70.0 * d), 1400, c.lg(b, 5000, 12000)).events(0.15, 0.7, 2.6, 0.25).gain(0.4 + 0.4 * i).place(0, 0.35).fade(300, 500); r.layers.back().src.event_q = 0.5;
                      r.add("ticks").particles(ParticleKind::Crackle, Traj(1.5 + 8.0 * d), 900, c.lg(b, 3500, 8000)).events(0.3, 1.4, 1.8, 0.2).drive(1.6).gain(0.5 + 0.4 * i).place(0, 0.5).fade(300, 500);
                      Hits pops; for (double s : { g.range(0.1, 0.6), g.range(0.7, 1.6) }) for (double t = s; t < c.duration - 0.05 && pops.size() < 200; t += turn) if (g.chance(0.35 + 0.6 * d)) pops.push_back(t / c.duration);
                      if (!pops.empty()) r.add("scratch").hit({ { {120,-6,9}, {350,0,7}, {900,-1,4}, {2400,-3,2.5}, {7000,-9,1.5} }, 8, 0.8 }, pops).hit_jitter(0.0, 0.7).vary(1.0).gain(0.5).place(0.05, 0.1);
                      r.add("groove").noise(NoiseColor::Pink).hp(500).lp(c.lg(b, 5000, 11000)).trem(1.0 / turn, 0.12).gain(0.035 + 0.045 * i).place(0, 0.8).fade(300, 500);
                      r.add("rumble").noise(NoiseColor::Brown).bp(38, 0.7).trem(1.0 / turn, 0.35).gain(0.04).place(0, 0.4).fade(300, 500);
                  });

                d("Tape Hiss", Sustained(), "The noise floor of an analogue tape: a smooth high hiss with a slow, uneven wobble.",
                  {"tape", "hiss", "noise", "analog"}, {"duration=12", "brightness=0.6", "depth=0.3"},
                  [](Rc r, Cc c) {
                      r.add("hiss").noise(NoiseColor::White).hp(1800).lp(Traj(c.lg(c.p("brightness"), 5000, 13000))).trem(Traj(0.35), Traj(0.15 * c.p("depth"))).gain(0.6).place(0, 0.5).fade(300, 500);
                      r.add("floor").noise(NoiseColor::Pink).lp(600).gain(0.05).fade(300, 500);
                  });

                d("Haunted House", Evolving(), "An empty, creaking old house: a deep drone, settling groans and a distant, formless whisper.",
                  {"haunted", "creepy", "horror", "ambience"}, {"duration=14", "intensity=0.6", "brightness=0.4", "width=1"},
                  [](Rc r, Cc c) {
                      const double b = c.p("brightness"), i = c.p("intensity"), w = c.p("width"); Rng g = c.rng(1); room(r, 24, 2.0, 0.42, 0.55);
                      r.add("draught").noise(NoiseColor::Pink).bp(Traj(260).to(0.3, 420, Interp::Smooth).to(0.55, 290, Interp::Smooth).to(0.8, 520, Interp::Smooth).to(1.0, 300, Interp::Smooth), 6.0, 4).filter_lfo(lfo(Mod::Shape::Smooth, 0.6, 0.3)).flutter(0.5, 9).gain(0.35).place(-0.3, w).fade(2000, 2000);
                      r.add("low").noise(NoiseColor::Brown).bp(c.lg(b, 60, 130), 1.2).flutter(0.4, 6).gain(0.7).place(0, w).fade(2000, 2000);
                      r.add("moan").noise(NoiseColor::Pink).bp(Traj(700).to(0.4, 980, Interp::Smooth).to(0.7, 640, Interp::Smooth).to(1.0, 860, Interp::Smooth), 18, 4).flutter(0.6, 14).gain(0.08 + 0.2 * i).place(0.5, 0.3).fade(2000, 2000);
                      const double at[] = { 0.12, 0.38, 0.66 }; for (int k = 0; k < 3; ++k) creak(r, "creak" + std::to_string(k), Traj(12).to(0.35, g.range(38.0, 70.0), Interp::Smooth).to(0.6, 26, Interp::Smooth).to(1.0, 10), g.range(-6.0, 1.0)).shape(Traj(0.03).to(0.3, 1.0, Interp::Smooth).to(0.7, 0.6).to(1.0, 0.01, Interp::Exp)).at(c.duration * at[k]).len(std::min(1.8, 0.2 * c.duration)).gain(0.15 + 0.35 * i).place(g.range(-0.8, 0.8) * w, 0.1).room_send(1.6);
                      r.add("steps").hit(tuned(objects::floor(), -3), { 0.5, 0.548, 0.6, 0.655 }).hit_levels({ 0.6, 0.8, 1.0, 0.7 }).hit_jitter(0.004, 0.2).vary(0.8).strike(4).lp(700).gain(0.12 + 0.2 * i).place(0.4 * w, 0.0).room_send(3.0);
                      talker(r, "whisper", c.duration * 0.5, 50, 1.0, 1.4, g).hp(500).at(c.duration * 0.42).len(c.duration * 0.5).gain(0.05 + 0.08 * i).place(0.7 * w, 0.2).room_send(3.0).fade(1500, 1500);
                      r.add("settle").particles(ParticleKind::Crackle, Traj(0.8), 200, 1300).events(6, 26, 1.4, 0.4).through(objects::door(), 0.8).gain(0.16).place(-0.2, 0.9);
                  });

                d("Night Forest", Sustained(), "A forest after dark: a soft breeze, slow crickets and the odd far-off creak of wood.",
                  {"forest", "night", "ambience", "outdoor"}, {"duration=14", "density=0.4", "brightness=0.4", "width=1"},
                  [](Rc r, Cc c) {
                      const double b = c.p("brightness"), d = c.p("density"), w = c.p("width"); room(r, 60, 1.0, 0.22, 0.7);
                      r.add("breeze").noise(NoiseColor::Pink).bp(c.lg(b, 230, 520), 0.7, 4).filter_lfo(lfo(Mod::Shape::Smooth, 0.2, 0.7)).flutter(0.3, 8).gain(0.5).place(0, w).fade(1500, 1500);
                      r.add("leaves").particles(ParticleKind::Crackle, Traj(700), 2000, c.lg(b, 6000, 10000)).events(1, 6, 1.8, 0.3).flutter(0.35, 13).gain(0.12).place(0, w).fade(1500, 1500);
                      for (int i = 0; i < 3; ++i) cricket(r, "cricket" + std::to_string(i), 108.6 - 1.4 * i, 1.7 - 0.25 * i, 31.0 - 2.0 * i, (0.16 + 0.22 * d) * (i == 0 ? 1.0 : 0.55), (i == 1 ? 0.7 : i == 0 ? -0.55 : 0.1) * w, 1.0 + i, static_cast<uint64_t>(i));
                      r.add("far").osc(Wave::Sine, 104.8).wander(0.1, 15).pulses(35.0, 28, 1.0, 0.08).flutter(1.2, 10).gain(0.02 + 0.06 * d).place(0, w).room_send(2.0).fade(1500, 1500);
                      const double t = c.duration * 0.33; auto hoot = [&](int k, double at, double len) { r.add("owl" + std::to_string(k)).voice({ {420,90,1}, {840,140,0.12}, {1900,260,0.02} }, Traj(63).to(0.3, 64.6, Interp::Smooth).to(1.0, 63.4, Interp::Smooth)).folds(0.03, 0.0, 0.1, 900).wander(0.2, 7).shape(Traj(0.02).to(0.25, 1.0, Interp::Smooth).to(0.7, 0.8).to(1.0, 0.002, Interp::Exp)).at(t + at).len(len).gain(0.17).place(0.55 * w, 0.0).room_send(3.5); };
                      hoot(0, 0.0, 0.35); hoot(1, 0.75, 0.16); hoot(2, 0.98, 0.5);
                      creak(r, "creak", Traj(12).to(0.4, 42, Interp::Smooth).to(1.0, 14), -7).shape(Traj(0.03).to(0.35, 1.0, Interp::Smooth).to(1.0, 0.01, Interp::Exp)).at(c.duration * 0.7).len(std::min(1.3, 0.2 * c.duration)).gain(0.09).place(-0.5 * w, 0.0).room_send(2.5);
                      r.add("twigs").particles(ParticleKind::Crackle, Traj(0.5 + 1.2 * d), 500, 3000).events(4, 14, 1.8, 0.6).gain(0.09).place(0.3, 0.9).room_send(1.5).fade(1500, 1500); r.layers.back().src.event_q = 2.0;
                  });
            }
        }
    }
}
