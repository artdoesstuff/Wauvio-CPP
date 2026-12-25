#pragma once
#include "natural_helpers.hpp"

namespace wauvio {
    namespace sfx {
        namespace presets {
            inline void register_impacts(Registry& R) {
                Def d{R, Category::Impacts};

                d("Cinematic Impact", OneShot(), "A deep slam with real weight: the ground giving way, a hard contact, and air and dust rolling off into a big space. The standard trailer hit.",
                  {"impact", "cinematic", "boom", "trailer"}, {"duration=2.5", "tail=2.5", "body=0.8", "sub=0.8", "transient=0.7", "brightness=0.6"},
                  [](Rc r, Cc c) {
                      const double b = c.p("brightness"), t = c.p("tail"); r.punch = 1.7; room(r, 70, 1.4 + 0.55 * t, 0.38, 0.6, t);
                      slam(r, 0.0, 32, c.duration, c.p("sub"), c.p("body"), c.p("transient"), b); aftermath(r, 0.0, c.duration + 0.3 * t, b, 0.8);
                      r.add("metal").hit(tuned(objects::plate(), -9, 1.8)).vary(0.6).strike(5).gain(0.16 * c.p("body")).place(0, 0.4).room_send(2.0).fade(1, 500);
                  });

                d("Sub Drop", OneShot(), "A pure sine falling from a low note to sub-bass with a gentle saturation; weight without any noise.",
                  {"sub", "drop", "bass", "weight"}, {"duration=2.2", "pitch=40", "range=24", "intensity=0.4"},
                  [](Rc r, Cc c) {
                      r.add("sine").osc(Wave::Sine, Traj(c.p("pitch") + c.p("range")).to(0.3, c.p("pitch"), Interp::Exp).to(1.0, c.p("pitch") - 5)).drive(1.0 + 3.0 * c.p("intensity"), DriveP::Tanh)
                          .lp(400).shape(Traj(1.0).to(0.2, 0.8).to(1.0, 0.002, Interp::Exp)).fade(0.5, 25);
                  });

                d("Reverse Impact", OneShot(), "A full cinematic hit rendered forwards and then reversed: the tail swells and the hit lands at the very end.",
                  {"impact", "reverse", "swell", "transition"}, {"duration=2.5", "tail=2", "body=0.8", "sub=0.7", "transient=0.7"},
                  [](Rc r, Cc c) {
                      const double t = c.p("tail"); r.punch = 1.7; const double ring = clampd(t, 0.1, 4.0); room(r, 60, ring, 0.5, 0.5, std::max(t, ring));
                      slam(r, 0.0, 34, c.duration, c.p("sub"), c.p("body"), c.p("transient"), 0.6); aftermath(r, 0.0, c.duration, 0.6, 1.0);
                      r.reverse_all = true; r.fade_in_ms = 4.0; r.fade_out_ms = 2.0;
                  }, true);

                d("Reverse Swell", Evolving(), "A chord pad and bright noise built from a decaying reverb tail reversed; slow and tonal rather than a hit.",
                  {"reverse", "swell", "pad", "tonal"}, {"duration=3.5", "pitch=52", "chord=1", "brightness=0.6", "width=0.9"},
                  [](Rc r, Cc c) {
                      r.add("pad").additive(c.p("pitch"), c.chord_notes(), 8, 1.3).shape(env_hit(0.02, 0.01)).len(0.6).ring(std::max(0.0, c.duration - 0.6)).reverb(3.5, 0.4, 1.5).reverse().place(0, c.p("width")).gain(0.9).fade(2, 3);
                      r.add("air").noise(NoiseColor::White).hp(2500).lp(c.lg(c.p("brightness"), 5000, 16000)).shape(env_hit(0.01, 0.01)).len(0.4).ring(std::max(0.0, c.duration - 0.4)).reverb(3.0, 0.3, 1.2).reverse().gain(0.4).place(0, 1).fade(2, 3);
                  }, true);

                d("Transition Hit", OneShot(), "A short mid-focused whoosh-and-thump: band-passed noise and a falling saw, tuned for scene cuts.",
                  {"transition", "hit", "whoosh", "short"}, {"duration=0.9", "tail=0.5", "intensity=0.6", "brightness=0.6"},
                  [](Rc r, Cc c) {
                      r.add("noise").noise(NoiseColor::White).bp(Traj::exp(c.lg(c.p("brightness"), 1800, 6000), 350), 1.0 + 2.0 * c.p("intensity"), 4).shape(env_hit(0.01, 0.002)).ring(c.p("tail")).reverb(0.7, 0.4, 0.5).place(0, 0.9).fade(0.3, 8);
                      r.add("thump").osc(Wave::Saw, Traj::linear(60, 36)).drive(2.0 + 3.0 * c.p("intensity")).lp(600).shape(env_hit(0.004, 0.002)).len(0.5).gain(0.9).fade(0.3, 8);
                  });

                d("Noise Burst", OneShot(), "A very short burst of high-passed white noise with an instant attack: a hit with no body.",
                  {"burst", "noise", "short", "click"}, {"duration=0.25", "brightness=0.7", "decay=0.4", "width=0.7"},
                  [](Rc r, Cc c) {
                      r.add("noise").noise(NoiseColor::White).hp(c.lg(c.p("brightness"), 300, 3000)).shape(Traj(1.0).to(1.0, 0.0008, Interp::Exp)).place(0, c.p("width")).fade(0.05, 4)
                          .len(0.04 + 0.2 * c.p("decay"));
                  });

                d("Bass Impact", OneShot(), "A punchy kick-like hit: a fast sine dive with a saturated saw layer and a tight noise click.",
                  {"impact", "bass", "punch", "kick-like"}, {"duration=1.3", "pitch=36", "intensity=0.7", "transient=0.6", "sub=0.8"},
                  [](Rc r, Cc c) {
                      r.add("dive").osc(Wave::Sine, Traj::pitch_hz(170, midi_to_hz(c.p("pitch")), Interp::Exp)).drive(1.5 + 4.0 * c.p("intensity")).shape(Traj(1.0).to(0.1, 0.9).to(1.0, 0.002, Interp::Exp)).gain(0.5 + 0.5 * c.p("sub")).fade(0.2, 15);
                      r.add("saw").osc(Wave::Saw, Traj::linear(c.p("pitch") + 12, c.p("pitch"))).drive(3.0).lp(Traj::exp(1800, 150)).shape(env_hit(0.002, 0.002)).len(0.4).gain(0.6).fade(0.2, 15);
                      r.add("click").noise(NoiseColor::White).bp(2500, 1.0).shape(env_hit(0.001, 0.001)).len(0.03).gain(0.6 * c.p("transient")).fade(0.05, 3);
                  });

                d("Tail-Out", OneShot(), "A tiny click that excites a long, darkening reverb tail: mostly tail, for ending a section.",
                  {"tail", "reverb", "decay", "end"}, {"duration=0.4", "tail=4", "brightness=0.6", "width=1"},
                  [](Rc r, Cc c) {
                      r.add("click").noise(NoiseColor::White).lp(c.lg(c.p("brightness"), 2500, 12000)).shape(env_hit(0.002, 0.001)).len(0.12).ring(c.p("tail")).reverb(1.0 + c.p("tail") * 0.9, 0.7, 1.4)
                          .lp(Traj::exp(9000, 400), 0.7).place(0, c.p("width")).fade(0.1, 40);
                  });

                d("Transition Decay", OneShot(), "A filtered saw-chord stab whose cutoff closes while echoes repeat and fade: a decaying hand-off between sections.",
                  {"transition", "stab", "echo", "decay"}, {"duration=1.8", "tail=1.2", "pitch=48", "chord=1", "brightness=0.6"},
                  [](Rc r, Cc c) {
                      r.add("chord").additive(c.p("pitch"), c.chord_notes(), 10, 1.0).lp(Traj::exp(c.lg(c.p("brightness"), 2500, 9000), 250), 1.5, 4).shape(env_hit(0.004, 0.002)).len(c.duration).ring(c.p("tail"))
                          .echo(0.28, 0.55, 0.9, 0.5).place(0, 0.7).fade(0.5, 20);
                  });

                d("Layered Impact", OneShot(), "Separate layers (contact, body, metal, ground and the air afterwards) so each part of the hit can be balanced on its own.",
                  {"impact", "layered", "heavy", "cinematic"}, {"duration=2.2", "tail=1.8", "transient=0.8", "body=0.9", "sub=0.9", "brightness=0.6", "intensity=0.6"},
                  [](Rc r, Cc c) {
                      const double b = c.p("brightness"), i = c.p("intensity"), t = c.p("tail"); r.punch = 1.4 + i; room(r, 55, 1.2 + 0.5 * t, 0.34, 0.6, t);
                      slam(r, 0.0, 30, c.duration, c.p("sub"), c.p("body"), c.p("transient"), b);
                      r.add("mid").hit(tuned(objects::door(), -8, 2.0), { 0.0, 0.018 }).hit_levels({ 1.0, 0.5 }).vary(0.6).strike(1.0).drive(1.2 + 2.0 * i).gain(0.6 * c.p("body")).place(0, 0.3);
                      r.add("metal").hit(tuned(objects::plate(), -5, 1.2)).vary(0.7).strike(2).gain(0.12 + 0.3 * i).place(0, 0.4).fade(0.5, 400);
                      aftermath(r, 0.0, c.duration + 0.3 * t, b, 0.9);
                  });

                d("Metallic Impact", OneShot(), "A big sheet of metal struck hard: a dense, uneven clang over a low thud, with a long gong-like ring.",
                  {"impact", "metallic", "gong", "inharmonic"}, {"duration=2.5", "pitch=40", "decay=0.6", "intensity=0.6", "brightness=0.6"},
                  [](Rc r, Cc c) {
                      const double p = c.p("pitch") - 40.0, d = c.p("decay"), i = c.p("intensity"), b = c.p("brightness"); r.punch = 1.3 + i; room(r, 40, 1.6, 0.26, 0.5);
                      r.add("sheet").hit(tuned(objects::plate(), p - 2, 1.0 + 4.0 * d, 3.0 * (b - 0.5)), { 0.0, 0.006 }).hit_levels({ 1.0, 0.4 }).vary(0.6).strike(0.6).gain(1.0).place(0, 0.5).fade(0.2, 400);
                      r.add("gong").modal({ {1,2.4,1}, {1.47,2.0,0.8}, {1.98,1.7,0.7}, {2.42,1.4,0.6}, {2.89,1.1,0.5}, {3.51,0.8,0.4}, {4.12,0.6,0.35}, {5.6,0.4,0.25} }, c.p("pitch") + 12, { 0.0 }).vary(0.7, 8).decay_scale(0.5 + 1.4 * d).strike(5).gain(0.5).place(0, 0.3).fade(0.5, 400);
                      r.add("clang").hit(tuned(objects::blade(), p - 5, 0.4, 2.0 * (b - 0.5)), { 0.0, 0.004 }).vary(0.8).len(0.8).gain(0.15 + 0.4 * i).place(0.1, 0.3);
                      slam(r, 0.0, midi_to_hz(c.p("pitch") - 5), 0.8, 0.5, 0.6, 0.3, b);
                  });

                d("Orchestral-Style Synthetic Hit", OneShot(), "A full orchestra stab: brass on the chosen chord, strings on top, timpani and bass drum below, and a cymbal ringing over it.",
                  {"impact", "orchestral", "stab", "brass-like"}, {"duration=1.6", "pitch=48", "chord=4", "brightness=0.7", "intensity=0.6"},
                  [](Rc r, Cc c) {
                      const double p = c.p("pitch"), b = c.p("brightness"), i = c.p("intensity"); const auto ch = c.chord_notes(); r.punch = 1.3 + 0.6 * i; room(r, 45, 1.7, 0.34, 0.45);
                      const Traj env = Traj(0.05).to(0.03, 1.0).to(0.2, 0.55, Interp::Exp).to(0.45, 0.12, Interp::Exp).to(1.0, 0.002, Interp::Exp);
                      for (size_t k = 0; k < ch.size() && k < 5; ++k) { brass(r, "brass" + std::to_string(k) + "_", p + ch[k], 2, 0.0, c.duration, env, c.lg(b, 1500, 5200), 1.3 + 2.0 * i, 0.34, 0.8); bowed(r, "strings" + std::to_string(k), p + 12 + ch[k], 4, env, 0.0, 0.0, 0.5, 0.18, -0.5 + 0.25 * static_cast<double>(k), 0.4, k); }
                      r.add("timpani").modal({ {1,0.9,1}, {1.504,0.7,0.6}, {1.98,0.5,0.4}, {2.44,0.35,0.3}, {2.9,0.25,0.2} }, p - 12, { 0.0 }).vary(0.4, 3).strike(5).gain(0.7).fade(0.3, 100);
                      r.add("bass_drum").hit({ { {40,0,260}, {75,-1,230}, {150,-5,140}, {330,-11,70}, {900,-19,30}, {3000,-30,10} }, 6, 0.45 }).strike(3).gain(0.6);
                      r.add("cymbal").hit(tuned(objects::cymbal(), 0, 0.8, b), { 0.0, 0.004 }).vary(0.4).gain(0.12 + 0.2 * b).place(0, 0.7).fade(0.3, 400);
                  });

                d("Granular Impact", OneShot(), "Something heavy bursting apart: a dense spray of fragments that thins out to a few last pieces, over a low thump.",
                  {"impact", "granular", "cloud", "debris"}, {"duration=1.8", "density=0.7", "brightness=0.6", "intensity=0.6", "sub=0.6"},
                  [](Rc r, Cc c) {
                      const double b = c.p("brightness"), d = c.p("density"), i = c.p("intensity"); Rng g = c.rng(1); r.punch = 1.7; room(r, 18, 0.6, 0.16, 0.5);
                      r.add("burst").particles(ParticleKind::Crackle, Traj(2500.0 + 6000.0 * d).to(0.2, 600.0 + 900.0 * d, Interp::Exp).to(1.0, 10, Interp::Exp), 500, c.lg(b, 3500, 11000)).events(0.8, 9, 1.6, 0.3).shape(Traj(0.7).to(0.03, 1.0).to(0.3, 0.35, Interp::Exp).to(1.0, 0.03, Interp::Exp)).gain(0.8).place(0, 1.0).fade(0.2, 60); r.layers.back().src.event_q = 1.8;
                      clatter(r, "pieces", tuned(objects::stone(), 2, 1.5, 2.0 * b - 1.0), 14 + static_cast<int>(40.0 * d), 0.02, 0.95, 0.0, 0.0, c.duration, 0.3 + 0.4 * i, 1.0, g);
                      clatter(r, "bits", tuned(objects::block(), 8, 0.6), 10 + static_cast<int>(26.0 * d), 0.05, 0.92, 0.0, 0.0, c.duration, 0.15 + 0.3 * i, 1.0, g);
                      slam(r, 0.0, 38, 0.8, 0.8 * c.p("sub") + 0.1, 0.6, 0.6, b);
                  });

                d("Dissonant Impact", OneShot(), "A tritone-and-semitone stack of saws with FM noise, driven hard, then a reverb decay: an unsettling hit.",
                  {"impact", "dissonant", "tritone", "horror"}, {"duration=2", "tail=1.5", "pitch=40", "intensity=0.7", "brightness=0.5"},
                  [](Rc r, Cc c) {
                      r.add("stack").additive(c.p("pitch"), { 0.0, 1.0, 6.0, 7.0, 13.0 }, 12, 1.0).spread(Traj(30)).drive(2.0 + 4.0 * c.p("intensity")).lp(Traj::exp(c.lg(c.p("brightness"), 2500, 8000), 300), 1.0, 4)
                          .shape(env_hit(0.002, 0.002)).len(c.duration).ring(c.p("tail")).reverb(1.5 + c.p("tail"), 0.5, 0.6).place(0, 0.6).fade(0.3, 25);
                      r.add("fm").osc(Wave::Sine, c.p("pitch") + 12).fm(Traj(6.0 * c.p("intensity") + 1.0), 1.41).shape(env_hit(0.002, 0.002)).len(0.9).gain(0.5).fade(0.2, 15);
                  });

                d("Low Boom", OneShot(), "A very low, slowly decaying sine with a slight pitch drop and soft clipping, band-limited to the bottom octaves.",
                  {"boom", "low", "sub", "slow"}, {"duration=3.2", "pitch=28", "intensity=0.5", "decay=0.7"},
                  [](Rc r, Cc c) {
                      r.add("boom").osc(Wave::Sine, Traj(c.p("pitch") + 5).to(0.2, c.p("pitch"), Interp::Exp)).drive(1.5 + 3.0 * c.p("intensity")).lp(220, 0.707, 4)
                          .shape(Traj(1.0).to(0.05, 1.0).to(1.0, 0.002 + 0.02 * (1.0 - c.p("decay")), Interp::Exp)).fade(2, 40);
                  });

                d("Upsweep Impact", Evolving(), "Air and a deep resonance rushing up to the exact moment a heavy hit lands: the build and the impact in one effect.",
                  {"impact", "upsweep", "transition", "build"}, {"duration=3.5", "tail=1.5", "brightness=0.7", "transient=0.7", "sub=0.8", "body=0.7"},
                  [](Rc r, Cc c) {
                      const double b = c.p("brightness"), t = c.p("tail"), at = c.duration * 0.78; r.punch = 1.5; room(r, 60, 1.0 + 0.6 * t, 0.32, 0.6, t);
                      r.add("rush").noise(NoiseColor::Pink).bp(Traj::exp(180, c.lg(b, 2200, 6500)), 0.9, 4).flutter(12, 5).shape(Traj::exp(0.03, 1.0)).len(at).gain(0.8).place(0, 0.9).fade(5, 4);
                      r.add("grain").particles(ParticleKind::Crackle, Traj::exp(300, 7000), 900, c.lg(b, 5000, 12000)).events(0.5, 3, 1.6, 0.1).shape(Traj::exp(0.02, 1.0)).len(at).gain(0.35).place(0, 1.0).fade(5, 4);
                      r.add("tone").additive(Traj::linear(40, 76), { 0.0, 7.0 }, 14, 0.9).wander(0.3, 7).lp(Traj::exp(300, 6000), 0.9, 4).flutter(9, 4).shape(Traj::exp(0.05, 0.8)).len(at).gain(0.35).place(0, 0.4).fade(5, 4);
                      slam(r, at, 32, c.duration - at + 0.4, c.p("sub"), c.p("body"), c.p("transient"), b); aftermath(r, at, c.duration - at + 0.5 * t, b, 0.8);
                  });
            }
        }
    }
}