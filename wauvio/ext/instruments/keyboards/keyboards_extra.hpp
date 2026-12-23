#pragma once
#include "../../core/model_instruments.hpp"

namespace wauvio {
    namespace instruments {
        using namespace wauvio::music;

        // Tangent strike: soft, dark, short (Bebung vibrato is not modelled).
        class Clavichord : public StringKeyboardInstrument {
        public:
            Clavichord() : StringKeyboardInstrument("Clavichord") {
                auto& p = recipe.plucked;
                p.inharm_B = 0.0001; p.tau_s = 0.45; p.hf_damp = 0.5; p.stage2_mix = 0.0; p.pluck_pos = 0.15; p.comb_depth = 0.85; p.exc_tilt = 1.4;
                p.exc_tilt_soft = 0.6; p.cutoff_hz = 3600.0; p.vel_sens = 0.8; p.res[0] = { 200.0, 3.0, 3.0 }; p.pick_db = -26.0; p.thump_db = -24.0;
                p.attack_ms = 3.0; p.level = 0.1683;
                p.tau_reg_exp = 0.6; p.cutoff_order = 2.0;
            }
        };

        class Virginal : public StringKeyboardInstrument {
        public:
            Virginal() : StringKeyboardInstrument("Virginal") {
                auto& p = recipe.plucked;
                p.inharm_B = 6e-05; p.tau_s = 0.42; p.hf_damp = 0.18; p.stage2_mix = 0.05; p.pluck_pos = 0.15; p.comb_depth = 0.85; p.exc_tilt = 0.35;
                p.exc_tilt_soft = 0.0; p.vel_sens = 0.1; p.cutoff_hz = 7000.0; p.res[0] = { 300.0, 3.0, 3.0 }; p.pick_db = -16.0; p.pick_hz = 5500.0;
                p.pick_ms = 2.0; p.thump_db = -24.0; p.thump_hz = 350.0; p.attack_ms = 1.0; p.level = 0.1277;
                p.tau_reg_exp = 0.5;
            }
        };

        // Light strings, leather hammers, two strings per note.
        class Fortepiano : public StringKeyboardInstrument {
        public:
            Fortepiano() : StringKeyboardInstrument("Fortepiano") {
                auto& p = recipe.plucked;
                p.inharm_B = 0.00012; p.inharm_B_oct = 0.5; p.tau_s = 0.3; p.tau_reg_exp = 0.6; p.hf_damp = 0.45; p.stage2_mix = 0.15; p.stage2_tau_mult = 5.0;
                p.pluck_pos = 0.125; p.comb_depth = 0.55; p.exc_tilt = 0.8; p.exc_tilt_soft = 1.6; p.cutoff_hz = 3380.0; p.cutoff_vel_gain = 1.0;
                p.extra_strings = 1; p.course_ratio = 1.0; p.course_mix = 0.9; p.course_detune_cents = 0.8; p.course_stagger_ms = 0.0; p.res[0] = { 90.0, 3.0, 2.0 };
                p.res[1] = { 250.0, 3.0, 1.5 }; p.res[2] = { 700.0, 2.0, 1.2 }; p.res[3] = { 3200.0, 2.0, 1.0 }; p.pick_db = -20.0; p.pick_hz = 2500.0;
                p.pick_ms = 4.0; p.thump_db = -22.0; p.thump_hz = 80.0; p.thump_ms = 25.0; p.attack_ms = 2.0; p.level = 0.0851;
                p.cutoff_order = 2.2;
            }
        };

        // Reed struck by a sticky pad (pad tick), electrostatic pickup.
        class Pianet : public StringKeyboardInstrument {
        public:
            Pianet() : StringKeyboardInstrument("Pianet") {
                auto& p = recipe.plucked;
                p.comb_depth = 0.0; p.stage2_mix = 0.0; p.cutoff_hz = 2200.0; p.cutoff_order = 1.0; p.cutoff_vel_gain = 0.5;
                p.pick_db = -26.0; p.pick_hz = 1500.0; p.pick_ms = 4.0; p.thump_db = -22.0; p.thump_hz = 160.0; p.thump_ms = 30.0; p.attack_ms = 6.0; p.level = 0.287;
                p.modes[0] = { 1.0, 1.0, 1.0 };
                p.modes[1] = { 6.27, 0.14, 0.1 };
                p.modes[2] = { 17.55, 0.028, 0.04 };
                p.tau_s = 0.8; p.tau_reg_exp = 0.44; p.pickup_bark = 0.28; p.pickup_offset = 0.32; p.pickup_bark_oct = 0.35; p.struck = true;
                recipe.nuance.ripple_db = 1.0;                             // no soundboard
            }
        };

        class FMElectricPiano : public KeyboardInstrument {
        public:
            FMElectricPiano() : KeyboardInstrument("FM Electric Piano") {
                recipe.use_fm = true; recipe.fm_ratio = 1.0; recipe.fm_index = 2.0; recipe.osc_mix = 0.6;
                recipe.filter_cutoff = 6500.0; recipe.envelope.decay = 1.8;
            }
        };

        // Transistor divider organ: square-wave (odd) 8, 4, 2 foot stops with vibrato.
        class FarfisaOrgan : public OrganKeyboardInstrument {
        public:
            FarfisaOrgan() : OrganKeyboardInstrument("Farfisa Organ") {
                auto& o = recipe.organ;
                o.stops[0] = { 1.0, 1.0, 1.0, 1.0, 0.0, 14 };
                o.stops[1] = { 2.0, 0.7, 1.0, 1.0, 0.0, 10 };
                o.stops[2] = { 4.0, 0.3, 1.0, 1.0, 0.0, 6 };
                o.vib_rate_hz = 6.0; o.vib_depth_cents = 10.0; o.attack_ms = 5.0; o.release_ms = 40.0; o.click_db = -30.0; o.drift_cents = 1.5;
                o.cutoff_hz = 3800.0; o.vel_sens = 0.0; recipe.stereo_width = 0.2; o.level = 0.135;
            }
        };

        class VoxContinental : public OrganKeyboardInstrument {
        public:
            VoxContinental() : OrganKeyboardInstrument("Vox Continental") {
                auto& o = recipe.organ;
                o.stops[0] = { 1.0, 1.0, 1.0, 1.0, 0.0, 14 };
                o.stops[1] = { 2.0, 0.5, 2.0, 1.0, 0.0, 6 };
                o.res[0] = { 1600.0, 5.0, 1.2 }; o.attack_ms = 5.0; o.release_ms = 40.0; o.click_db = -30.0; o.drift_cents = 1.0; o.cutoff_hz = 5200.0;
                o.vel_sens = 0.0; o.level = 0.1447;
            }
        };

        // Single free reed in a small cavity, breath noise.
        class Melodica : public OrganKeyboardInstrument {
        public:
            Melodica() : OrganKeyboardInstrument("Melodica") {
                auto& o = recipe.organ;
                o.stops[0] = { 1.0, 1.0, 1.1, 0.0, 0.0, 14 };
                o.res[0] = { 1800.0, 3.0, 1.5 }; o.attack_ms = 45.0; o.release_ms = 70.0; o.wind_db = -24.8; o.wind_hz = 2500.0; o.vib_rate_hz = 5.0;
                o.vib_depth_cents = 4.0; o.vib_delay_s = 0.3; o.am_depth = 0.04; o.cutoff_hz = 4000.0; o.vel_sens = 0.4; o.level = 0.1464;
            }
        };

        // Beating-reed stop: buzzy, strong formants near 1 and 2.3 kHz.
        class RegalOrgan : public OrganKeyboardInstrument {
        public:
            RegalOrgan() : OrganKeyboardInstrument("Regal Organ") {
                auto& o = recipe.organ;
                o.stops[0] = { 1.0, 1.0, 0.6, 0.0, 0.0, 20 };
                o.res[0] = { 1000.0, 6.0, 1.2 }; o.res[1] = { 2300.0, 3.0, 1.5 }; o.attack_ms = 30.0; o.release_ms = 60.0; o.click_db = -34.0;
                o.cutoff_hz = 4500.0; o.vel_sens = 0.0; o.level = 0.1183;
                recipe.nuance.motion_db = 1.2; o.wind_db = -38.0;
            }
        };

        class PositiveOrgan : public OrganKeyboardInstrument {
        public:
            PositiveOrgan() : OrganKeyboardInstrument("Positive Organ") {
                auto& o = recipe.organ;
                o.stops[0] = { 1.0, 1.0, 2.0, 0.9, 0.0, 6 };
                o.stops[1] = { 2.0, 0.5, 1.4, 0.0, -1.6, 6 };
                o.stops[2] = { 4.0, 0.25, 1.4, 0.0, 1.8, 5 };
                o.attack_ms = 50.0; o.onset_ms = 30.0; o.release_ms = 120.0; o.chiff_db = -25.0; o.wind_db = -39.0; o.cutoff_hz = 4500.0;
                o.vel_sens = 0.0; o.level = 0.1471;
                recipe.nuance.motion_db = 1.0;
            }
        };

    }
}
