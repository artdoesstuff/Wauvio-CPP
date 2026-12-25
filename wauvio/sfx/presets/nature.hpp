#pragma once
#include "natural_helpers.hpp"

namespace wauvio {
    namespace sfx {
        namespace presets {
            inline void register_nature(Registry& R) {
                Def d{R, Category::Nature};

                d("Light Rain", Sustained(), "Soft, sparse drops over a faint hiss of fine rain: steady and calm.",
                  {"rain", "weather", "ambience", "calm"}, {"duration=10", "density=0.4", "brightness=0.6", "width=0.8"},
                  [](Rc r, Cc c) {
                      const double b = c.p("brightness"), d = c.p("density"), w = c.p("width"); room(r, 16, 0.4, 0.14, 0.6);
                      r.add("fine").particles(ParticleKind::Crackle, Traj(500.0 + 1000.0 * d), 1800, c.lg(b, 6500, 12000)).events(0.4, 2.2, 1.8, 0.0).flutter(1.5, 2.5).gain(0.6).place(0, w).fade(400, 800);
                      r.add("patter").particles(ParticleKind::Crackle, Traj(20.0 + 90.0 * d), 700, c.lg(b, 2400, 4600)).events(2, 10, 2.2, 0.0).gain(0.55).place(0, w).fade(300, 700); r.layers.back().src.event_q = 2.0;
                      r.add("puddle").particles(ParticleKind::Bubble, Traj(6.0 + 30.0 * d), 600, 3000).events(10, 42, 1.9, 0.1).gain(0.26).place(0, w).fade(300, 700);
                      r.add("close").particles(ParticleKind::Crackle, Traj(3.0 + 9.0 * d), 350, 1600).events(6, 22, 1.3, 0.0).gain(0.24).place(0, 0.8 * w).fade(200, 700);
                      r.add("air").noise(NoiseColor::Pink).bp(c.lg(b, 1900, 4200), 0.35).flutter(0.8, 2.5).gain(0.06).place(0, w).fade(500, 900);
                  });

                d("Heavy Rain", Sustained(), "Dense downpour: thousands of drops, a body of pink noise and a low rumble beneath.",
                  {"rain", "storm", "weather", "downpour"}, {"duration=10", "density=0.7", "brightness=0.5", "width=0.9"},
                  [](Rc r, Cc c) {
                      const double b = c.p("brightness"), d = c.p("density"), w = c.p("width"); room(r, 18, 0.5, 0.12, 0.6);
                      r.add("sheet").particles(ParticleKind::Crackle, Traj(4000.0 + 6500.0 * d), 1200, c.lg(b, 7000, 13000)).events(0.4, 2.5, 1.2, 0.0).flutter(1.2, 2).gain(1.0).place(0, w).fade(500, 900);
                      r.add("splashes").particles(ParticleKind::Crackle, Traj(180.0 + 340.0 * d), 500, 3000).events(2, 8, 1.8, 0.0).gain(0.45).place(0, w).fade(500, 900); r.layers.back().src.event_q = 0.5;
                      r.add("puddles").particles(ParticleKind::Bubble, Traj(20.0 + 60.0 * d), 400, 2200).events(10, 40, 2.0, 0.1).gain(0.2).place(0, w).fade(500, 900);
                      r.add("wash").noise(NoiseColor::Pink).bp(c.lg(b, 1200, 2500), 0.3).flutter(1, 3).gain(0.4).place(0, w).fade(500, 900);
                      r.add("roar").noise(NoiseColor::Brown).bp(260, 0.5).flutter(0.8, 3).gain(0.16).place(0, w).fade(500, 900);
                  });

                d("Rain on Roof", Sustained(), "Rain heard from inside: the drops turn into small hollow taps over a dull wash.",
                  {"rain", "roof", "indoors", "weather"}, {"duration=10", "density=0.5", "brightness=0.4", "width=0.5"},
                  [](Rc r, Cc c) {
                      const double b = c.p("brightness"), d = c.p("density"), w = c.p("width"); room(r, 6, 0.4, 0.16, 0.6);
                      r.add("drum").particles(ParticleKind::Crackle, Traj(150.0 + 540.0 * d), 160, c.lg(b, 1100, 2400)).events(2, 9, 1.5, 0.0).flutter(0.8, 2).gain(1.0).place(0, w).fade(400, 800); r.layers.back().src.event_q = 0.5;
                      r.add("close").particles(ParticleKind::Crackle, Traj(5.0 + 18.0 * d), 250, 1800).events(3, 10, 1.6, 0.1).gain(0.5).place(0, w).fade(400, 800); r.layers.back().src.event_q = 0.6;
                      r.add("shingles").particles(ParticleKind::Crackle, Traj(1500.0 + 4000.0 * d), 700, 4500).events(0.4, 2, 1.4, 0.0).lp(c.lg(b, 1900, 4200)).flutter(0.7, 2.5).gain(0.4).place(0, w).fade(400, 800);
                      r.add("wash").noise(NoiseColor::Pink).bp(600, 0.35).flutter(0.6, 3).gain(0.22).place(0, w).fade(400, 800);
                      r.add("gutter").particles(ParticleKind::Bubble, Traj(4.0 + 12.0 * d), 350, 1400).events(14, 45, 2.0, 0.4).lp(1800).gain(0.12).place(0.6, 0.2).fade(600, 800);
                  });

                d("Distant Thunder", OneShot(), "A long, low roll of thunder far away: no crack, just a swelling rumble and a big room.",
                  {"thunder", "storm", "distant", "rumble"}, {"duration=5", "tail=3", "intensity=0.6", "brightness=0.3"},
                  [](Rc r, Cc c) {
                      const double b = c.p("brightness"), t = c.p("tail"); room(r, 150, 2.0 + 0.5 * t, 0.5, 0.8, t);
                      r.add("claps").particles(ParticleKind::Crackle, Traj(5).to(0.15, 16).to(0.5, 10).to(1.0, 3), 40, c.lg(b, 180, 420)).events(150, 520, 1.3, 0.4).shape(Traj(0.05).to(0.16, 1.0, Interp::Smooth).to(0.5, 0.5).to(1.0, 0.01, Interp::Exp)).drive(1.6).gain(1.0).place(0, 0.8).fade(40, 300);
                      r.add("roll").noise(NoiseColor::Brown).lp(Traj(c.lg(b, 130, 320)).to(0.2, c.lg(b, 200, 500), Interp::Exp).to(1.0, 60, Interp::Exp), 0.8, 4).flutter(4, 11).shape(Traj(0.02).to(0.14, 1.0, Interp::Smooth).to(0.35, 0.5).to(0.5, 0.7, Interp::Smooth).to(1.0, 0.003, Interp::Exp)).gain(0.9).place(0, 0.9).fade(40, 300);
                      r.add("sub").noise(NoiseColor::Brown).lp(60).flutter(2.5, 9).shape(Traj(0.02).to(0.18, 1.0, Interp::Smooth).to(1.0, 0.005, Interp::Exp)).gain(0.2 + 0.7 * c.p("intensity")).fade(40, 300);
                  });

                d("Thunderclap", OneShot(), "A close strike: a sharp crack, a heavy body of rumble and the long rolling decay behind it.",
                  {"thunder", "storm", "crack", "close"}, {"duration=4", "tail=3", "intensity=0.8", "brightness=0.7"},
                  [](Rc r, Cc c) {
                      const double b = c.p("brightness"), i = c.p("intensity"), t = c.p("tail"); room(r, 110, 1.6 + 0.4 * t, 0.4, 0.75, t);
                      r.add("tear").particles(ParticleKind::Crackle, Traj(900).to(0.2, 2500).to(0.5, 500).to(1.0, 20, Interp::Exp), 500, c.lg(b, 3000, 9000)).events(2, 14, 2.0, 0.5).shape(Traj(0.3).to(0.15, 1.0).to(0.5, 0.3, Interp::Exp).to(1.0, 0.005, Interp::Exp)).drive(1.6).len(std::min(0.75, c.duration)).gain(0.45).place(0, 0.7);
                      r.add("crack").noise(NoiseColor::White).lp(Traj::exp(c.lg(b, 4500, 12000), 300), 0.707, 4).shape(Traj(0.3).to(0.01, 1.0).to(0.2, 0.35, Interp::Exp).to(0.24, 0.7).to(0.45, 0.15, Interp::Exp).to(0.5, 0.35).to(1.0, 0.001, Interp::Exp)).drive(2.0).len(std::min(0.9, c.duration)).gain(0.7).place(0, 0.5).fade(0.05, 20);
                      r.add("claps").particles(ParticleKind::Crackle, Traj(26).to(0.3, 14).to(1.0, 4), 45, 420).events(90, 380, 1.4, 0.4).shape(Traj(0.6).to(0.06, 1.0).to(0.4, 0.5).to(1.0, 0.02, Interp::Exp)).drive(1.5 + i).gain(1.0).place(0, 0.8).fade(1, 200);
                      r.add("roll").noise(NoiseColor::Brown).lp(Traj(420).to(0.3, 200, Interp::Exp).to(1.0, 80, Interp::Exp)).flutter(5, 11).shape(Traj(0.05).to(0.05, 1.0).to(0.35, 0.55).to(0.7, 0.3).to(1.0, 0.005, Interp::Exp)).gain(0.9).place(0, 0.9).fade(1, 200);
                      r.add("sub").noise(NoiseColor::Brown).lp(65).flutter(3, 9).shape(Traj(0.05).to(0.08, 1.0).to(1.0, 0.01, Interp::Exp)).gain(0.7 * i).fade(1, 200);
                  });

                d("Gentle Wind", Sustained(), "A slow breath of wind: filtered noise whose pitch drifts up and down by itself.",
                  {"wind", "breeze", "weather", "ambience"}, {"duration=12", "brightness=0.5", "depth=0.5", "width=0.8"},
                  [](Rc r, Cc c) {
                      const double b = c.p("brightness"), d = c.p("depth"), w = c.p("width");
                      r.add("low").noise(NoiseColor::Pink).bp(c.lg(b, 220, 420), 0.7, 4).filter_lfo(lfo(Mod::Shape::Smooth, 0.25, 0.9 * d)).flutter(0.45, 9.0 * d).flutter(3, 3).gain(1.0).place(0, w).fade(1200, 1500);
                      r.add("gust").noise(NoiseColor::Pink).bp(c.lg(b, 600, 1400), 0.9).filter_lfo(lfo(Mod::Shape::Smooth, 0.35, 0.8 * d)).flutter(0.4, 13.0 * d).flutter(7, 4).gain(0.32).place(0, w).fade(1200, 1500);
                      r.add("edge").noise(NoiseColor::White).bp(c.lg(b, 1100, 2400), 8.0).filter_lfo(lfo(Mod::Shape::Smooth, 0.5, 0.35)).flutter(0.6, 16.0 * d).gain(0.07).place(-0.3, 0.4).fade(1500, 1500);
                      r.add("leaves").particles(ParticleKind::Crackle, Traj(420), 2600, 8500).events(1, 5, 2.0, 0.4).flutter(0.45, 15.0 * d).gain(0.13).place(0, w).fade(1200, 1500);
                  });

                d("Howling Wind", Sustained(), "A thin, wailing wind: narrow resonances sliding up and down over a rushing bed.",
                  {"wind", "howl", "storm", "eerie"}, {"duration=12", "intensity=0.6", "brightness=0.5", "width=0.9"},
                  [](Rc r, Cc c) {
                      const double b = c.p("brightness"), i = c.p("intensity"), w = c.p("width"), q = 9.0 + 14.0 * i; room(r, 14, 0.8, 0.18, 0.6);
                      r.add("rumble").noise(NoiseColor::Brown).bp(130, 0.5).flutter(1.5, 8).gain(0.45).place(0, w).fade(1500, 1500);
                      r.add("body").noise(NoiseColor::Pink).bp(c.lg(b, 420, 950), 0.8).filter_lfo(lfo(Mod::Shape::Smooth, 0.5, 0.7)).flutter(0.6, 8).flutter(6, 5).gain(0.6).place(0, w).fade(1500, 1500);
                      r.add("howl").noise(NoiseColor::Pink).bp(Traj(430).to(0.2, 760, Interp::Smooth).to(0.42, 500, Interp::Smooth).to(0.65, 880, Interp::Smooth).to(1.0, 460, Interp::Smooth), q, 4).filter_lfo(lfo(Mod::Shape::Smooth, 0.9, 0.3)).flutter(0.7, 9).flutter(4, 5).gain(0.35 + 0.35 * i).place(-0.45, 0.3 * w).fade(1500, 1500);
                      r.add("howl2").noise(NoiseColor::Pink).bp(Traj(680).to(0.25, 900, Interp::Smooth).to(0.5, 1240, Interp::Smooth).to(0.75, 800, Interp::Smooth).to(1.0, 660, Interp::Smooth), q * 1.3, 4).filter_lfo(lfo(Mod::Shape::Smooth, 1.3, 0.25)).flutter(0.6, 13).flutter(5, 6).gain(0.2 + 0.25 * i).place(0.5, 0.3 * w).fade(1500, 1500);
                      r.add("hiss").particles(ParticleKind::Crackle, Traj(1500), 1800, c.lg(b, 5000, 10000)).events(0.6, 3, 1.8, 0.1).flutter(0.6, 12).gain(0.12).place(0, w).fade(1500, 1500);
                  });

                d("Wind Gust", OneShot(), "A single gust rising out of calm and dying away: the filter opens and closes with the level.",
                  {"wind", "gust", "whoosh", "weather"}, {"duration=3.5", "tail=1", "brightness=0.6", "width=0.8"},
                  [](Rc r, Cc c) {
                      const double b = c.p("brightness"), w = c.p("width"), t = c.p("tail"), top = c.lg(b, 700, 1700); room(r, 20, 0.6, 0.12, 0.6, t);
                      r.add("low").noise(NoiseColor::Pink).bp(Traj(200).to(0.42, 620, Interp::Smooth).to(0.7, 420).to(1.0, 180, Interp::Smooth), 0.7, 4).flutter(3, 6).shape(Traj(0.02).to(0.42, 1.0, Interp::Smooth).to(0.65, 0.6).to(1.0, 0.004, Interp::Exp)).gain(1.0).place(0, w).fade(10, 60);
                      r.add("gust").noise(NoiseColor::Pink).bp(Traj(450).to(0.42, top, Interp::Smooth).to(0.65, 0.6 * top, Interp::Smooth).to(1.0, 380, Interp::Smooth), 1.1).filter_lfo(lfo(Mod::Shape::Smooth, 2.3, 0.4)).flutter(7, 7).shape(Traj(0.01).to(0.4, 1.0, Interp::Smooth).to(0.6, 0.5).to(1.0, 0.003, Interp::Exp)).gain(0.5).place(0, w).fade(10, 60);
                      r.add("edge").noise(NoiseColor::White).bp(Traj(900).to(0.42, 2100, Interp::Smooth).to(0.7, 1300, Interp::Smooth).to(1.0, 800), 9).filter_lfo(lfo(Mod::Shape::Smooth, 3, 0.25)).flutter(5, 9).shape(Traj(0.005).to(0.44, 1.0, Interp::Smooth).to(0.75, 0.3).to(1.0, 0.002, Interp::Exp)).gain(0.12).place(-0.3, 0.4);
                      r.add("leaves").particles(ParticleKind::Crackle, Traj(20).to(0.42, 900).to(0.7, 300).to(1.0, 20), 2600, c.lg(b, 6500, 11000)).events(1, 5, 2, 0.4).shape(Traj(0.02).to(0.44, 1.0, Interp::Smooth).to(0.7, 0.4).to(1.0, 0.02, Interp::Exp)).gain(0.18).place(0, w);
                  });

                d("Ocean Waves", Evolving(), "Slow surf: two out-of-step swells of filtered noise, with foam hissing on each crest.",
                  {"ocean", "waves", "sea", "beach", "ambience"}, {"duration=16", "brightness=0.5", "depth=0.9", "width=0.9"},
                  [](Rc r, Cc c) {
                      const double b = c.p("brightness"), d = c.p("depth"), w = c.p("width"); Rng g = c.rng(3);
                      const double every = 6.2; const int waves = std::max(1, std::min(12, static_cast<int>(std::ceil(c.duration / every))));
                      r.add("surf").noise(NoiseColor::Pink).lp(c.lg(b, 380, 900)).flutter(0.3, 5).gain(0.12 + 0.3 * (1.0 - d)).place(0, w).fade(1500, 1800);
                      r.add("deep").noise(NoiseColor::Brown).lp(130).flutter(0.4, 7).gain(0.2).place(0, w).fade(1500, 1800);
                      for (int k = 0; k < waves; ++k) {
                          const std::string n = std::to_string(k); const double at = std::max(0.0, every * k + g.range(-0.6, 0.6)), len = g.range(6.4, 8.0), lv = g.range(0.65, 1.0), hi = c.lg(b, 2600, 6200), pan = g.range(-0.3, 0.3);
                          if (at > c.duration - 2.0 && k > 0) break;
                          const double cut = std::min(len, c.duration - at); const double fo = cut < len ? 1200.0 : 200.0;
                          r.add("body" + n).noise(NoiseColor::Pink).lp(Traj(260).to(0.33, hi, Interp::Exp).to(0.55, hi * 0.5).to(1.0, 450, Interp::Exp)).flutter(6, 4).shape(Traj(0.01).to(0.3, 0.6, Interp::Smooth).to(0.38, 1.0, Interp::Smooth).to(0.6, 0.4).to(1.0, 0.005, Interp::Exp)).at(at).len(cut).gain(0.8 * lv).place(pan, w).fade(k ? 100 : 900, fo);
                          r.add("crash" + n).particles(ParticleKind::Crackle, Traj(0).to(0.28, 300).to(0.4, 4500).to(0.7, 2200).to(1.0, 300), 900, hi * 1.5).events(1, 6, 1.8, 0.2).shape(Traj(0.001).to(0.3, 0.3, Interp::Exp).to(0.4, 1.0, Interp::Smooth).to(0.65, 0.4).to(1.0, 0.01, Interp::Exp)).at(at).len(cut).gain(0.5 * lv).place(pan, w).fade(50, fo);
                          r.add("foam" + n).particles(ParticleKind::Crackle, Traj(0).to(0.42, 600).to(0.6, 6000).to(1.0, 1200), 3800, 12000).events(0.4, 1.6, 2.0, 0.0).shape(Traj(0.001).to(0.4, 0.1, Interp::Exp).to(0.58, 1.0, Interp::Smooth).to(1.0, 0.01, Interp::Exp)).at(at).len(cut).gain(0.26 * lv).place(-pan, w).fade(50, fo);
                      }
                  });

                d("Stream", Sustained(), "A shallow brook: a stream of tiny bubbling resonances over a smooth, bright flow.",
                  {"water", "stream", "brook", "nature"}, {"duration=10", "density=0.6", "brightness=0.6", "width=0.8"},
                  [](Rc r, Cc c) {
                      const double b = c.p("brightness"), d = c.p("density"), w = c.p("width"); room(r, 12, 0.35, 0.08, 0.6);
                      r.add("burble").particles(ParticleKind::Bubble, Traj(50.0 + 130.0 * d), 380, c.lg(b, 1500, 3400)).events(10, 42, 1.8, 0.35).flutter(1.4, 4).gain(1.0).place(0, w).fade(500, 800); r.layers.back().src.rise = 0.4;
                      r.add("glug").particles(ParticleKind::Bubble, Traj(3.0 + 14.0 * d), 170, 620).events(25, 75, 1.6, 0.5).flutter(0.8, 6).gain(0.4).place(0, 0.7 * w).fade(500, 800);
                      r.add("trickle").particles(ParticleKind::Bubble, Traj(120.0 + 260.0 * d), 1500, 5500).events(3, 12, 2.0, 0.2).flutter(2.2, 5).gain(0.35).place(0, w).fade(500, 800);
                      r.add("flow").particles(ParticleKind::Crackle, Traj(4500), 700, c.lg(b, 4000, 9000)).events(0.6, 3, 1.4, 0.1).flutter(1.1, 3).gain(0.24).place(0, w).fade(500, 800);
                      r.add("rush").noise(NoiseColor::Pink).bp(c.lg(b, 700, 1500), 0.4).flutter(0.9, 4).gain(0.16).place(0, w).fade(500, 800);
                  });

                d("Waterfall", Sustained(), "A broad, constant roar of falling water with a heavy low end and a bright mist on top.",
                  {"water", "waterfall", "roar", "nature"}, {"duration=12", "brightness=0.6", "intensity=0.7", "width=1"},
                  [](Rc r, Cc c) {
                      const double b = c.p("brightness"), i = c.p("intensity"), w = c.p("width"); room(r, 40, 0.7, 0.12, 0.6);
                      r.add("fall").particles(ParticleKind::Crackle, Traj(13000), 500, c.lg(b, 5000, 12000)).events(0.6, 4, 1.1, 0.05).flutter(1.0, 1.5).gain(0.8).place(0, w).fade(800, 1000);
                      r.add("roar").noise(NoiseColor::Pink).lp(c.lg(b, 2200, 6000)).hp(120).flutter(2.5, 2).gain(0.5).place(0, w).fade(800, 1000);
                      r.add("plunge").noise(NoiseColor::Brown).lp(240).flutter(5, 5).gain(0.2 + 0.5 * i).place(0, w).fade(800, 1000);
                      r.add("churn").particles(ParticleKind::Bubble, Traj(90), 140, 900).events(18, 70, 1.6, 0.4).flutter(3, 5).gain(0.12 + 0.3 * i).place(0, w).fade(800, 1000);
                      r.add("spray").particles(ParticleKind::Crackle, Traj(2600), 4500, 13000).events(0.4, 1.6, 2.2, 0.0).flutter(0.7, 4).gain(0.05 + 0.18 * b).place(0, w).fade(800, 1000);
                  });

                d("Fire Crackle", Sustained(), "A campfire: irregular pops and snaps over a soft, low roar of flame.",
                  {"fire", "crackle", "campfire", "fireplace"}, {"duration=10", "density=0.5", "intensity=0.6", "brightness=0.6"},
                  [](Rc r, Cc c) {
                      const double b = c.p("brightness"), d = c.p("density"), i = c.p("intensity"); r.punch = 0.8; room(r, 30, 0.35, 0.08, 0.7);
                      r.add("flames").noise(NoiseColor::Brown).bp(220, 0.5).flutter(3, 6).flutter(6, 5).gain(0.45).place(0, 0.7).fade(300, 500);
                      r.add("draft").noise(NoiseColor::Pink).bp(c.lg(b, 650, 1300), 0.5).flutter(4, 7).flutter(9, 6).gain(0.13).place(0, 0.8).fade(300, 500);
                      r.add("crackle").particles(ParticleKind::Crackle, Traj(8.0 + 60.0 * d), 1000, c.lg(b, 4500, 10000)).events(1, 7, 3.0, 0.72).drive(1.5 + 1.8 * i).gain(0.45 + 0.35 * i).place(0, 0.8).fade(300, 500);
                      r.add("snaps").particles(ParticleKind::Crackle, Traj(1.0 + 7.0 * d), 450, 2600).events(6, 22, 1.8, 0.45).drive(1.5 + i).gain(0.5 + 0.45 * i).place(0, 0.6).fade(300, 500); r.layers.back().src.event_q = 1.8;
                      r.add("sap").particles(ParticleKind::Bubble, Traj(0.6 + 3.5 * d), 160, 420).events(14, 35, 1.2, 0.2).gain(0.35).place(0, 0.5).fade(300, 500); r.layers.back().src.rise = -0.8;
                      r.add("sparks").particles(ParticleKind::Crackle, Traj(40.0 + 200.0 * d), 4500, 12000).events(0.4, 1.5, 2.6, 0.5).flutter(2, 8).gain(0.2).place(0, 1.0).fade(300, 500);
                      r.add("hiss").noise(NoiseColor::White).bp(5200, 1.2).flutter(1.5, 12).gain(0.03).place(0.3, 0.3).fade(300, 500);
                  });

                d("Bird Chirps", Evolving(), "A handful of small birds: quick rising and falling chirps scattered through time at different pitches.",
                  {"bird", "chirp", "nature", "morning"}, {"duration=8", "density=0.4", "pitch=92", "width=0.9", "tail=0.5"},
                  [](Rc r, Cc c) {
                      const double w = c.p("width"); Rng g = c.rng(1); const int n = 4 + static_cast<int>(12.0 * c.p("density")); room(r, 40, 0.25 + 0.5 * c.p("tail"), 0.14, 0.7, c.p("tail"));
                      struct Bird { int kind; double pitch, pan, level; }; std::vector<Bird> who; for (int i = 0; i < 4; ++i) who.push_back({ (i * 2 + g.index(2)) % 5, c.p("pitch") + 7.0 + g.range(-5.0, 7.0), g.range(-0.9, 0.9) * w, g.range(0.5, 1.0) });
                      for (int i = 0; i < n; ++i) {
                          const Bird& b = who[static_cast<size_t>(g.index(4))]; double at = c.duration * (i + g.range(0.1, 0.8)) / n; const int calls = b.kind == 0 ? 2 + g.index(2) : b.kind == 1 ? 1 + g.index(2) : 1;
                          for (int k = 0; k < calls && at < c.duration - 0.3; ++k) { LayerSpec& l = bird(r, "call" + std::to_string(i) + "_" + std::to_string(k), b.kind, b.pitch + g.range(-0.4, 0.4), g); l.at(at).gain(b.level * g.range(0.7, 1.0)).place(b.pan, 0.0).fade(1, 10); at += l.length + g.range(0.05, 0.12); }
                      }
                      r.add("air").noise(NoiseColor::Pink).bp(900, 0.4).flutter(0.5, 5).gain(0.02).place(0, 1.0).fade(500, 700);
                  });

                d("Dawn Chorus", Sustained(), "A thick morning chorus: many birds at once, near and far, in a light outdoor reverb.",
                  {"bird", "chorus", "dawn", "forest"}, {"duration=12", "density=0.8", "pitch=90", "width=1", "tail=0.5"},
                  [](Rc r, Cc c) {
                      const double w = c.p("width"); Rng g = c.rng(2); const int n = 18 + static_cast<int>(30.0 * c.p("density")); room(r, 60, 0.45 + 0.9 * c.p("tail"), 0.26, 0.7, c.p("tail"));
                      for (int i = 0; i < n; ++i) {
                          const bool near = i % 4 == 0; LayerSpec& l = bird(r, "bird" + std::to_string(i), g.index(5), c.p("pitch") + 8.0 + g.range(-9.0, 9.0), g);
                          const double body = l.length; l.at(clampd(c.duration * (i + g.range(-0.6, 0.9)) / n, 0.0, std::max(0.0, c.duration - body))).gain(near ? g.range(0.6, 1.0) : g.range(0.08, 0.35)).place(g.range(-1.0, 1.0) * w, 0.0).room_send(near ? 0.7 : 2.5).fade(1, 12);
                          if (!near) l.lp(5200);
                      }
                      r.add("dove").voice({ {480,110,1}, {900,160,0.18}, {2200,300,0.03} }, Traj(63).to(0.3, 66, Interp::Smooth).to(1.0, 64.5, Interp::Smooth)).folds(0.04, 0.0, 0.1, 1300).pulses_at({ 0.0, 0.3, 0.72 }, 330, 60).at(c.duration * 0.35).len(std::min(1.6, c.duration * 0.5)).gain(0.12).place(-0.5 * w, 0.0).room_send(3.0).fade(10, 80);
                      r.add("air").noise(NoiseColor::Pink).bp(1200, 0.4).flutter(0.4, 5).gain(0.03).place(0, w).fade(600, 900);
                      r.add("leaves").particles(ParticleKind::Crackle, Traj(160), 2600, 8000).events(1, 5, 2.0, 0.4).flutter(0.5, 9).gain(0.03).place(0, w).fade(600, 900);
                  });

                d("Crickets", Sustained(), "Night crickets: short trains of very high-pitched pulses, repeating at slightly different speeds.",
                  {"cricket", "night", "insect", "ambience"}, {"duration=10", "rate=3", "density=0.5", "width=0.8"},
                  [](Rc r, Cc c) {
                      const double d = c.p("density"), w = c.p("width"); room(r, 40, 0.6, 0.2, 0.5);
                      for (int i = 0; i < 3; ++i) cricket(r, "cricket" + std::to_string(i), hz_to_midi(4150.0 + (i == 1 ? -420.0 : 330.0 * i)), c.p("rate") * (1.0 + 0.11 * i), 31.0 - 2.0 * i, (i == 0 ? 0.6 : i == 1 ? 0.32 : 0.2) * (0.7 + 0.6 * d), (-0.6 + 0.65 * i) * w, 1.0 + 0.8 * i, static_cast<uint64_t>(i));
                      r.add("far").osc(Wave::Sine, 104.8).wander(0.1, 15).pulses(35.0, 28, 1.0, 0.08).flutter(1.5, 9).gain(0.05 + 0.08 * d).place(0, w).room_send(2.0).fade(400, 600);
                      r.add("field").osc(Wave::Sine, 106.3).wander(0.12, 13).pulses(29.0, 30, 0.9, 0.1).flutter(1.1, 10).gain(0.03 + 0.06 * d).place(0, w).room_send(2.0).fade(400, 600);
                      r.add("night").noise(NoiseColor::Pink).bp(5200, 0.7).flutter(0.6, 4).gain(0.03).place(0, w).fade(400, 600);
                  });

                d("Frogs", Sustained(), "A small pond at night: a few frogs croaking in short, throaty trains at different pitches.",
                  {"frog", "pond", "night", "ambience"}, {"duration=10", "pitch=50", "rate=5", "width=0.9"},
                  [](Rc r, Cc c) {
                      const double w = c.p("width"), p = c.p("pitch") - 50.0; Rng g = c.rng(1); room(r, 30, 0.7, 0.18, 0.6);
                      const double period = std::max(0.55, 5.0 / c.p("rate")), T = c.duration;
                      for (int f = 0; f < 3; ++f) {   // each frog is one voice that opens for every croak: a low "rib" and a higher "bit"
                          const double pan = (-0.7 + 0.7 * f) * w, lv = f == 1 ? 1.0 : 0.35, send = f == 1 ? 1.0 : 3.0, size = 1.0 + 0.12 * (f == 0 ? 1 : f == 2 ? -1 : 0), every = period * (1.0 + 0.23 * f), base = 34 + p + 3.0 * f; int k = 0;
                          Traj rib(0.0), bit(0.0), low(base - 4), high(base + 6);
                          for (double t = std::min(0.15 + 0.4 * f, 0.2 * T); t < T - 0.45 && k < 400; t += every * g.range(0.8, 1.25), ++k) {
                              const double m = base + g.range(-0.6, 0.6), v = g.range(0.75, 1.0); const auto at = [&](double s) { return (t + s) / T; };
                              low.to(at(0.0), m - 4).to(at(0.2), m + 5, Interp::Smooth).to(at(0.21), m - 4);
                              rib.to(at(0.0), 0.0).to(at(0.004), 0.05 * v).to(at(0.12), 0.7 * v, Interp::Smooth).to(at(0.18), v).to(at(0.2), 0.0);
                              high.to(at(0.22), m + 6).to(at(0.32), m + 10, Interp::Smooth).to(at(0.42), m + 7).to(at(0.43), m + 6);
                              bit.to(at(0.22), 0.0).to(at(0.224), 0.1 * v).to(at(0.27), v, Interp::Smooth).to(at(0.34), 0.7 * v).to(at(0.42), 0.0);
                          }
                          if (k == 0) continue;
                          const std::string n = std::to_string(f);
                          r.add("rib" + n).voice({ {620*size,140,0.5}, {1180*size,130,1}, {2150*size,260,0.85}, {3100*size,400,0.2} }, low).folds(0.12, 0.1, 0.1, 7000).drive(4.0).shape(rib).gain(0.75 * lv).place(pan, 0.0).room_send(send).variation(static_cast<uint64_t>(f));
                          r.add("bit" + n).voice({ {700*size,140,0.5}, {1420*size,130,1}, {2350*size,260,0.9}, {3300*size,400,0.25} }, high).folds(0.12, 0.1, 0.1, 7000).drive(4.0).shape(bit).gain(lv).place(pan, 0.0).room_send(send).variation(static_cast<uint64_t>(f + 5));
                      }
                      r.add("pond").particles(ParticleKind::Bubble, Traj(8), 300, 1500).events(30, 120, 3.0, 0.3).gain(0.06).place(0, w).fade(500, 700);
                      r.add("night").noise(NoiseColor::Pink).bp(4800, 0.7).flutter(0.7, 5).gain(0.02).place(0, w).fade(500, 700);
                  });

                d("Rustling Leaves", Sustained(), "A canopy moving in the breeze: soft bursts of dry, high noise that come and go.",
                  {"leaves", "rustle", "forest", "wind"}, {"duration=10", "density=0.5", "brightness=0.6", "width=0.9"},
                  [](Rc r, Cc c) {
                      const double b = c.p("brightness"), d = c.p("density"), w = c.p("width"); r.punch = 1.4;
                      r.add("rustle").particles(ParticleKind::Crackle, Traj(900.0 + 3200.0 * d), 1900, c.lg(b, 6500, 11000)).events(1, 6, 1.2, 0.2).flutter(0.7, 9).flutter(3, 4).gain(1.0).place(0, w).fade(500, 800);
                      r.add("dry").particles(ParticleKind::Crackle, Traj(20.0 + 130.0 * d), 900, 4000).events(3, 14, 1.4, 0.4).flutter(0.7, 9).gain(0.35).place(0, w).fade(500, 800);
                      r.add("mass").noise(NoiseColor::Pink).bp(c.lg(b, 2000, 4000), 0.4).flutter(0.7, 8).flutter(5, 3).gain(0.28).place(0, w).fade(500, 800);
                      r.add("twigs").particles(ParticleKind::Crackle, Traj(4.0 + 14.0 * d), 700, 2600).events(4, 14, 2.4, 0.5).gain(0.2).place(0, w).fade(500, 800); r.layers.back().src.event_q = 2.0;
                      r.add("air").noise(NoiseColor::Pink).bp(520, 0.6).flutter(0.5, 9).gain(0.12).place(0, w).fade(500, 800);
                  });
            }
        }
    }
}
