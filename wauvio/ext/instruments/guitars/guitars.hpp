#pragma once
#include "../../core/model_instruments.hpp"

namespace wauvio {
    namespace instruments {
        using namespace wauvio::music;

        // Steel string: stiff-string partials (B=2e-4, estimate), tau(k)=tau/(1+0.35(k-1)^1.3), two-stage decay, pluck-position comb at 0.16, A0/top-plate body modes, pick click.
        class AcousticGuitar : public PluckedModelInstrument {
        public:
            AcousticGuitar() : PluckedModelInstrument("Acoustic Guitar") {
                auto& p = recipe.plucked;
                p.inharm_B = 0.0002; p.tau_s = 0.55; p.tau_reg_exp = 0.57; p.hf_damp = 0.262; p.stage2_mix = 0.25; p.stage2_tau_mult = 4.0;
                p.pluck_pos = 0.208; p.comb_depth = 0.85; p.exc_tilt = 0.72; p.exc_tilt_soft = 0.8; p.res[0] = { 98.0, 5.5, 6.0 }; p.res[1] = { 200.0, 4.0, 5.0 };
                p.res[2] = { 400.0, 0.0, 3.0 }; p.res[3] = { 2500.0, 3.0, 1.0 }; p.cutoff_hz = 6450.0; p.pick_db = -16.0; p.pick_hz = 5000.0;
                p.pick_ms = 3.0; p.thump_db = -26.0; p.thump_hz = 200.0; p.thump_ms = 15.0; p.twang_cents = 6.0; p.twang_ms = 50.0;
                p.cutoff_order = 1.6;
            }
        };

        // Nylon: lower stiffness, faster high-partial decay, finger/nail transient.
        class NylonGuitar : public PluckedModelInstrument {
        public:
            NylonGuitar() : PluckedModelInstrument("Nylon Guitar") {
                auto& p = recipe.plucked;
                p.inharm_B = 5e-05; p.tau_s = 0.52; p.hf_damp = 0.55; p.stage2_mix = 0.2; p.pluck_pos = 0.224; p.exc_tilt = 0.55; p.exc_tilt_soft = 1.2;
                p.res[0] = { 95.0, 5.5, 6.0 }; p.res[1] = { 190.0, 4.0, 5.0 }; p.res[2] = { 400.0, 4.0, 3.0 }; p.res[3] = { 2200.0, 2.0, 1.0 };
                p.cutoff_hz = 4200.0; p.pick_db = -30.0; p.pick_hz = 3000.0; p.thump_db = -22.0; p.thump_hz = 150.0; p.thump_ms = 12.0; p.attack_ms = 3.0;
                p.cutoff_order = 2.1; p.tau_reg_exp = 0.72; p.comb_depth = 0.74;
            }
        };

        class SteelStringGuitar : public PluckedModelInstrument {
        public:
            SteelStringGuitar() : PluckedModelInstrument("Steel-String Guitar") {
                auto& p = recipe.plucked;
                p.inharm_B = 0.0002; p.tau_s = 0.6; p.tau_reg_exp = 0.57; p.hf_damp = 0.262; p.stage2_mix = 0.25; p.stage2_tau_mult = 4.0;
                p.pluck_pos = 0.208; p.comb_depth = 0.85; p.exc_tilt = 0.72; p.exc_tilt_soft = 0.8; p.res[0] = { 98.0, 5.5, 6.0 }; p.res[1] = { 200.0, 4.0, 5.0 };
                p.res[2] = { 400.0, 0.0, 3.0 }; p.res[3] = { 2500.0, 3.0, 1.0 }; p.cutoff_hz = 7740.0; p.pick_db = -13.0; p.pick_hz = 5000.0;
                p.pick_ms = 3.0; p.thump_db = -26.0; p.thump_hz = 200.0; p.thump_ms = 15.0; p.twang_cents = 8.0; p.twang_ms = 50.0;
                p.cutoff_order = 1.6;
            }
        };
        using SteelGuitar = SteelStringGuitar;

        class ClassicalGuitar : public PluckedModelInstrument {
        public:
            ClassicalGuitar() : PluckedModelInstrument("Classical Guitar") {
                auto& p = recipe.plucked;
                p.inharm_B = 5e-05; p.tau_s = 0.585; p.hf_damp = 0.55; p.stage2_mix = 0.2; p.pluck_pos = 0.224; p.exc_tilt = 0.55; p.exc_tilt_soft = 1.2;
                p.res[0] = { 95.0, 5.5, 6.0 }; p.res[1] = { 190.0, 4.0, 5.0 }; p.res[2] = { 400.0, 4.0, 3.0 }; p.res[3] = { 2200.0, 2.0, 1.0 };
                p.cutoff_hz = 3800.0; p.pick_db = -30.0; p.pick_hz = 3000.0; p.thump_db = -22.0; p.thump_hz = 150.0; p.thump_ms = 12.0; p.attack_ms = 3.0;
                p.cutoff_order = 2.1; p.tau_reg_exp = 0.72; p.comb_depth = 0.74;
            }
        };

        // Second string per course: octave partner on the low courses, unison on the high ones, struck a few ms later.
        class TwelveStringGuitar : public PluckedModelInstrument {
        public:
            TwelveStringGuitar() : PluckedModelInstrument("12-String Guitar") {
                auto& p = recipe.plucked;
                p.inharm_B = 0.0002; p.tau_s = 0.5; p.tau_reg_exp = 0.57; p.hf_damp = 0.262; p.stage2_mix = 0.25; p.stage2_tau_mult = 4.0;
                p.pluck_pos = 0.208; p.comb_depth = 0.85; p.exc_tilt = 0.72; p.exc_tilt_soft = 0.8; p.res[0] = { 98.0, 5.5, 6.0 }; p.res[1] = { 200.0, 4.0, 5.0 };
                p.res[2] = { 400.0, 0.0, 3.0 }; p.res[3] = { 2500.0, 3.0, 1.0 }; p.cutoff_hz = 7740.0; p.pick_db = -16.0; p.pick_hz = 5000.0;
                p.pick_ms = 3.0; p.thump_db = -26.0; p.thump_hz = 200.0; p.thump_ms = 15.0; p.twang_cents = 6.0; p.twang_ms = 50.0; p.extra_strings = 1;
                p.course_ratio = 1.0; p.course_mix = 0.6; p.course_detune_cents = 6.0; p.course_stagger_ms = 3.0; p.course_octave_below_midi = 62.0;
                recipe.stereo_width = 0.35;
                p.cutoff_order = 1.6;
            }
        };

        class FingerpickedAcousticGuitar : public PluckedModelInstrument {
        public:
            FingerpickedAcousticGuitar() : PluckedModelInstrument("Fingerpicked Acoustic Guitar") {
                auto& p = recipe.plucked;
                p.inharm_B = 0.0002; p.tau_s = 0.6; p.tau_reg_exp = 0.57; p.hf_damp = 0.262; p.stage2_mix = 0.25; p.stage2_tau_mult = 4.0;
                p.pluck_pos = 0.26; p.comb_depth = 0.85; p.exc_tilt = 1.02; p.exc_tilt_soft = 0.8; p.res[0] = { 98.0, 5.5, 6.0 }; p.res[1] = { 200.0, 4.0, 5.0 };
                p.res[2] = { 400.0, 0.0, 3.0 }; p.res[3] = { 2500.0, 3.0, 1.0 }; p.cutoff_hz = 5590.0; p.pick_db = -26.0; p.pick_hz = 3500.0;
                p.pick_ms = 3.0; p.thump_db = -26.0; p.thump_hz = 200.0; p.thump_ms = 15.0; p.twang_cents = 6.0; p.twang_ms = 50.0; recipe.gain = 0.85;
                p.cutoff_order = 1.6;
            }
        };

        class StrummedAcousticGuitar : public PluckedModelInstrument {
        public:
            StrummedAcousticGuitar() : PluckedModelInstrument("Strummed Acoustic Guitar") {
                auto& p = recipe.plucked;
                p.inharm_B = 0.0002; p.tau_s = 0.45; p.tau_reg_exp = 0.57; p.hf_damp = 0.262; p.stage2_mix = 0.25; p.stage2_tau_mult = 4.0;
                p.pluck_pos = 0.208; p.comb_depth = 0.85; p.exc_tilt = 0.72; p.exc_tilt_soft = 0.8; p.res[0] = { 98.0, 5.5, 6.0 }; p.res[1] = { 200.0, 4.0, 5.0 };
                p.res[2] = { 400.0, 0.0, 3.0 }; p.res[3] = { 2500.0, 3.0, 1.0 }; p.cutoff_hz = 7310.0; p.pick_db = -12.0; p.pick_hz = 5000.0;
                p.pick_ms = 3.0; p.thump_db = -26.0; p.thump_hz = 200.0; p.thump_ms = 15.0; p.twang_cents = 6.0; p.twang_ms = 50.0; p.extra_strings = 1;
                p.course_ratio = 1.0; p.course_mix = 0.7; p.course_detune_cents = 7.0; p.course_stagger_ms = 6.0; p.course_octave_below_midi = -1.0;
                recipe.stereo_width = 0.3;
                p.cutoff_order = 1.6;
            }
        };

        // Natural harmonic: node at the 12th fret, near-sinusoidal.
        class AcousticGuitarHarmonics : public PluckedModelInstrument {
        public:
            AcousticGuitarHarmonics() : PluckedModelInstrument("Acoustic Guitar Harmonics") {
                auto& p = recipe.plucked;
                p.inharm_B = 0.0002; p.tau_s = 0.9; p.tau_reg_exp = 0.4; p.hf_damp = 0.35; p.stage2_mix = 0.25; p.stage2_tau_mult = 4.0;
                p.pluck_pos = 0.5; p.comb_depth = 0.85; p.exc_tilt = 2.2; p.exc_tilt_soft = 0.8; p.res[0] = { 98.0, 4.0, 6.0 }; p.res[1] = { 200.0, 4.0, 5.0 };
                p.res[2] = { 400.0, 2.0, 3.0 }; p.res[3] = { 2500.0, 3.0, 1.0 }; p.cutoff_hz = 9000.0; p.pick_db = -16.0; p.pick_hz = 5000.0;
                p.pick_ms = 3.0; p.thump_db = -26.0; p.thump_hz = 200.0; p.thump_ms = 15.0; p.twang_cents = 6.0; p.twang_ms = 50.0; p.level = 0.115;
                recipe.art_pitch_shift[Articulation::Sustain] = 12.0;
            }
        };

        // Solid body: pickup-position comb, pickup resonance ~2.8 kHz, slow decay, light amp saturation.
        class ElectricGuitar : public PluckedModelInstrument {
        public:
            ElectricGuitar() : PluckedModelInstrument("Electric Guitar") {
                auto& p = recipe.plucked;
                p.inharm_B = 0.00015; p.tau_s = 0.552; p.hf_damp = 0.18; p.stage2_mix = 0.15; p.pluck_pos = 0.091; p.pickup_pos = 0.22; p.pickup_depth = 0.9;
                p.pickup_res = { 2800.0, 4.0, 1.5 }; p.cutoff_hz = 3900.0; p.pick_db = -18.0; p.pick_hz = 4500.0; p.thump_db = -34.0; p.twang_cents = 5.0;
                p.twang_ms = 40.0; p.drive = 0.6; p.cab_lp_hz = 6000.0; p.level = 0.155;
                p.exc_tilt = 1.2; p.cutoff_order = 2.0; p.tau_reg_exp = 0.5;
            }
        };

        class CleanElectricGuitar : public PluckedModelInstrument {
        public:
            CleanElectricGuitar() : PluckedModelInstrument("Clean Electric Guitar") {
                auto& p = recipe.plucked;
                p.inharm_B = 0.00015; p.tau_s = 0.552; p.hf_damp = 0.18; p.stage2_mix = 0.15; p.pluck_pos = 0.091; p.pickup_pos = 0.22; p.pickup_depth = 0.9;
                p.pickup_res = { 2800.0, 4.0, 1.5 }; p.cutoff_hz = 3900.0; p.pick_db = -18.0; p.pick_hz = 4500.0; p.thump_db = -34.0; p.twang_cents = 5.0;
                p.twang_ms = 40.0;
                p.exc_tilt = 1.2; p.cutoff_order = 2.0; p.tau_reg_exp = 0.5;
                recipe.gain *= 0.85;
            }
        };

        // Bridge pickup into tanh drive and a cabinet low-pass: the saturated tail sustains while the string decays.
        class OverdrivenElectricGuitar : public PluckedModelInstrument {
        public:
            OverdrivenElectricGuitar() : PluckedModelInstrument("Overdriven Electric Guitar") {
                auto& p = recipe.plucked;
                p.inharm_B = 0.00015; p.tau_s = 1.0; p.hf_damp = 0.18; p.stage2_mix = 0.15; p.pluck_pos = 0.105; p.pickup_pos = 0.1; p.pickup_depth = 0.9;
                p.pickup_res = { 2800.0, 4.0, 1.5 }; p.cutoff_hz = 6400.0; p.pick_db = -18.0; p.pick_hz = 4500.0; p.thump_db = -34.0; p.twang_cents = 5.0;
                p.twang_ms = 40.0; p.level = 0.13; p.cab_lp_hz = 5000.0; p.cab_mid_hz = 800.0; p.cab_mid_db = 3.0; p.drive = 3.0;
            }
        };

        class DistortedElectricGuitar : public PluckedModelInstrument {
        public:
            DistortedElectricGuitar() : PluckedModelInstrument("Distorted Electric Guitar") {
                auto& p = recipe.plucked;
                p.inharm_B = 0.00015; p.tau_s = 1.2; p.hf_damp = 0.18; p.stage2_mix = 0.15; p.pluck_pos = 0.105; p.pickup_pos = 0.1; p.pickup_depth = 0.9;
                p.pickup_res = { 2800.0, 4.0, 1.5 }; p.cutoff_hz = 6400.0; p.pick_db = -18.0; p.pick_hz = 4500.0; p.thump_db = -34.0; p.twang_cents = 5.0;
                p.twang_ms = 40.0; p.level = 0.13; p.cab_lp_hz = 4500.0; p.cab_mid_hz = 900.0; p.cab_mid_db = 4.0; p.drive = 8.0;
            }
        };

        class PalmMutedElectricGuitar : public PluckedModelInstrument {
        public:
            PalmMutedElectricGuitar() : PluckedModelInstrument("Palm-Muted Electric Guitar") {
                auto& p = recipe.plucked;
                p.inharm_B = 0.00015; p.tau_s = 0.12; p.hf_damp = 0.18; p.stage2_mix = 0.15; p.pluck_pos = 0.14; p.pickup_pos = 0.1; p.pickup_depth = 0.9;
                p.pickup_res = { 2800.0, 4.0, 1.5 }; p.cutoff_hz = 3000.0; p.pick_db = -18.0; p.pick_hz = 4500.0; p.thump_db = -16.0; p.twang_cents = 5.0;
                p.twang_ms = 40.0; p.level = 0.17; p.cab_lp_hz = 5000.0; p.cab_mid_hz = 800.0; p.cab_mid_db = 3.0; p.drive = 3.0; p.thump_hz = 150.0;
                recipe.gain *= 0.83;
            }
        };
        using MutedElectricGuitar = PalmMutedElectricGuitar;

        // Root + fifth + octave into the same drive: intermodulation gives the power-chord growl.
        class ElectricGuitarPowerChords : public PluckedModelInstrument {
        public:
            ElectricGuitarPowerChords() : PluckedModelInstrument("Electric Guitar Power Chords") {
                auto& p = recipe.plucked;
                p.inharm_B = 0.00015; p.tau_s = 0.6; p.hf_damp = 0.18; p.stage2_mix = 0.15; p.pluck_pos = 0.105; p.pickup_pos = 0.1; p.pickup_depth = 0.9;
                p.pickup_res = { 2800.0, 4.0, 1.5 }; p.cutoff_hz = 6400.0; p.pick_db = -18.0; p.pick_hz = 4500.0; p.thump_db = -34.0; p.twang_cents = 5.0;
                p.twang_ms = 40.0; p.level = 0.13; p.cab_lp_hz = 4200.0; p.cab_mid_hz = 800.0; p.cab_mid_db = 3.0; p.drive = 6.0; p.chord_notes = 2;
                p.chord_ratio1 = 1.4983; p.chord_ratio2 = 2.0; p.chord_mix = 0.9; p.strum_ms = 6.0;
            }
        };

        class ElectricGuitarHarmonics : public PluckedModelInstrument {
        public:
            ElectricGuitarHarmonics() : PluckedModelInstrument("Electric Guitar Harmonics") {
                auto& p = recipe.plucked;
                p.inharm_B = 0.00015; p.tau_s = 1.0; p.hf_damp = 0.18; p.stage2_mix = 0.15; p.pluck_pos = 0.5; p.pickup_pos = 0.22; p.pickup_depth = 0.9;
                p.pickup_res = { 2800.0, 4.0, 1.5 }; p.cutoff_hz = 6500.0; p.pick_db = -18.0; p.pick_hz = 4500.0; p.thump_db = -34.0; p.twang_cents = 5.0;
                p.twang_ms = 40.0; p.drive = 1.2; p.exc_tilt = 2.2; p.level = 0.13;
                recipe.art_pitch_shift[Articulation::Sustain] = 12.0;
            }
        };

        // Paired steel courses, short bright plectrum notes.
        class Mandolin : public PluckedModelInstrument {
        public:
            Mandolin() : PluckedModelInstrument("Mandolin") {
                auto& p = recipe.plucked;
                p.inharm_B = 0.0006; p.tau_s = 0.25; p.tau_reg_exp = 0.5; p.hf_damp = 0.225; p.stage2_mix = 0.25; p.stage2_tau_mult = 4.0;
                p.pluck_pos = 0.12; p.comb_depth = 0.85; p.exc_tilt = 0.75; p.exc_tilt_soft = 0.8; p.res[0] = { 350.0, 4.0, 5.0 }; p.res[1] = { 650.0, 3.0, 4.0 };
                p.res[2] = { 2800.0, 4.0, 1.0 }; p.cutoff_hz = 7650.0; p.pick_db = -10.0; p.pick_hz = 5500.0; p.pick_ms = 2.0; p.thump_db = -26.0;
                p.thump_hz = 200.0; p.thump_ms = 15.0; p.twang_cents = 5.0; p.twang_ms = 50.0; p.extra_strings = 1; p.course_ratio = 1.0;
                p.course_mix = 0.9; p.course_detune_cents = 4.0; p.course_stagger_ms = 1.0; p.course_octave_below_midi = -1.0;
            }
        };

        // Membrane head: resonances near 0.5 / 1.1 / 2.5 kHz and a head thwack.
        class Banjo : public PluckedModelInstrument {
        public:
            Banjo() : PluckedModelInstrument("Banjo") {
                auto& p = recipe.plucked;
                p.inharm_B = 0.0003; p.tau_s = 0.18; p.tau_reg_exp = 0.5; p.hf_damp = 0.15; p.stage2_mix = 0.1; p.stage2_tau_mult = 4.0; p.pluck_pos = 0.12;
                p.comb_depth = 0.85; p.exc_tilt = 0.85; p.exc_tilt_soft = 0.8; p.res[0] = { 500.0, 5.0, 3.0 }; p.res[1] = { 1100.0, 6.0, 2.0 };
                p.res[2] = { 2500.0, 4.0, 1.5 }; p.cutoff_hz = 7200.0; p.pick_db = -8.0; p.pick_hz = 5000.0; p.pick_ms = 3.0; p.thump_db = -20.0;
                p.thump_hz = 400.0; p.thump_ms = 15.0; p.twang_cents = 8.0; p.twang_ms = 50.0;
            }
        };

        class Ukulele : public PluckedModelInstrument {
        public:
            Ukulele() : PluckedModelInstrument("Ukulele") {
                auto& p = recipe.plucked;
                p.inharm_B = 3e-05; p.tau_s = 0.264; p.hf_damp = 0.55; p.stage2_mix = 0.2; p.pluck_pos = 0.15; p.exc_tilt = 0.8; p.exc_tilt_soft = 1.0;
                p.res[0] = { 280.0, 4.0, 6.0 }; p.res[1] = { 560.0, 3.0, 4.0 }; p.res[2] = { 1200.0, 2.0, 2.0 }; p.cutoff_hz = 3800.0; p.pick_db = -30.0;
                p.pick_hz = 3000.0; p.thump_db = -22.0; p.thump_hz = 150.0; p.thump_ms = 12.0; p.attack_ms = 3.0;
                p.cutoff_order = 2.0; p.tau_reg_exp = 0.6; p.comb_depth = 0.76;
            }
        };

        // Gut/nylon strings plucked with fingertips, long decay, soundboard modes.
        class Harp : public PluckedModelInstrument {
        public:
            Harp() : PluckedModelInstrument("Harp") {
                auto& p = recipe.plucked;
                p.inharm_B = 6e-05; p.tau_s = 0.528; p.hf_damp = 0.3; p.stage2_mix = 0.2; p.stage2_tau_mult = 3.0; p.pluck_pos = 0.24; p.exc_tilt = 1.25;
                p.exc_tilt_soft = 1.0; p.res[0] = { 120.0, 5.5, 4.0 }; p.res[1] = { 300.0, 3.0, 3.0 }; p.res[2] = { 900.0, 5.5, 1.5 }; p.cutoff_hz = 5950.0;
                p.pick_db = -34.0; p.thump_db = -24.0; p.thump_hz = 250.0; p.attack_ms = 4.0;
                p.cutoff_order = 1.8; p.tau_reg_exp = 0.8; p.comb_depth = 0.62;
                recipe.nuance.ring_s = 3.0; recipe.nuance.damp_s = 0.9;
            }
        };

        // Double courses: octave partners on the bass courses.
        class Lute : public PluckedModelInstrument {
        public:
            Lute() : PluckedModelInstrument("Lute") {
                auto& p = recipe.plucked;
                p.inharm_B = 8e-05; p.tau_s = 0.48; p.hf_damp = 0.55; p.stage2_mix = 0.2; p.pluck_pos = 0.2; p.exc_tilt = 0.9; p.exc_tilt_soft = 1.0;
                p.res[0] = { 180.0, 4.0, 5.0 }; p.res[1] = { 360.0, 3.0, 4.0 }; p.res[2] = { 1200.0, 2.0, 2.0 }; p.cutoff_hz = 3800.0; p.pick_db = -30.0;
                p.pick_hz = 3000.0; p.thump_db = -22.0; p.thump_hz = 150.0; p.thump_ms = 12.0; p.attack_ms = 3.0; p.extra_strings = 1; p.course_ratio = 1.0;
                p.course_mix = 0.8; p.course_detune_cents = 4.0; p.course_stagger_ms = 2.0; p.course_octave_below_midi = 60.0;
                p.cutoff_order = 2.0; p.tau_reg_exp = 0.6; p.comb_depth = 0.76;
            }
        };

        class Theorbo : public PluckedModelInstrument {
        public:
            Theorbo() : PluckedModelInstrument("Theorbo") {
                auto& p = recipe.plucked;
                p.inharm_B = 5e-05; p.tau_s = 0.72; p.hf_damp = 0.55; p.stage2_mix = 0.2; p.pluck_pos = 0.2; p.exc_tilt = 0.9; p.exc_tilt_soft = 1.0;
                p.res[0] = { 110.0, 4.0, 5.0 }; p.res[1] = { 220.0, 3.0, 4.0 }; p.res[2] = { 700.0, 2.0, 2.0 }; p.cutoff_hz = 2600.0; p.pick_db = -30.0;
                p.pick_hz = 3000.0; p.thump_db = -22.0; p.thump_hz = 150.0; p.thump_ms = 12.0; p.attack_ms = 3.0; p.extra_strings = 1; p.course_ratio = 1.0;
                p.course_mix = 0.8; p.course_detune_cents = 4.0; p.course_stagger_ms = 2.0; p.course_octave_below_midi = 55.0;
                p.cutoff_order = 2.0; p.tau_reg_exp = 0.6; p.comb_depth = 0.76;
            }
        };

        // Plectrum, unfretted, double courses.
        class Oud : public PluckedModelInstrument {
        public:
            Oud() : PluckedModelInstrument("Oud") {
                auto& p = recipe.plucked;
                p.inharm_B = 5e-05; p.tau_s = 0.42; p.hf_damp = 0.55; p.stage2_mix = 0.2; p.pluck_pos = 0.15; p.exc_tilt = 0.75; p.exc_tilt_soft = 1.0;
                p.res[0] = { 130.0, 4.0, 5.0 }; p.res[1] = { 260.0, 4.0, 4.0 }; p.res[2] = { 900.0, 3.0, 2.0 }; p.cutoff_hz = 3420.0; p.pick_db = -22.0;
                p.pick_hz = 3000.0; p.thump_db = -22.0; p.thump_hz = 150.0; p.thump_ms = 12.0; p.attack_ms = 3.0; p.extra_strings = 1; p.course_ratio = 1.0;
                p.course_mix = 0.8; p.course_detune_cents = 5.0; p.course_stagger_ms = 1.5; p.course_octave_below_midi = -1.0;
                p.cutoff_order = 2.0; p.tau_reg_exp = 0.6;
                recipe.gain *= 0.69;
            }
        };

        class Bouzouki : public PluckedModelInstrument {
        public:
            Bouzouki() : PluckedModelInstrument("Bouzouki") {
                auto& p = recipe.plucked;
                p.inharm_B = 0.0004; p.tau_s = 0.35; p.tau_reg_exp = 0.5; p.hf_damp = 0.262; p.stage2_mix = 0.25; p.stage2_tau_mult = 4.0;
                p.pluck_pos = 0.16; p.comb_depth = 0.85; p.exc_tilt = 0.85; p.exc_tilt_soft = 0.8; p.res[0] = { 250.0, 4.0, 5.0 }; p.res[1] = { 500.0, 3.0, 4.0 };
                p.res[2] = { 2400.0, 3.0, 1.0 }; p.cutoff_hz = 7200.0; p.pick_db = -12.0; p.pick_hz = 5000.0; p.pick_ms = 3.0; p.thump_db = -26.0;
                p.thump_hz = 200.0; p.thump_ms = 15.0; p.twang_cents = 6.0; p.twang_ms = 50.0; p.extra_strings = 1; p.course_ratio = 1.0;
                p.course_mix = 0.85; p.course_detune_cents = 4.0; p.course_stagger_ms = 1.0; p.course_octave_below_midi = 60.0;
                recipe.gain *= 0.82;
            }
        };

        class Balalaika : public PluckedModelInstrument {
        public:
            Balalaika() : PluckedModelInstrument("Balalaika") {
                auto& p = recipe.plucked;
                p.inharm_B = 0.0002; p.tau_s = 0.3; p.tau_reg_exp = 0.5; p.hf_damp = 0.262; p.stage2_mix = 0.25; p.stage2_tau_mult = 4.0;
                p.pluck_pos = 0.16; p.comb_depth = 0.85; p.exc_tilt = 0.85; p.exc_tilt_soft = 0.8; p.res[0] = { 300.0, 4.0, 5.0 }; p.res[1] = { 800.0, 3.0, 3.0 };
                p.res[2] = { 2000.0, 3.0, 1.2 }; p.cutoff_hz = 6750.0; p.pick_db = -14.0; p.pick_hz = 5000.0; p.pick_ms = 3.0; p.thump_db = -26.0;
                p.thump_hz = 200.0; p.thump_ms = 15.0; p.twang_cents = 6.0; p.twang_ms = 50.0;
            }
        };

        class Charango : public PluckedModelInstrument {
        public:
            Charango() : PluckedModelInstrument("Charango") {
                auto& p = recipe.plucked;
                p.inharm_B = 0.0004; p.tau_s = 0.22; p.tau_reg_exp = 0.5; p.hf_damp = 0.262; p.stage2_mix = 0.25; p.stage2_tau_mult = 4.0;
                p.pluck_pos = 0.16; p.comb_depth = 0.85; p.exc_tilt = 0.85; p.exc_tilt_soft = 0.8; p.res[0] = { 400.0, 3.0, 5.0 }; p.res[1] = { 900.0, 4.0, 3.0 };
                p.res[2] = { 3000.0, 3.0, 1.0 }; p.cutoff_hz = 7650.0; p.pick_db = -14.0; p.pick_hz = 5000.0; p.pick_ms = 3.0; p.thump_db = -26.0;
                p.thump_hz = 200.0; p.thump_ms = 15.0; p.twang_cents = 6.0; p.twang_ms = 50.0; p.extra_strings = 1; p.course_ratio = 1.0;
                p.course_mix = 0.85; p.course_detune_cents = 5.0; p.course_stagger_ms = 1.0; p.course_octave_below_midi = -1.0;
            }
        };

        class Cuatro : public PluckedModelInstrument {
        public:
            Cuatro() : PluckedModelInstrument("Cuatro") {
                auto& p = recipe.plucked;
                p.inharm_B = 5e-05; p.tau_s = 0.36; p.hf_damp = 0.55; p.stage2_mix = 0.2; p.pluck_pos = 0.2; p.exc_tilt = 0.9; p.exc_tilt_soft = 1.0;
                p.res[0] = { 95.0, 4.0, 6.0 }; p.res[1] = { 190.0, 4.0, 5.0 }; p.res[2] = { 400.0, 2.0, 3.0 }; p.res[3] = { 2200.0, 2.0, 1.0 };
                p.cutoff_hz = 4600.0; p.pick_db = -30.0; p.pick_hz = 3000.0; p.thump_db = -22.0; p.thump_hz = 150.0; p.thump_ms = 12.0; p.attack_ms = 3.0;
                p.cutoff_order = 2.0; p.tau_reg_exp = 0.6; p.comb_depth = 0.76;
            }
        };

        // Shimmer from extra unison strings (stand-in for sympathetic strings).
        class Autoharp : public PluckedModelInstrument {
        public:
            Autoharp() : PluckedModelInstrument("Autoharp") {
                auto& p = recipe.plucked;
                p.inharm_B = 0.0002; p.tau_s = 0.8; p.tau_reg_exp = 0.5; p.hf_damp = 0.262; p.stage2_mix = 0.25; p.stage2_tau_mult = 4.0;
                p.pluck_pos = 0.16; p.comb_depth = 0.85; p.exc_tilt = 0.85; p.exc_tilt_soft = 0.8; p.res[0] = { 200.0, 3.0, 3.0 }; p.res[1] = { 700.0, 3.0, 2.0 };
                p.cutoff_hz = 5850.0; p.pick_db = -20.0; p.pick_hz = 5000.0; p.pick_ms = 3.0; p.thump_db = -26.0; p.thump_hz = 200.0; p.thump_ms = 15.0;
                p.twang_cents = 6.0; p.twang_ms = 50.0; p.extra_strings = 2; p.course_ratio = 1.0; p.course_mix = 0.5; p.course_detune_cents = 8.0;
                p.course_stagger_ms = 1.5; p.course_octave_below_midi = -1.0;
                recipe.nuance.ring_s = 2.5; recipe.nuance.damp_s = 0.5;
            }
        };

        class Zither : public PluckedModelInstrument {
        public:
            Zither() : PluckedModelInstrument("Zither") {
                auto& p = recipe.plucked;
                p.inharm_B = 0.0002; p.tau_s = 0.7; p.tau_reg_exp = 0.5; p.hf_damp = 0.262; p.stage2_mix = 0.25; p.stage2_tau_mult = 4.0;
                p.pluck_pos = 0.16; p.comb_depth = 0.85; p.exc_tilt = 0.85; p.exc_tilt_soft = 0.8; p.res[0] = { 250.0, 3.0, 3.0 }; p.cutoff_hz = 6300.0;
                p.pick_db = -16.0; p.pick_hz = 5000.0; p.pick_ms = 3.0; p.thump_db = -26.0; p.thump_hz = 200.0; p.thump_ms = 15.0; p.twang_cents = 6.0;
                p.twang_ms = 50.0; p.extra_strings = 1; p.course_ratio = 1.0; p.course_mix = 0.7; p.course_detune_cents = 5.0; p.course_stagger_ms = 1.5;
                p.course_octave_below_midi = -1.0;
                recipe.nuance.ring_s = 2.5; recipe.nuance.damp_s = 0.5;
            }
        };

        class Lyre : public PluckedModelInstrument {
        public:
            Lyre() : PluckedModelInstrument("Lyre") {
                auto& p = recipe.plucked;
                p.inharm_B = 5e-05; p.tau_s = 0.5; p.hf_damp = 0.55; p.stage2_mix = 0.2; p.pluck_pos = 0.2; p.exc_tilt = 1.65; p.exc_tilt_soft = 1.0;
                p.res[0] = { 200.0, 3.0, 4.0 }; p.cutoff_hz = 3200.0; p.pick_db = -30.0; p.pick_hz = 3000.0; p.thump_db = -22.0; p.thump_hz = 150.0;
                p.thump_ms = 12.0; p.attack_ms = 3.0;
                p.cutoff_order = 1.8; p.tau_reg_exp = 0.7; p.comb_depth = 0.65;
                recipe.nuance.ring_s = 2.5; recipe.nuance.damp_s = 0.5;
            }
        };

        class AppalachianDulcimer : public PluckedModelInstrument {
        public:
            AppalachianDulcimer() : PluckedModelInstrument("Appalachian Dulcimer") {
                auto& p = recipe.plucked;
                p.inharm_B = 0.0002; p.tau_s = 0.45; p.tau_reg_exp = 0.5; p.hf_damp = 0.262; p.stage2_mix = 0.25; p.stage2_tau_mult = 4.0;
                p.pluck_pos = 0.16; p.comb_depth = 0.85; p.exc_tilt = 0.85; p.exc_tilt_soft = 0.8; p.res[0] = { 180.0, 4.0, 5.0 }; p.res[1] = { 450.0, 3.0, 3.0 };
                p.cutoff_hz = 5400.0; p.pick_db = -16.0; p.pick_hz = 5000.0; p.pick_ms = 3.0; p.thump_db = -26.0; p.thump_hz = 200.0; p.thump_ms = 15.0;
                p.twang_cents = 6.0; p.twang_ms = 50.0; p.extra_strings = 1; p.course_ratio = 1.0; p.course_mix = 0.7; p.course_detune_cents = 3.0;
                p.course_stagger_ms = 2.0; p.course_octave_below_midi = -1.0;
                recipe.gain *= 0.85;
                recipe.nuance.ring_s = 2.5; recipe.nuance.damp_s = 0.5;
            }
        };
        using Dulcimer = AppalachianDulcimer;

        // Wooden hammers on paired steel strings that nobody damps.
        class HammeredDulcimer : public PluckedModelInstrument {
        public:
            HammeredDulcimer() : PluckedModelInstrument("Hammered Dulcimer") {
                auto& p = recipe.plucked;
                p.inharm_B = 2e-4; p.tau_s = 0.7; p.tau_reg_exp = 0.4; p.hf_damp = 0.09; p.hf_pow = 1.2; p.stage2_mix = 0.25; p.stage2_tau_mult = 4.0;
                p.pluck_pos = 0.09; p.exc_tilt = 1.0; p.exc_tilt_soft = 0.8; p.cutoff_hz = 7000.0; p.res[0] = { 180.0, 3.0, 3.0 }; p.res[1] = { 400.0, 3.0, 3.0 };
                p.res[2] = { 1500.0, 2.0, 1.5 };
                p.pick_db = -14.0; p.pick_hz = 2500.0; p.pick_ms = 3.0; p.thump_db = -20.0; p.thump_hz = 200.0;
                p.extra_strings = 1; p.course_ratio = 1.0; p.course_mix = 0.9; p.course_detune_cents = 2.5; p.course_stagger_ms = 0.3; recipe.nuance.ring_s = 3.0;
                recipe.nuance.damp_s = 0.8;
                recipe.gain *= 1.20;
            }
        };

        // Wound strings (B=1e-4, estimate), pickup comb at 0.15, finger thump near 120 Hz.
        class BassGuitar : public PluckedModelInstrument {
        public:
            BassGuitar() : PluckedModelInstrument("Bass Guitar") {
                auto& p = recipe.plucked;
                p.inharm_B = 0.0001; p.tau_s = 0.9; p.hf_damp = 0.3; p.stage2_mix = 0.25; p.pluck_pos = 0.24; p.exc_tilt = 0.9; p.exc_tilt_soft = 1.0;
                p.pickup_pos = 0.124; p.pickup_depth = 0.85; p.pickup_res = { 1800.0, 3.0, 1.5 }; p.cutoff_hz = 1820.0; p.pick_db = -24.0;
                p.pick_hz = 1500.0; p.thump_db = -20.0; p.thump_hz = 120.0; p.thump_ms = 20.0; p.twang_cents = 8.0; p.twang_ms = 70.0;
                p.cutoff_order = 1.8; p.tau_reg_exp = 0.48; p.comb_depth = 0.65;
            }
        };
        using FingerBass = BassGuitar;

        class PickBass : public PluckedModelInstrument {
        public:
            PickBass() : PluckedModelInstrument("Pick Bass") {
                auto& p = recipe.plucked;
                p.inharm_B = 0.0001; p.tau_s = 0.7; p.hf_damp = 0.3; p.stage2_mix = 0.25; p.pluck_pos = 0.15; p.exc_tilt = 0.9; p.exc_tilt_soft = 1.0;
                p.pickup_pos = 0.15; p.pickup_depth = 0.85; p.pickup_res = { 1800.0, 3.0, 1.5 }; p.cutoff_hz = 3380.0; p.pick_db = -14.0;
                p.pick_hz = 2500.0; p.thump_db = -20.0; p.thump_hz = 120.0; p.thump_ms = 20.0; p.twang_cents = 8.0; p.twang_ms = 70.0;
                p.cutoff_order = 1.8; p.tau_reg_exp = 0.48; p.comb_depth = 0.72;
            }
        };

        class SlapBass : public PluckedModelInstrument {
        public:
            SlapBass() : PluckedModelInstrument("Slap Bass") {
                auto& p = recipe.plucked;
                p.inharm_B = 0.0001; p.tau_s = 0.35; p.hf_damp = 0.15; p.stage2_mix = 0.25; p.pluck_pos = 0.2; p.exc_tilt = 0.6; p.exc_tilt_soft = 1.0;
                p.pickup_pos = 0.15; p.pickup_depth = 0.85; p.pickup_res = { 1800.0, 3.0, 1.5 }; p.cutoff_hz = 4500.0; p.pick_db = -6.0;
                p.pick_hz = 3500.0; p.thump_db = -12.0; p.thump_hz = 120.0; p.thump_ms = 20.0; p.twang_cents = 15.0; p.twang_ms = 70.0; p.pick_ms = 4.0;
                p.attack_ms = 1.0;
                p.cutoff_order = 1.8; p.tau_reg_exp = 0.48; p.comb_depth = 0.72;
            }
        };

        class MutedBass : public PluckedModelInstrument {
        public:
            MutedBass() : PluckedModelInstrument("Muted Bass") {
                auto& p = recipe.plucked;
                p.inharm_B = 0.0001; p.tau_s = 0.12; p.hf_damp = 0.3; p.stage2_mix = 0.25; p.pluck_pos = 0.24; p.exc_tilt = 0.9; p.exc_tilt_soft = 1.0;
                p.pickup_pos = 0.124; p.pickup_depth = 0.85; p.pickup_res = { 1800.0, 3.0, 1.5 }; p.cutoff_hz = 936.0; p.pick_db = -24.0;
                p.pick_hz = 1500.0; p.thump_db = -16.0; p.thump_hz = 120.0; p.thump_ms = 20.0; p.twang_cents = 8.0; p.twang_ms = 70.0;
                p.cutoff_order = 1.8; p.tau_reg_exp = 0.48; p.comb_depth = 0.65;
            }
        };

        class FretlessBass : public PluckedModelInstrument {
        public:
            FretlessBass() : PluckedModelInstrument("Fretless Bass") {
                auto& p = recipe.plucked;
                p.inharm_B = 0.0001; p.tau_s = 1.0; p.hf_damp = 0.3; p.stage2_mix = 0.25; p.pluck_pos = 0.24; p.exc_tilt = 1.1; p.exc_tilt_soft = 1.0;
                p.pickup_pos = 0.124; p.pickup_depth = 0.85; p.pickup_res = { 1800.0, 3.0, 1.5 }; p.cutoff_hz = 1460.0; p.pick_db = -24.0;
                p.pick_hz = 1500.0; p.thump_db = -20.0; p.thump_hz = 120.0; p.thump_ms = 20.0; p.twang_cents = 3.0; p.twang_ms = 70.0;
                p.cutoff_order = 1.8; p.tau_reg_exp = 0.48; p.comb_depth = 0.65;
            }
        };

        class UprightBassPluck : public PluckedModelInstrument {
        public:
            UprightBassPluck() : PluckedModelInstrument("Upright Bass Pluck") {
                auto& p = recipe.plucked;
                p.inharm_B = 0.0001; p.tau_s = 0.43; p.hf_damp = 0.38; p.stage2_mix = 0.36; p.pluck_pos = 0.22; p.exc_tilt = 1.2; p.exc_tilt_soft = 1.0;
                p.pickup_pos = 0.0; p.pickup_depth = 0.85; p.cutoff_hz = 2110.0; p.pick_db = -22.8; p.pick_hz = 1200.0; p.thump_db = -14.0;
                p.thump_hz = 90.0; p.thump_ms = 25.0; p.twang_cents = 8.0; p.twang_ms = 70.0; p.res[0] = { 60.0, 5.0, 6.0 }; p.res[1] = { 95.0, 4.0, 5.0 };
                p.res[2] = { 300.0, 2.6, 2.0 };
                p.comb_depth = 0.65;
                recipe.gain *= 1.04;
            }
        };

        // Metal cone: strong 1.1 kHz resonance.
        class ResonatorGuitar : public PluckedModelInstrument {
        public:
            ResonatorGuitar() : PluckedModelInstrument("Resonator Guitar") {
                auto& p = recipe.plucked;
                p.inharm_B = 0.0002; p.tau_s = 0.5; p.tau_reg_exp = 0.5; p.hf_damp = 0.262; p.stage2_mix = 0.25; p.stage2_tau_mult = 4.0;
                p.pluck_pos = 0.16; p.comb_depth = 0.85; p.exc_tilt = 0.85; p.exc_tilt_soft = 0.8; p.res[0] = { 180.0, 3.0, 4.0 }; p.res[1] = { 1100.0, 6.0, 2.5 };
                p.res[2] = { 2600.0, 5.0, 1.5 }; p.cutoff_hz = 7650.0; p.pick_db = -12.0; p.pick_hz = 5000.0; p.pick_ms = 3.0; p.thump_db = -26.0;
                p.thump_hz = 200.0; p.thump_ms = 15.0; p.twang_cents = 6.0; p.twang_ms = 50.0;
            }
        };

        // Strings read by a strong magnet close by: round when soft, growling on low and hard notes. Grew out of an electric piano that sounded like a guitar.
        class TineGuitar : public PluckedModelInstrument {
        public:
            TineGuitar() : PluckedModelInstrument("Tine Guitar") {
                auto& p = recipe.plucked;
                p.comb_depth = 0.0; p.stage2_mix = 0.09; p.stage2_tau_mult = 3.0; p.cutoff_hz = 908.0; p.cutoff_vel_gain = 0.5; p.pick_db = -36.0;
                p.pick_hz = 2500.0; p.pick_ms = 2.0; p.thump_db = -32.0; p.thump_hz = 200.0; p.attack_ms = 1.6; p.level = 0.2899; p.modes[0] = { 1.0, 1.0, 1.0 };
                p.modes[1] = { 6.27, 0.12, 0.18 };
                p.modes[2] = { 17.55, 0.03, 0.05 };
                p.modes[3] = { 34.4, 0.02, 0.03 };
                p.tau_s = 1.6;
                p.tau_reg_exp = 0.44; p.cutoff_order = 2.5; p.pickup_bark = 0.6; p.pickup_offset = 0.54; p.pickup_bark_oct = 0.9;
            }
        };

        // The same idea, reedier and shorter.
        class ReedGuitar : public PluckedModelInstrument {
        public:
            ReedGuitar() : PluckedModelInstrument("Reed Guitar") {
                auto& p = recipe.plucked;
                p.comb_depth = 0.0; p.stage2_mix = 0.0; p.stage2_tau_mult = 3.0; p.cutoff_hz = 1800.0; p.cutoff_vel_gain = 0.5; p.pick_db = -28.0;
                p.pick_hz = 3000.0; p.pick_ms = 3.0; p.thump_db = -30.0; p.thump_hz = 200.0; p.attack_ms = 2.0; p.level = 0.4690; p.modes[0] = { 1.0, 1.0, 1.0 };
                p.modes[1] = { 6.27, 0.2, 0.07 };
                p.modes[2] = { 17.55, 0.06, 0.04 };
                p.tau_s = 1.0;
                p.pickup_bark = 0.85; p.pickup_offset = 0.42; p.pickup_bark_oct = 0.5; p.cutoff_order = 2.0; p.tau_reg_exp = 0.44;
            }
        };

        // Tight and percussive, for muted sixteenth notes; shares its strings with the Clavinet.
        class FunkGuitar : public PluckedModelInstrument {
        public:
            FunkGuitar() : PluckedModelInstrument("Funk Guitar") {
                auto& p = recipe.plucked;
                p.inharm_B = 0.0002; p.tau_s = 0.81; p.hf_damp = 0.16; p.stage2_mix = 0.22; p.pluck_pos = 0.11; p.comb_depth = 0.58; p.exc_tilt = 0.6;
                p.exc_tilt_soft = 0.6; p.pickup_pos = 0.16; p.pickup_depth = 0.9; p.pickup_res = { 3200.0, 4.0, 2.0 }; p.cutoff_hz = 4930.0;
                p.pick_db = -9.0; p.pick_hz = 3500.0; p.pick_ms = 2.0; p.thump_db = -18.0; p.attack_ms = 1.0; p.vel_sens = 0.9; p.level = 0.2141;
                p.tau_reg_exp = 0.71; p.cutoff_order = 1.69; p.thump_hz = 164.0; p.thump_ms = 40.3; p.hf_pow = 1.26; p.pickup_res.gain_db = 2.88;
                p.pickup_res.hz = 4070.0;
            }
        };

        // Sympathetic strings approximated as extra quiet unison strings (estimate).
        class Sarod : public PluckedModelInstrument {
        public:
            Sarod() : PluckedModelInstrument("Sarod") {
                auto& p = recipe.plucked;
                p.inharm_B = 0.0002; p.tau_s = 0.9; p.tau_reg_exp = 0.5; p.hf_damp = 0.262; p.stage2_mix = 0.25; p.stage2_tau_mult = 4.0;
                p.pluck_pos = 0.16; p.comb_depth = 0.85; p.exc_tilt = 0.85; p.exc_tilt_soft = 0.8; p.res[0] = { 250.0, 3.0, 4.0 }; p.res[1] = { 1500.0, 4.0, 2.0 };
                p.cutoff_hz = 6300.0; p.pick_db = -12.0; p.pick_hz = 5000.0; p.pick_ms = 3.0; p.thump_db = -26.0; p.thump_hz = 200.0; p.thump_ms = 15.0;
                p.twang_cents = 4.0; p.twang_ms = 50.0; p.extra_strings = 2; p.course_ratio = 1.0; p.course_mix = 0.35; p.course_detune_cents = 3.0;
                p.course_stagger_ms = 2.0; p.course_octave_below_midi = -1.0;
            }
        };

        // Feather-light hammers, four strings to a note.
        class Santur : public PluckedModelInstrument {
        public:
            Santur() : PluckedModelInstrument("Santur") {
                auto& p = recipe.plucked;
                p.inharm_B = 2e-4; p.tau_s = 0.65; p.tau_reg_exp = 0.4; p.hf_damp = 0.08; p.hf_pow = 1.2; p.stage2_mix = 0.25; p.stage2_tau_mult = 4.0;
                p.pluck_pos = 0.08; p.exc_tilt = 0.9; p.exc_tilt_soft = 0.8; p.cutoff_hz = 8000.0; p.res[0] = { 250.0, 3.0, 3.0 }; p.res[1] = { 550.0, 3.0, 3.0 };
                p.res[2] = { 2400.0, 3.0, 1.2 };
                p.pick_db = -12.0; p.pick_hz = 3500.0; p.pick_ms = 2.0; p.thump_db = -24.0; p.thump_hz = 220.0;
                p.extra_strings = 3; p.course_ratio = 1.0; p.course_mix = 0.9; p.course_detune_cents = 3.0; p.course_stagger_ms = 0.3; recipe.nuance.ring_s = 3.0;
                recipe.nuance.damp_s = 0.8;
            }
        };

        class Kantele : public PluckedModelInstrument {
        public:
            Kantele() : PluckedModelInstrument("Kantele") {
                auto& p = recipe.plucked;
                p.inharm_B = 5e-05; p.tau_s = 0.8; p.hf_damp = 0.413; p.stage2_mix = 0.2; p.pluck_pos = 0.2; p.exc_tilt = 1.15; p.exc_tilt_soft = 1.0;
                p.res[0] = { 150.0, 3.0, 4.0 }; p.res[1] = { 500.0, 2.0, 3.0 }; p.cutoff_hz = 4950.0; p.pick_db = -30.0; p.pick_hz = 3000.0;
                p.thump_db = -22.0; p.thump_hz = 150.0; p.thump_ms = 12.0; p.attack_ms = 3.0;
                p.tau_reg_exp = 0.5;
                recipe.nuance.ring_s = 2.5; recipe.nuance.damp_s = 0.5;
            }
        };

    }
}
