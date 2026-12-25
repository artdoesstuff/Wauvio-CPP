#pragma once
#include "natural_helpers.hpp"

namespace wauvio {
    namespace sfx {
        namespace presets {
            inline void register_machines(Registry& R) {
                Def d{R, Category::Machines};

                d("Engine Idle", Sustained(), "A petrol engine ticking over: a low, lumpy idle built from firing pulses and an exhaust rumble.",
                  {"engine", "idle", "car", "motor"}, {"duration=8", "rate=14", "pitch=34", "brightness=0.4", "width=0.5"},
                  [](Rc r, Cc c) {
                      const double p = semis_to_ratio(c.p("pitch") - 34.0), b = c.p("brightness"), rate = c.p("rate") * 1.9; r.punch = 1.2; room(r, 9, 0.35, 0.1, 0.6);
                      r.add("exhaust").motor(rate, 4, 0.45, 0.12).wander(0.7, 2.2).comb(92 * p, 0.6, 0.4).drive(2.2).lp(c.lg(b, 500, 1500)).gain(1.0).place(0, 0.1).fade(300, 500);
                      r.add("pipe").motor(rate, 4, 0.5, 0.5).wander(0.7, 2.2).bp(210 * p, 0.8).flutter(9, 3).gain(0.4).place(0, 0.3 * c.p("width")).fade(300, 500);
                      r.add("valves").particles(ParticleKind::Crackle, Traj(rate * 7.0), 1300, c.lg(b, 3000, 6500)).events(1.5, 6, 1.4, 0.2).pulses(rate, 45, 0.6, 0.06).gain(0.09).place(0, c.p("width")).fade(300, 500); r.layers.back().src.event_q = 4.0;
                      r.add("belt").noise(NoiseColor::Pink).bp(c.lg(b, 900, 2000), 0.6).trem(rate * 0.25, 0.25).flutter(5, 3).gain(0.05).place(0, c.p("width")).fade(300, 500);
                      r.add("body").noise(NoiseColor::Brown).lp(120).pulses(rate, 70, 0.6, 0.05).gain(0.3).fade(300, 500);
                  });

                d("Engine Rev", OneShot(), "An engine being revved: the firing rate and pitch climb quickly, hold at the top and fall back.",
                  {"engine", "rev", "car", "motor"}, {"duration=3", "pitch=34", "range=19", "intensity=0.7", "brightness=0.5"},
                  [](Rc r, Cc c) {
                      const double k = semis_to_ratio(c.p("pitch") - 34.0), i = c.p("intensity"), b = c.p("brightness"), hi = semis_to_ratio(c.p("range") * 1.1); r.punch = 1.4; room(r, 14, 0.5, 0.12, 0.6);
                      const Traj rate = Traj(28 * k).to(0.05, 28 * k).to(0.3, 28 * k * hi, Interp::Smooth).to(0.45, 27 * k * hi).to(0.55, 26 * k * hi).to(0.85, 34 * k, Interp::Exp).to(1.0, 28 * k), load = Traj(0.45).to(0.08, 1.0, Interp::Smooth).to(0.5, 1.0).to(0.6, 0.5, Interp::Smooth).to(1.0, 0.4);
                      r.add("exhaust").motor(rate, 4, 0.35, 0.12).wander(0.3, 5).comb(105, 0.55, 0.35).drive(2.0 + 2.0 * i).lp(Traj(c.lg(b, 500, 1000)).to(0.3, c.lg(b, 1500, 4500), Interp::Exp).to(0.55, c.lg(b, 1400, 4000)).to(1.0, c.lg(b, 450, 900), Interp::Exp)).shape(load).gain(1.0).place(0, 0.1).fade(30, 150);
                      r.add("rasp").motor(rate, 4, 0.5, 0.55).wander(0.3, 5).bp(c.lg(b, 1200, 2600), 0.5).drive(2.0).flutter(24, 4).shape(load).gain(0.2 + 0.25 * i).fade(30, 150);
                      r.add("intake").noise(NoiseColor::Pink).bp(Traj(300).to(0.3, 900, Interp::Exp).to(0.55, 800).to(1.0, 280, Interp::Exp), 1.2).flutter(16, 5).shape(Traj(0.05).to(0.1, 0.8, Interp::Smooth).to(0.5, 1.0).to(0.62, 0.15, Interp::Smooth).to(1.0, 0.03)).gain(0.25).place(0, 0.3);
                      r.add("pops").hit({ { {80,-4,45}, {180,0,40}, {420,-3,26}, {1100,-6,14}, {3000,-14,7} }, 6, 0.8 }, { 0.6, 0.66, 0.69, 0.77 }).hit_levels({ 0.8, 1.0, 0.5, 0.35 }).vary(1.0).drive(2.0).gain(0.15 + 0.25 * i);
                  });

                d("Car Pass-By", OneShot(), "A car driving past: the engine note falls in pitch as it goes by, with the level and tyre noise swelling and fading.",
                  {"car", "pass", "doppler", "vehicle"}, {"duration=4", "pitch=48", "range=6", "brightness=0.5"},
                  [](Rc r, Cc c) {
                      const double k = semis_to_ratio(c.p("pitch") - 48.0), b = c.p("brightness"), v = clampd(4.0 + 2.6 * c.p("range"), 4.0, 90.0); r.pass = { v, 6.0, c.duration * 0.5, 0.95, 0.9, 1.0 }; room(r, 40, 0.5, 0.08, 0.7);
                      r.add("tyres").noise(NoiseColor::Pink).bp(c.lg(b, 650, 1300), 0.5).flutter(8, 3).gain(0.9).place(0, 0.5).fade(60, 250);
                      r.add("road").particles(ParticleKind::Crackle, Traj(6000), 600, c.lg(b, 3500, 8000)).events(0.5, 2.5, 1.4, 0.1).flutter(6, 3).gain(0.3).place(0, 0.5).fade(60, 250);
                      r.add("engine").motor(Traj(74 * k).to(1.0, 84 * k), 4, 0.25, 0.2).wander(0.3, 2).drive(1.8).lp(c.lg(b, 500, 1100)).gain(0.65).fade(60, 250);
                      r.add("body").noise(NoiseColor::Brown).bp(190, 0.6).flutter(5, 4).gain(0.5).place(0, 0.4).fade(60, 250);
                      r.add("air").noise(NoiseColor::Pink).bp(c.lg(b, 1800, 3400), 0.5).flutter(7, 3).gain(0.14).place(0, 0.7).fade(60, 250);
                  });

                d("Jet Flyby", OneShot(), "A jet passing overhead: a rising scream of noise and a heavy rumble, dropping away behind you.",
                  {"jet", "flyby", "aircraft", "plane"}, {"duration=6", "tail=1.5", "brightness=0.6", "intensity=0.7"},
                  [](Rc r, Cc c) {
                      const double b = c.p("brightness"), i = c.p("intensity"); room(r, 110, 1.3, 0.14, 0.8, c.p("tail")); r.pass = { 95.0, 85.0, c.duration * 0.42, 0.85, 0.35, 1.0 };
                      r.add("roar").noise(NoiseColor::Brown).bp(170, 0.35).flutter(7, 7).gain(0.4 + 0.7 * i).place(0, 0.7).fade(200, 600);
                      r.add("tear").noise(NoiseColor::Pink).bp(c.lg(b, 550, 1000), 0.35).flutter(13, 7).gain(0.65).place(0, 0.7).fade(200, 600);
                      r.add("crackle").particles(ParticleKind::Crackle, Traj(700), 250, c.lg(b, 1600, 3000)).events(2, 9, 1.6, 0.4).flutter(9, 6).drive(1.5).gain(0.15 + 0.35 * i).place(0, 0.6).fade(200, 600);
                      r.add("fan").osc(Wave::Saw, 93.5).wander(0.12, 5).unison(3, 9).bp(2700, 1.6).flutter(6, 4).gain(0.1 + 0.12 * b).fade(200, 600);
                      r.add("whine").osc(Wave::Sine, 99.8).wander(0.12, 5).gain(0.05).fade(200, 600);
                  });

                d("Helicopter", Sustained(), "A helicopter hovering: a fast, thudding rotor beat over a turbine whine and rushing air.",
                  {"helicopter", "rotor", "aircraft", "chopper"}, {"duration=8", "rate=11", "intensity=0.7", "width=0.6"},
                  [](Rc r, Cc c) {
                      const double rate = c.p("rate"), i = c.p("intensity"), w = c.p("width"); room(r, 60, 0.7, 0.12, 0.7); auto beat = [&](LayerSpec& l, double decay, double attack) -> LayerSpec& { PulsesP p; p.rate = rate; p.decay_ms = decay * 11.0 / std::max(4.0, rate); p.attack_ms = attack; p.jitter = 0.01; l.chain.push_back(p); return l; };
                      beat(r.add("slap").noise(NoiseColor::Brown).bp(150, 0.5), 95, 13).flutter(3, 3).drive(1.5 + 1.5 * i).gain(1.0).place(0, 0.3 * w).fade(500, 700);
                      beat(r.add("blade").noise(NoiseColor::Pink).bp(620, 0.5), 70, 10).flutter(5, 5).gain(0.35 + 0.3 * i).place(0, 0.6 * w).fade(500, 700);
                      r.add("wash").noise(NoiseColor::Pink).bp(1500, 0.4).trem(rate, 0.6).flutter(9, 4).gain(0.17).place(0, w).fade(500, 700);
                      r.add("turbine").osc(Wave::Saw, 88.3).wander(0.08, 6).unison(3, 7).bp(2200, 2).gain(0.1).fade(500, 700);
                      r.add("tail").motor(rate * 5.4, 2, 0.35, 0.3).wander(0.1, 5).bp(420, 0.7).gain(0.24).place(0.2, 0.0).fade(500, 700);
                      r.add("gearbox").osc(Wave::Saw, 71.4).wander(0.05, 7).bp(900, 1.5).flutter(12, 5).gain(0.1).fade(500, 700);
                  });

                d("Police Siren", Sustained(), "A rising and falling wail: a siren sweeping smoothly between two pitches, with a slightly harsh edge.",
                  {"siren", "police", "emergency", "wail"}, {"duration=6", "pitch=76", "range=10", "rate=0.4"},
                  [](Rc r, Cc c) {
                      const double p = c.p("pitch"), hi = p + c.p("range"); Traj sweep(p); const int keys = 2 * std::max(1, static_cast<int>(std::round(c.duration * c.p("rate"))));
                      for (int k = 1; k <= keys; ++k) sweep.to(static_cast<double>(k) / keys, k % 2 ? hi : p, Interp::Smooth);
                      room(r, 45, 1.1, 0.3, 0.6);
                      r.add("wail").osc(Wave::Square, sweep).wander(0.05, 9).bp(1500, 0.7).drive(2.0).hp(500).gain(1.0).fade(20, 120);
                      r.add("horn").osc(Wave::Saw, sweep).wander(0.05, 9).bp(3000, 0.9).flutter(13, 1.5).gain(0.4).fade(20, 120);
                      r.add("cone").osc(Wave::Square, sweep).bp(1150, 6).drive(2.5, DriveP::Asym).hp(700).gain(0.16).fade(20, 120);
                      r.add("motor").motor(78, 6, 0.35, 0.35).wander(0.5, 1.2).lp(700).gain(0.12).fade(200, 300);
                      r.add("street").noise(NoiseColor::Pink).bp(500, 0.4).flutter(1.5, 4).gain(0.05).place(0, 0.8).fade(200, 300);
                  });

                d("Ambulance Siren", Sustained(), "A two-tone emergency horn: two alternating, hard-edged notes that never glide.",
                  {"siren", "ambulance", "emergency", "two-tone"}, {"duration=5", "pitch=79", "rate=1.5"},
                  [](Rc r, Cc c) {
                      const double p = c.p("pitch"); const int swaps = std::max(2, static_cast<int>(std::round(c.duration * c.p("rate") * 2.0))); Hits n; for (int i = 0; i < swaps; ++i) n.push_back(i % 2 ? p - 5 : p); room(r, 45, 1.1, 0.3, 0.6);
                      r.add("tone").osc(Wave::Saw, stair(n)).wander(0.04, 14).drive(2.5).bp(1500, 0.6).gain(1.0).fade(20, 120);
                      r.add("reed").osc(Wave::Pulse, stair(n).shifted(0.05)).pw(0.15).wander(0.04, 11).bp(2800, 0.8).gain(0.4).fade(20, 120);
                      r.add("second").osc(Wave::Saw, stair(n).shifted(-11.93)).wander(0.04, 12).drive(2.0).bp(1100, 0.6).gain(0.28).fade(20, 120);
                      r.add("motor").motor(66, 4, 0.35, 0.4).wander(0.5, 1.2).lp(700).gain(0.12).fade(200, 300);
                      r.add("street").noise(NoiseColor::Pink).bp(500, 0.4).flutter(1.5, 4).gain(0.05).place(0, 0.8).fade(200, 300);
                  });

                d("Train Pass", OneShot(), "A train going by: a rolling rumble with a steady clickety-clack that swells and fades, and a distant horn.",
                  {"train", "pass", "rail", "vehicle"}, {"duration=10", "rate=7", "brightness=0.5", "width=1"},
                  [](Rc r, Cc c) {
                      const double b = c.p("brightness"), w = c.p("width"), bogie = 7.0 / c.p("rate"); Rng g = c.rng(1); r.punch = 1.2; room(r, 40, 0.9, 0.16, 0.6); r.pass = { 24.0, 7.0, c.duration * 0.52, 0.9, 0.6, 0.6 };
                      r.add("roar").noise(NoiseColor::Brown).bp(210, 0.4).flutter(7, 6).gain(0.9).place(0, 0.6 * w).fade(300, 600);
                      r.add("rush").noise(NoiseColor::Pink).bp(c.lg(b, 800, 1800), 0.35).flutter(11, 5).gain(0.5).place(0, 0.7 * w).fade(300, 600);
                      Hits hits, lv, rail; for (double t = 0.2; t < c.duration - 0.3 && hits.size() < 900; t += bogie) for (double o : { 0.0, 0.11, 0.42, 0.53 }) { hits.push_back((t + o * bogie + g.range(-0.004, 0.004)) / c.duration); lv.push_back(g.range(0.6, 1.0)); }
                      for (size_t i = 0; i < hits.size(); i += 2) rail.push_back(hits[i]);
                      r.add("wheels").hit(objects::rail(), hits).hit_levels(lv).hit_notes({ 0, -0.7, 0.4, -1.1 }).vary(0.7).strike(1.2).drive(1.6).gain(0.85).fade(100, 300);
                      r.add("rail").modal({ {1,0.35,1}, {1.83,0.25,0.6}, {2.9,0.16,0.5} }, 91, rail).vary(0.9, 10).strike(0.4).gain(0.1).fade(100, 300);
                      r.add("squeal").osc(Wave::Saw, 95.5).wander(0.5, 6).bp(4200, 3).flutter(3, 16).gain(0.02 + 0.05 * b).fade(500, 600);
                      const double hl = std::min(2.0, c.duration * 0.24);
                      r.add("horn").additive(Traj(49.4).to(0.08, 51, Interp::Smooth).to(0.88, 51).to(1.0, 49.5, Interp::Smooth), { 0, 3.05, 5.95, 9.1 }, 12, 0.75).wander(0.06, 6).spread(5).drive(1.6).lp(2600).shape(Traj(0.02).to(0.08, 1.0, Interp::Smooth).to(0.86, 0.9).to(1.0, 0.002, Interp::Exp)).at(c.duration * 0.14).len(hl).gain(0.4).room_send(3.0);
                  });

                d("Factory Hum", Sustained(), "An industrial hall: a steady low hum of machinery, a regular thump and distant clatter.",
                  {"factory", "industrial", "machinery", "hum"}, {"duration=12", "rate=1.5", "brightness=0.4", "width=0.9"},
                  [](Rc r, Cc c) {
                      const double b = c.p("brightness"), w = c.p("width"), rate = c.p("rate"); Rng g = c.rng(1); room(r, 45, 1.8, 0.3, 0.5);
                      const Hits press = regular(c.duration, 1.0 / rate, 0.012, g, 0.3); Hits back; for (double t : press) back.push_back(std::min(1.0, t + 0.42 / rate / c.duration));
                      r.add("motors").motor(49.6, 6, 0.12, 0.2).wander(0.12, 0.7).comb(148, 0.5, 0.3).lp(c.lg(b, 450, 1500)).flutter(1.3, 2).gain(0.4).place(0, 0.5 * w).fade(1000, 1200);
                      r.add("mains").additive(Traj(hz_to_midi(100.0)), { 0.0, 0.07 }, 12, 1.0).wander(0.03, 0.8).lp(c.lg(b, 700, 2400)).flutter(2, 1.5).gain(0.16).place(0, w).fade(1000, 1200);
                      r.add("fans").noise(NoiseColor::Pink).bp(c.lg(b, 380, 850), 0.4).flutter(1.1, 2).gain(0.28).place(0, w).fade(1000, 1200);
                      if (!press.empty()) {
                          r.add("press").hit({ { {45,0,110}, {90,-1,100}, {190,-4,70}, {420,-7,45}, {1000,-12,25}, {3000,-20,12} }, 7, 0.5 }, press).hit_jitter(0.0, 0.2).vary(0.6).strike(3.0).drive(1.6).gain(0.6).place(-0.2, 0.0).fade(300, 600);
                          r.add("jaw").hit(tuned(objects::plate(), 5, 0.5), back).hit_jitter(0.0, 0.4).vary(0.9).strike(0.5).gain(0.2).place(-0.2, 0.0).room_send(2.0).fade(300, 600);
                          r.add("air").noise(NoiseColor::White).bp(3600, 0.5).pulses_at(back, 420, 12).flutter(20, 4).gain(0.07).place(-0.1, 0.3).fade(300, 600);
                      }
                      clatter(r, "tools", tuned(objects::latch(), 6, 1.6), std::max(6, static_cast<int>(c.duration * 2.2)), 0.03, 0.97, 0.0, 0.0, c.duration, 0.13, 1.0, g);
                      r.add("rattle").particles(ParticleKind::Crackle, Traj(60), 1200, 5500).events(2, 9, 2.2, 0.75).flutter(0.8, 10).gain(0.12).place(0.4, 0.5).room_send(2.0).fade(1000, 1200); r.layers.back().src.event_q = 5.0;
                  });

                d("Electric Fan", Sustained(), "A desk fan: a smooth airy whoosh with a gentle, regular flutter from the blades.",
                  {"fan", "air", "appliance", "household"}, {"duration=10", "rate=7", "brightness=0.5", "width=0.6"},
                  [](Rc r, Cc c) {
                      const double b = c.p("brightness"), rate = c.p("rate"), w = c.p("width"); room(r, 5, 0.35, 0.1, 0.5);
                      r.add("air").noise(NoiseColor::Pink).bp(c.lg(b, 420, 950), 0.4).trem(rate, 0.14).flutter(3, 2).gain(0.9).place(0, w).fade(500, 700);
                      r.add("chop").noise(NoiseColor::Pink).bp(c.lg(b, 170, 330), 0.8).trem(rate * 3.0, 0.45).flutter(4, 3).gain(0.4).place(0, 0.4 * w).fade(500, 700);
                      r.add("breeze").noise(NoiseColor::White).bp(c.lg(b, 2600, 5200), 0.4).trem(rate, 0.1).flutter(6, 2.5).gain(0.1).place(0, w).fade(500, 700);
                      r.add("motor").additive(Traj(hz_to_midi(100.0)), { 0.0 }, 9, 1.2).wander(0.04, 1).flutter(rate, 1.5).gain(0.07).fade(500, 700);
                      r.add("bearing").particles(ParticleKind::Crackle, Traj(rate * 5.0), 1500, 4500).events(1, 4, 1.6, 0.3).pulses(rate, 60, 0.85, 0.02).gain(0.03).fade(500, 700);
                  });

                d("Servo Motor", OneShot(), "A small electric motor: a quick whine that rises, holds a moment and settles, with a faint gear chatter.",
                  {"servo", "motor", "robot", "mechanical"}, {"duration=1", "pitch=78", "range=12", "intensity=0.6"},
                  [](Rc r, Cc c) {
                      const double p = c.p("pitch"), hi = p + c.p("range"), i = c.p("intensity"); r.punch = 1.2; room(r, 4, 0.25, 0.1, 0.5);
                      const Traj run = Traj(0.02).to(0.08, 1.0, Interp::Smooth).to(0.86, 0.9).to(0.97, 0.3).to(1.0, 0.003, Interp::Exp), pitch = Traj(p - 3).to(0.2, hi, Interp::Smooth).to(0.72, hi - 0.4).to(1.0, p - 5, Interp::Smooth);
                      auto hz = [&](double m, double k) { return midi_to_hz(m) * k; };
                      r.add("gears").motor(Traj(hz(p - 3, 0.5)).to(0.2, hz(hi, 0.5), Interp::Smooth).to(0.72, hz(hi - 0.4, 0.5)).to(1.0, hz(p - 5, 0.5), Interp::Smooth), 9, 0.55, 0.35).wander(0.25, 14).bp(2300, 0.5).through(tuned(objects::plastic(), 4), 0.5).shape(run).gain(0.8).fade(3, 30);
                      r.add("whine").osc(Wave::Saw, pitch).wander(0.2, 12).bp(2600, 1.4).flutter(22, 4).shape(run).gain(0.3).fade(5, 30);
                      r.add("chatter").particles(ParticleKind::Crackle, Traj(300).to(0.2, 1300).to(0.75, 1300).to(1.0, 200), 1400, 6500).events(0.6, 3, 1.4, 0.1).shape(run).gain(0.08 + 0.3 * i).place(0, 0.15); r.layers.back().src.event_q = 3.0;
                      r.add("stop").hit(tuned(objects::plastic(), -3), { 0.0, 0.5 }).hit_levels({ 1.0, 0.3 }).at(c.duration * 0.95).len(0.1).gain(0.35);
                      r.add("start").hit(tuned(objects::plastic(), 2)).len(0.1).gain(0.2);
                  });

                d("Gear Grind", OneShot(), "A gearbox protesting: a harsh, juddering grind of clashing metal teeth and a falling, strained groan.",
                  {"gear", "grind", "mechanical", "metal"}, {"duration=1.5", "pitch=52", "intensity=0.7"},
                  [](Rc r, Cc c) {
                      const double k = semis_to_ratio(c.p("pitch") - 52.0), i = c.p("intensity"); r.punch = 0.6; room(r, 10, 0.4, 0.12, 0.5);
                      const Traj env = Traj(0.05).to(0.06, 1.0, Interp::Smooth).to(0.4, 0.75).to(0.6, 1.0).to(0.85, 0.7).to(1.0, 0.003, Interp::Exp);
                      r.add("grind").particles(ParticleKind::Crackle, Traj(1900 * k).to(0.5, 2600 * k).to(1.0, 700 * k), 500, 6500).events(0.5, 3, 1.6, 0.2).through(tuned(objects::plate(), 5.0 + 12.0 * std::log2(k), 0.35, 2.0), 1.0).pulses(Traj(42 * k).to(0.5, 55 * k).to(1.0, 20 * k), 26, 0.75, 0.2).drive(1.5 + 2.5 * i).shape(env).gain(1.0).place(0, 0.2).fade(3, 60);
                      r.add("teeth").motor(Traj(42 * k).to(0.5, 55 * k).to(1.0, 20 * k), 11, 0.8, 0.3).through(objects::latch(), 0.8).drive(2.0 + 2.0 * i).shape(env).gain(0.7).fade(3, 60);
                      r.add("squeal").osc(Wave::Saw, Traj(c.p("pitch") + 34).to(0.5, c.p("pitch") + 37, Interp::Smooth).to(1.0, c.p("pitch") + 29, Interp::Smooth)).wander(1.6, 22).through(tuned(objects::plate(), 14, 0.3), 0.7).flutter(28, 14).shape(env).gain(0.06 + 0.2 * i).fade(10, 60);
                      r.add("knocks").hit(objects::latch(), { 0.0, 0.1, 0.19, 0.33, 0.41, 0.55, 0.62, 0.78, 0.93 }).hit_notes({ -5 }).hit_jitter(0.015, 0.5).vary(1.0).strike(0.5).gain(0.7);
                  });

                d("Steam Hiss", OneShot(), "A release of steam: a long, hissing burst that starts hard and thins out with a low rushing body.",
                  {"steam", "hiss", "vent", "pressure"}, {"duration=2", "tail=0.6", "brightness=0.7", "intensity=0.6"},
                  [](Rc r, Cc c) {
                      const double b = c.p("brightness"), i = c.p("intensity"), t = c.p("tail"); room(r, 16, 0.3 + 0.5 * t, 0.14, 0.45, t);
                      const Traj env = Traj(0.03).to(0.025, 1.0, Interp::Smooth).to(0.25, 0.6).to(0.6, 0.35).to(1.0, 0.003, Interp::Exp);
                      r.add("valve").hit(tuned(objects::latch(), 2), { 0.0, 0.02 }).hit_levels({ 1.0, 0.4 }).vary(0.8).len(0.3).gain(0.3);
                      r.add("jet").noise(NoiseColor::White).bp(Traj(c.lg(b, 2600, 5200)).to(1.0, c.lg(b, 4200, 7800)), 0.45).flutter(26, 4).shape(env).at(0.01).ring(0.1).gain(0.9).place(0, 0.5).fade(1, 60);
                      r.add("rush").noise(NoiseColor::Pink).bp(Traj(950).to(1.0, 600, Interp::Exp), 0.6).flutter(17, 6).shape(env).at(0.01).gain(0.12 + 0.5 * i).place(0, 0.4).fade(1, 60);
                      r.add("spit").particles(ParticleKind::Crackle, Traj(1700).to(0.3, 600).to(1.0, 120), 2200, 10000).events(0.5, 3, 2.2, 0.5).shape(env).at(0.01).gain(0.25).place(0, 0.7);
                      r.add("drips").particles(ParticleKind::Bubble, Traj(0).to(0.5, 4).to(1.0, 9), 700, 2200).events(8, 26, 1.6, 0.4).gain(0.05).place(0.2, 0.4);
                  });

                d("Elevator Ding", OneShot(), "An elevator arriving: a clean, soft two-tone bell with a rounded attack.",
                  {"elevator", "ding", "bell", "arrival"}, {"duration=1.4", "tail=0.8", "pitch=79"},
                  [](Rc r, Cc c) {
                      const double p = c.p("pitch"), t = c.p("tail"); room(r, 8, 0.8, 0.22, 0.45, t);
                      auto bar = [&](const char* n, double m, double at, double len) { r.add(n).modal(modes_chime_bar(), m, { 0.0 }).decay_scale(0.8).vary(0.3, 4).strike(1.4).at(at).len(len).ring(t).gain(0.85).place(0.1, 0.0).fade(0.5, 250); };
                      bar("ding", p, 0.0, c.duration); bar("dong", p - 5, 0.55, c.duration - 0.55);
                      r.add("mallet").hit(tuned(objects::plastic(), -4), { 0.0, 0.55 / c.duration }).vary(0.6).strike(1.2).gain(0.12);
                      r.add("panel").hit(tuned(objects::plate(), 6, 0.25), { 0.0, 0.55 / c.duration }).vary(0.4).strike(3.0).gain(0.06);
                  });

                d("Phone Ring", Sustained(), "An old landline: a dual-tone electric bell ringing in two bursts followed by a pause.",
                  {"phone", "ring", "telephone", "landline"}, {"duration=6", "rate=20", "intensity=0.6"},
                  [](Rc r, Cc c) {
                      const double rate = c.p("rate"), i = c.p("intensity"); Hits a, b, both, bursts; r.punch = 1.2; room(r, 6, 0.6, 0.18, 0.45);
                      for (double t0 = 0.0; t0 < c.duration && both.size() < 1200; t0 += 2.25) for (double s : { 0.0, 0.75 }) for (double t = t0 + s; t < t0 + s + 0.5 && t < c.duration - 0.03; t += 1.0 / rate) { const double u = t / c.duration, v = std::min(1.0, (t + 0.5 / rate) / c.duration); a.push_back(u); b.push_back(v); both.push_back(u); both.push_back(v); }
                      r.add("bell").modal({ {1,0.5,1}, {1.506,0.36,0.5}, {2.74,0.28,0.7}, {4.1,0.18,0.4}, {5.42,0.12,0.35} }, 86.2, a).vary(0.35, 6).hit_jitter(0.0002, 0.25).strike(0.6).ring(0.2).gain(0.6).place(-0.12, 0.0).fade(0.3, 200);
                      r.add("bell2").modal({ {1,0.5,1}, {1.512,0.36,0.5}, {2.71,0.28,0.7}, {4.05,0.18,0.4}, {5.4,0.12,0.35} }, 89.4, b).vary(0.35, 6).hit_jitter(0.0002, 0.25).strike(0.6).ring(0.2).gain(0.35 + 0.33 * i).place(0.12, 0.0).fade(0.3, 200);
                      r.add("clapper").modal({ {1,0.012,1}, {1.7,0.009,0.7}, {3,0.006,0.5} }, 78, both).vary(0.7).strike(0.8).gain(0.08 + 0.2 * i);
                      r.add("case").modal({ {1,0.04,1}, {1.6,0.03,0.7}, {2.7,0.02,0.4} }, 57, both).vary(0.6).strike(0).gain(0.16);
                  });

                d("Alarm Clock", Sustained(), "A bedside alarm: rapid, harsh electronic beeps in fast groups of four with a short gap between.",
                  {"alarm", "clock", "beep", "wake"}, {"duration=5", "pitch=96", "rate=8"},
                  [](Rc r, Cc c) {
                      const double p = c.p("pitch"); room(r, 5, 0.35, 0.14, 0.45); const Hits pat { 1, 0, 1, 0, 1, 0, 1, 0, 0, 0, 0, 0 }; const double step = 1.0 / (c.p("rate") * 2.0);
                      r.add("disc").osc(Wave::Square, p).wander(0.03, 8).gate_sec(pat, step, 1.0, 1.2).through(tuned(objects::plastic(), 12, 0.7, 2), 0.45).bp(3400, 0.5).drive(1.5).gain(0.9).fade(3, 30);
                      r.add("overtone").osc(Wave::Triangle, p + 19.02).gate_sec(pat, step, 1.0, 1.0).bp(5800, 1.2).gain(0.18).fade(3, 30);
                      r.add("case").osc(Wave::Square, p - 12).gate_sec(pat, step, 1.0, 1.5).through(objects::plastic(), 1.0).gain(0.12).fade(3, 30);
                      r.add("table").noise(NoiseColor::Pink).bp(420, 1.0).trem(midi_to_hz(p) / 32.0, 0.5).gate_sec(pat, step, 1.0, 3.0).gain(0.03);
                  });

                d("Doorbell", OneShot(), "A two-note chime: a rising pair of bell tones, the second ringing out into the room.",
                  {"doorbell", "chime", "bell", "household"}, {"duration=2", "tail=1.5", "pitch=76", "decay=0.5"},
                  [](Rc r, Cc c) {
                      const double p = c.p("pitch"), d = 0.5 + 1.1 * c.p("decay"), t = c.p("tail"); room(r, 8, 0.8, 0.2, 0.45, t);
                      auto bar = [&](const char* n, double m, double at) { r.add(n).modal(modes_chime_bar(), m, { 0.0 }).decay_scale(d).vary(0.35, 5).strike(0.8).at(at).len(c.duration - at).ring(t).gain(0.85).place(0.05, 0.0).fade(0.3, 300); };
                      bar("ding", p, 0.0); bar("dong", p - 4, 0.55);
                      r.add("plunger").hit(tuned(objects::latch(), 5, 0.6), { 0.0, 0.55 / c.duration, 0.57 / c.duration }).hit_levels({ 1.0, 0.8, 0.3 }).vary(0.8).gain(0.16);
                      r.add("box").hit(tuned(objects::door(), 7, 1.4), { 0.0, 0.55 / c.duration }).vary(0.5).strike(1.2).gain(0.2);
                      r.add("coil").additive(Traj(hz_to_midi(100.0)), { 0.0 }, 9, 0.8).shape(Traj(1.0).to(0.8, 0.8).to(1.0, 0.0)).len(0.5).gain(0.02).fade(10, 40);
                  });

                d("Ship Horn", OneShot(), "A large vessel's horn: a huge, low, slowly swelling blast that rings across open water.",
                  {"ship", "horn", "foghorn", "vessel"}, {"duration=3", "tail=2.5", "pitch=36", "intensity=0.7"},
                  [](Rc r, Cc c) {
                      const double p = c.p("pitch"), i = c.p("intensity"), t = c.p("tail"); room(r, 130, 2.0 + 0.4 * t, 0.36, 0.7, t);
                      const Traj env = Traj(0.02).to(0.1, 1.0, Interp::Smooth).to(0.8, 0.9).to(0.97, 0.05, Interp::Exp).to(1.0, 0.002, Interp::Exp);
                      r.add("horn").additive(Traj(p - 1.4).to(0.07, p + 0.05, Interp::Smooth).to(0.85, p).to(1.0, p - 1.5, Interp::Smooth), { 0.0, 0.12 }, 30, 0.7).wander(0.07, 6).spread(4).drive(1.3 + 0.8 * i).lp(Traj(400).to(0.12, c.lg(i, 1000, 2400), Interp::Smooth).to(0.82, c.lg(i, 900, 2100)).to(1.0, 400, Interp::Smooth)).flutter(11, 2).shape(env).gain(1.0).place(0, 0.2).fade(10, 60);
                      r.add("fifth").additive(Traj(p + 5.8).to(0.07, p + 7.15, Interp::Smooth).to(0.85, p + 7.05).to(1.0, p + 5.5, Interp::Smooth), { 0.0 }, 18, 0.8).wander(0.07, 5).lp(1500).shape(env).gain(0.35).fade(10, 60);
                      r.add("air").noise(NoiseColor::Pink).bp(1100, 0.5).flutter(23, 5).shape(Traj(0.05).to(0.05, 1.0, Interp::Smooth).to(0.15, 0.5).to(0.85, 0.45).to(1.0, 0.003, Interp::Exp)).gain(0.07);
                      r.add("water").particles(ParticleKind::Bubble, Traj(16), 250, 1200).events(25, 90, 2.0, 0.5).gain(0.04).place(0, 1.0).fade(300, 600);
                      r.add("swell").noise(NoiseColor::Pink).lp(700).flutter(1.4, 8).gain(0.04).place(0, 1.0).fade(300, 600);
                  });
            }
        }
    }
}
