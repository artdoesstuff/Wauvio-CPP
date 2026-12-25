#pragma once
#include "natural_helpers.hpp"

namespace wauvio {
    namespace sfx {
        namespace presets {
            inline void register_action(Registry& R) {
                Def d{R, Category::Action};

                d("Pistol Shot", OneShot(), "A handgun: a sharp crack, a light thump and a short bark of room reflections.",
                  {"gun", "pistol", "shot", "weapon"}, {"duration=0.6", "tail=0.6", "body=0.6"},
                  [](Rc r, Cc c) {
                      r.punch = 1.8; room(r, 24, 0.35 + 0.58 * c.p("tail"), 0.22, 0.55, c.p("tail")); shot(r, 0.0, 0.12, c.p("body"));
                      r.add("slide").hit(tuned(objects::latch(), 7), { 0.0, 0.5, 0.56 }).hit_levels({ 0.6, 1.0, 0.4 }).vary(0.9).at(0.045).len(0.14).gain(0.14);
                      r.add("shell").modal({ {1,0.12,1}, {1.72,0.09,0.7}, {2.9,0.05,0.4} }, 104, { 0.0, 0.42, 0.7 }).hit_notes({ 0, 0.4, -0.3 }).hit_jitter(0.02, 0.6).vary(1.0, 9).strike(0.4).at(0.36).len(0.24).gain(0.025).place(0.4, 0.0);
                  });

                d("Rifle Shot", OneShot(), "A rifle: a harder crack, a deeper punch and a long echo rolling off into the distance.",
                  {"gun", "rifle", "shot", "weapon"}, {"duration=1", "tail=1.5", "body=0.8"},
                  [](Rc r, Cc c) {
                      const double t = c.p("tail"); r.punch = 1.2; room(r, 90, 1.0 + 0.4 * t, 0.26, 0.65, t); shot(r, 0.0, 0.42, c.p("body"));
                      r.add("bolt").hit(tuned(objects::latch(), 4), { 0.0, 0.6 }).hit_levels({ 0.7, 1.0 }).vary(0.9).at(0.06).len(0.16).gain(0.1);
                      r.add("hills").noise(NoiseColor::Pink).lp(Traj::exp(1700, 260)).flutter(6, 9).shape(Traj(0.02).to(0.12, 1.0, Interp::Smooth).to(0.4, 0.4).to(0.55, 0.55, Interp::Smooth).to(1.0, 0.002, Interp::Exp)).at(0.2).len(c.duration + 0.5 * t).gain(0.13).place(0, 1.0).fade(20, 80);
                  });

                d("Shotgun Blast", OneShot(), "A big, wide boom: a thick burst of noise and a heavy low thump with a blooming tail.",
                  {"gun", "shotgun", "blast", "weapon"}, {"duration=1.2", "tail=1.4", "body=1"},
                  [](Rc r, Cc c) {
                      const double t = c.p("tail"); r.punch = 1.2; room(r, 45, 0.9 + 0.3 * t, 0.26, 0.6, t); shot(r, 0.0, 0.62, c.p("body"));
                      r.add("pellets").particles(ParticleKind::Crackle, Traj(5000).to(1.0, 200, Interp::Exp), 700, 8000).events(1, 6, 1.4, 0.3).drive(2.0).shape(Traj(1.0).to(1.0, 0.01, Interp::Exp)).len(0.18).gain(0.45).place(0, 0.9);
                      r.add("pump").hit(tuned(objects::latch(), 0, 1.2), { 0.0, 0.08, 0.52, 0.6 }).hit_levels({ 0.8, 0.4, 1.0, 0.5 }).hit_notes({ 2, 5, -2, 1 }).vary(0.9).at(0.62).len(0.4).gain(0.13);
                      r.add("slide").particles(ParticleKind::Crackle, Traj(700).to(1.0, 1200), 900, 5000).events(0.6, 3, 1.8, 0.3).through(objects::latch(), 0.7).pulses_at({ 0.02, 0.52 }, 210, 30).at(0.6).len(0.42).gain(0.06);
                  });

                d("Explosion", OneShot(), "A solid blast: a bright crack, a huge low thump, a rolling roar and debris pattering down.",
                  {"explosion", "blast", "boom", "bomb"}, {"duration=3", "tail=2.5", "intensity=0.8", "brightness=0.6"},
                  [](Rc r, Cc c) {
                      const double t = c.p("tail"), i = c.p("intensity"); r.punch = 1.6; room(r, 70, 1.1 + 0.35 * t, 0.26, 0.7, t);
                      blast(r, 0.0, std::min(c.duration, 0.75 * c.duration + 0.6), i, c.p("brightness"), 29, 0.4 + 0.6 * i);
                  });

                d("Big Explosion", OneShot(), "A massive detonation: a long, deep, shuddering blast that shakes the whole sound field.",
                  {"explosion", "huge", "blast", "nuke"}, {"duration=5", "tail=4", "intensity=0.9", "brightness=0.5"},
                  [](Rc r, Cc c) {
                      const double t = c.p("tail"), i = c.p("intensity"); r.punch = 1.8; room(r, 130, 1.5 + 0.4 * t, 0.32, 0.75, t);
                      blast(r, 0.0, c.duration, 1.2 * i, c.p("brightness"), 23, 1.0);
                      r.add("second").noise(NoiseColor::Pink).lp(Traj::exp(1800, 120)).flutter(9, 8).shape(Traj(0.02).to(0.05, 1.0, Interp::Smooth).to(1.0, 0.002, Interp::Exp)).drive(2.0).at(0.42).len(c.duration * 0.7).gain(0.5 * i).place(0, 0.9).fade(5, 80);
                      r.add("quake").noise(NoiseColor::Brown).lp(58).flutter(7, 8).shape(Traj(0.03).to(0.06, 1.0, Interp::Smooth).to(0.5, 0.6).to(1.0, 0.004, Interp::Exp)).gain(0.5 + 0.4 * i).fade(10, 200);
                      r.add("collapse").particles(ParticleKind::Crackle, Traj(0).to(0.3, 60).to(0.6, 90).to(1.0, 6), 120, 1100).events(20, 90, 1.8, 0.5).shape(Traj(0.02).to(0.35, 1.0, Interp::Smooth).to(1.0, 0.02, Interp::Exp)).at(0.4).len(c.duration).gain(0.4).place(0, 1.0).fade(20, 200);
                  });

                d("Sword Swing", OneShot(), "A blade cutting the air: a fast, narrow whoosh that sweeps up and away.",
                  {"sword", "swing", "whoosh", "melee"}, {"duration=0.4", "brightness=0.6", "intensity=0.6"},
                  [](Rc r, Cc c) {
                      const double b = c.p("brightness"), i = c.p("intensity"); room(r, 10, 0.3, 0.08, 0.5); r.punch = 1.8; const double top = c.lg(b, 1500, 3600);
                      swish(r, "body", 0.0, c.duration, 320, 0.55 * top, 0.55, 0.9).gain(0.9).place(-0.15, 0.25);
                      swish(r, "edge", 0.0, c.duration, 900, 1.5 * top, 0.55, 2.0 + 3.5 * i).gain(0.35 + 0.4 * i).place(-0.1, 0.2);
                      r.add("hum").noise(NoiseColor::White).bp(Traj(1700).to(0.55, 1.9 * top, Interp::Exp).to(1.0, 1500, Interp::Exp), 14).flutter(30, 6).shape(Traj(0.005).to(0.57, 1.0, Interp::Exp).to(1.0, 0.004, Interp::Exp)).gain(0.12);
                      r.add("sleeve").particles(ParticleKind::Crackle, Traj(1500), 500, 3500).events(0.5, 3, 1.8, 0.4).flutter(30, 9).shape(env_bell(0.35, 0.18)).gain(0.07);
                  });

                d("Sword Clash", OneShot(), "Two blades meeting: a bright, ringing strike of metal on metal with a quick scraping slide.",
                  {"sword", "clash", "metal", "melee"}, {"duration=1.2", "tail=0.8", "pitch=84", "decay=0.5"},
                  [](Rc r, Cc c) {
                      const double p = c.p("pitch") - 84.0, d = 0.5 + c.p("decay"), t = c.p("tail"); r.punch = 1.5; room(r, 18, 0.7, 0.12, 0.45, t);
                      r.add("blade").hit(tuned(objects::blade(), p, d), { 0.0, 0.013, 0.037 }).hit_levels({ 1.0, 0.5, 0.35 }).vary(0.9).ring(t).gain(0.9).place(-0.15, 0.1).fade(0.2, 500);
                      BodyShape other = tuned(objects::blade(), p + 3.4, 0.9 * d); other.dense = 13; r.add("other").hit(other, { 0.002, 0.022 }).hit_levels({ 1.0, 0.6 }).vary(0.9).ring(t).gain(0.7).place(0.2, 0.1).fade(0.2, 500);
                      r.add("clank").hit({ { {150,-8,30}, {350,-1,40}, {800,0,36}, {1800,-2,24}, {4000,-5,14}, {9000,-11,9} }, 9, 0.6 }).len(0.2).gain(0.45);
                      r.add("scrape").particles(ParticleKind::Crackle, Traj(900).to(0.6, 2600).to(1.0, 300), 1500, 11000).events(0.3, 2, 2.0, 0.4).through(tuned(objects::blade(), p), 1.0).bp(Traj::exp(2200, 5200), 0.5).flutter(26, 8).shape(Traj(0.05).to(0.25, 0.7, Interp::Smooth).to(0.8, 1.0).to(1.0, 0.02, Interp::Exp)).at(0.08).len(0.36).ring(0.5).gain(0.3).place(0, 0.35);
                  });

                d("Punch", OneShot(), "A fist landing: a dull, meaty thud with a short body slap on top.",
                  {"punch", "hit", "impact", "fight"}, {"duration=0.3", "intensity=0.7", "pitch=48"},
                  [](Rc r, Cc c) {
                      const double p = c.p("pitch") - 48.0, i = c.p("intensity"); r.punch = 1.2 + 0.9 * i; room(r, 9, 0.3, 0.08, 0.55);
                      r.add("flesh").hit(tuned(objects::flesh(), p)).vary(0.4).strike(1.1 - i).gain(1.0);
                      r.add("knuckles").hit(tuned({ { {250,-6,22}, {600,0,22}, {1300,-1,17}, {2800,-5,12}, {6000,-12,8} }, 9, 0.55 }, 0.5 * p), { 0.003, 0.025 }).hit_levels({ 1.0, 0.5 }).len(0.12).gain(0.15 + 0.45 * i);
                      r.add("cloth").particles(ParticleKind::Crackle, Traj(2500).to(1.0, 200), 400, 3500).events(0.5, 3, 2.0, 0.4).flutter(35, 8).shape(Traj(0.2).to(0.2, 1.0, Interp::Smooth).to(1.0, 0.01, Interp::Exp)).at(0.008).len(0.2).gain(0.09).place(0, 0.2);
                  });

                d("Kick Hit", OneShot(), "A heavy kick or body blow: a deeper thud with a harder slap and a hint of grunt-like weight.",
                  {"kick", "hit", "impact", "fight"}, {"duration=0.4", "intensity=0.8", "pitch=44"},
                  [](Rc r, Cc c) {
                      const double p = c.p("pitch") - 44.0, i = c.p("intensity"); r.punch = 1.4 + i; room(r, 9, 0.35, 0.09, 0.55);
                      r.add("flesh").hit(tuned(objects::flesh(), p - 3, 1.35), { 0.0, 0.03 }).hit_levels({ 1.0, 0.35 }).vary(0.4).strike(1.4 - i).gain(1.0);
                      r.add("shoe").hit(tuned(objects::sole(), 5, 1.2, 1.0)).vary(0.5).len(0.2).gain(0.25 + 0.4 * i);
                      r.add("slap").hit({ { {250,-6,22}, {600,0,22}, {1300,-1,17}, {2800,-5,12}, {6000,-12,8} }, 9, 0.7 }, { 0.004, 0.05 }).hit_levels({ 1.0, 0.4 }).len(0.15).gain(0.15 + 0.35 * i);
                      r.add("breath").voice(breath_tract(0.4), Traj(50 + p).to(1.0, 43 + p)).folds(0.6, 0.4, 0.7, 2500).shape(Traj(0.02).to(0.2, 1.0, Interp::Smooth).to(1.0, 0.004, Interp::Exp)).at(0.02).len(0.16).gain(0.09);
                      r.add("cloth").particles(ParticleKind::Crackle, Traj(3000).to(1.0, 200), 350, 3200).events(0.5, 3, 2.0, 0.4).flutter(35, 8).shape(Traj(0.2).to(0.2, 1.0, Interp::Smooth).to(1.0, 0.01, Interp::Exp)).at(0.01).len(0.26).gain(0.11).place(0, 0.2);
                  });

                d("Arrow Whoosh", OneShot(), "An arrow passing by: a thin, quick whistle of air that sweeps past from one side to the other.",
                  {"arrow", "whoosh", "projectile", "flyby"}, {"duration=0.6", "brightness=0.7"},
                  [](Rc r, Cc c) {
                      const double b = c.p("brightness"); room(r, 25, 0.35, 0.07, 0.6); r.punch = 1.2; r.pass = { 48.0, 2.2, c.duration * 0.45, 0.95, 0.6, 1.1 };
                      r.add("air").noise(NoiseColor::Pink).bp(c.lg(b, 1500, 3000), 0.8).flutter(48, 6).gain(1.0).place(0, 0.2).fade(3, 40);
                      r.add("feathers").particles(ParticleKind::Crackle, Traj(5000), 1500, c.lg(b, 5000, 10500)).events(0.4, 2, 1.6, 0.1).trem(62, 0.55).gain(0.4).place(0, 0.2).fade(3, 40);
                      r.add("shaft").noise(NoiseColor::White).bp(c.lg(b, 2600, 4600), 10).trem(47, 0.4).gain(0.18).fade(3, 40);
                  });

                d("Bow Twang", OneShot(), "A bowstring released: a low, springy twang that rings briefly and fades.",
                  {"bow", "twang", "string", "archery"}, {"duration=0.8", "pitch=48", "decay=0.5"},
                  [](Rc r, Cc c) {
                      const double p = c.p("pitch") - 48.0, d = c.p("decay"); r.punch = 1.4; room(r, 12, 0.4, 0.09, 0.6);
                      r.add("string").hit(tuned({ { {75,-8,80}, {140,0,85}, {280,-2,62}, {560,-5,44}, {1100,-8,30}, {2300,-11,20}, {5000,-18,12}, {11000,-28,7} }, 5, 0.35 }, p, 0.6 + 0.8 * d), { 0.0, 0.006 }).hit_levels({ 1.0, 0.5 }).strike(0.4).gain(0.9);
                      r.add("hum").pluck(Traj(c.p("pitch") + 0.7).to(0.15, c.p("pitch"), Interp::Exp), { 0.0 }, 0.45 + 0.35 * (1.0 - d)).decay_scale(0.25 + 0.5 * d).wander(0.1, 18).trem(23, 0.25).gain(0.4);
                      r.add("limbs").hit(tuned(objects::block(), p - 7, 0.8), { 0.004, 0.05 }).hit_levels({ 1.0, 0.3 }).vary(0.6).gain(0.3);
                      r.add("fingers").hit(objects::skin()).len(0.06).gain(0.16);
                      swish(r, "arrow", 0.01, 0.3, 900, 2600, 0.15, 0.8).gain(0.16);
                  });

                d("Whip Crack", OneShot(), "A whip: an extremely sharp, bright crack with a tiny falling tone from the loop breaking the sound barrier.",
                  {"whip", "crack", "snap", "western"}, {"duration=0.5", "tail=0.4", "brightness=0.8"},
                  [](Rc r, Cc c) {
                      const double b = c.p("brightness"), t = c.p("tail"); r.punch = 2.0; room(r, 45, 0.35 + 0.87 * t, 0.16, 0.5, t); const double at = 0.11;
                      swish(r, "swish", 0.0, at + 0.01, 300, c.lg(b, 1600, 3600), 0.93, 1.0).gain(0.3).place(-0.25, 0.3);
                      r.add("leather").particles(ParticleKind::Crackle, Traj(200).to(1.0, 2600), 500, 4200).events(0.6, 4, 1.8, 0.4).shape(Traj(0.02).to(0.95, 1.0, Interp::Exp).to(1.0, 0.1)).len(at).gain(0.1);
                      r.add("crack").noise(NoiseColor::White).lp(Traj::exp(18000, c.lg(b, 1500, 4200))).hp(350).drive(4.0).shape(env_hit(0.002, 0.0008)).at(at).len(0.035).gain(1.0).fade(0.02, 5);
                      r.add("tip").hit(tuned(objects::skin(), 5, 0.8, 1.0), { 0.0, 0.16 }).hit_levels({ 1.0, 0.45 }).vary(0.8).at(at).len(0.1).gain(0.6);
                      r.add("push").osc(Wave::Sine, Traj::pitch_hz(520, 190, Interp::Exp)).shape(env_hit(0.02, 0.001)).at(at).len(0.03).gain(0.35);
                  });

                d("Cannon Fire", OneShot(), "A big gun going off: a flat, enormous thump, a roaring blast and a long boom rolling away.",
                  {"cannon", "artillery", "boom", "weapon"}, {"duration=2", "tail=2.5", "intensity=0.8"},
                  [](Rc r, Cc c) {
                      const double t = c.p("tail"), i = c.p("intensity"); r.punch = 1.6 + 0.6 * i; room(r, 110, 1.2 + 0.4 * t, 0.32, 0.75, t);
                      shot(r, 0.0, 1.0, 0.5 + 0.6 * i);
                      r.add("fuse").particles(ParticleKind::Crackle, Traj(900), 2500, 9000).events(0.5, 3, 2.0, 0.5).len(0.03).gain(0.12);
                      r.add("roll").noise(NoiseColor::Brown).lp(Traj::exp(520, 85)).flutter(5, 10).shape(Traj(0.05).to(0.06, 1.0, Interp::Smooth).to(1.0, 0.003, Interp::Exp)).at(0.03).len(c.duration + 0.4 * t).gain(0.7).place(0, 0.9).fade(5, 120);
                      r.add("carriage").hit(tuned(objects::door(), -9, 1.4), { 0.06, 0.13, 0.17, 0.26 }).hit_levels({ 1.0, 0.5, 0.6, 0.25 }).vary(0.8).strike(1.5).gain(0.2);
                      r.add("smoke").noise(NoiseColor::Pink).bp(1400, 0.4).flutter(9, 6).shape(Traj(0.05).to(0.08, 1.0, Interp::Smooth).to(1.0, 0.003, Interp::Exp)).at(0.03).gain(0.09).place(0, 0.8);
                  });

                d("Bullet Whiz", OneShot(), "A bullet flying past your head: a very fast, high-pitched zip that drops in pitch as it passes.",
                  {"bullet", "whiz", "flyby", "projectile"}, {"duration=0.35", "pitch=100", "range=16"},
                  [](Rc r, Cc c) {
                      const double p = c.p("pitch"), v = clampd(14.0 * c.p("range"), 40.0, 290.0); r.pass = { v, 1.6, c.duration * 0.42, 0.95, 0.4, 1.0 }; room(r, 30, 0.3, 0.06, 0.6); r.punch = 1.8;
                      r.add("air").noise(NoiseColor::White).bp(midi_to_hz(p) * 1.05, 2.2).flutter(70, 6).gain(0.9).place(0, 0.1).fade(2, 20);
                      r.add("whine").osc(Wave::Saw, Traj(p - 6)).wander(0.8, 45).bp(midi_to_hz(p) * 0.9, 3).trem(88, 0.5).gain(0.35).fade(2, 20);
                      r.add("tear").particles(ParticleKind::Crackle, Traj(9000), 2000, 12000).events(0.3, 1.2, 1.6, 0.1).gain(0.35).place(0, 0.2).fade(2, 20);
                  });

                d("Ricochet", OneShot(), "A bullet glancing off metal: a sharp strike followed by a high, whining falling whine.",
                  {"ricochet", "bullet", "metal", "whine"}, {"duration=0.9", "tail=0.4", "pitch=96", "intensity=0.6"},
                  [](Rc r, Cc c) {
                      const double p = c.p("pitch"), i = c.p("intensity"), t = c.p("tail"); r.punch = 1.5; room(r, 50, 0.45 + 1.12 * t, 0.2, 0.55, t);
                      r.add("strike").hit(tuned(objects::stone(), 0, 1.4, 1.5), { 0.0, 0.02 }).hit_levels({ 1.0, 0.4 }).vary(0.8).len(0.25).gain(1.0);
                      r.add("metal").hit(tuned(objects::plate(), p - 80, 0.35, 1.5)).vary(0.8).len(0.4).gain(0.3);
                      const Traj fall = Traj(p + 1).to(0.15, p - 1, Interp::Smooth).to(0.6, p - 12, Interp::Smooth).to(1.0, p - 24, Interp::Smooth), env = Traj(0.05).to(0.06, 1.0, Interp::Smooth).to(0.4, 0.45).to(1.0, 0.002, Interp::Exp);
                      r.add("whine").osc(Wave::Triangle, fall).fm(0.6 + 1.2 * i, 0.5).wander(0.5, 28).trem(Traj(78).to(1.0, 34, Interp::Exp), 0.55).flutter(30, 6).shape(env).at(0.012).len(c.duration).gain(0.4).place(0.25, 0.1);
                      r.add("air").noise(NoiseColor::White).bp(Traj(midi_to_hz(p)).to(1.0, midi_to_hz(p - 22), Interp::Exp), 5).trem(Traj(78).to(1.0, 34, Interp::Exp), 0.6).shape(env).at(0.012).len(c.duration).gain(0.2).place(0.3, 0.1);
                      r.add("chips").particles(ParticleKind::Crackle, Traj(300).to(1.0, 6), 900, 6500).events(1.5, 8, 1.8, 0.5).shape(Traj::decay(0.05)).at(0.03).len(0.5).gain(0.2).place(0, 0.7); r.layers.back().src.event_q = 2.5;
                  });

                d("Shield Block", OneShot(), "Taking a hit on a shield: a heavy clang with a dull, woody thud underneath.",
                  {"shield", "block", "clang", "defence"}, {"duration=0.8", "pitch=58", "intensity=0.7"},
                  [](Rc r, Cc c) {
                      const double p = c.p("pitch") - 58.0, i = c.p("intensity"); r.punch = 1.3 + 0.8 * i; room(r, 18, 0.7, 0.18, 0.5);
                      r.add("metal").modal({ {1,0.28,1}, {1.38,0.25,0.9}, {1.87,0.21,0.9}, {2.51,0.17,0.8}, {3.23,0.13,0.7}, {4.4,0.09,0.5}, {6.1,0.06,0.4} }, 67 + p, { 0.0 }).vary(0.7, 12).strike(3).gain(0.8);
                      r.add("boss").hit(tuned(objects::plate(), 6 + p, 0.4)).vary(0.6).gain(0.5);
                      r.add("wood").modal({ {1,0.11,1}, {1.6,0.08,0.8}, {2.5,0.05,0.5} }, 43 + p, { 0.0 }).vary(0.4).strike(5).gain(0.4 + 0.5 * i);
                      r.add("hit").noise(NoiseColor::White).bp(2400, 0.4).shape(env_hit(0.01, 0.001)).len(0.04).gain(0.2 + 0.4 * i);
                      r.add("blade").modal({ {1,0.4,1}, {1.7,0.3,0.7}, {2.9,0.2,0.5} }, 89 + p, { 0.0 }).vary(0.6, 10).strike(0.4).at(0.008).gain(0.2).place(0.3, 0.0);
                      r.add("straps").modal({ {1,0.03,1}, {1.6,0.024,0.7}, {2.8,0.015,0.5} }, 80, { 0.12, 0.17, 0.21, 0.27, 0.34 }).vary(1.0).strike(1).hit_jitter(0.01, 0.6).gain(0.13);
                  });

                d("Slash", OneShot(), "A fast slashing cut: a quick, bright swipe with a wet-sounding impact at the end.",
                  {"slash", "cut", "blade", "melee"}, {"duration=0.4", "intensity=0.6", "brightness=0.7"},
                  [](Rc r, Cc c) {
                      const double b = c.p("brightness"), i = c.p("intensity"), at = c.duration * 0.55; r.punch = 1.4; room(r, 9, 0.3, 0.08, 0.5);
                      swish(r, "blade", 0.0, c.duration * 0.68, 500, c.lg(b, 2200, 5200), 0.78, 1.2 + 2.0 * i).gain(0.7).place(-0.2, 0.3);
                      r.add("edge").particles(ParticleKind::Crackle, Traj(600).to(0.8, 5500).to(1.0, 500), 2200, 13000).events(0.25, 1.4, 1.8, 0.2).through(objects::blade(), 0.6).shape(Traj(0.02).to(0.8, 1.0, Interp::Exp).to(1.0, 0.02, Interp::Exp)).len(c.duration * 0.68).gain(0.22).place(-0.1, 0.2);
                      r.add("cut").particles(ParticleKind::Crackle, Traj(7000).to(1.0, 500, Interp::Exp), 500, c.lg(b, 3500, 8000)).events(0.6, 5, 1.6, 0.3).flutter(38, 8).shape(Traj(0.3).to(0.1, 1.0).to(1.0, 0.01, Interp::Exp)).at(at).len(0.15).gain(0.3 + 0.5 * i);
                      r.add("wet").particles(ParticleKind::Bubble, Traj(420).to(1.0, 30), 280, 1600).events(5, 24, 1.6, 0.5).shape(Traj(0.4).to(0.15, 1.0).to(1.0, 0.02, Interp::Exp)).at(at + 0.01).len(0.18).gain(0.2 + 0.4 * i);
                      r.add("flesh").hit(objects::flesh()).strike(0.8).at(at).len(0.2).gain(0.15 + 0.6 * i);
                  });
            }
        }
    }
}
