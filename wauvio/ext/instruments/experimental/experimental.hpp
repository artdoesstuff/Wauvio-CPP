#pragma once
#include "../../core/model_instruments.hpp"

namespace wauvio {
    namespace instruments {
        using namespace wauvio::music;

        // A bowed blade: nearly a sine, slides into its notes, wide vibrato from the player's knee.
        class MusicalSaw : public ExperimentalInstrument {
        public:
            MusicalSaw() : ExperimentalInstrument("Musical Saw") {
                auto& s = recipe.bowed; s.kind = TimbreRecipe::Bowed::Kind::Bowed;
                s.tilt_soft = 3.1; s.tilt_loud = 2.6; s.cutoff_hz = 7000.0; s.onset_tilt = 0.4; s.scrape_db = -60.0; s.bow_noise_db = -56.0;
                s.bow_noise_center_hz = 1500.0; s.attack_ms = 140.0; s.attack_shape = 1.3; s.release_ms = 600.0;
                s.scoop_cents = 70.0; s.scoop_ms = 130.0; s.vib_depth_cents = 35.0; s.vib_rate_hz = 4.8; s.vib_delay_s = 0.1; s.vib_am = 0.1;
                recipe.filter_cutoff = 16000.0; recipe.noise_mix = 0.0; recipe.stereo_width = 0.3;
                auto& u = recipe.nuance; u.motion_db = 1.4; u.motion_hz = 3.0; u.vary = 1.0; u.carry = true; u.ring_s = 0.0;
                recipe.gain *= 1.47;
            }
        };

        class Theremin : public ExperimentalInstrument {
        public:
            Theremin() : ExperimentalInstrument("Theremin") {
                recipe.osc1_shape = wauvio::osc::WaveShape::Sine; recipe.osc_mix = 0.0;
                recipe.vibrato_rate_hz = 5.5; recipe.vibrato_depth_cents = 20.0; recipe.vibrato_delay_sec = 0.0;
                recipe.pitch_instability = 14.0; recipe.pitch_attack_cents = 200.0; recipe.pitch_attack_time = 0.15;
                recipe.envelope = wauvio::env::DAHDSR{0.0, 0.2, 0.0, 0.2, 0.9, 0.5};
                recipe.filter_cutoff = 3500.0; recipe.stereo_width = 0.4;
            }
        };

        class OndesMartenot : public ExperimentalInstrument {
        public:
            OndesMartenot() : ExperimentalInstrument("Ondes Martenot") {
                recipe.osc1_shape = wauvio::osc::WaveShape::Sine; recipe.osc2_shape = wauvio::osc::WaveShape::Triangle;
                recipe.osc_mix = 0.25; recipe.vibrato_rate_hz = 5.0; recipe.vibrato_depth_cents = 24.0;
                recipe.pitch_instability = 6.0; recipe.envelope = wauvio::env::DAHDSR{0.0, 0.15, 0.0, 0.2, 0.88, 0.5};
                recipe.filter_cutoff = 4200.0; recipe.stereo_width = 0.35;
            }
        };

        // Strings sung by the wind: overtones of one low note swell and fade by themselves, the fundamental is hardly there.
        class AeolianHarp : public ExperimentalInstrument {
        public:
            AeolianHarp() : ExperimentalInstrument("Aeolian Harp") {
                auto& o = recipe.organ; o.kind = TimbreRecipe::Organ::Kind::Organ;
                o.stops[0] = { 1.0, 0.25, 0.0, 0.0, 0.0, 1 }; o.stops[1] = { 2.0, 0.8, 0.0, 0.0, 1.0, 1 }; o.stops[2] = { 3.0, 1.0, 0.0, 0.0, -1.0, 1 }; o.stops[3] = { 4.0, 0.8, 0.0, 0.0, 1.5, 1 }; o.stops[4] = { 5.0, 0.6, 0.0, 0.0, 0.0, 1 };
                o.stops[5] = { 6.0, 0.45, 0.0, 0.0, -1.5, 1 }; o.stops[6] = { 7.0, 0.25, 0.0, 0.0, 0.0, 1 }; o.stops[7] = { 8.0, 0.3, 0.0, 0.0, 2.0, 1 }; o.stops[8] = { 2.0, 0.6, 0.0, 0.0, -3.0, 1 }; o.stops[9] = { 3.0, 0.6, 0.0, 0.0, 4.0, 1 };
                o.attack_ms = 1100.0; o.onset_ms = 900.0; o.release_ms = 1800.0; o.wind_db = -30.0; o.wind_hz = 700.0; o.wind_q = 0.4; o.vel_sens = 0.6; o.level = 0.0269;
                recipe.filter_cutoff = 16000.0; recipe.noise_mix = 0.0; recipe.stereo_width = 0.6;
                auto& u = recipe.nuance; u.ripple_db = 2.0; u.motion_db = 6.0; u.motion_hz = 0.7; u.vary = 1.0; u.carry = true;
            }
        };

        // A wet finger on the rim of a wine glass.
        class SingingGlass : public ExperimentalInstrument {
        public:
            SingingGlass() : ExperimentalInstrument("Singing Glass") {
                auto& s = recipe.bowed; s.kind = TimbreRecipe::Bowed::Kind::Bowed;
                s.tilt_soft = 3.1; s.tilt_loud = 2.6; s.cutoff_hz = 7000.0; s.onset_tilt = 0.4; s.scrape_db = -60.0; s.bow_noise_db = -56.0;
                s.bow_noise_center_hz = 1500.0; s.attack_ms = 380.0; s.attack_shape = 1.3; s.release_ms = 900.0;
                s.scoop_cents = 0.0; s.vib_depth_cents = 2.0; s.vib_rate_hz = 3.5; s.vib_am = 0.18;
                recipe.filter_cutoff = 16000.0; recipe.noise_mix = 0.0; recipe.stereo_width = 0.3;
                auto& u = recipe.nuance; u.motion_db = 1.4; u.motion_hz = 3.0; u.vary = 1.0; u.carry = true; u.ring_s = 0.0;
                recipe.gain *= 1.25;
            }
        };

        // A bow drawn up the edge of a cymbal: it squeals on a few of its modes, others come and go, and the plate rings on.
        class BowedCymbal : public ExperimentalInstrument {
        public:
            BowedCymbal() : ExperimentalInstrument("Bowed Cymbal") {
                auto& p = recipe.perc; p.kind = TimbreRecipe::Perc::Kind::Perc;
                p.bow_ms = 700.0; p.f_ref = 1046.0; p.mode_vel = 0.4;
                p.modes[0] = { 0.41, 0.12, 900.0 }; p.modes[1] = { 1.0, 0.8, 1100.0 }; p.modes[2] = { 1.62, 0.5, 1000.0 }; p.modes[3] = { 2.0, 0.55, 900.0 }; p.modes[4] = { 3.0, 0.4, 800.0 }; p.modes[5] = { 3.71, 0.22, 700.0 }; p.modes[6] = { 4.0, 0.25, 600.0 }; p.modes[7] = { 5.0, 0.15, 500.0 }; p.modes[8] = { 6.0, 0.1, 400.0 };
                p.dense_n = 60; p.dense_lo_hz = 500; p.dense_hi_hz = 9000; p.dense_jitter = 1.0; p.dense_seed = 41;
                p.wash_db = -8.0; p.wash_tone_db = -4.0;
                p.wash[2] = { -60.0, 20.0, -40.0, 900.0 }; p.wash[3] = { -60.0, 20.0, -30.0, 900.0 }; p.wash[4] = { -60.0, 20.0, -20.0, 900.0 }; p.wash[5] = { -60.0, 20.0, -14.0, 800.0 }; p.wash[6] = { -60.0, 20.0, -12.0, 700.0 }; p.wash[7] = { -60.0, 20.0, -18.0, 400.0 }; p.wash[8] = { -60.0, 20.0, -30.0, 200.0 };
                recipe.stereo_width = 0.4; p.level = 0.0345;
                recipe.filter_cutoff = 16000.0; recipe.noise_mix = 0.0; recipe.nuance.vary = 1.0; recipe.nuance.ring_s = 3.0;
            }
        };

        // The same bow on the rim of a gong: a low hum builds up slowly under wandering overtones.
        class BowedGong : public ExperimentalInstrument {
        public:
            BowedGong() : ExperimentalInstrument("Bowed Gong") {
                auto& p = recipe.perc; p.kind = TimbreRecipe::Perc::Kind::Perc;
                p.bow_ms = 1100.0; p.f_ref = 110.0; p.mode_vel = 0.4;
                p.modes[0] = { 1.0, 0.8, 2600.0 }; p.modes[1] = { 1.52, 0.5, 2400.0 }; p.modes[2] = { 2.24, 0.7, 2200.0 }; p.modes[3] = { 2.76, 0.6, 2000.0 }; p.modes[4] = { 3.61, 0.6, 1800.0 }; p.modes[5] = { 4.48, 0.4, 1600.0 }; p.modes[6] = { 5.52, 0.35, 1400.0 }; p.modes[7] = { 7.22, 0.25, 1200.0 }; p.modes[8] = { 9.1, 0.15, 1000.0 };
                p.dense_n = 60; p.dense_lo_hz = 300; p.dense_hi_hz = 6000; p.dense_jitter = 1.0; p.dense_seed = 43;
                p.wash_db = -8.0; p.wash_tone_db = -2.0;
                p.wash[0] = { -60.0, 20.0, -40.0, 1500.0 }; p.wash[1] = { -60.0, 20.0, -30.0, 1500.0 }; p.wash[2] = { -60.0, 20.0, -22.0, 1500.0 }; p.wash[3] = { -60.0, 20.0, -16.0, 1400.0 }; p.wash[4] = { -60.0, 20.0, -15.0, 1200.0 }; p.wash[5] = { -60.0, 20.0, -20.0, 900.0 }; p.wash[6] = { -60.0, 20.0, -28.0, 600.0 }; p.wash[7] = { -60.0, 20.0, -42.0, 300.0 }; p.wash[8] = { -60.0, 20.0, -58.0, 200.0 };
                recipe.stereo_width = 0.45; p.level = 0.0176;
                recipe.filter_cutoff = 16000.0; recipe.noise_mix = 0.0; recipe.nuance.vary = 1.0; recipe.nuance.ring_s = 4.0;
            }
        };

        class GlassInstruments : public ExperimentalInstrument {
        public:
            GlassInstruments() : ExperimentalInstrument("Glass Instruments") {
                recipe.use_fm = true; recipe.fm_ratio = 4.4; recipe.fm_index = 1.2; recipe.osc_mix = 0.6;
                recipe.filter_cutoff = 8500.0; recipe.filter_q = 2.5;
                recipe.envelope = wauvio::env::DAHDSR{0.0, 0.02, 0.0, 1.5, 0.1, 0.8};
                recipe.pitch_instability = 5.0;
            }
        };

        class ResonantMetal : public ExperimentalInstrument {
        public:
            ResonantMetal() : ExperimentalInstrument("Resonant Metal") {
                recipe.use_fm = true; recipe.fm_ratio = 3.14; recipe.fm_index = 2.6; recipe.osc_mix = 0.7;
                recipe.filter_cutoff = 5500.0; recipe.filter_q = 2.0;
                recipe.envelope = wauvio::env::DAHDSR{0.0, 0.01, 0.0, 2.0, 0.05, 1.2};
                recipe.pitch_instability = 20.0; recipe.noise_mix = 0.1;
            }
        };

        class FoundPercussion : public ExperimentalInstrument {
        public:
            FoundPercussion() : ExperimentalInstrument("Found Percussion") {
                recipe.percussive = true; recipe.noise_mix = 0.6; recipe.pink_noise = false;
                recipe.filter_cutoff = 3500.0; recipe.envelope = wauvio::env::DAHDSR{0.0, 0.001, 0.0, 0.3, 0.0, 0.1};
                recipe.pitch_instability = 30.0;
            }
        };

        class TapePiano : public ExperimentalInstrument {
        public:
            TapePiano() : ExperimentalInstrument("Tape Piano") {
                recipe.osc1_shape = wauvio::osc::WaveShape::Triangle; recipe.osc2_shape = wauvio::osc::WaveShape::Sine;
                recipe.osc_mix = 0.25; recipe.filter_cutoff = 2600.0; recipe.noise_mix = 0.04;
                recipe.envelope = wauvio::env::DAHDSR{0.0, 0.01, 0.0, 1.0, 0.0, 0.4};
                recipe.pitch_instability = 9.0; recipe.percussive = true;
            }
        };

        class TapeChoir : public ExperimentalInstrument {
        public:
            TapeChoir() : ExperimentalInstrument("Tape Choir") {
                recipe.formant1_hz = 700.0; recipe.formant1_gain_db = 5.0; recipe.detune_cents = 14.0;
                recipe.filter_cutoff = 2400.0; recipe.noise_mix = 0.05;
                recipe.envelope = wauvio::env::DAHDSR{0.0, 0.3, 0.0, 0.3, 0.8, 0.8};
                recipe.pitch_instability = 10.0; recipe.stereo_width = 0.4;
            }
        };

        class TapeStrings : public ExperimentalInstrument {
        public:
            TapeStrings() : ExperimentalInstrument("Tape Strings") {
                recipe.osc1_shape = wauvio::osc::WaveShape::BL_Sawtooth; recipe.detune_cents = 18.0;
                recipe.filter_cutoff = 2800.0; recipe.noise_mix = 0.04;
                recipe.envelope = wauvio::env::DAHDSR{0.0, 0.25, 0.0, 0.2, 0.8, 0.5};
                recipe.pitch_instability = 9.0; recipe.stereo_width = 0.4;
            }
        };

        class GranularVocal : public ExperimentalInstrument {
        public:
            GranularVocal() : ExperimentalInstrument("Granular Vocal") {
                recipe.formant1_hz = 600.0; recipe.formant1_gain_db = 5.0;
                recipe.noise_mix = 0.2; recipe.filter_cutoff = 3200.0;
                recipe.envelope = wauvio::env::DAHDSR{0.0, 0.4, 0.0, 0.4, 0.65, 1.0};
                recipe.pitch_instability = 35.0; recipe.stereo_width = 0.5; recipe.gain = 0.6;
            }
        };

    }
}