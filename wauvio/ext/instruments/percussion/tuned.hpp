#pragma once
#include "../../core/model_instruments.hpp"

namespace wauvio {
    namespace instruments {
        using namespace wauvio::music;

        // Thick bronze discs. Free-edge plate modes; the lowest one carries the pitch.
        class Crotales : public MalletInstrument {
        public:
            Crotales() : MalletInstrument("Crotales") {
                recipe.use_fm = false; recipe.percussive = false; recipe.envelope = wauvio::env::DAHDSR{0.0, 0.0008, 0.0, 0.0, 1.0, 0.06};
                recipe.modes = { {1.0, 1.0, 5.0}, {1.73, 0.12, 2.2}, {2.328, 0.3, 2.8}, {3.91, 0.22, 1.6}, {4.11, 0.18, 1.5}, {6.3, 0.1, 0.8} };
                recipe.filter_cutoff = 16000.0; recipe.nuance.split_cents = 1.5;
                recipe.gain *= 1.66;
            }
        };

        class Glockenspiel : public MalletInstrument {
        public:
            Glockenspiel() : MalletInstrument("Glockenspiel") {
                recipe.use_fm = false; recipe.percussive = false;
                recipe.envelope = wauvio::env::DAHDSR{0.0, 0.0008, 0.0, 0.0, 1.0, 0.06};
                // uniform steel bars: 1 : 2.756 : 5.404 : 8.933
                recipe.modes = { {1.0, 1.0, 2.4}, {2.756, 0.55, 1.4}, {5.404, 0.30, 0.7}, {8.933, 0.15, 0.35} };
                recipe.filter_cutoff = 14000.0;
                recipe.gain = 1.0;
                recipe.nuance.split_cents = 1.0;
            }
        };

        class SoftGlockenspiel : public MalletInstrument {
        public:
            SoftGlockenspiel() : MalletInstrument("Soft Glockenspiel") {
                recipe.use_fm = false; recipe.percussive = false;
                recipe.envelope = wauvio::env::DAHDSR{0.0, 0.0008, 0.0, 0.0, 1.0, 0.06};
                recipe.modes = { {1.0, 1.0, 2.6}, {2.756, 0.28, 1.3}, {5.404, 0.12, 0.6}, {8.933, 0.05, 0.3} };
                recipe.filter_cutoff = 9000.0; recipe.gain = 0.8;
            }
        };

        class HardGlockenspiel : public MalletInstrument {
        public:
            HardGlockenspiel() : MalletInstrument("Hard Glockenspiel") {
                recipe.use_fm = false; recipe.percussive = false;
                recipe.envelope = wauvio::env::DAHDSR{0.0, 0.0008, 0.0, 0.0, 1.0, 0.06};
                recipe.modes = { {1.0, 1.0, 2.0}, {2.756, 0.75, 1.2}, {5.404, 0.45, 0.6}, {8.933, 0.25, 0.3} };
                recipe.filter_cutoff = 15000.0; recipe.noise_attack_burst = 0.1;
                recipe.gain = 1.0;
            }
        };

        class Vibraphone : public MalletInstrument {
        public:
            Vibraphone() : MalletInstrument("Vibraphone") {
                recipe.use_fm = false; recipe.percussive = false;
                recipe.envelope = wauvio::env::DAHDSR{0.0, 0.0008, 0.0, 0.0, 1.0, 0.06};
                // aluminium bars tuned 1 : 4 : 10; the motor turns discs in the resonators, which opens and closes them: a pulse in loudness, not in pitch
                recipe.modes = { {1.0, 1.0, 4.5}, {4.0, 0.28, 2.2}, {10.0, 0.07, 0.8} };
                recipe.filter_cutoff = 8000.0;
                recipe.nuance.trem_hz = 5.0; recipe.nuance.trem_depth = 0.4; recipe.nuance.damp_s = 0.35;

                recipe.gain = 1.0;
                recipe.gain *= 1.28;
            }
        };

        using VibraphoneWithMotor = Vibraphone;

        class VibraphoneWithoutMotor : public MalletInstrument {
        public:
            VibraphoneWithoutMotor() : MalletInstrument("Vibraphone without Motor") {
                recipe.use_fm = false; recipe.percussive = false;
                recipe.envelope = wauvio::env::DAHDSR{0.0, 0.0008, 0.0, 0.0, 1.0, 0.06};
                recipe.modes = { {1.0, 1.0, 5.0}, {4.0, 0.28, 2.4}, {10.0, 0.07, 0.9} };
                recipe.filter_cutoff = 8000.0;
                recipe.gain = 1.0;
                recipe.nuance.damp_s = 0.35;
            }
        };

        class Marimba : public MalletInstrument {
        public:
            Marimba() : MalletInstrument("Marimba") {
                recipe.use_fm = false; recipe.percussive = false;
                recipe.envelope = wauvio::env::DAHDSR{0.0, 0.0008, 0.0, 0.0, 1.0, 0.06};
                // rosewood bars tuned 1 : 4 : 10
                recipe.modes = { {1.0, 1.0, 1.8}, {4.0, 0.45, 0.6}, {10.0, 0.15, 0.2} };
                recipe.filter_cutoff = 6000.0; recipe.noise_attack_burst = 0.1;
                recipe.gain = 1.0;
            }
        };

        class BassMarimba : public MalletInstrument {
        public:
            BassMarimba() : MalletInstrument("Bass Marimba") {
                recipe.use_fm = false; recipe.percussive = false;
                recipe.envelope = wauvio::env::DAHDSR{0.0, 0.0008, 0.0, 0.0, 1.0, 0.06};
                recipe.modes = { {1.0, 1.0, 2.4}, {4.0, 0.4, 0.7}, {10.0, 0.12, 0.2} };
                recipe.filter_cutoff = 3500.0; recipe.noise_attack_burst = 0.12;
                recipe.gain = 1.03;
            }
        };

        class Xylophone : public MalletInstrument {
        public:
            Xylophone() : MalletInstrument("Xylophone") {
                recipe.use_fm = false; recipe.percussive = false;
                recipe.envelope = wauvio::env::DAHDSR{0.0, 0.0008, 0.0, 0.0, 1.0, 0.06};
                // rosewood bars tuned 1 : 3 : 6
                recipe.modes = { {1.0, 1.0, 0.9}, {3.0, 0.7, 0.3}, {6.0, 0.4, 0.12} };
                recipe.filter_cutoff = 11000.0; recipe.noise_attack_burst = 0.2;
                recipe.gain = 1.4;
            }
        };

        // Free tube: modes 4, 5 and 6 (2 : 3 : 4.2) make the ear supply the strike note an octave below mode 4.
        class TubularBells : public MalletInstrument {
        public:
            TubularBells() : MalletInstrument("Tubular Bells") {
                recipe.use_fm = false; recipe.percussive = false; recipe.envelope = wauvio::env::DAHDSR{0.0, 0.0008, 0.0, 0.0, 1.0, 0.06};
                recipe.modes = { {0.224, 0.1, 5.0}, {0.617, 0.25, 5.0}, {1.21, 0.4, 4.5}, {2.0, 1.0, 4.0}, {2.99, 0.8, 3.0}, {4.17, 0.6, 2.2}, {5.56, 0.35, 1.5}, {7.1, 0.18, 1.0} };
                recipe.filter_cutoff = 9000.0; recipe.stereo_width = 0.35; recipe.mode_decay_pitch_exp = 0.4; recipe.noise_attack_burst = 0.03;
                recipe.nuance.split_cents = 1.5; recipe.nuance.damp_s = 0.9;
                recipe.gain *= 2.56;
            }
        };
        using OrchestralBells = TubularBells;

        // Kettle-loaded membrane: the ring modes line up near 1 : 1.5 : 2 : 2.44 : 2.9 and give the pitch; the centre mode only thumps.
        class Timpani : public MalletInstrument {
        public:
            Timpani() : MalletInstrument("Timpani") {
                recipe.use_fm = false; recipe.percussive = false; recipe.envelope = wauvio::env::DAHDSR{0.0, 0.0008, 0.0, 0.0, 1.0, 0.06};
                recipe.modes = { {0.85, 0.55, 0.35}, {1.0, 1.0, 2.6}, {1.504, 0.8, 2.2}, {1.98, 0.45, 1.6}, {2.44, 0.28, 1.1}, {2.9, 0.16, 0.8} };
                recipe.filter_cutoff = 1800.0; recipe.noise_attack_burst = 0.12; recipe.mode_decay_pitch_exp = 0.3; recipe.mode_vel_brightness = 0.35;
                recipe.stereo_width = 0.2; recipe.nuance.split_cents = 3.0;
                recipe.gain *= 2.05;
            }
        };

        // Tuned to the fundamental and its twelfth.
        class Handbells : public MalletInstrument {
        public:
            Handbells() : MalletInstrument("Handbells") {
                recipe.use_fm = false; recipe.percussive = false; recipe.envelope = wauvio::env::DAHDSR{0.0, 0.0008, 0.0, 0.0, 1.0, 0.06};
                recipe.modes = { {1.0, 1.0, 4.5}, {3.0, 0.38, 2.0}, {6.1, 0.1, 0.7}, {8.6, 0.05, 0.4} };
                recipe.filter_cutoff = 9000.0; recipe.stereo_width = 0.25; recipe.nuance.split_cents = 1.5; recipe.nuance.damp_s = 0.3;
                recipe.gain *= 1.31;
            }
        };

        // Rubbed glass is a bowed vibration: nearly pure, slow to speak and slow to stop.
        class GlassHarmonica : public MalletInstrument {
        public:
            GlassHarmonica() : MalletInstrument("Glass Harmonica") {
                auto& s = recipe.bowed; s.kind = TimbreRecipe::Bowed::Kind::Bowed;
                s.tilt_soft = 3.1; s.tilt_loud = 2.6; s.cutoff_hz = 7000.0; s.onset_tilt = 0.4; s.scrape_db = -60.0; s.bow_noise_db = -56.0;
                s.bow_noise_center_hz = 1500.0; s.attack_ms = 180.0; s.attack_shape = 1.3; s.release_ms = 500.0;
                s.scoop_cents = 0.0; s.vib_depth_cents = 3.0; s.vib_rate_hz = 4.5; s.vib_am = 0.12;
                recipe.filter_cutoff = 16000.0; recipe.noise_mix = 0.0; recipe.stereo_width = 0.3;
                auto& u = recipe.nuance; u.motion_db = 1.4; u.motion_hz = 3.0; u.vary = 1.0; u.carry = true; u.ring_s = 0.0;
                recipe.gain *= 1.80;
            }
        };

        // Plain glass bars.
        class GlassMarimba : public MalletInstrument {
        public:
            GlassMarimba() : MalletInstrument("Glass Marimba") {
                recipe.use_fm = false; recipe.percussive = false; recipe.envelope = wauvio::env::DAHDSR{0.0, 0.0008, 0.0, 0.0, 1.0, 0.06};
                recipe.modes = { {1.0, 1.0, 0.9}, {2.756, 0.35, 0.4}, {5.404, 0.12, 0.15} };
                recipe.filter_cutoff = 10000.0; recipe.noise_attack_burst = 0.04;
                recipe.gain *= 1.93;
            }
        };

        class MusicBox : public MalletInstrument {
        public:
            MusicBox() : MalletInstrument("Music Box") {
                recipe.use_fm = false; recipe.percussive = false;
                recipe.envelope = wauvio::env::DAHDSR{0.0, 0.0008, 0.0, 0.0, 1.0, 0.06};
                // clamped-free tines (1 : 6.267 : 17.55), with the octave tines sounding along
                recipe.modes = { {1.0, 1.0, 1.8}, {2.0, 0.3, 1.4}, {4.0, 0.15, 1.1}, {6.267, 0.12, 0.35}, {17.55, 0.04, 0.1} };
                recipe.filter_cutoff = 12000.0; recipe.noise_attack_burst = 0.18;
                recipe.gain = 1.0597;
            }
        };

        // Bronze rods of unrelated lengths over moving water: a cluster that bends.
        class Waterphone : public MalletInstrument {
        public:
            Waterphone() : MalletInstrument("Waterphone") {
                recipe.use_fm = false; recipe.percussive = false; recipe.envelope = wauvio::env::DAHDSR{0.0, 0.0008, 0.0, 0.0, 1.0, 0.06};
                recipe.modes = { {1.0, 1.0, 4.0}, {1.83, 0.7, 3.5}, {2.61, 0.6, 3.0}, {3.42, 0.5, 2.6}, {4.7, 0.35, 2.0}, {6.1, 0.2, 1.2} };
                recipe.pitch_instability = 65.0; recipe.filter_cutoff = 6500.0; recipe.stereo_width = 0.4; recipe.nuance.split_cents = 9.0;
                recipe.gain *= 2.41;
            }
        };

    }
}