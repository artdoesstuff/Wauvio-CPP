#pragma once
#include "../../core/model_instruments.hpp"

namespace wauvio {
    namespace instruments {
        using namespace wauvio::music;

        // Snake-skin resonator: strong nasal modes, no bridge hill, wide vibrato and a slide into the note.
        class Erhu : public BowedModelInstrument {
        public:
            Erhu() : BowedModelInstrument("Erhu") {
                auto& s = recipe.bowed;
                s.res[0] = { 450.0, 6.0, 5.0 }; s.res[1] = { 1100.0, 7.0, 2.5 }; s.res[2] = { 2600.0, 4.0, 1.5 }; s.tilt_soft = 1.2; s.tilt_loud = 0.9;
                s.cutoff_hz = 5000.0;
                s.attack_ms = 60.0; s.vib_rate_hz = 5.8; s.vib_depth_cents = 28.0; s.scoop_cents = 18.0; s.scoop_ms = 60.0; s.bow_noise_db = -29.0;
                s.bow_noise_center_hz = 2800.0; s.pluck_tau_s = 0.2;
                recipe.gain *= 1.11;
            }
        };

        // Steel strings over a long hollow body, plucked with fingerpicks close to the bridge; rings on.
        class Guzheng : public PluckedModelInstrument {
        public:
            Guzheng() : PluckedModelInstrument("Guzheng") {
                auto& p = recipe.plucked;
                p.inharm_B = 1e-4; p.tau_s = 0.9; p.tau_reg_exp = 0.4; p.hf_damp = 0.1; p.hf_pow = 1.2; p.stage2_mix = 0.25; p.stage2_tau_mult = 4.0;
                p.pluck_pos = 0.12; p.exc_tilt = 1.0; p.exc_tilt_soft = 0.8; p.cutoff_hz = 7500.0; p.res[0] = { 200.0, 3.0, 3.0 }; p.res[1] = { 450.0, 3.0, 3.0 };
                p.res[2] = { 2600.0, 3.0, 1.2 };
                p.pick_db = -16.0; p.pick_hz = 4500.0; p.pick_ms = 3.0; p.thump_db = -24.0; p.thump_hz = 200.0;
                p.twang_cents = 5.0; recipe.nuance.ring_s = 3.0; recipe.nuance.damp_s = 0.5;
                recipe.gain *= 1.19;
            }
        };

        // The curved bridge (jawari) makes a bright band that sweeps down through the partials; sympathetic strings answer a moment later.
        class Sitar : public PluckedModelInstrument {
        public:
            Sitar() : PluckedModelInstrument("Sitar") {
                auto& p = recipe.plucked;
                p.inharm_B = 1e-4; p.tau_s = 1.1; p.tau_reg_exp = 0.4; p.hf_damp = 0.08; p.hf_pow = 1.2; p.stage2_mix = 0.25; p.stage2_tau_mult = 4.0;
                p.pluck_pos = 0.1; p.exc_tilt = 0.9; p.exc_tilt_soft = 0.8; p.cutoff_hz = 7500.0; p.res[0] = { 250.0, 3.0, 3.0 }; p.res[1] = { 700.0, 3.0, 2.0 };
                p.res[2] = { 1800.0, 3.0, 1.5 };
                p.pick_db = -12.0; p.pick_hz = 4500.0; p.pick_ms = 2.0; p.thump_db = -24.0; p.thump_hz = 200.0;
                p.buzz_db = 12.0; p.buzz_hz = 6000.0; p.buzz_tau_s = 0.5; p.extra_strings = 2; p.course_ratio = 1.0; p.course_mix = 0.22; p.course_detune_cents = 4.0;
                p.course_stagger_ms = 25.0; recipe.nuance.ring_s = 2.0; recipe.nuance.damp_s = 0.4;
                recipe.gain *= 1.14;
            }
        };

        // Silk or nylon strings on movable bridges, struck with ivory picks: hard attack, medium ring.
        class Koto : public PluckedModelInstrument {
        public:
            Koto() : PluckedModelInstrument("Koto") {
                auto& p = recipe.plucked;
                p.inharm_B = 6e-5; p.tau_s = 0.5; p.tau_reg_exp = 0.4; p.hf_damp = 0.2; p.hf_pow = 1.2; p.stage2_mix = 0.25; p.stage2_tau_mult = 4.0;
                p.pluck_pos = 0.1; p.exc_tilt = 1.0; p.exc_tilt_soft = 0.8; p.cutoff_hz = 6000.0; p.res[0] = { 180.0, 3.0, 3.0 }; p.res[1] = { 400.0, 3.0, 3.0 };
                p.res[2] = { 1500.0, 2.0, 1.5 };
                p.pick_db = -11.0; p.pick_hz = 3500.0; p.pick_ms = 3.0; p.thump_db = -24.0; p.thump_hz = 200.0;
                recipe.nuance.ring_s = 2.0; recipe.nuance.damp_s = 0.4;
            }
        };

        // Skin body struck by a large plectrum, short notes, buzzing sawari on the string.
        class Shamisen : public PluckedModelInstrument {
        public:
            Shamisen() : PluckedModelInstrument("Shamisen") {
                auto& p = recipe.plucked;
                p.inharm_B = 5e-5; p.tau_s = 0.2; p.tau_reg_exp = 0.4; p.hf_damp = 0.12; p.hf_pow = 1.2; p.stage2_mix = 0.25; p.stage2_tau_mult = 4.0;
                p.pluck_pos = 0.09; p.exc_tilt = 0.9; p.exc_tilt_soft = 0.8; p.cutoff_hz = 6500.0; p.res[0] = { 550.0, 5.0, 3.0 }; p.res[1] = { 1300.0, 5.0, 2.0 };
                p.res[2] = { 2800.0, 4.0, 1.5 };
                p.pick_db = -6.0; p.pick_hz = 3000.0; p.pick_ms = 4.0; p.thump_db = -10.0; p.thump_hz = 350.0;
                p.buzz_db = 5.0; p.buzz_hz = 3500.0; p.buzz_tau_s = 0.15; recipe.nuance.damp_s = 0.08;
                recipe.gain *= 0.82;
            }
        };

        // Wooden body, very large plectrum, and a wide sawari buzz that outlasts the attack.
        class Biwa : public PluckedModelInstrument {
        public:
            Biwa() : PluckedModelInstrument("Biwa") {
                auto& p = recipe.plucked;
                p.inharm_B = 6e-5; p.tau_s = 0.4; p.tau_reg_exp = 0.4; p.hf_damp = 0.12; p.hf_pow = 1.2; p.stage2_mix = 0.25; p.stage2_tau_mult = 4.0;
                p.pluck_pos = 0.1; p.exc_tilt = 1.0; p.exc_tilt_soft = 0.8; p.cutoff_hz = 5000.0; p.res[0] = { 250.0, 4.0, 4.0 }; p.res[1] = { 700.0, 3.0, 2.5 };
                p.res[2] = { 1800.0, 3.0, 1.5 };
                p.pick_db = -5.0; p.pick_hz = 2200.0; p.pick_ms = 5.0; p.thump_db = -12.0; p.thump_hz = 250.0;
                p.buzz_db = 9.0; p.buzz_hz = 3500.0; p.buzz_tau_s = 0.35;
            }
        };

        // Steel strings, wooden belly, fingernail picks: bright and quick.
        class Pipa : public PluckedModelInstrument {
        public:
            Pipa() : PluckedModelInstrument("Pipa") {
                auto& p = recipe.plucked;
                p.inharm_B = 2e-4; p.tau_s = 0.35; p.tau_reg_exp = 0.4; p.hf_damp = 0.14; p.hf_pow = 1.2; p.stage2_mix = 0.25; p.stage2_tau_mult = 4.0;
                p.pluck_pos = 0.1; p.exc_tilt = 0.9; p.exc_tilt_soft = 0.8; p.cutoff_hz = 8000.0; p.res[0] = { 450.0, 4.0, 4.0 }; p.res[1] = { 800.0, 4.0, 3.0 };
                p.res[2] = { 2500.0, 4.0, 1.2 };
                p.pick_db = -9.0; p.pick_hz = 4500.0; p.pick_ms = 2.0; p.thump_db = -24.0; p.thump_hz = 200.0;
                recipe.gain *= 0.91;
            }
        };

        // Snake-skin drum body, long unfretted neck: dry and nasal.
        class Sanxian : public PluckedModelInstrument {
        public:
            Sanxian() : PluckedModelInstrument("Sanxian") {
                auto& p = recipe.plucked;
                p.inharm_B = 5e-5; p.tau_s = 0.25; p.tau_reg_exp = 0.4; p.hf_damp = 0.16; p.hf_pow = 1.2; p.stage2_mix = 0.25; p.stage2_tau_mult = 4.0;
                p.pluck_pos = 0.12; p.exc_tilt = 1.0; p.exc_tilt_soft = 0.8; p.cutoff_hz = 5500.0; p.res[0] = { 450.0, 5.0, 3.0 }; p.res[1] = { 1000.0, 5.0, 2.0 };
                p.res[2] = { 2400.0, 3.0, 1.5 };
                p.pick_db = -8.0; p.pick_hz = 3500.0; p.pick_ms = 3.0; p.thump_db = -14.0; p.thump_hz = 300.0;
                recipe.gain *= 0.90;
            }
        };

        // Long silk strings plucked by the fingertips: dark, quiet and very slow to fade.
        class Guqin : public PluckedModelInstrument {
        public:
            Guqin() : PluckedModelInstrument("Guqin") {
                auto& p = recipe.plucked;
                p.inharm_B = 5e-5; p.tau_s = 1.3; p.tau_reg_exp = 0.4; p.hf_damp = 0.2; p.hf_pow = 1.2; p.stage2_mix = 0.35; p.stage2_tau_mult = 4.0;
                p.pluck_pos = 0.16; p.exc_tilt = 1.6; p.exc_tilt_soft = 0.8; p.cutoff_hz = 2600.0; p.res[0] = { 110.0, 3.0, 3.0 }; p.res[1] = { 230.0, 3.0, 3.0 };
                p.res[2] = { 600.0, 2.0, 2.0 };
                p.pick_db = -28.0; p.pick_hz = 1800.0; p.pick_ms = 5.0; p.thump_db = -22.0; p.thump_hz = 140.0;
                recipe.nuance.ring_s = 3.0; recipe.nuance.damp_s = 0.7;
            }
        };

        // Silk strings plucked and flicked with bare fingers.
        class Gayageum : public PluckedModelInstrument {
        public:
            Gayageum() : PluckedModelInstrument("Gayageum") {
                auto& p = recipe.plucked;
                p.inharm_B = 5e-5; p.tau_s = 0.45; p.tau_reg_exp = 0.4; p.hf_damp = 0.22; p.hf_pow = 1.2; p.stage2_mix = 0.25; p.stage2_tau_mult = 4.0;
                p.pluck_pos = 0.14; p.exc_tilt = 1.4; p.exc_tilt_soft = 0.8; p.cutoff_hz = 4500.0; p.res[0] = { 170.0, 3.0, 3.0 }; p.res[1] = { 380.0, 3.0, 3.0 };
                p.res[2] = { 1200.0, 2.0, 1.5 };
                p.pick_db = -20.0; p.pick_hz = 2500.0; p.pick_ms = 3.0; p.thump_db = -18.0; p.thump_hz = 180.0;
                p.twang_cents = 10.0; recipe.nuance.ring_s = 2.0; recipe.nuance.damp_s = 0.4;
                recipe.gain *= 1.10;
            }
        };

        // Wide bamboo bore: breathy, slides into its notes.
        class Bansuri : public AirJetInstrument {
        public:
            Bansuri() : AirJetInstrument("Bansuri") {
                auto& w = recipe.wind;
                w.g_soft = 0.22; w.g_loud = 0.48; w.cutoff_hz = 3000.0; w.breath_db = -24.0; w.breath_center_hz = 2000.0; w.chiff_ms = 40.0; w.attack_ms = 70.0;
                w.scoop_cents = 25.0; w.scoop_ms = 80.0; w.vib_rate_hz = 5.0; w.vib_depth_cents = 18.0; w.vib_am = 0.15;
                recipe.gain *= 0.85;
            }
        };

        // Large double reed on a cylindrical apricot-wood bore: weak even harmonics, dark and warm.
        class Duduk : public DoubleReedInstrument {
        public:
            Duduk() : DoubleReedInstrument("Duduk") {
                auto& w = recipe.wind;
                w.even_low = 0.35; w.even_open_hz = 1500.0; w.tilt_soft = 1.1; w.tilt_loud = 0.7; w.cutoff_hz = 1600.0; w.res[0] = { 500.0, 6.0, 1.5 };
                w.res[1] = { 1200.0, 3.0, 1.5 };
                w.breath_db = -32.0; w.breath_center_hz = 1500.0; w.attack_ms = 65.0; w.release_ms = 110.0; w.scoop_cents = 20.0; w.scoop_ms = 80.0; w.vib_rate_hz = 5.2;
                w.vib_depth_cents = 20.0;
                recipe.gain *= 0.87;
            }
        };

        // Rim-blown reed pipe: the breath is nearly as loud as the upper harmonics.
        class Ney : public AirJetInstrument {
        public:
            Ney() : AirJetInstrument("Ney") {
                auto& w = recipe.wind;
                w.g_soft = 0.35; w.g_loud = 0.65; w.cutoff_hz = 3300.0; w.breath_db = -17.0; w.breath_center_hz = 2200.0; w.breath_tone_mod = 0.5; w.chiff_db = -14.0;
                w.chiff_ms = 60.0;
                w.attack_ms = 85.0; w.scoop_cents = 20.0; w.scoop_ms = 90.0; w.vib_rate_hz = 4.8; w.vib_depth_cents = 16.0;
                recipe.gain *= 0.88;
            }
        };

        // Rim-blown bamboo: a burst of breath, a bend up into the note, late and deep vibrato.
        class Shakuhachi : public AirJetInstrument {
        public:
            Shakuhachi() : AirJetInstrument("Shakuhachi") {
                auto& w = recipe.wind;
                w.g_soft = 0.28; w.g_loud = 0.58; w.cutoff_hz = 3000.0; w.breath_db = -17.0; w.breath_center_hz = 1900.0; w.breath_tone_mod = 0.5; w.chiff_db = -10.0;
                w.chiff_ms = 70.0; w.chiff_center_hz = 2200.0;
                w.attack_ms = 90.0; w.scoop_cents = 45.0; w.scoop_ms = 120.0; w.jitter_cents = 3.0; w.vib_rate_hz = 4.5; w.vib_depth_cents = 25.0; w.vib_delay_s = 0.5;
                w.vib_onset_s = 0.6; w.vib_am = 0.25;
                recipe.gain *= 0.87;
            }
        };

        // End-blown and quiet: soft edge, soft breath.
        class Xiao : public AirJetInstrument {
        public:
            Xiao() : AirJetInstrument("Xiao") {
                auto& w = recipe.wind;
                w.g_soft = 0.18; w.g_loud = 0.38; w.cutoff_hz = 2400.0; w.breath_db = -22.0; w.breath_center_hz = 1700.0; w.chiff_ms = 45.0; w.attack_ms = 85.0;
                w.release_ms = 120.0; w.vib_rate_hz = 4.8; w.vib_depth_cents = 12.0;
                recipe.gain *= 0.90;
            }
        };

        // Free reed in a gourd with a cylindrical pipe: smooth, clarinet-like, no vibrato to speak of.
        class Hulusi : public SingleReedInstrument {
        public:
            Hulusi() : SingleReedInstrument("Hulusi") {
                auto& w = recipe.wind;
                w.even_low = 0.35; w.even_open_hz = 1600.0; w.cutoff_hz = 1900.0; w.res[0] = { 700.0, 3.5, 1.5 }; w.breath_db = -38.0; w.attack_ms = 45.0;
                w.scoop_cents = 15.0; w.scoop_ms = 60.0; w.vib_depth_cents = 8.0;
                recipe.gain *= 1.22;
            }
        };

        // Free reeds coupled to bamboo pipes.
        class Sheng : public OrganKeyboardInstrument {
        public:
            Sheng() : OrganKeyboardInstrument("Sheng") {
                auto& o = recipe.organ;
                o.stops[0] = { 1.0, 1.0, 0.7, 0.0, 0.0, 18 }; o.stops[1] = { 2.0, 0.35, 1.0, 0.0, 0.0, 8 };
                o.res[0] = { 1500.0, 4.0, 1.5 }; o.res[1] = { 3000.0, 3.0, 1.5 }; o.attack_ms = 40.0; o.release_ms = 90.0; o.wind_db = -36.0; o.wind_hz = 2200.0;
                o.cutoff_hz = 4500.0;
                recipe.nuance.ripple_db = 3.0; recipe.nuance.motion_db = 0.8;
                recipe.gain *= 1.21;
            }
        };

        // Conical bore, small reed, metal bell: loud and piercing.
        class Suona : public DoubleReedInstrument {
        public:
            Suona() : DoubleReedInstrument("Suona") {
                auto& w = recipe.wind;
                w.tilt_soft = 0.3; w.tilt_loud = 0.1; w.cutoff_hz = 5000.0; w.res[0] = { 1500.0, 8.0, 1.5 }; w.res[1] = { 3200.0, 6.0, 1.5 }; w.scoop_cents = 20.0;
                w.scoop_ms = 50.0; w.vib_rate_hz = 5.6; w.vib_depth_cents = 20.0;
                recipe.gain *= 0.70;
            }
        };

        // A thin membrane over one hole buzzes along: a flute with a bright, reedy halo.
        class Dizi : public AirJetInstrument {
        public:
            Dizi() : AirJetInstrument("Dizi") {
                auto& w = recipe.wind;
                w.tilt_soft = 0.8; w.tilt_loud = 0.6; w.g_soft = 0.6; w.g_loud = 0.86; w.cutoff_hz = 7500.0; w.res[0] = { 3500.0, 9.0, 1.2 }; w.breath_db = -27.0;
                w.breath_center_hz = 3500.0;
                w.attack_ms = 38.0; w.vib_rate_hz = 5.6; w.vib_depth_cents = 16.0;
            }
        };

        // Outdoor shawm: hard, bright, nearly constant pressure.
        class Zurna : public DoubleReedInstrument {
        public:
            Zurna() : DoubleReedInstrument("Zurna") {
                auto& w = recipe.wind;
                w.tilt_soft = 0.3; w.tilt_loud = 0.1; w.cutoff_hz = 5500.0; w.res[0] = { 1700.0, 8.0, 1.5 }; w.res[1] = { 3400.0, 6.0, 1.5 }; w.vib_depth_cents = 10.0;
                w.breath_db = -36.0;
                recipe.gain *= 0.67;
            }
        };

        // North African shawm.
        class Raita : public DoubleReedInstrument {
        public:
            Raita() : DoubleReedInstrument("Raita") {
                auto& w = recipe.wind;
                w.tilt_soft = 0.35; w.tilt_loud = 0.15; w.cutoff_hz = 5000.0; w.res[0] = { 1500.0, 8.0, 1.5 }; w.res[1] = { 3000.0, 5.0, 1.5 }; w.vib_depth_cents = 9.0;
                w.breath_db = -36.0;
                recipe.gain *= 0.69;
            }
        };

        // Softer than the other shawms, with long slides.
        class Shehnai : public DoubleReedInstrument {
        public:
            Shehnai() : DoubleReedInstrument("Shehnai") {
                auto& w = recipe.wind;
                w.tilt_soft = 0.6; w.tilt_loud = 0.3; w.cutoff_hz = 3800.0; w.res[0] = { 1100.0, 7.0, 1.4 }; w.res[1] = { 2600.0, 4.0, 1.5 }; w.scoop_cents = 40.0;
                w.scoop_ms = 100.0; w.vib_depth_cents = 18.0; w.attack_ms = 35.0;
                recipe.gain *= 0.68;
            }
        };

        // Fipple flute in cedar: warm, few harmonics, deep breath vibrato.
        class NativeAmericanFlute : public AirJetInstrument {
        public:
            NativeAmericanFlute() : AirJetInstrument("Native American Flute") {
                auto& w = recipe.wind;
                w.g_soft = 0.2; w.g_loud = 0.36; w.cutoff_hz = 2600.0; w.breath_db = -26.0; w.breath_center_hz = 1800.0; w.chiff_db = -18.0; w.chiff_ms = 35.0;
                w.attack_ms = 55.0;
                w.vib_rate_hz = 5.0; w.vib_depth_cents = 24.0; w.vib_delay_s = 0.4; w.vib_am = 0.25;
            }
        };

        // Clamped iron tines: a pure fundamental under short, very high overtones.
        class Mbira : public MalletInstrument {
        public:
            Mbira() : MalletInstrument("Mbira") {
                recipe.use_fm = false; recipe.percussive = false; recipe.envelope = wauvio::env::DAHDSR{0.0, 0.0008, 0.0, 0.0, 1.0, 0.06};
                recipe.modes = { {1.0, 1.0, 1.6}, {5.7, 0.32, 0.35}, {14.2, 0.08, 0.1} };
                recipe.filter_cutoff = 7000.0; recipe.noise_attack_burst = 0.12;
                recipe.gain *= 1.51;
            }
        };

        // Hardwood bars over gourds: short and woody.
        class Balafon : public MalletInstrument {
        public:
            Balafon() : MalletInstrument("Balafon") {
                recipe.use_fm = false; recipe.percussive = false; recipe.envelope = wauvio::env::DAHDSR{0.0, 0.0008, 0.0, 0.0, 1.0, 0.06};
                recipe.modes = { {1.0, 1.0, 0.7}, {3.1, 0.42, 0.25}, {6.4, 0.2, 0.12} };
                recipe.filter_cutoff = 5500.0; recipe.noise_attack_burst = 0.15;
                recipe.gain *= 2.26;
            }
        };

        // Lighter tines than the mbira, on a wooden box.
        class Kalimba : public MalletInstrument {
        public:
            Kalimba() : MalletInstrument("Kalimba") {
                recipe.use_fm = false; recipe.percussive = false; recipe.envelope = wauvio::env::DAHDSR{0.0, 0.0008, 0.0, 0.0, 1.0, 0.06};
                recipe.modes = { {1.0, 1.0, 1.8}, {5.9, 0.22, 0.25}, {15.5, 0.05, 0.08} };
                recipe.filter_cutoff = 8000.0; recipe.noise_attack_burst = 0.1;
                recipe.gain *= 1.65;
            }
        };

        // Each note area is tuned to 1 : 2 : 3 : 4, and the partials trade energy (slow beating).
        class SteelPan : public MalletInstrument {
        public:
            SteelPan() : MalletInstrument("Steel Pan") {
                recipe.use_fm = false; recipe.percussive = false; recipe.envelope = wauvio::env::DAHDSR{0.0, 0.0008, 0.0, 0.0, 1.0, 0.06};
                recipe.modes = { {1.0, 1.0, 1.6}, {2.0, 0.75, 1.3}, {3.0, 0.3, 0.8}, {4.0, 0.25, 0.6}, {5.1, 0.1, 0.3}, {6.2, 0.07, 0.2} };
                recipe.filter_cutoff = 7000.0; recipe.stereo_width = 0.3; recipe.nuance.split_cents = 4.0;
                recipe.gain *= 1.99;
            }
        };

        // Cut steel tongues: nearly pure, with a faint octave.
        class SteelTongueDrum : public MalletInstrument {
        public:
            SteelTongueDrum() : MalletInstrument("Steel Tongue Drum") {
                recipe.use_fm = false; recipe.percussive = false; recipe.envelope = wauvio::env::DAHDSR{0.0, 0.0008, 0.0, 0.0, 1.0, 0.06};
                recipe.modes = { {1.0, 1.0, 3.2}, {2.0, 0.2, 2.0}, {4.1, 0.1, 0.8}, {6.3, 0.05, 0.3} };
                recipe.filter_cutoff = 5000.0; recipe.stereo_width = 0.2; recipe.noise_attack_burst = 0.04;
                recipe.gain *= 1.28;
            }
        };
        using TongueDrum = SteelTongueDrum;

        // Note areas tuned to 1 : 2 : 3 (fundamental, octave, twelfth).
        class Handpan : public MalletInstrument {
        public:
            Handpan() : MalletInstrument("Handpan") {
                recipe.use_fm = false; recipe.percussive = false; recipe.envelope = wauvio::env::DAHDSR{0.0, 0.0008, 0.0, 0.0, 1.0, 0.06};
                recipe.modes = { {1.0, 1.0, 3.4}, {2.0, 0.55, 2.6}, {3.0, 0.4, 2.0}, {4.1, 0.08, 0.8}, {5.3, 0.05, 0.4} };
                recipe.filter_cutoff = 6000.0; recipe.stereo_width = 0.3; recipe.noise_attack_burst = 0.05; recipe.nuance.split_cents = 2.0;
                recipe.gain *= 1.52;
            }
        };
        using HangDrum = Handpan;

        // Lip drone near D2; the player's mouth shapes strong moving formants.
        class Didgeridoo : public LipReedInstrument {
        public:
            Didgeridoo() : LipReedInstrument("Didgeridoo") {
                auto& w = recipe.wind;
                w.tilt_soft = 0.9; w.tilt_loud = 0.6; w.g_soft = 0.9; w.g_loud = 0.97; w.g_pow = 1.0; w.bell_depth = 0.0; w.cutoff_hz = 1100.0;
                w.res[0] = { 180.0, 6.0, 3.0 }; w.res[1] = { 520.0, 9.0, 4.0 }; w.res[2] = { 1400.0, 7.0, 4.0 };
                w.breath_db = -26.0; w.breath_center_hz = 700.0; w.attack_ms = 117.0; w.release_ms = 160.0; w.scoop_cents = 30.0; w.scoop_ms = 120.0;
                w.vib_depth_cents = 0.0;
                recipe.nuance.motion_db = 4.0; recipe.nuance.motion_hz = 2.0; recipe.fixed_pitch_hz = 73.4;
                recipe.gain *= 0.56;
                recipe.gain *= 0.75;
            }
        };

        // Chanter fed from a bag: constant pressure, so no swell, no vibrato and an instant start.
        class Bagpipes : public DoubleReedInstrument {
        public:
            Bagpipes() : DoubleReedInstrument("Bagpipes") {
                auto& w = recipe.wind;
                w.tilt_soft = 0.4; w.tilt_loud = 0.3; w.cutoff_hz = 4000.0; w.res[0] = { 1100.0, 6.0, 1.4 }; w.res[1] = { 2400.0, 5.0, 1.5 }; w.attack_ms = 10.0;
                w.release_ms = 20.0; w.overshoot = 0.0;
                w.vib_depth_cents = 0.0; w.vib_am = 0.0; w.breath_db = -40.0; recipe.nuance.motion_db = 0.5; recipe.nuance.vary = 0.3;
            }
        };

        // Wide conical chanter: weak fundamental, very strong harmonics 3 to 8.
        class GreatHighlandBagpipe : public DoubleReedInstrument {
        public:
            GreatHighlandBagpipe() : DoubleReedInstrument("Great Highland Bagpipe") {
                auto& w = recipe.wind;
                w.tilt_soft = 0.1; w.tilt_loud = 0.05; w.fund_drop_db = 6.0; w.cutoff_hz = 4500.0; w.res[0] = { 1300.0, 7.0, 1.2 }; w.res[1] = { 2800.0, 6.0, 1.5 };
                w.attack_ms = 8.0; w.release_ms = 15.0; w.overshoot = 0.0;
                w.vib_depth_cents = 0.0; w.vib_am = 0.0; w.breath_db = -42.0; recipe.nuance.motion_db = 0.5; recipe.nuance.vary = 0.3;
            }
        };

        // Bellows-blown, narrower bore: sweeter than the Highland pipes and able to use vibrato.
        class UilleannPipes : public DoubleReedInstrument {
        public:
            UilleannPipes() : DoubleReedInstrument("Uilleann Pipes") {
                auto& w = recipe.wind;
                w.tilt_soft = 0.6; w.tilt_loud = 0.4; w.cutoff_hz = 3300.0; w.res[0] = { 1000.0, 5.0, 1.4 }; w.res[1] = { 2200.0, 4.0, 1.5 }; w.attack_ms = 14.0;
                w.release_ms = 30.0; w.overshoot = 0.0;
                w.vib_depth_cents = 9.0; w.vib_delay_s = 0.4; w.breath_db = -40.0; recipe.nuance.motion_db = 0.7; recipe.nuance.vary = 0.4;
            }
        };

        // A rosined wheel bows two melody strings without ever changing direction: steady, nasal and a little rough.
        class HurdyGurdy : public BowedModelInstrument {
        public:
            HurdyGurdy() : BowedModelInstrument("Hurdy-Gurdy") {
                auto& s = recipe.bowed;
                s.res[0] = { 250.0, 4.0, 5.0 }; s.res[1] = { 480.0, 4.0, 5.0 }; s.res[2] = { 1200.0, 6.0, 2.0 }; s.res[3] = { 2600.0, 5.0, 1.5 }; s.tilt_soft = 1.0;
                s.tilt_loud = 0.8; s.cutoff_hz = 5000.0;
                s.attack_ms = 35.0; s.release_ms = 60.0; s.scoop_cents = 0.0; s.vib_depth_cents = 0.0; s.bow_noise_db = -24.0; s.amp_jitter = 0.03; s.ensemble_voices = 2;
                s.ensemble_cents = 7.0; s.ensemble_drift_cents = 3.0; recipe.stereo_width = 0.2;
                recipe.gain *= 0.92;
            }
        };

        // One steel reed per note in a small box: clean, no tremolo, audible buttons.
        class Concertina : public OrganKeyboardInstrument {
        public:
            Concertina() : OrganKeyboardInstrument("Concertina") {
                auto& o = recipe.organ;
                o.stops[0] = { 1.0, 1.0, 0.8, 0.0, 0.0, 20 }; o.res[0] = { 1600.0, 4.0, 1.5 }; o.res[1] = { 3200.0, 2.0, 1.5 }; o.attack_ms = 22.0; o.release_ms = 45.0;
                o.click_db = -34.0; o.click_hz = 2000.0; o.wind_db = -40.0; o.cutoff_hz = 4500.0; recipe.nuance.ripple_db = 3.0;
                recipe.gain *= 1.72;
            }
        };

        // Two reeds an octave apart, tuned dead straight: dark on the note, bright above it.
        class Bandoneon : public OrganKeyboardInstrument {
        public:
            Bandoneon() : OrganKeyboardInstrument("Bandoneon") {
                auto& o = recipe.organ;
                o.stops[0] = { 1.0, 1.0, 0.8, 0.0, 0.0, 20 }; o.stops[1] = { 2.0, 0.65, 0.9, 0.0, 0.0, 12 }; o.res[0] = { 900.0, 4.0, 1.5 };
                o.res[1] = { 2200.0, 3.0, 1.5 };
                o.attack_ms = 30.0; o.release_ms = 70.0; o.click_db = -36.0; o.click_hz = 1500.0; o.wind_db = -38.0; o.cutoff_hz = 3600.0; recipe.nuance.ripple_db = 3.0;
                recipe.nuance.motion_db = 0.6;
            }
        };

    }
}