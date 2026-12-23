#pragma once
#include "../../core/model_instruments.hpp"

namespace wauvio {
    namespace instruments {
        using namespace wauvio::music;

        // Three unison strings (0.8 cent spread), stiffness B=3e-4 at C4 doubling per ~1.25 octaves (estimates), two-stage decay, strike point 1/8, hammer brightness rises with velocity, hammer and soundboard thump.
        class AcousticGrandPiano : public StringKeyboardInstrument {
        public:
            AcousticGrandPiano() : StringKeyboardInstrument("Acoustic Grand Piano") {
                auto& p = recipe.plucked;
                p.inharm_B = 0.0003; p.inharm_B_oct = 0.8; p.tau_s = 0.743; p.tau_reg_exp = 0.7; p.hf_damp = 0.187; p.stage2_mix = 0.35; p.stage2_tau_mult = 5.0;
                p.pluck_pos = 0.125; p.comb_depth = 0.45; p.exc_tilt = 1.0; p.exc_tilt_soft = 1.6; p.cutoff_hz = 4050.0; p.cutoff_vel_gain = 1.2;
                p.extra_strings = 2; p.course_ratio = 1.0; p.course_mix = 0.9; p.course_detune_cents = 0.8; p.course_stagger_ms = 0.0; p.res[0] = { 90.0, 1.0, 2.0 };
                p.res[1] = { 250.0, 3.0, 1.5 }; p.res[2] = { 700.0, 3.5, 1.2 }; p.res[3] = { 3200.0, 2.0, 1.0 }; p.pick_db = -24.0; p.pick_hz = 2500.0;
                p.pick_ms = 4.0; p.thump_db = -14.0; p.thump_hz = 80.0; p.thump_ms = 25.0; p.attack_ms = 2.0; p.level = 0.0661;
                p.cutoff_order = 2.6; p.hf_pow = 1.0;
            }
        };

        class UprightPiano : public StringKeyboardInstrument {
        public:
            UprightPiano() : StringKeyboardInstrument("Upright Piano") {
                auto& p = recipe.plucked;
                p.inharm_B = 0.00035; p.inharm_B_oct = 0.8; p.tau_s = 0.38; p.tau_reg_exp = 0.85; p.hf_damp = 0.279; p.stage2_mix = 0.35; p.stage2_tau_mult = 5.0;
                p.pluck_pos = 0.115; p.comb_depth = 0.65; p.exc_tilt = 0.6; p.exc_tilt_soft = 1.6; p.cutoff_hz = 2860.0; p.cutoff_vel_gain = 1.2;
                p.extra_strings = 2; p.course_ratio = 1.0; p.course_mix = 0.9; p.course_detune_cents = 0.8; p.course_stagger_ms = 0.0; p.res[0] = { 120.0, 2.0, 2.0 };
                p.res[1] = { 300.0, 3.0, 1.5 }; p.res[2] = { 700.0, 2.0, 1.2 }; p.res[3] = { 3200.0, 2.0, 1.0 }; p.pick_db = -24.0; p.pick_hz = 2500.0;
                p.pick_ms = 4.0; p.thump_db = -11.0; p.thump_hz = 80.0; p.thump_ms = 25.0; p.attack_ms = 2.0; p.level = 0.0661;
                p.cutoff_order = 2.5; p.hf_pow = 1.0;
            }
        };

        // Tine/reed modes 1 : 6.27 : 17.55 (clamped-free beam), electromagnetic pickup nonlinearity adds a second harmonic that fades as the note decays.
        class ElectricPiano : public StringKeyboardInstrument {
        public:
            ElectricPiano() : StringKeyboardInstrument("Electric Piano") {
                auto& p = recipe.plucked;
                p.comb_depth = 0.0; p.stage2_mix = 0.15; p.stage2_tau_mult = 3.0; p.cutoff_hz = 4500.0; p.cutoff_vel_gain = 0.5; p.pick_db = -22.0;
                p.pick_hz = 2500.0; p.pick_ms = 3.0; p.thump_db = -26.0; p.thump_hz = 200.0; p.attack_ms = 2.0; p.level = 0.1695; p.modes[0] = { 1.0, 1.0, 1.0 };
                p.modes[1] = { 6.27, 0.16, 0.09 };
                p.modes[2] = { 17.55, 0.05, 0.04 };
                p.tau_s = 1.3; p.pickup_asym = 0.3;
            }
        };

        // Tine plus tonebar: fundamental sustains, the 6.27x bell partial decays in ~0.15 s.
        class RhodesMarkI : public StringKeyboardInstrument {
        public:
            RhodesMarkI() : StringKeyboardInstrument("Rhodes Mark I") {
                auto& p = recipe.plucked;
                p.comb_depth = 0.0; p.stage2_mix = 0.15; p.stage2_tau_mult = 3.0; p.cutoff_hz = 5000.0; p.cutoff_vel_gain = 0.5; p.pick_db = -22.0;
                p.pick_hz = 2500.0; p.pick_ms = 3.0; p.thump_db = -26.0; p.thump_hz = 200.0; p.attack_ms = 2.0; p.level = 0.1676; p.modes[0] = { 1.0, 1.0, 1.0 };
                p.modes[1] = { 6.27, 0.14, 0.1 };
                p.modes[2] = { 17.55, 0.05, 0.05 };
                p.modes[3] = { 34.4, 0.02, 0.03 };
                p.tau_s = 1.6; p.pickup_asym = 0.35;
            }
        };
        using Rhodes = RhodesMarkI;

        class RhodesMarkII : public StringKeyboardInstrument {
        public:
            RhodesMarkII() : StringKeyboardInstrument("Rhodes Mark II") {
                auto& p = recipe.plucked;
                p.comb_depth = 0.0; p.stage2_mix = 0.15; p.stage2_tau_mult = 3.0; p.cutoff_hz = 6000.0; p.cutoff_vel_gain = 0.5; p.pick_db = -22.0;
                p.pick_hz = 2500.0; p.pick_ms = 3.0; p.thump_db = -26.0; p.thump_hz = 200.0; p.attack_ms = 2.0; p.level = 0.1676; p.modes[0] = { 1.0, 1.0, 1.0 };
                p.modes[1] = { 6.27, 0.2, 0.1 };
                p.modes[2] = { 17.55, 0.07, 0.05 };
                p.modes[3] = { 34.4, 0.03, 0.03 };
                p.tau_s = 1.3; p.pickup_asym = 0.45;
            }
        };

        // Reed with an electrostatic pickup: strong, velocity-dependent second harmonic.
        class Wurlitzer200A : public StringKeyboardInstrument {
        public:
            Wurlitzer200A() : StringKeyboardInstrument("Wurlitzer 200A") {
                auto& p = recipe.plucked;
                p.comb_depth = 0.0; p.stage2_mix = 0.0; p.stage2_tau_mult = 3.0; p.cutoff_hz = 4600.0; p.cutoff_vel_gain = 0.5; p.pick_db = -20.0;
                p.pick_hz = 3000.0; p.pick_ms = 3.0; p.thump_db = -26.0; p.thump_hz = 200.0; p.attack_ms = 2.0; p.level = 0.1582; p.modes[0] = { 1.0, 1.0, 1.0 };
                p.modes[1] = { 6.27, 0.2, 0.07 };
                p.modes[2] = { 17.55, 0.06, 0.04 };
                p.tau_s = 1.0; p.pickup_asym = 0.9;
            }
        };
        using Wurlitzer = Wurlitzer200A;

        // String struck against an anvil, read by a pickup: bright, percussive.
        class ClavinetD6 : public StringKeyboardInstrument {
        public:
            ClavinetD6() : StringKeyboardInstrument("Clavinet D6") {
                auto& p = recipe.plucked;
                p.inharm_B = 0.0002; p.tau_s = 0.25; p.hf_damp = 0.2; p.stage2_mix = 0.0; p.pluck_pos = 0.08; p.comb_depth = 0.85; p.exc_tilt = 0.6;
                p.exc_tilt_soft = 0.6; p.pickup_pos = 0.18; p.pickup_depth = 0.9; p.pickup_res = { 3200.0, 4.0, 2.0 }; p.cutoff_hz = 6000.0;
                p.pick_db = -6.0; p.pick_hz = 3500.0; p.pick_ms = 2.0; p.thump_db = -24.0; p.attack_ms = 1.0; p.vel_sens = 0.9; p.level = 0.1637;
            }
        };
        using Clavinet = ClavinetD6;

        // Quill pluck, almost no velocity response, 8 foot plus 4 foot course.
        class Harpsichord : public StringKeyboardInstrument {
        public:
            Harpsichord() : StringKeyboardInstrument("Harpsichord") {
                auto& p = recipe.plucked;
                p.inharm_B = 8e-05; p.tau_s = 0.5; p.hf_damp = 0.15; p.stage2_mix = 0.1; p.stage2_tau_mult = 3.0; p.pluck_pos = 0.17; p.comb_depth = 0.85;
                p.exc_tilt = 0.25; p.exc_tilt_soft = 0.0; p.vel_sens = 0.05; p.cutoff_hz = 7650.0; p.extra_strings = 1; p.course_ratio = 2.0;
                p.course_mix = 0.45; p.course_detune_cents = 1.0; p.course_stagger_ms = 0.0; p.res[0] = { 200.0, 3.0, 3.0 }; p.res[1] = { 600.0, 2.0, 2.0 };
                p.pick_db = -14.0; p.pick_hz = 6000.0; p.pick_ms = 2.0; p.thump_db = -20.0; p.thump_hz = 400.0; p.thump_ms = 8.0; p.attack_ms = 1.0;
                p.level = 0.1122;
                p.tau_reg_exp = 0.5;
            }
        };

        // Free-free steel bars 1 : 2.756 : 5.404 over resonators (same ratios as the mallet family).
        class Celesta : public StringKeyboardInstrument {
        public:
            Celesta() : StringKeyboardInstrument("Celesta") {
                auto& p = recipe.plucked;
                p.comb_depth = 0.0; p.stage2_mix = 0.0; p.stage2_tau_mult = 3.0; p.cutoff_hz = 9500.0; p.cutoff_vel_gain = 0.5; p.pick_db = -24.0;
                p.pick_hz = 4000.0; p.pick_ms = 3.0; p.thump_db = -26.0; p.thump_hz = 200.0; p.attack_ms = 2.0; p.level = 0.1703; p.modes[0] = { 1.0, 1.0, 1.0 };
                p.modes[1] = { 2.756, 0.25, 0.3 };
                p.modes[2] = { 5.404, 0.08, 0.12 };
                p.tau_s = 1.5;
            }
        };

        // Tuned steel rods: inharmonic, bright, short.
        class ToyPiano : public StringKeyboardInstrument {
        public:
            ToyPiano() : StringKeyboardInstrument("Toy Piano") {
                auto& p = recipe.plucked;
                p.comb_depth = 0.0; p.stage2_mix = 0.0; p.stage2_tau_mult = 3.0; p.cutoff_hz = 8000.0; p.cutoff_vel_gain = 0.5; p.pick_db = -8.0;
                p.pick_hz = 4500.0; p.pick_ms = 2.0; p.thump_db = -22.0; p.thump_hz = 600.0; p.attack_ms = 2.0; p.level = 0.1722; p.modes[0] = { 1.0, 1.0, 1.0 };
                p.modes[1] = { 2.756, 0.6, 0.5 };
                p.modes[2] = { 5.404, 0.45, 0.35 };
                p.modes[3] = { 8.933, 0.3, 0.25 };
                p.tau_s = 0.4;
            }
        };

        // 8 foot principal, 4 foot principal and a stopped flute; higher partials speak later; chiff and wind noise.
        class PipeOrgan : public OrganKeyboardInstrument {
        public:
            PipeOrgan() : OrganKeyboardInstrument("Pipe Organ") {
                auto& o = recipe.organ;
                o.stops[0] = { 1.0, 1.0, 1.2, 0.0, 0.0, 10 };
                o.stops[1] = { 2.0, 0.5, 1.4, 0.0, 0.0, 6 };
                o.stops[2] = { 1.0, 0.5, 2.0, 0.9, 0.0, 5 };
                o.attack_ms = 50.0; o.onset_ms = 40.0; o.release_ms = 150.0; o.chiff_db = -26.0; o.chiff_ms = 40.0; o.chiff_hz = 2500.0;
                o.wind_db = -42.0; o.wind_hz = 1200.0; o.cutoff_hz = 6000.0; o.vel_sens = 0.0; recipe.stereo_width = 0.35; o.level = 0.135;
            }
        };

        // Principal chorus with 16 foot, quint, octave and mixture.
        class ChurchOrgan : public OrganKeyboardInstrument {
        public:
            ChurchOrgan() : OrganKeyboardInstrument("Church Organ") {
                auto& o = recipe.organ;
                o.stops[0] = { 0.5, 0.5, 1.4, 0.0, 0.0, 6 };
                o.stops[1] = { 1.0, 1.0, 1.0, 0.0, 0.0, 12 };
                o.stops[2] = { 2.0, 0.7, 1.1, 0.0, 0.0, 10 };
                o.stops[3] = { 3.0, 0.4, 1.2, 0.0, 0.0, 8 };
                o.stops[4] = { 4.0, 0.4, 1.2, 0.0, 0.0, 8 };
                o.stops[5] = { 6.0, 0.25, 1.3, 0.0, 0.0, 6 };
                o.stops[6] = { 8.0, 0.2, 1.3, 0.0, 0.0, 5 };
                o.attack_ms = 80.0; o.onset_ms = 70.0; o.release_ms = 300.0; o.chiff_db = -30.0; o.chiff_ms = 60.0; o.wind_db = -42.0; o.cutoff_hz = 6500.0;
                o.vel_sens = 0.0; recipe.stereo_width = 0.4; o.level = 0.1305;
            }
        };

        // Drawbars 88 8000 000: sine tonewheels with ~-36 dB harmonic leakage, third-harmonic percussion, key click, slow Leslie.
        class HammondOrgan : public OrganKeyboardInstrument {
        public:
            HammondOrgan() : OrganKeyboardInstrument("Hammond Organ") {
                auto& o = recipe.organ;
                o.stops[0] = { 0.5, 1.0, 6.0, 0.0, 0.0, 3 };
                o.stops[1] = { 1.5, 1.0, 6.0, 0.0, 0.0, 3 };
                o.stops[2] = { 1.0, 1.0, 6.0, 0.0, 0.0, 3 };
                o.perc_ratio = 3.0; o.perc_level = 0.35; o.perc_ms = 250.0; o.attack_ms = 3.0; o.release_ms = 30.0; o.click_db = -28.0; o.click_ms = 3.0;
                o.click_hz = 3500.0; o.leslie_rate_hz = 0.8; o.leslie_cents = 3.0; o.leslie_am = 0.15; o.cutoff_hz = 7500.0; o.vel_sens = 0.0;
                recipe.stereo_width = 0.25; o.level = 0.1447;
            }
        };

        class SpinetPiano : public StringKeyboardInstrument {
        public:
            SpinetPiano() : StringKeyboardInstrument("Spinet Piano") {
                auto& p = recipe.plucked;
                p.inharm_B = 0.00045; p.inharm_B_oct = 0.8; p.tau_s = 0.285; p.tau_reg_exp = 0.85; p.hf_damp = 0.279; p.stage2_mix = 0.35; p.stage2_tau_mult = 5.0;
                p.pluck_pos = 0.115; p.comb_depth = 0.65; p.exc_tilt = 0.6; p.exc_tilt_soft = 1.6; p.cutoff_hz = 2180.0; p.cutoff_vel_gain = 1.2;
                p.extra_strings = 2; p.course_ratio = 1.0; p.course_mix = 0.9; p.course_detune_cents = 0.8; p.course_stagger_ms = 0.0; p.res[0] = { 150.0, 2.0, 2.0 };
                p.res[1] = { 350.0, 2.0, 1.5 }; p.res[2] = { 700.0, 2.0, 1.2 }; p.res[3] = { 3200.0, 2.0, 1.0 }; p.pick_db = -24.0; p.pick_hz = 2500.0;
                p.pick_ms = 4.0; p.thump_db = -10.0; p.thump_hz = 80.0; p.thump_ms = 25.0; p.attack_ms = 2.0; p.level = 0.0661;
                p.cutoff_order = 2.5; p.hf_pow = 1.0;
            }
        };

        class CloseMicGrandPiano : public StringKeyboardInstrument {
        public:
            CloseMicGrandPiano() : StringKeyboardInstrument("Close-Mic Grand Piano") {
                auto& p = recipe.plucked;
                p.inharm_B = 0.0003; p.inharm_B_oct = 0.8; p.tau_s = 0.743; p.tau_reg_exp = 0.7; p.hf_damp = 0.187; p.stage2_mix = 0.35; p.stage2_tau_mult = 5.0;
                p.pluck_pos = 0.125; p.comb_depth = 0.45; p.exc_tilt = 1.0; p.exc_tilt_soft = 1.6; p.cutoff_hz = 6050.0; p.cutoff_vel_gain = 1.2;
                p.extra_strings = 2; p.course_ratio = 1.0; p.course_mix = 0.9; p.course_detune_cents = 0.8; p.course_stagger_ms = 0.0; p.res[0] = { 90.0, 1.0, 2.0 };
                p.res[1] = { 250.0, 3.0, 1.5 }; p.res[2] = { 700.0, 3.5, 1.2 }; p.res[3] = { 3200.0, 2.0, 1.0 }; p.pick_db = -18.0; p.pick_hz = 2500.0;
                p.pick_ms = 4.0; p.thump_db = -14.0; p.thump_hz = 80.0; p.thump_ms = 25.0; p.attack_ms = 2.0; p.level = 0.0646; recipe.stereo_width = 0.08;
                p.cutoff_order = 2.6; p.hf_pow = 1.0;
            }
        };

        class RoomMicGrandPiano : public StringKeyboardInstrument {
        public:
            RoomMicGrandPiano() : StringKeyboardInstrument("Room-Mic Grand Piano") {
                auto& p = recipe.plucked;
                p.inharm_B = 0.0003; p.inharm_B_oct = 0.8; p.tau_s = 0.81; p.tau_reg_exp = 0.7; p.hf_damp = 0.187; p.stage2_mix = 0.35; p.stage2_tau_mult = 5.0;
                p.pluck_pos = 0.125; p.comb_depth = 0.45; p.exc_tilt = 1.0; p.exc_tilt_soft = 1.6; p.cutoff_hz = 3380.0; p.cutoff_vel_gain = 1.2;
                p.extra_strings = 2; p.course_ratio = 1.0; p.course_mix = 0.9; p.course_detune_cents = 0.8; p.course_stagger_ms = 0.0; p.res[0] = { 90.0, 1.0, 2.0 };
                p.res[1] = { 250.0, 3.0, 1.5 }; p.res[2] = { 700.0, 3.5, 1.2 }; p.res[3] = { 3200.0, 2.0, 1.0 }; p.pick_db = -24.0; p.pick_hz = 2500.0;
                p.pick_ms = 4.0; p.thump_db = -14.0; p.thump_hz = 80.0; p.thump_ms = 25.0; p.attack_ms = 2.0; p.level = 0.0596; recipe.stereo_width = 0.45;
                p.cutoff_order = 2.6; p.hf_pow = 1.0;
                recipe.gain *= 1.20;
            }
        };

        // Unisons detuned by ~9 cents: audible chorus beating.
        class HonkyTonkPiano : public StringKeyboardInstrument {
        public:
            HonkyTonkPiano() : StringKeyboardInstrument("Honky-Tonk Piano") {
                auto& p = recipe.plucked;
                p.inharm_B = 0.0003; p.inharm_B_oct = 0.8; p.tau_s = 0.427; p.tau_reg_exp = 0.85; p.hf_damp = 0.279; p.stage2_mix = 0.35; p.stage2_tau_mult = 5.0;
                p.pluck_pos = 0.115; p.comb_depth = 0.65; p.exc_tilt = 0.6; p.exc_tilt_soft = 1.6; p.cutoff_hz = 2310.0; p.cutoff_vel_gain = 1.2;
                p.extra_strings = 2; p.course_ratio = 1.0; p.course_mix = 0.9; p.course_detune_cents = 9.0; p.course_stagger_ms = 0.0; p.res[0] = { 90.0, 2.0, 2.0 };
                p.res[1] = { 250.0, 3.0, 1.5 }; p.res[2] = { 700.0, 2.0, 1.2 }; p.res[3] = { 3200.0, 2.0, 1.0 }; p.pick_db = -24.0; p.pick_hz = 2500.0;
                p.pick_ms = 4.0; p.thump_db = -14.0; p.thump_hz = 80.0; p.thump_ms = 25.0; p.attack_ms = 2.0; p.level = 0.0912;
                p.cutoff_order = 2.5; p.hf_pow = 1.0;
            }
        };

        class FeltPiano : public StringKeyboardInstrument {
        public:
            FeltPiano() : StringKeyboardInstrument("Felt Piano") {
                auto& p = recipe.plucked;
                p.inharm_B = 0.0003; p.inharm_B_oct = 0.8; p.tau_s = 0.945; p.tau_reg_exp = 0.7; p.hf_damp = 0.187; p.stage2_mix = 0.35; p.stage2_tau_mult = 5.0;
                p.pluck_pos = 0.125; p.comb_depth = 0.45; p.exc_tilt = 1.7; p.exc_tilt_soft = 1.2; p.cutoff_hz = 1170.0; p.cutoff_vel_gain = 0.6;
                p.extra_strings = 2; p.course_ratio = 1.0; p.course_mix = 0.9; p.course_detune_cents = 0.8; p.course_stagger_ms = 0.0; p.res[0] = { 90.0, 1.0, 2.0 };
                p.res[1] = { 250.0, 3.0, 1.5 }; p.res[2] = { 700.0, 3.5, 1.2 }; p.res[3] = { 3200.0, 2.0, 1.0 }; p.pick_db = -34.0; p.pick_hz = 2500.0;
                p.pick_ms = 4.0; p.thump_db = -14.0; p.thump_hz = 80.0; p.thump_ms = 25.0; p.attack_ms = 2.0; p.level = 0.0661;
                p.cutoff_order = 2.6; p.hf_pow = 1.0;
            }
        };

        class TackPiano : public StringKeyboardInstrument {
        public:
            TackPiano() : StringKeyboardInstrument("Tack Piano") {
                auto& p = recipe.plucked;
                p.inharm_B = 0.0003; p.inharm_B_oct = 0.8; p.tau_s = 0.285; p.tau_reg_exp = 0.85; p.hf_damp = 0.186; p.stage2_mix = 0.35; p.stage2_tau_mult = 5.0;
                p.pluck_pos = 0.115; p.comb_depth = 0.65; p.exc_tilt = 0.0; p.exc_tilt_soft = 0.6; p.cutoff_hz = 7000.0; p.cutoff_vel_gain = 1.2;
                p.extra_strings = 2; p.course_ratio = 1.0; p.course_mix = 0.9; p.course_detune_cents = 1.5; p.course_stagger_ms = 0.0; p.res[0] = { 90.0, 2.0, 2.0 };
                p.res[1] = { 250.0, 3.0, 1.5 }; p.res[2] = { 700.0, 2.0, 1.2 }; p.res[3] = { 3200.0, 2.0, 1.0 }; p.pick_db = -6.0; p.pick_hz = 4500.0;
                p.pick_ms = 3.0; p.thump_db = -14.0; p.thump_hz = 80.0; p.thump_ms = 25.0; p.attack_ms = 2.0; p.level = 0.0653;
                p.cutoff_order = 2.5; p.hf_pow = 1.0;
            }
        };

        // Objects on the strings: large stiffness, widely detuned unisons.
        class PreparedPiano : public StringKeyboardInstrument {
        public:
            PreparedPiano() : StringKeyboardInstrument("Prepared Piano") {
                auto& p = recipe.plucked;
                p.inharm_B = 0.002; p.inharm_B_oct = 0.5; p.tau_s = 0.405; p.tau_reg_exp = 0.7; p.hf_damp = 0.249; p.stage2_mix = 0.35; p.stage2_tau_mult = 5.0;
                p.pluck_pos = 0.125; p.comb_depth = 0.45; p.exc_tilt = 0.8; p.exc_tilt_soft = 1.6; p.cutoff_hz = 1530.0; p.cutoff_vel_gain = 1.2;
                p.extra_strings = 2; p.course_ratio = 1.0; p.course_mix = 0.9; p.course_detune_cents = 35.0; p.course_stagger_ms = 0.0; p.res[0] = { 90.0, 1.0, 2.0 };
                p.res[1] = { 250.0, 3.0, 1.5 }; p.res[2] = { 700.0, 3.5, 1.2 }; p.res[3] = { 3200.0, 2.0, 1.0 }; p.pick_db = -6.0; p.pick_hz = 3000.0;
                p.pick_ms = 4.0; p.thump_db = -8.0; p.thump_hz = 80.0; p.thump_ms = 25.0; p.attack_ms = 2.0; p.level = 0.091;
                p.cutoff_order = 2.6; p.hf_pow = 1.0;
            }
        };

        // Tape replay: wow and flutter, tape hiss, three detuned tracks.
        class Mellotron : public OrganKeyboardInstrument {
        public:
            Mellotron() : OrganKeyboardInstrument("Mellotron") {
                auto& o = recipe.organ;
                o.stops[0] = { 1.0, 1.0, 2.0, 0.0, 0.0, 8 };
                o.stops[1] = { 1.0, 0.8, 2.0, 0.0, 7.0, 8 };
                o.stops[2] = { 1.0, 0.6, 2.2, 0.0, -7.0, 6 };
                o.res[0] = { 900.0, 3.0, 1.2 }; o.attack_ms = 25.0; o.release_ms = 100.0; o.wow_cents = 5.0; o.flutter_cents = 2.5; o.drift_cents = 2.0;
                o.wind_db = -34.0; o.wind_hz = 5000.0; o.wind_q = 0.5; o.cutoff_hz = 3800.0; o.vel_sens = 0.3; recipe.stereo_width = 0.3;
                o.level = 0.1801;
            }
        };

        // Tibia with celeste rank and a heavy tremulant.
        class TheaterOrgan : public OrganKeyboardInstrument {
        public:
            TheaterOrgan() : OrganKeyboardInstrument("Theater Organ") {
                auto& o = recipe.organ;
                o.stops[0] = { 1.0, 1.0, 1.6, 0.7, 0.0, 8 };
                o.stops[1] = { 1.0, 0.8, 1.6, 0.7, 9.0, 8 };
                o.stops[2] = { 2.0, 0.4, 2.0, 0.6, 0.0, 5 };
                o.stops[3] = { 0.5, 0.4, 1.8, 0.0, 0.0, 6 };
                o.vib_rate_hz = 6.2; o.vib_depth_cents = 14.0; o.am_depth = 0.12; o.attack_ms = 30.0; o.release_ms = 120.0; o.chiff_db = -24.0;
                o.chiff_ms = 45.0; o.cutoff_hz = 6000.0; o.vel_sens = 0.0; recipe.stereo_width = 0.4; o.level = 0.132;
            }
        };

        // Musette: three free reeds per note, detuned +-8 cents (wet tuning), bellows noise.
        class Accordion : public OrganKeyboardInstrument {
        public:
            Accordion() : OrganKeyboardInstrument("Accordion") {
                auto& o = recipe.organ;
                o.stops[0] = { 1.0, 1.0, 1.0, 0.0, 0.0, 18 };
                o.stops[1] = { 1.0, 0.9, 1.0, 0.0, 8.0, 18 };
                o.stops[2] = { 1.0, 0.9, 1.0, 0.0, -8.0, 18 };
                o.stops[3] = { 2.0, 0.5, 1.2, 0.0, 0.0, 10 };
                o.res[0] = { 1500.0, 4.0, 1.5 }; o.res[1] = { 3200.0, 2.0, 1.5 }; o.attack_ms = 35.0; o.release_ms = 80.0; o.wind_db = -36.0;
                o.wind_hz = 2000.0; o.click_db = -34.0; o.click_hz = 1800.0; o.am_depth = 0.03; o.vib_rate_hz = 5.5; o.cutoff_hz = 4500.0;
                o.vel_sens = 0.3; recipe.stereo_width = 0.2; o.level = 0.135;
            }
        };

        class AccordionBass : public OrganKeyboardInstrument {
        public:
            AccordionBass() : OrganKeyboardInstrument("Accordion Bass") {
                auto& o = recipe.organ;
                o.stops[0] = { 1.0, 1.0, 1.0, 0.0, 0.0, 12 };
                o.stops[1] = { 0.5, 0.8, 1.0, 0.0, 0.0, 12 };
                o.res[0] = { 400.0, 3.0, 1.5 }; o.attack_ms = 30.0; o.release_ms = 70.0; o.wind_db = -38.0; o.wind_hz = 1200.0; o.cutoff_hz = 1800.0;
                o.vel_sens = 0.3; recipe.stereo_width = 0.15; o.level = 0.1232;
            }
        };

        class ChamberOrgan : public OrganKeyboardInstrument {
        public:
            ChamberOrgan() : OrganKeyboardInstrument("Chamber Organ") {
                auto& o = recipe.organ;
                o.stops[0] = { 1.0, 1.0, 2.0, 0.9, 0.0, 6 };
                o.stops[1] = { 2.0, 0.5, 2.5, 0.8, 0.0, 4 };
                o.stops[2] = { 4.0, 0.25, 1.3, 0.0, 0.0, 5 };
                o.attack_ms = 40.0; o.onset_ms = 30.0; o.release_ms = 120.0; o.chiff_db = -30.0; o.wind_db = -44.0; o.cutoff_hz = 4500.0;
                o.vel_sens = 0.0; recipe.stereo_width = 0.25; o.level = 0.143;
            }
        };

        // Free reeds in a wind chest.
        class Harmonium : public OrganKeyboardInstrument {
        public:
            Harmonium() : OrganKeyboardInstrument("Harmonium") {
                auto& o = recipe.organ;
                o.stops[0] = { 1.0, 1.0, 1.0, 0.0, 0.0, 16 };
                o.stops[1] = { 1.0, 0.6, 1.0, 0.0, 6.0, 16 };
                o.stops[2] = { 2.0, 0.4, 1.2, 0.0, 0.0, 8 };
                o.res[0] = { 800.0, 3.0, 1.5 }; o.res[1] = { 1800.0, 2.0, 1.5 }; o.attack_ms = 85.0; o.release_ms = 100.0; o.wind_db = -34.0;
                o.wind_hz = 1500.0; o.cutoff_hz = 3000.0; o.vel_sens = 0.3; o.level = 0.132;
            }
        };

        class ReedOrgan : public OrganKeyboardInstrument {
        public:
            ReedOrgan() : OrganKeyboardInstrument("Reed Organ") {
                auto& o = recipe.organ;
                o.stops[0] = { 1.0, 1.0, 1.0, 0.0, 0.0, 16 };
                o.stops[1] = { 1.0, 0.6, 1.0, 0.0, 8.0, 16 };
                o.stops[2] = { 2.0, 0.4, 1.2, 0.0, 0.0, 8 };
                o.res[0] = { 800.0, 3.0, 1.5 }; o.res[1] = { 1800.0, 2.0, 1.5 }; o.attack_ms = 40.0; o.release_ms = 90.0; o.wind_db = -36.0;
                o.wind_hz = 1500.0; o.cutoff_hz = 3400.0; o.vel_sens = 0.3; o.level = 0.135;
            }
        };

        // Strings with piezo pickups (no soundboard).
        class CPElectricPiano : public StringKeyboardInstrument {
        public:
            CPElectricPiano() : StringKeyboardInstrument("CP Electric Piano") {
                auto& p = recipe.plucked;
                p.inharm_B = 0.0002; p.inharm_B_oct = 0.5; p.tau_s = 0.6; p.hf_damp = 0.4; p.stage2_mix = 0.3; p.stage2_tau_mult = 4.0; p.pluck_pos = 0.125;
                p.comb_depth = 0.85; p.exc_tilt = 1.2; p.exc_tilt_soft = 1.2; p.cutoff_hz = 6500.0; p.cutoff_vel_gain = 0.8; p.extra_strings = 2;
                p.course_ratio = 1.0; p.course_mix = 0.9; p.course_detune_cents = 0.6; p.pickup_res = { 2500.0, 3.0, 1.5 }; p.pick_db = -22.0;
                p.pick_hz = 2500.0; p.thump_db = -22.0; p.thump_hz = 120.0; p.attack_ms = 2.0; p.level = 0.0902;
                recipe.gain *= 0.80;
            }
        };

        // Una corda: hammers strike only two of the three strings.
        class SoftPedalPiano : public StringKeyboardInstrument {
        public:
            SoftPedalPiano() : StringKeyboardInstrument("Soft-Pedal Piano") {
                auto& p = recipe.plucked;
                p.inharm_B = 0.0003; p.inharm_B_oct = 0.8; p.tau_s = 0.81; p.tau_reg_exp = 0.7; p.hf_damp = 0.187; p.stage2_mix = 0.35; p.stage2_tau_mult = 5.0;
                p.pluck_pos = 0.125; p.comb_depth = 0.45; p.exc_tilt = 1.5; p.exc_tilt_soft = 1.6; p.cutoff_hz = 1530.0; p.cutoff_vel_gain = 0.6;
                p.extra_strings = 1; p.course_ratio = 1.0; p.course_mix = 0.9; p.course_detune_cents = 0.8; p.course_stagger_ms = 0.0; p.res[0] = { 90.0, 1.0, 2.0 };
                p.res[1] = { 250.0, 3.0, 1.5 }; p.res[2] = { 700.0, 3.5, 1.2 }; p.res[3] = { 3200.0, 2.0, 1.0 }; p.pick_db = -24.0; p.pick_hz = 2500.0;
                p.pick_ms = 4.0; p.thump_db = -14.0; p.thump_hz = 80.0; p.thump_ms = 25.0; p.attack_ms = 2.0; p.level = 0.0933;
                p.cutoff_order = 2.6; p.hf_pow = 1.0;
            }
        };

    }
}
