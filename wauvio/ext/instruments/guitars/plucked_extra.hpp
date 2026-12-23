#pragma once
#include "../../core/model_instruments.hpp"

namespace wauvio {
    namespace instruments {
        using namespace wauvio::music;

        class PedalSteelGuitar : public PluckedModelInstrument {
        public:
            PedalSteelGuitar() : PluckedModelInstrument("Pedal Steel Guitar") {
                auto& p = recipe.plucked;
                p.inharm_B = 0.00015; p.tau_s = 1.2; p.hf_damp = 0.15; p.stage2_mix = 0.15; p.pluck_pos = 0.14; p.pickup_pos = 0.18; p.pickup_depth = 0.9;
                p.pickup_res = { 2800.0, 4.0, 1.5 }; p.cutoff_hz = 6000.0; p.pick_db = -18.0; p.pick_hz = 4500.0; p.thump_db = -34.0; p.twang_cents = 5.0;
                p.twang_ms = 40.0;
                p.cutoff_order = 1.8;
            }
        };

        class LapSteelGuitar : public PluckedModelInstrument {
        public:
            LapSteelGuitar() : PluckedModelInstrument("Lap Steel Guitar") {
                auto& p = recipe.plucked;
                p.inharm_B = 0.00015; p.tau_s = 1.0; p.hf_damp = 0.18; p.stage2_mix = 0.15; p.pluck_pos = 0.14; p.pickup_pos = 0.2; p.pickup_depth = 0.9;
                p.pickup_res = { 2800.0, 4.0, 1.5 }; p.cutoff_hz = 5600.0; p.pick_db = -18.0; p.pick_hz = 4500.0; p.thump_db = -34.0; p.twang_cents = 5.0;
                p.twang_ms = 40.0;
                p.cutoff_order = 1.8;
            }
        };

        // Archtop with the neck humbucker and tone rolled off.
        class JazzGuitar : public PluckedModelInstrument {
        public:
            JazzGuitar() : PluckedModelInstrument("Jazz Guitar") {
                auto& p = recipe.plucked;
                p.inharm_B = 0.00015; p.tau_s = 0.45; p.hf_damp = 0.3; p.stage2_mix = 0.15; p.pluck_pos = 0.14; p.pickup_pos = 0.22; p.pickup_depth = 0.9;
                p.pickup_res = { 2000.0, 3.0, 1.5 }; p.cutoff_hz = 2240.0; p.pick_db = -26.0; p.pick_hz = 4500.0; p.thump_db = -34.0; p.twang_cents = 5.0;
                p.twang_ms = 40.0; p.res[0] = { 120.0, 3.0, 4.0 }; p.res[1] = { 230.0, 3.0, 3.0 };
                p.cutoff_order = 2.0; p.tau_reg_exp = 0.5;
            }
        };

        class BaritoneGuitar : public PluckedModelInstrument {
        public:
            BaritoneGuitar() : PluckedModelInstrument("Baritone Guitar") {
                auto& p = recipe.plucked;
                p.inharm_B = 0.0003; p.tau_s = 0.39; p.tau_reg_exp = 0.5; p.hf_damp = 0.35; p.stage2_mix = 0.25; p.stage2_tau_mult = 4.0;
                p.pluck_pos = 0.104; p.comb_depth = 0.85; p.exc_tilt = 1.2; p.exc_tilt_soft = 0.8; p.res[0] = { 80.0, 4.0, 6.0 }; p.res[1] = { 160.0, 4.0, 5.0 };
                p.res[2] = { 320.0, 2.0, 3.0 }; p.res[3] = { 2500.0, 3.0, 1.0 }; p.cutoff_hz = 3900.0; p.pick_db = -16.0; p.pick_hz = 5000.0;
                p.pick_ms = 3.0; p.thump_db = -26.0; p.thump_hz = 200.0; p.thump_ms = 15.0; p.twang_cents = 6.0; p.twang_ms = 50.0;
                p.cutoff_order = 2.0;
            }
        };

        class AcousticBassGuitar : public PluckedModelInstrument {
        public:
            AcousticBassGuitar() : PluckedModelInstrument("Acoustic Bass Guitar") {
                auto& p = recipe.plucked;
                p.inharm_B = 0.0001; p.tau_s = 0.45; p.hf_damp = 0.3; p.stage2_mix = 0.25; p.pluck_pos = 0.2; p.exc_tilt = 0.9; p.exc_tilt_soft = 1.0;
                p.pickup_pos = 0.0; p.pickup_depth = 0.85; p.cutoff_hz = 1650.0; p.pick_db = -24.0; p.pick_hz = 1500.0; p.thump_db = -16.0;
                p.thump_hz = 100.0; p.thump_ms = 20.0; p.twang_cents = 8.0; p.twang_ms = 70.0; p.res[0] = { 80.0, 5.0, 6.0 }; p.res[1] = { 160.0, 4.0, 5.0 };
                p.cutoff_order = 1.8; p.comb_depth = 0.7;
            }
        };

        class BassUkulele : public PluckedModelInstrument {
        public:
            BassUkulele() : PluckedModelInstrument("Bass Ukulele") {
                auto& p = recipe.plucked;
                p.inharm_B = 5e-05; p.tau_s = 0.264; p.hf_damp = 0.5; p.stage2_mix = 0.2; p.pluck_pos = 0.2; p.exc_tilt = 0.9; p.exc_tilt_soft = 1.0;
                p.res[0] = { 110.0, 4.0, 5.0 }; p.res[1] = { 230.0, 3.0, 4.0 }; p.cutoff_hz = 1800.0; p.pick_db = -30.0; p.pick_hz = 3000.0;
                p.thump_db = -14.0; p.thump_hz = 120.0; p.thump_ms = 12.0; p.attack_ms = 3.0;
                p.cutoff_order = 2.0; p.tau_reg_exp = 0.6; p.comb_depth = 0.76;
            }
        };

        class Cavaquinho : public PluckedModelInstrument {
        public:
            Cavaquinho() : PluckedModelInstrument("Cavaquinho") {
                auto& p = recipe.plucked;
                p.inharm_B = 0.0002; p.tau_s = 0.24; p.tau_reg_exp = 0.6; p.hf_damp = 0.35; p.stage2_mix = 0.25; p.stage2_tau_mult = 4.0;
                p.pluck_pos = 0.16; p.comb_depth = 0.76; p.exc_tilt = 0.4; p.exc_tilt_soft = 0.8; p.res[0] = { 330.0, 4.0, 5.0 }; p.res[1] = { 1000.0, 3.0, 2.0 };
                p.res[2] = { 2800.0, 3.0, 1.0 }; p.cutoff_hz = 7500.0; p.pick_db = -12.0; p.pick_hz = 5000.0; p.pick_ms = 3.0; p.thump_db = -26.0;
                p.thump_hz = 200.0; p.thump_ms = 15.0; p.twang_cents = 6.0; p.twang_ms = 50.0;
                p.cutoff_order = 2.0;
                recipe.gain *= 0.86;
            }
        };

        class TresCubano : public PluckedModelInstrument {
        public:
            TresCubano() : PluckedModelInstrument("Tres Cubano") {
                auto& p = recipe.plucked;
                p.inharm_B = 0.0002; p.tau_s = 0.25; p.tau_reg_exp = 0.5; p.hf_damp = 0.262; p.stage2_mix = 0.25; p.stage2_tau_mult = 4.0;
                p.pluck_pos = 0.16; p.comb_depth = 0.85; p.exc_tilt = 0.85; p.exc_tilt_soft = 0.8; p.res[0] = { 98.0, 4.0, 6.0 }; p.res[1] = { 200.0, 4.0, 5.0 };
                p.res[2] = { 400.0, 2.0, 3.0 }; p.res[3] = { 2500.0, 3.0, 1.0 }; p.cutoff_hz = 7200.0; p.pick_db = -12.0; p.pick_hz = 5000.0;
                p.pick_ms = 3.0; p.thump_db = -26.0; p.thump_hz = 200.0; p.thump_ms = 15.0; p.twang_cents = 6.0; p.twang_ms = 50.0; p.extra_strings = 2;
                p.course_ratio = 1.0; p.course_mix = 0.8; p.course_detune_cents = 5.0; p.course_stagger_ms = 1.0; p.course_octave_below_midi = -1.0;
            }
        };

        class Tiple : public PluckedModelInstrument {
        public:
            Tiple() : PluckedModelInstrument("Tiple") {
                auto& p = recipe.plucked;
                p.inharm_B = 0.0002; p.tau_s = 0.28; p.tau_reg_exp = 0.5; p.hf_damp = 0.262; p.stage2_mix = 0.25; p.stage2_tau_mult = 4.0;
                p.pluck_pos = 0.16; p.comb_depth = 0.85; p.exc_tilt = 0.85; p.exc_tilt_soft = 0.8; p.res[0] = { 98.0, 4.0, 6.0 }; p.res[1] = { 200.0, 4.0, 5.0 };
                p.res[2] = { 400.0, 2.0, 3.0 }; p.res[3] = { 2500.0, 3.0, 1.0 }; p.cutoff_hz = 5850.0; p.pick_db = -16.0; p.pick_hz = 5000.0;
                p.pick_ms = 3.0; p.thump_db = -26.0; p.thump_hz = 200.0; p.thump_ms = 15.0; p.twang_cents = 6.0; p.twang_ms = 50.0; p.extra_strings = 1;
                p.course_ratio = 1.0; p.course_mix = 0.7; p.course_detune_cents = 5.0; p.course_stagger_ms = 1.0; p.course_octave_below_midi = -1.0;
            }
        };

        class Vihuela : public PluckedModelInstrument {
        public:
            Vihuela() : PluckedModelInstrument("Vihuela") {
                auto& p = recipe.plucked;
                p.inharm_B = 5e-05; p.tau_s = 0.3; p.hf_damp = 0.413; p.stage2_mix = 0.2; p.pluck_pos = 0.2; p.exc_tilt = 1.35; p.exc_tilt_soft = 1.0;
                p.res[0] = { 95.0, 4.0, 6.0 }; p.res[1] = { 190.0, 4.0, 5.0 }; p.res[2] = { 400.0, 2.0, 3.0 }; p.res[3] = { 2200.0, 2.0, 1.0 };
                p.cutoff_hz = 4050.0; p.pick_db = -30.0; p.pick_hz = 3000.0; p.thump_db = -22.0; p.thump_hz = 150.0; p.thump_ms = 12.0; p.attack_ms = 3.0;
                p.tau_reg_exp = 0.5;
            }
        };

        class Domra : public PluckedModelInstrument {
        public:
            Domra() : PluckedModelInstrument("Domra") {
                auto& p = recipe.plucked;
                p.inharm_B = 0.0002; p.tau_s = 0.3; p.tau_reg_exp = 0.5; p.hf_damp = 0.262; p.stage2_mix = 0.25; p.stage2_tau_mult = 4.0;
                p.pluck_pos = 0.16; p.comb_depth = 0.85; p.exc_tilt = 0.85; p.exc_tilt_soft = 0.8; p.res[0] = { 300.0, 4.0, 5.0 }; p.res[1] = { 1000.0, 3.0, 2.0 };
                p.cutoff_hz = 5850.0; p.pick_db = -16.0; p.pick_hz = 5000.0; p.pick_ms = 3.0; p.thump_db = -26.0; p.thump_hz = 200.0; p.thump_ms = 15.0;
                p.twang_cents = 6.0; p.twang_ms = 50.0;
            }
        };

        class Gusli : public PluckedModelInstrument {
        public:
            Gusli() : PluckedModelInstrument("Gusli") {
                auto& p = recipe.plucked;
                p.inharm_B = 0.0002; p.tau_s = 1.0; p.tau_reg_exp = 0.5; p.hf_damp = 0.188; p.stage2_mix = 0.25; p.stage2_tau_mult = 4.0;
                p.pluck_pos = 0.16; p.comb_depth = 0.85; p.exc_tilt = 1.05; p.exc_tilt_soft = 0.8; p.res[0] = { 200.0, 3.0, 3.0 }; p.res[1] = { 600.0, 3.0, 2.0 };
                p.cutoff_hz = 4950.0; p.pick_db = -16.0; p.pick_hz = 5000.0; p.pick_ms = 3.0; p.thump_db = -26.0; p.thump_hz = 200.0; p.thump_ms = 15.0;
                p.twang_cents = 6.0; p.twang_ms = 50.0;
                recipe.nuance.ring_s = 2.5; recipe.nuance.damp_s = 0.5;
            }
        };

        // Buzzing bridge emulated with saturation and extra stiffness (estimate).
        class ElectricSitar : public PluckedModelInstrument {
        public:
            ElectricSitar() : PluckedModelInstrument("Electric Sitar") {
                auto& p = recipe.plucked;
                p.inharm_B = 0.0005; p.tau_s = 0.5; p.hf_damp = 0.18; p.stage2_mix = 0.15; p.pluck_pos = 0.14; p.pickup_pos = 0.12; p.pickup_depth = 0.9;
                p.pickup_res = { 2800.0, 4.0, 1.5 }; p.cutoff_hz = 9000.0; p.pick_db = -18.0; p.pick_hz = 4500.0; p.thump_db = -34.0; p.twang_cents = 5.0;
                p.twang_ms = 40.0; p.drive = 1.5; p.cab_lp_hz = 7000.0; p.level = 0.16;
            }
        };

    }
}
