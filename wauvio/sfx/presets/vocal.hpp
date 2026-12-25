#pragma once
#include "natural_helpers.hpp"

namespace wauvio {
    namespace sfx {
        namespace presets {
            inline void register_vocal(Registry& R) {
                Def d{R, Category::Vocal};

                d("Synthetic Breath", OneShot(), "One short breath out of a mouth that is nearly closed: air over the lips and teeth, uneven the way real breath is.",
                  {"breath", "whisper", "formant", "short"}, {"duration=1.2", "pitch=50", "brightness=0.6", "width=0.6"},
                  [](Rc r, Cc c) {
                      const double b = semis_to_ratio(c.p("brightness") * 6.0 - 3.6 + 0.15 * (c.p("pitch") - 50.0)), w = c.p("width"); room(r, 3, 0.2, 0.08, 0.5); auto tract = breath_tract(0.7); for (auto& f : tract) f.hz *= b;
                      const Traj env = Traj(0.01).to(0.12, 0.45, Interp::Smooth).to(0.35, 1.0, Interp::Smooth).to(0.6, 0.6).to(1.0, 0.003, Interp::Exp);
                      r.add("breath").voice(tract, c.p("pitch")).folds(0.3, 0.0, 1.0, 8000).flutter(17, 3.5).flutter(6, 2).shape(env).gain(1.0).place(0, 0.3 * w).fade(10, 30);
                      r.add("lips").noise(NoiseColor::Pink).bp(420 * b, 0.8).flutter(28, 7).shape(env).gain(0.18).place(0, 0.2 * w);
                      r.add("teeth").noise(NoiseColor::White).bp(5200 * b, 0.9).flutter(24, 6).shape(env).gain(0.1).place(0, 0.4 * w);
                  });

                d("Breathy Noise Swell", Evolving(), "A whispered vowel that opens from 'u' to 'a' while its level swells, then cuts: a breath that builds.",
                  {"breath", "swell", "whisper", "vowel"}, {"duration=2.5", "pitch=50", "brightness=0.6", "width=0.8"},
                  [](Rc r, Cc c) {
                      const double b = c.p("brightness"), w = c.p("width"), k = semis_to_ratio(0.15 * (c.p("pitch") - 50.0) + 4.0 * (b - 0.6)); room(r, 6, 0.35, 0.1, 0.45); auto open = breath_tract(0.0), shut = breath_tract(1.0); for (auto& f : open) f.hz *= k; for (auto& f : shut) f.hz *= k;
                      const Traj env = Traj(0.02).to(0.3, 0.12, Interp::Smooth).to(0.97, 1.0, Interp::Exp).to(1.0, 0.4);
                      r.add("swell").voice(open, c.p("pitch")).mouth(shut, Traj(0.0).to(1.0, 1.0, Interp::Smooth)).folds(0.3, 0.0, 1.0, c.lg(b, 5000, 10000)).flutter(19, 4).flutter(4, 2.5).shape(env).gain(1.0).place(0, 0.4 * w).fade(10, 12);
                      r.add("throat").noise(NoiseColor::Pink).bp(Traj(320).to(1.0, 640), 1.0).flutter(26, 6).shape(env).gain(0.25).place(0, 0.3 * w).fade(10, 12);
                      r.add("edge").noise(NoiseColor::White).bp(Traj(3800).to(1.0, 6200), 0.8).flutter(22, 5).shape(env).gain(0.05 + 0.12 * b).place(0, w).fade(10, 12);
                  });

                d("Vocal-Like Riser", Evolving(), "A voiced formant tone rising two octaves with the vowel opening from 'u' to 'a' and a growing breath component.",
                  {"vocal-like", "riser", "formant", "pitch"}, {"duration=3", "pitch=48", "range=24", "intensity=0.5", "brightness=0.6"},
                  [](Rc r, Cc c) {
                      r.add("voice").formant(Traj::linear(4, 0), Traj::linear(c.p("pitch"), c.p("pitch") + c.p("range")), 0.0).shift(Traj::linear(0, 5.0 * c.p("brightness"))).drive(1.0 + 3.0 * c.p("intensity")).shape(Traj::exp(0.1, 1.0)).place(0, 0.5).fade(2, 10);
                      r.add("air").formant(Traj::linear(4, 0), Traj::linear(c.p("pitch"), c.p("pitch") + c.p("range")), 1.0).shape(Traj::exp(0.05, 1.0)).gain(0.4).place(0, 1).fade(2, 10);
                  });

                d("Formant Transition", Sustained(), "A steady voiced tone whose vowel glides a -> i -> u: movement without any change of pitch.",
                  {"vocal-like", "formant", "vowel", "glide"}, {"duration=2.5", "pitch=55", "brightness=0.5", "intensity=0.4"},
                  [](Rc r, Cc c) {
                      r.add("voice").formant(Traj(0).to(0.5, 2, Interp::Smooth).to(1.0, 4, Interp::Smooth), c.p("pitch")).shift(Traj(c.p("brightness") * 6.0 - 3.0)).drive(1.0 + 2.0 * c.p("intensity")).shape(Traj(0.001).to(0.1, 1.0, Interp::Smooth).to(0.9, 1.0).to(1.0, 0.001, Interp::Smooth)).place(0, 0.4).fade(5, 10);
                  });

                d("Whispery Texture", Sustained(), "A long whispered texture whose formants wander between vowels at random: breath without words.",
                  {"vocal-like", "whisper", "texture", "evolving"}, {"duration=6", "pitch=50", "brightness=0.6", "width=1"},
                  [](Rc r, Cc c) {
                      Rng g = c.rng(2); const double k = 4.0 * (c.p("brightness") - 0.6) + 0.15 * (c.p("pitch") - 50.0), w = c.p("width"); room(r, 9, 0.7, 0.2, 0.4);
                      for (int v = 0; v < 3; ++v) talker(r, "whisper" + std::to_string(v), c.duration, 50, 1.0, v == 0 ? 0.35 : 0.6, g).shift(k).hp(300).flutter(13, 4).gain(v == 0 ? 0.9 : 0.5).place((v == 0 ? -0.1 : v == 1 ? 0.7 : -0.7) * w, 0.15).room_send(v == 0 ? 0.7 : 1.6).fade(300, 500).variation(static_cast<uint64_t>(v));
                      r.add("air").voice(breath_tract(0.5), 50).folds(0.3, 0.0, 1.0, 6000).flutter(0.9, 9).gain(0.16).place(0, 0.6 * w).fade(500, 700);
                  });

                d("Vocal Chop Burst", OneShot(), "Short voiced vowel bursts in a rhythmic pattern, each with a different vowel: a synthetic chopped-vocal figure.",
                  {"vocal-like", "chop", "rhythmic", "burst"}, {"duration=1.5", "pitch=55", "subdivision=0.25", "steps=6", "intensity=0.5"},
                  [](Rc r, Cc c) {
                      Rng g = c.rng(4);
                      r.add("chops").formant(random_stairs(g, static_cast<int>(c.p("steps")), 0, 4, true), random_stairs(g, 4, c.p("pitch") - 3, c.p("pitch") + 7)).drive(1.5 + 2.0 * c.p("intensity"))
                          .gate({ 1, 0, 1, 1, 0, 1, 0, 0 }, c.p("subdivision"), 1.0, 2.0).place(0, 0.5).fade(0.3, 12);
                  });

                d("Stuttered Vocal-Like Texture", OneShot(), "A sustained vowel tone whose buffer is repeated in 50-90 ms slices: a stuck, stammering voice.",
                  {"vocal-like", "stutter", "formant", "repeat"}, {"duration=2", "pitch=52", "intensity=0.7", "brightness=0.5"},
                  [](Rc r, Cc c) {
                      r.add("voice").formant(Traj(0).to(1.0, 3.0, Interp::Smooth), Traj::linear(c.p("pitch"), c.p("pitch") + 3)).shift(Traj(c.p("brightness") * 6.0 - 3.0)).stutter(0.05 + 0.04 * (1.0 - c.p("intensity")), 3, 0.5 + 0.4 * c.p("intensity"), 0.1, 1.0)
                          .shape(Traj(1.0).to(0.85, 0.9).to(1.0, 0.01, Interp::Exp)).place(0, 0.5).fade(1, 12);
                  });

                d("Synthetic Inhale", OneShot(), "A breath drawn in: air rushing past the teeth, rising as the lungs fill, and cut off by a small catch in the throat.",
                  {"breath", "inhale", "whisper", "formant"}, {"duration=1.1", "pitch=52", "brightness=0.6", "width=0.6"},
                  [](Rc r, Cc c) {
                      const double b = c.p("brightness"), w = c.p("width"), k = semis_to_ratio(0.15 * (c.p("pitch") - 52.0) + 4.0 * (b - 0.6)); room(r, 3, 0.2, 0.08, 0.5); auto open = breath_tract(0.1), shut = breath_tract(0.9); for (auto& f : open) f.hz *= 1.08 * k; for (auto& f : shut) f.hz *= k;
                      const Traj env = Traj(0.01).to(0.15, 0.35, Interp::Smooth).to(0.75, 1.0, Interp::Smooth).to(0.86, 0.5, Interp::Exp).to(1.0, 0.003, Interp::Exp);
                      r.add("inhale").voice(open, c.p("pitch")).mouth(shut, Traj(0.0).to(0.8, 1.0, Interp::Smooth)).folds(0.3, 0.0, 1.0, c.lg(b, 5500, 11000)).hp(300).flutter(23, 4).shape(env).gain(1.0).place(0, 0.3 * w).fade(8, 15);
                      r.add("teeth").noise(NoiseColor::White).bp(Traj(4200 * k).to(0.8, 6000 * k), 1.0).flutter(26, 6).shape(env).gain(0.15).place(0, 0.4 * w);
                      r.add("catch").noise(NoiseColor::Pink).bp(1200, 1).shape(env_hit(0.05, 0.001)).at(0.88 * c.duration).len(0.04).gain(0.08);
                  });

                d("Synthetic Exhale", OneShot(), "A breath let go: a quick start, then a long, uneven stream of air that sinks as the lungs empty.",
                  {"breath", "exhale", "whisper", "formant"}, {"duration=1.6", "pitch=48", "brightness=0.5", "width=0.6"},
                  [](Rc r, Cc c) {
                      const double b = c.p("brightness"), w = c.p("width"), k = semis_to_ratio(0.15 * (c.p("pitch") - 48.0) + 4.0 * (b - 0.5)); room(r, 3, 0.2, 0.08, 0.5); auto open = breath_tract(0.25), shut = breath_tract(1.0); for (auto& f : open) f.hz *= 0.95 * k; for (auto& f : shut) f.hz *= 0.85 * k;
                      const Traj env = Traj(0.01).to(0.1, 1.0, Interp::Smooth).to(0.4, 0.5).to(0.75, 0.15, Interp::Exp).to(1.0, 0.002, Interp::Exp);
                      r.add("exhale").voice(open, c.p("pitch")).mouth(shut, Traj(1.0).to(1.0, 0.0, Interp::Smooth)).folds(0.3, 0.0, 1.0, Traj(c.lg(b, 5000, 9500)).to(1.0, 3000, Interp::Exp)).flutter(15, 4).flutter(5, 2.5).shape(env).gain(1.0).place(0, 0.3 * w).fade(6, 40);
                      r.add("chest").noise(NoiseColor::Pink).bp(Traj(520 * k).to(1.0, 300 * k), 1.1).flutter(21, 6).shape(env).gain(0.28).place(0, 0.2 * w);
                  });

                d("Formant Glitch", OneShot(), "A voiced formant tone with random vowel jumps, bit reduction and dropouts: a broken speech-synthesis fragment.",
                  {"vocal-like", "glitch", "formant", "crushed"}, {"duration=1.4", "pitch=57", "bits=6", "intensity=0.7"},
                  [](Rc r, Cc c) {
                      Rng g = c.rng(6);
                      r.add("voice").formant(random_stairs(g, 10, 0, 4, false), random_stairs(g, 6, c.p("pitch") - 5, c.p("pitch") + 5)).crush(c.p("bits"), 2.0 + 4.0 * c.p("intensity")).dropout(8.0 + 12.0 * c.p("intensity"), 8, 40, 1.0)
                          .shape(Traj(1.0).to(0.8, 0.9).to(1.0, 0.005, Interp::Exp)).place(0, 0.5).fade(0.3, 12);
                  });

                d("Vowel Sweep", Evolving(), "A voiced tone that glides up through all five vowels and back, with a slight pitch lift in the middle.",
                  {"vocal-like", "vowel", "sweep", "formant"}, {"duration=3", "pitch=52", "range=5", "brightness=0.5"},
                  [](Rc r, Cc c) {
                      r.add("voice").formant(Traj(0).to(0.5, 4, Interp::Smooth).to(1.0, 0, Interp::Smooth), Traj(c.p("pitch")).to(0.5, c.p("pitch") + c.p("range"), Interp::Smooth).to(1.0, c.p("pitch"), Interp::Smooth))
                          .shift(Traj(c.p("brightness") * 5.0 - 2.0)).shape(Traj(0.001).to(0.1, 1.0, Interp::Smooth).to(0.9, 1.0).to(1.0, 0.001, Interp::Smooth)).place(0, 0.4).fade(5, 12);
                  });

                d("Vocal-Like Impact", OneShot(), "A low 'oh' that drops in pitch with a noise breath on the attack and a reverb tail: a hit with a human-ish body.",
                  {"vocal-like", "impact", "formant", "low"}, {"duration=1.4", "tail=1.5", "pitch=45", "intensity=0.6", "brightness=0.5"},
                  [](Rc r, Cc c) {
                      r.add("voice").formant(Traj(3).to(1.0, 4.0), Traj::linear(c.p("pitch") + 7, c.p("pitch") - 3)).shift(Traj(c.p("brightness") * 4.0 - 2.0)).drive(1.5 + 3.0 * c.p("intensity")).shape(env_hit(0.01, 0.002)).len(c.duration).ring(c.p("tail"))
                          .reverb(1.5 + c.p("tail"), 0.5, 0.5).place(0, 0.6).fade(1, 20);
                      r.add("breath").formant(Traj(1), c.p("pitch") + 12, 1.0).shape(env_hit(0.005, 0.002)).len(0.25).gain(0.5).place(0, 1).fade(0.5, 10);
                  });

                d("Breath Rhythm", Sustained(), "Someone breathing on every beat division, in and out in turn, each breath a little different: a rhythmic panting texture.",
                  {"breath", "rhythmic", "whisper", "tempo-sync"}, {"duration=4", "pitch=50", "subdivision=0.5", "brightness=0.6", "width=0.8"},
                  [](Rc r, Cc c) {
                      const double step = c.beats(c.p("subdivision")), b = c.p("brightness"), w = c.p("width"), k = semis_to_ratio(0.15 * (c.p("pitch") - 50.0) + 4.0 * (b - 0.6)); room(r, 4, 0.25, 0.1, 0.5);
                      Hits in, out; int n = 0; for (double x = 0.0; n == 0 || (x + step * 0.5 < c.duration && n < 2000); x += step, ++n) (n % 2 ? out : in).push_back(x / c.duration);
                      auto breaths = [&](const std::string& name, const Hits& t, double closed, double top, double level) {
                          if (t.empty()) return;
                          auto tract = breath_tract(closed); for (auto& f : tract) f.hz *= k; const double dec = std::max(60.0, step * 900.0), att = std::max(8.0, step * 260.0);
                          r.add(name).voice(tract, c.p("pitch")).folds(0.3, 0.0, 1.0, top).flutter(17, 4).pulses_at(t, dec, att).gain(level).place(0, 0.3 * w).fade(4, 20);
                          r.add(name + "_edge").noise(NoiseColor::White).bp(4800 * k, 0.8).flutter(24, 6).pulses_at(t, dec * 0.8, att).gain(0.12 * level).place(0, 0.5 * w).fade(4, 20);
                      };
                      breaths("in", in, 0.8, c.lg(b, 5500, 11000), 0.8); breaths("out", out, 0.15, c.lg(b, 3500, 7500), 1.0);
                  });

                d("Pitch-Granulated Vocal-Like Texture", Sustained(), "Tiny grains of a sung vowel tone scattered across pitch and position: a shimmering, choir-like granular cloud.",
                  {"vocal-like", "granular", "choir-like", "texture"}, {"duration=6", "pitch=57", "density=0.6", "spread=0.5", "width=1"},
                  [](Rc r, Cc c) {
                      r.add("cloud").grain(GrainSource::Vowel, 25 + 110 * c.p("density"), Traj::linear(25, 70), c.p("pitch")).scatter(0.3 + 7.0 * c.p("spread"), 0.9).grain_pos(Traj::linear(0.0, 0.6))
                          .shape(Traj(0.001).to(0.15, 1.0, Interp::Smooth).to(0.85, 1.0).to(1.0, 0.001, Interp::Smooth)).place(0, c.p("width")).fade(5, 12);
                  });

                d("Synthetic Gasp", OneShot(), "A sharp intake of breath: air rushing in through an open mouth, with a trace of voice in it and a catch at the end.",
                  {"breath", "gasp", "whisper", "sharp"}, {"duration=0.55", "pitch=60", "brightness=0.7", "width=0.5"},
                  [](Rc r, Cc c) {
                      const double p = c.p("pitch") - 60.0, k = 4.0 * (c.p("brightness") - 0.7) + 0.2 * p, w = c.p("width"); room(r, 4, 0.3, 0.1, 0.5);
                      r.add("air").voice({ {560,200,0.7}, {1350,200,1}, {2500,300,1}, {3500,400,0.7}, {5200,900,0.45} }, 60 + p).mouth({ {400,200,0.7}, {1700,250,1}, {2500,300,0.8}, {3400,400,0.5}, {5000,900,0.3} }, Traj(0.0).to(0.6, 1.0, Interp::Smooth)).shift(k).folds(0.3, 0.0, 1.0, 8000).hp(350).flutter(26, 5).shape(Traj(0.01).to(0.3, 0.6, Interp::Smooth).to(0.62, 1.0).to(0.8, 0.3, Interp::Exp).to(1.0, 0.002, Interp::Exp)).len(0.9 * c.duration).gain(1.0).place(0, 0.25 * w);
                      r.add("voiced").voice({ {600,150,1}, {1400,180,0.6}, {2600,280,0.35}, {3600,400,0.15} }, Traj(66 + p).to(0.6, 75 + p, Interp::Smooth).to(1.0, 72 + p)).shift(k).folds(0.5, 0.3, 0.5, 4000).shape(Traj(0.01).to(0.4, 0.6, Interp::Smooth).to(0.65, 1.0).to(1.0, 0.002, Interp::Exp)).at(0.08 * c.duration).len(0.7 * c.duration).gain(0.18);
                      r.add("catch").noise(NoiseColor::Pink).bp(1200, 1).shape(env_hit(0.05, 0.001)).at(0.82 * c.duration).len(0.04).gain(0.12);
                  });

                d("Vocal Texture Tail", OneShot(), "A short voiced 'ah' that dissolves into a long whispered, reverberant tail.",
                  {"vocal-like", "tail", "reverb", "whisper"}, {"duration=1", "tail=4", "pitch=55", "brightness=0.5", "width=1"},
                  [](Rc r, Cc c) {
                      r.add("voice").formant(Traj(0).to(1.0, 3.0), c.p("pitch"), 0.0).shape(Traj(0.001).to(0.1, 1.0, Interp::Smooth).to(1.0, 0.002, Interp::Exp)).len(c.duration).ring(c.p("tail")).reverb(1.5 + c.p("tail"), 0.6, 1.2)
                          .place(0, c.p("width")).fade(2, 25);
                      r.add("whisper").formant(Traj(0).to(1.0, 3.0), c.p("pitch"), 1.0).shape(Traj(0.01).to(0.3, 0.8, Interp::Smooth).to(1.0, 0.001, Interp::Exp)).len(c.duration).ring(c.p("tail")).reverb(1.5 + c.p("tail"), 0.6, 1.5)
                          .gain(0.4).place(0, 1).fade(2, 25);
                  });
            }
        }
    }
}
