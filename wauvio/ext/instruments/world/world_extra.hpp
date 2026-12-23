#pragma once
#include "../../core/model_instruments.hpp"

namespace wauvio {
    namespace instruments {
        using namespace wauvio::music;

        // Long neck, thin steel courses, plectrum.
        class Saz : public PluckedModelInstrument {
        public:
            Saz() : PluckedModelInstrument("Saz") {
                auto& p = recipe.plucked;
                p.inharm_B = 2e-4; p.tau_s = 0.35; p.tau_reg_exp = 0.4; p.hf_damp = 0.14; p.hf_pow = 1.2; p.stage2_mix = 0.25; p.stage2_tau_mult = 4.0;
                p.pluck_pos = 0.13; p.exc_tilt = 1.0; p.exc_tilt_soft = 0.8; p.cutoff_hz = 7000.0; p.res[0] = { 230.0, 4.0, 4.0 }; p.res[1] = { 500.0, 3.0, 3.0 };
                p.res[2] = { 2200.0, 3.0, 1.2 };
                p.pick_db = -12.0; p.pick_hz = 4500.0; p.pick_ms = 2.0; p.thump_db = -24.0; p.thump_hz = 200.0;
                p.extra_strings = 1; p.course_ratio = 1.0; p.course_mix = 0.8; p.course_detune_cents = 5.0; p.course_stagger_ms = 1.5; p.course_octave_below_midi = 58.0;
                recipe.gain *= 0.74;
            }
        };

        // Triple courses over a skin-covered bridge: bright, shimmering.
        class Qanun : public PluckedModelInstrument {
        public:
            Qanun() : PluckedModelInstrument("Qanun") {
                auto& p = recipe.plucked;
                p.inharm_B = 7e-5; p.tau_s = 0.55; p.tau_reg_exp = 0.4; p.hf_damp = 0.14; p.hf_pow = 1.2; p.stage2_mix = 0.25; p.stage2_tau_mult = 4.0;
                p.pluck_pos = 0.11; p.exc_tilt = 1.0; p.exc_tilt_soft = 0.8; p.cutoff_hz = 7500.0; p.res[0] = { 300.0, 3.0, 3.0 }; p.res[1] = { 700.0, 4.0, 2.0 };
                p.res[2] = { 2500.0, 3.0, 1.2 };
                p.pick_db = -12.0; p.pick_hz = 4000.0; p.pick_ms = 2.0; p.thump_db = -24.0; p.thump_hz = 200.0;
                p.extra_strings = 2; p.course_ratio = 1.0; p.course_mix = 0.9; p.course_detune_cents = 3.0; p.course_stagger_ms = 1.0; recipe.stereo_width = 0.35;
                recipe.nuance.ring_s = 2.0; recipe.nuance.damp_s = 0.35;
                recipe.gain *= 0.66;
            }
        };

        // Struck with cotton-wrapped hammers, four strings to a note, with a damper pedal.
        class Cimbalom : public PluckedModelInstrument {
        public:
            Cimbalom() : PluckedModelInstrument("Cimbalom") {
                auto& p = recipe.plucked;
                p.inharm_B = 2e-4; p.tau_s = 0.75; p.tau_reg_exp = 0.4; p.hf_damp = 0.1; p.hf_pow = 1.2; p.stage2_mix = 0.25; p.stage2_tau_mult = 4.0;
                p.pluck_pos = 0.09; p.exc_tilt = 1.0; p.exc_tilt_soft = 0.8; p.cutoff_hz = 6500.0; p.res[0] = { 120.0, 3.0, 3.0 }; p.res[1] = { 280.0, 3.0, 3.0 };
                p.res[2] = { 900.0, 2.0, 1.5 };
                p.pick_db = -16.0; p.pick_hz = 1800.0; p.pick_ms = 4.0; p.thump_db = -16.0; p.thump_hz = 160.0;
                p.extra_strings = 3; p.course_ratio = 1.0; p.course_mix = 0.9; p.course_detune_cents = 2.0; p.course_stagger_ms = 0.3; p.attack_ms = 2.0;
                recipe.nuance.ring_s = 2.0; recipe.nuance.damp_s = 0.25;
                recipe.gain *= 0.52;
            }
        };

        // Light bamboo hammers on steel courses.
        class Yangqin : public PluckedModelInstrument {
        public:
            Yangqin() : PluckedModelInstrument("Yangqin") {
                auto& p = recipe.plucked;
                p.inharm_B = 2e-4; p.tau_s = 0.6; p.tau_reg_exp = 0.4; p.hf_damp = 0.08; p.hf_pow = 1.2; p.stage2_mix = 0.25; p.stage2_tau_mult = 4.0;
                p.pluck_pos = 0.08; p.exc_tilt = 0.9; p.exc_tilt_soft = 0.8; p.cutoff_hz = 8000.0; p.res[0] = { 200.0, 3.0, 3.0 }; p.res[1] = { 450.0, 3.0, 3.0 };
                p.res[2] = { 2200.0, 3.0, 1.2 };
                p.pick_db = -13.0; p.pick_hz = 3000.0; p.pick_ms = 3.0; p.thump_db = -20.0; p.thump_hz = 220.0;
                p.extra_strings = 3; p.course_ratio = 1.0; p.course_mix = 0.9; p.course_detune_cents = 2.5; p.course_stagger_ms = 0.3; recipe.nuance.ring_s = 2.5;
                recipe.nuance.damp_s = 0.6;
                recipe.gain *= 0.55;
            }
        };

        // Round body, mellow.
        class Ruan : public PluckedModelInstrument {
        public:
            Ruan() : PluckedModelInstrument("Ruan") {
                auto& p = recipe.plucked;
                p.inharm_B = 1e-4; p.tau_s = 0.4; p.tau_reg_exp = 0.4; p.hf_damp = 0.2; p.hf_pow = 1.2; p.stage2_mix = 0.25; p.stage2_tau_mult = 4.0;
                p.pluck_pos = 0.15; p.exc_tilt = 1.2; p.exc_tilt_soft = 0.8; p.cutoff_hz = 5000.0; p.res[0] = { 250.0, 4.0, 4.0 }; p.res[1] = { 500.0, 3.0, 3.0 };
                p.res[2] = { 1500.0, 2.0, 1.5 };
                p.pick_db = -15.0; p.pick_hz = 3000.0; p.pick_ms = 3.0; p.thump_db = -24.0; p.thump_hz = 200.0;
            }
        };

        // Small, high and hard.
        class Liuqin : public PluckedModelInstrument {
        public:
            Liuqin() : PluckedModelInstrument("Liuqin") {
                auto& p = recipe.plucked;
                p.inharm_B = 4e-4; p.tau_s = 0.2; p.tau_reg_exp = 0.4; p.hf_damp = 0.12; p.hf_pow = 1.2; p.stage2_mix = 0.25; p.stage2_tau_mult = 4.0;
                p.pluck_pos = 0.1; p.exc_tilt = 0.8; p.exc_tilt_soft = 0.8; p.cutoff_hz = 9000.0; p.res[0] = { 600.0, 4.0, 4.0 }; p.res[1] = { 1200.0, 4.0, 3.0 };
                p.res[2] = { 3200.0, 4.0, 1.2 };
                p.pick_db = -9.0; p.pick_hz = 5000.0; p.pick_ms = 2.0; p.thump_db = -24.0; p.thump_hz = 200.0;
                recipe.gain *= 0.74;
            }
        };

        // Nylon strings over a calabash and skin, plucked by thumbs and forefingers.
        class Kora : public PluckedModelInstrument {
        public:
            Kora() : PluckedModelInstrument("Kora") {
                auto& p = recipe.plucked;
                p.inharm_B = 5e-5; p.tau_s = 0.6; p.tau_reg_exp = 0.4; p.hf_damp = 0.22; p.hf_pow = 1.2; p.stage2_mix = 0.25; p.stage2_tau_mult = 4.0;
                p.pluck_pos = 0.14; p.exc_tilt = 1.2; p.exc_tilt_soft = 0.8; p.cutoff_hz = 6000.0; p.res[0] = { 180.0, 4.0, 4.0 }; p.res[1] = { 400.0, 3.0, 3.0 };
                p.res[2] = { 1100.0, 3.0, 1.5 };
                p.pick_db = -20.0; p.pick_hz = 2500.0; p.pick_ms = 3.0; p.thump_db = -18.0; p.thump_hz = 180.0;
                recipe.stereo_width = 0.35; recipe.nuance.ring_s = 2.0; recipe.nuance.damp_s = 0.4;
                recipe.gain *= 1.25;
            }
        };

        // Skin-topped lute: dry and percussive.
        class Ngoni : public PluckedModelInstrument {
        public:
            Ngoni() : PluckedModelInstrument("Ngoni") {
                auto& p = recipe.plucked;
                p.inharm_B = 5e-5; p.tau_s = 0.22; p.tau_reg_exp = 0.4; p.hf_damp = 0.25; p.hf_pow = 1.2; p.stage2_mix = 0.25; p.stage2_tau_mult = 4.0;
                p.pluck_pos = 0.12; p.exc_tilt = 1.1; p.exc_tilt_soft = 0.8; p.cutoff_hz = 4500.0; p.res[0] = { 300.0, 5.0, 3.0 }; p.res[1] = { 800.0, 5.0, 2.0 };
                p.res[2] = { 1900.0, 3.0, 1.5 };
                p.pick_db = -12.0; p.pick_hz = 2500.0; p.pick_ms = 3.0; p.thump_db = -12.0; p.thump_hz = 250.0;
                recipe.gain *= 0.84;
            }
        };

        // Curved bridge like the sitar's, but heavier strings and a wooden body: rounder buzz, longer notes.
        class Veena : public PluckedModelInstrument {
        public:
            Veena() : PluckedModelInstrument("Veena") {
                auto& p = recipe.plucked;
                p.inharm_B = 1e-4; p.tau_s = 1.3; p.tau_reg_exp = 0.4; p.hf_damp = 0.09; p.hf_pow = 1.2; p.stage2_mix = 0.25; p.stage2_tau_mult = 4.0;
                p.pluck_pos = 0.12; p.exc_tilt = 1.1; p.exc_tilt_soft = 0.8; p.cutoff_hz = 6500.0; p.res[0] = { 180.0, 3.0, 3.0 }; p.res[1] = { 500.0, 3.0, 2.0 };
                p.res[2] = { 1500.0, 3.0, 1.5 };
                p.pick_db = -16.0; p.pick_hz = 3000.0; p.pick_ms = 3.0; p.thump_db = -24.0; p.thump_hz = 200.0;
                p.buzz_db = 8.0; p.buzz_hz = 4500.0; p.buzz_tau_s = 0.7; p.extra_strings = 1; p.course_ratio = 1.0; p.course_mix = 0.2; p.course_detune_cents = 4.0;
                p.course_stagger_ms = 25.0; recipe.nuance.ring_s = 2.0; recipe.nuance.damp_s = 0.5;
                recipe.gain *= 1.39;
            }
        };

        // The jawari drone: soft pluck, then a slow bright sweep through the partials.
        class Tanpura : public PluckedModelInstrument {
        public:
            Tanpura() : PluckedModelInstrument("Tanpura") {
                auto& p = recipe.plucked;
                p.inharm_B = 1e-4; p.tau_s = 2.2; p.tau_reg_exp = 0.4; p.hf_damp = 0.05; p.hf_pow = 1.2; p.stage2_mix = 0.25; p.stage2_tau_mult = 4.0;
                p.pluck_pos = 0.3; p.exc_tilt = 1.2; p.exc_tilt_soft = 0.8; p.cutoff_hz = 7000.0; p.res[0] = { 150.0, 3.0, 3.0 }; p.res[1] = { 400.0, 3.0, 2.0 };
                p.res[2] = { 1300.0, 2.0, 1.5 };
                p.pick_db = -36.0; p.pick_hz = 1500.0; p.pick_ms = 4.0; p.thump_db = -28.0; p.thump_hz = 150.0;
                p.buzz_db = 14.0; p.buzz_hz = 5000.0; p.buzz_tau_s = 1.2; p.attack_ms = 6.0; recipe.stereo_width = 0.4; recipe.nuance.ring_s = 4.0;
                recipe.nuance.damp_s = 1.5;
                recipe.gain *= 1.91;
            }
        };

        // Double-bowl body with a lambskin top.
        class Tar : public PluckedModelInstrument {
        public:
            Tar() : PluckedModelInstrument("Tar") {
                auto& p = recipe.plucked;
                p.inharm_B = 1.5e-4; p.tau_s = 0.35; p.tau_reg_exp = 0.4; p.hf_damp = 0.16; p.hf_pow = 1.2; p.stage2_mix = 0.25; p.stage2_tau_mult = 4.0;
                p.pluck_pos = 0.12; p.exc_tilt = 1.0; p.exc_tilt_soft = 0.8; p.cutoff_hz = 6500.0; p.res[0] = { 450.0, 5.0, 3.0 }; p.res[1] = { 1000.0, 5.0, 2.0 };
                p.res[2] = { 2600.0, 3.0, 1.5 };
                p.pick_db = -11.0; p.pick_hz = 3800.0; p.pick_ms = 3.0; p.thump_db = -16.0; p.thump_hz = 300.0;
                p.extra_strings = 1; p.course_ratio = 1.0; p.course_mix = 0.85; p.course_detune_cents = 4.0; p.course_stagger_ms = 1.0;
                recipe.gain *= 0.77;
            }
        };

        // Small wooden body played with a fingernail: thin and delicate.
        class Setar : public PluckedModelInstrument {
        public:
            Setar() : PluckedModelInstrument("Setar") {
                auto& p = recipe.plucked;
                p.inharm_B = 1.5e-4; p.tau_s = 0.4; p.tau_reg_exp = 0.4; p.hf_damp = 0.15; p.hf_pow = 1.2; p.stage2_mix = 0.25; p.stage2_tau_mult = 4.0;
                p.pluck_pos = 0.13; p.exc_tilt = 1.1; p.exc_tilt_soft = 0.8; p.cutoff_hz = 7000.0; p.res[0] = { 300.0, 4.0, 4.0 }; p.res[1] = { 650.0, 3.0, 3.0 };
                p.res[2] = { 2400.0, 3.0, 1.2 };
                p.pick_db = -18.0; p.pick_hz = 4000.0; p.pick_ms = 2.0; p.thump_db = -24.0; p.thump_hz = 200.0;
                p.extra_strings = 1; p.course_ratio = 1.0; p.course_mix = 0.5; p.course_detune_cents = 4.0; p.course_stagger_ms = 1.0;
            }
        };

        // Two silk or nylon strings on a long neck.
        class Dutar : public PluckedModelInstrument {
        public:
            Dutar() : PluckedModelInstrument("Dutar") {
                auto& p = recipe.plucked;
                p.inharm_B = 5e-5; p.tau_s = 0.4; p.tau_reg_exp = 0.4; p.hf_damp = 0.24; p.hf_pow = 1.2; p.stage2_mix = 0.25; p.stage2_tau_mult = 4.0;
                p.pluck_pos = 0.15; p.exc_tilt = 1.3; p.exc_tilt_soft = 0.8; p.cutoff_hz = 4500.0; p.res[0] = { 240.0, 4.0, 4.0 }; p.res[1] = { 520.0, 3.0, 3.0 };
                p.res[2] = { 1500.0, 2.0, 1.5 };
                p.pick_db = -20.0; p.pick_hz = 2500.0; p.pick_ms = 3.0; p.thump_db = -24.0; p.thump_hz = 200.0;
                p.extra_strings = 1; p.course_ratio = 1.0; p.course_mix = 0.7; p.course_detune_cents = 4.0; p.course_stagger_ms = 2.0;
            }
        };

        // Large reed on a short cylindrical bore: loud, nasal, slides up into every note.
        class Hichiriki : public DoubleReedInstrument {
        public:
            Hichiriki() : DoubleReedInstrument("Hichiriki") {
                auto& w = recipe.wind;
                w.even_low = 0.5; w.even_open_hz = 1200.0; w.tilt_soft = 0.5; w.tilt_loud = 0.3; w.cutoff_hz = 3400.0; w.res[0] = { 1200.0, 7.0, 1.5 };
                w.res[1] = { 2600.0, 5.0, 1.5 };
                w.attack_ms = 45.0; w.scoop_cents = 80.0; w.scoop_ms = 160.0; w.vib_depth_cents = 14.0; w.vib_delay_s = 0.5;
                recipe.gain *= 0.64;
            }
        };

        // Court flute: strong breath, slow bend into the note.
        class Ryuteki : public AirJetInstrument {
        public:
            Ryuteki() : AirJetInstrument("Ryuteki") {
                auto& w = recipe.wind;
                w.g_soft = 0.35; w.g_loud = 0.62; w.cutoff_hz = 4200.0; w.breath_db = -22.0; w.breath_center_hz = 2800.0; w.chiff_db = -14.0; w.chiff_ms = 50.0;
                w.attack_ms = 80.0; w.scoop_cents = 60.0; w.scoop_ms = 140.0; w.vib_depth_cents = 12.0;
                recipe.gain *= 0.90;
            }
        };

        // Free-reed mouth organ that swells from nothing.
        class Sho : public OrganKeyboardInstrument {
        public:
            Sho() : OrganKeyboardInstrument("Sho") {
                auto& o = recipe.organ;
                o.stops[0] = { 1.0, 1.0, 0.8, 0.0, 0.0, 18 }; o.stops[1] = { 1.0, 0.4, 0.8, 0.0, 4.0, 14 }; o.res[0] = { 2000.0, 4.0, 1.5 }; o.attack_ms = 260.0;
                o.release_ms = 300.0;
                o.wind_db = -38.0; o.wind_hz = 2500.0; o.cutoff_hz = 4200.0; recipe.stereo_width = 0.3; recipe.nuance.ripple_db = 3.0; recipe.nuance.motion_db = 0.8;
                recipe.gain *= 1.29;
            }
        };

        // The largest of the shawms: powerful, with a strong low formant.
        class Nadaswaram : public DoubleReedInstrument {
        public:
            Nadaswaram() : DoubleReedInstrument("Nadaswaram") {
                auto& w = recipe.wind;
                w.tilt_soft = 0.35; w.tilt_loud = 0.15; w.cutoff_hz = 4800.0; w.res[0] = { 1300.0, 9.0, 1.4 }; w.res[1] = { 2800.0, 5.0, 1.5 }; w.scoop_cents = 35.0;
                w.scoop_ms = 90.0; w.vib_depth_cents = 7.0;
                recipe.gain *= 0.69;
            }
        };

        // Single reeds in a gourd, blown without a pause: buzzing, unwavering.
        class Pungi : public SingleReedInstrument {
        public:
            Pungi() : SingleReedInstrument("Pungi") {
                auto& w = recipe.wind;
                w.even_low = 0.3; w.even_open_hz = 2000.0; w.tilt_soft = 0.8; w.tilt_loud = 0.4; w.cutoff_hz = 3600.0; w.res[0] = { 1600.0, 6.0, 1.5 };
                w.attack_ms = 20.0; w.vib_depth_cents = 0.0; w.vib_am = 0.0;
            }
        };

        // Bellows drone: slow in, slow out.
        class ShrutiBox : public OrganKeyboardInstrument {
        public:
            ShrutiBox() : OrganKeyboardInstrument("Shruti Box") {
                auto& o = recipe.organ;
                o.stops[0] = { 1.0, 1.0, 1.0, 0.0, 0.0, 16 }; o.stops[1] = { 1.0, 0.5, 1.0, 0.0, 3.0, 14 }; o.stops[2] = { 2.0, 0.35, 1.2, 0.0, 0.0, 8 };
                o.res[0] = { 800.0, 3.0, 1.5 };
                o.attack_ms = 250.0; o.release_ms = 400.0; o.wind_db = -36.0; o.wind_hz = 1200.0; o.cutoff_hz = 2600.0; recipe.stereo_width = 0.3;
                recipe.nuance.motion_db = 0.6;
                recipe.gain *= 1.26;
            }
        };

    }
}
