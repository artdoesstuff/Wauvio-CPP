#pragma once
#include "../../core/model_instruments.hpp"

namespace wauvio {
    namespace instruments {
        using namespace wauvio::music;

        class Kick : public PercussionModelInstrument {
        public:
            Kick() : PercussionModelInstrument("Kick") {
                auto& p = recipe.perc;
                p.click_db = -14.0; p.click_hz = 2500.0; p.click_ms = 3.0; p.mode_vel = 0.4; p.cutoff_vel_gain = 0.5; p.f_ref = 92.0; p.modes[0] = { 0.628, 1.0, 286.0 }; p.modes[1] = { 1.0, 0.5, 260.0 }; p.modes[2] = { 1.34, 0.2, 204.4 }; p.modes[3] = { 1.441, 0.2, 192.2 }; p.modes[4] = { 1.665, 0.12, 169.7 }; p.modes[5] = { 1.831, 0.08, 156.2 }; p.modes[6] = { 1.98, 0.05, 145.7 }; p.modes[7] = { 2.197, 0.03, 132.8 };
                p.pitch_drop = 0.35; p.drop_ms = 35.0; p.cutoff_hz = 2500.0; recipe.stereo_width = 0.05; p.level = 0.09;
            }
        };

        using KickDrum = Kick;
        class ConcertBassDrum : public PercussionModelInstrument {
        public:
            ConcertBassDrum() : PercussionModelInstrument("Concert Bass Drum") {
                auto& p = recipe.perc;
                p.click_db = -24.0; p.click_hz = 1200.0; p.click_ms = 4.0; p.mode_vel = 0.4; p.cutoff_vel_gain = 0.5; p.f_ref = 66.0; p.modes[0] = { 0.628, 1.0, 990.0 }; p.modes[1] = { 1.0, 0.6, 900.0 }; p.modes[2] = { 1.34, 0.3, 707.5 }; p.modes[3] = { 1.441, 0.25, 665.3 }; p.modes[4] = { 1.665, 0.15, 587.5 }; p.modes[5] = { 1.831, 0.1, 540.6 }; p.modes[6] = { 1.98, 0.06, 504.5 }; p.modes[7] = { 2.197, 0.04, 459.7 };
                p.pitch_drop = 0.04; p.drop_ms = 80.0; p.cutoff_hz = 1500.0; recipe.stereo_width = 0.2; p.level = 0.09;
            }
        };

        class Snare : public PercussionModelInstrument {
        public:
            Snare() : PercussionModelInstrument("Snare") {
                auto& p = recipe.perc;
                p.click_db = -16.0; p.click_hz = 4000.0; p.click_ms = 1.5; p.mode_vel = 0.4; p.cutoff_vel_gain = 0.5; p.f_ref = 190.0; p.modes[0] = { 0.628, 0.2, 176.0 }; p.modes[1] = { 1.0, 1.0, 160.0 }; p.modes[2] = { 1.34, 0.6, 122.5 }; p.modes[3] = { 1.441, 0.45, 114.5 }; p.modes[4] = { 1.665, 0.35, 100.1 }; p.modes[5] = { 1.831, 0.3, 91.5 }; p.modes[6] = { 1.98, 0.2, 85.0 }; p.modes[7] = { 2.197, 0.15, 77.0 };
                p.cutoff_hz = 9000.0; p.rim_noise_gain = 1.4; p.noise[0] = { 5500.0, 0.5, -4.0, 140, 0.5, 0.0 };
                p.noise[1] = { 2200.0, 0.8, -12.0, 112.0, 0.5, 0.0 };
                p.level = 0.0793;
            }
        };

        class ConcertSnare : public PercussionModelInstrument {
        public:
            ConcertSnare() : PercussionModelInstrument("Concert Snare") {
                auto& p = recipe.perc;
                p.click_db = -20.0; p.click_hz = 4000.0; p.click_ms = 1.5; p.mode_vel = 0.4; p.cutoff_vel_gain = 0.5; p.f_ref = 220.0; p.modes[0] = { 0.628, 0.2, 330.0 }; p.modes[1] = { 1.0, 1.0, 300.0 }; p.modes[2] = { 1.34, 0.6, 229.7 }; p.modes[3] = { 1.441, 0.45, 214.8 }; p.modes[4] = { 1.665, 0.35, 187.7 }; p.modes[5] = { 1.831, 0.3, 171.6 }; p.modes[6] = { 1.98, 0.2, 159.4 }; p.modes[7] = { 2.197, 0.15, 144.4 };
                p.cutoff_hz = 10000.0; p.rim_noise_gain = 1.4; p.noise[0] = { 6000.0, 0.5, -6.0, 220, 0.5, 0.0 };
                p.noise[1] = { 2200.0, 0.8, -14.0, 176.0, 0.5, 0.0 };
                recipe.stereo_width = 0.2; p.level = 0.09;
            }
        };

        class MarchingSnare : public PercussionModelInstrument {
        public:
            MarchingSnare() : PercussionModelInstrument("Marching Snare") {
                auto& p = recipe.perc;
                p.click_db = -14.0; p.click_hz = 4000.0; p.click_ms = 1.5; p.mode_vel = 0.4; p.cutoff_vel_gain = 0.5; p.f_ref = 320.0; p.modes[0] = { 0.628, 0.2, 110.0 }; p.modes[1] = { 1.0, 1.0, 100.0 }; p.modes[2] = { 1.34, 0.6, 76.6 }; p.modes[3] = { 1.441, 0.45, 71.6 }; p.modes[4] = { 1.665, 0.35, 62.6 }; p.modes[5] = { 1.831, 0.3, 57.2 }; p.modes[6] = { 1.98, 0.2, 53.1 }; p.modes[7] = { 2.197, 0.15, 48.1 };
                p.cutoff_hz = 9000.0; p.rim_noise_gain = 1.4; p.noise[0] = { 6500.0, 0.5, -3.0, 90, 0.5, 0.0 };
                p.noise[1] = { 2200.0, 0.8, -11.0, 72.0, 0.5, 0.0 };
                p.level = 0.0775;
            }
        };

        class FieldDrum : public PercussionModelInstrument {
        public:
            FieldDrum() : PercussionModelInstrument("Field Drum") {
                auto& p = recipe.perc;
                p.click_db = -16.0; p.click_hz = 4000.0; p.click_ms = 1.5; p.mode_vel = 0.4; p.cutoff_vel_gain = 0.5; p.f_ref = 200.0; p.modes[0] = { 0.628, 0.2, 440.0 }; p.modes[1] = { 1.0, 1.0, 400.0 }; p.modes[2] = { 1.34, 0.6, 306.3 }; p.modes[3] = { 1.441, 0.45, 286.3 }; p.modes[4] = { 1.665, 0.35, 250.2 }; p.modes[5] = { 1.831, 0.3, 228.8 }; p.modes[6] = { 1.98, 0.2, 212.5 }; p.modes[7] = { 2.197, 0.15, 192.6 };
                p.cutoff_hz = 6000.0; p.rim_noise_gain = 1.4; p.noise[0] = { 4500.0, 0.5, -12.0, 300, 0.5, 0.0 };
                p.noise[1] = { 2200.0, 0.8, -20.0, 240.0, 0.5, 0.0 };
                p.level = 0.09;
            }
        };

        class TenorDrum : public PercussionModelInstrument {
        public:
            TenorDrum() : PercussionModelInstrument("Tenor Drum") {
                auto& p = recipe.perc;
                p.click_db = -18.0; p.click_hz = 3000.0; p.click_ms = 2.0; p.mode_vel = 0.4; p.cutoff_vel_gain = 0.5; p.f_ref = 260.0; p.modes[0] = { 0.628, 0.45, 330.0 }; p.modes[1] = { 1.0, 1.0, 300.0 }; p.modes[2] = { 1.34, 0.6, 229.7 }; p.modes[3] = { 1.441, 0.45, 214.8 }; p.modes[4] = { 1.665, 0.35, 187.7 }; p.modes[5] = { 1.831, 0.3, 171.6 }; p.modes[6] = { 1.98, 0.2, 159.4 }; p.modes[7] = { 2.197, 0.15, 144.4 };
                p.cutoff_hz = 5000.0; p.level = 0.09;
            }
        };

        class Rimshot : public PercussionModelInstrument {
        public:
            Rimshot() : PercussionModelInstrument("Rimshot") {
                auto& p = recipe.perc;
                p.click_db = -4.0; p.click_hz = 4500.0; p.click_ms = 3.0; p.mode_vel = 0.4; p.cutoff_vel_gain = 0.5; p.f_ref = 900.0; p.modes[0] = { 1.0, 1.0, 18.0 }; p.modes[1] = { 1.8, 0.7, 12.0 }; p.modes[2] = { 2.9, 0.5, 9.0 }; p.modes[3] = { 0.21, 0.5, 70.0 }; p.modes[4] = { 0.33, 0.35, 55.0 };
                p.cutoff_hz = 9000.0; p.level = 0.0715;
            }
        };

        class Tom : public PercussionModelInstrument {
        public:
            Tom() : PercussionModelInstrument("Tom") {
                auto& p = recipe.perc;
                p.click_db = -20.0; p.click_hz = 3000.0; p.click_ms = 2.0; p.mode_vel = 0.4; p.cutoff_vel_gain = 0.5; p.f_ref = 150.0; p.modes[0] = { 0.628, 0.45, 385.0 }; p.modes[1] = { 1.0, 1.0, 350.0 }; p.modes[2] = { 1.34, 0.6, 282.7 }; p.modes[3] = { 1.441, 0.45, 267.4 }; p.modes[4] = { 1.665, 0.35, 238.8 }; p.modes[5] = { 1.831, 0.3, 221.3 }; p.modes[6] = { 1.98, 0.2, 207.6 }; p.modes[7] = { 2.197, 0.15, 190.4 };
                p.pitch_drop = 0.06; p.drop_ms = 45.0; p.cutoff_hz = 4500.0; p.level = 0.09;
            }
        };

        using RackTom = Tom;
        class FloorTom : public PercussionModelInstrument {
        public:
            FloorTom() : PercussionModelInstrument("Floor Tom") {
                auto& p = recipe.perc;
                p.click_db = -20.0; p.click_hz = 3000.0; p.click_ms = 2.0; p.mode_vel = 0.4; p.cutoff_vel_gain = 0.5; p.f_ref = 90.0; p.modes[0] = { 0.628, 0.45, 495.0 }; p.modes[1] = { 1.0, 1.0, 450.0 }; p.modes[2] = { 1.34, 0.6, 363.5 }; p.modes[3] = { 1.441, 0.45, 343.9 }; p.modes[4] = { 1.665, 0.35, 307.1 }; p.modes[5] = { 1.831, 0.3, 284.5 }; p.modes[6] = { 1.98, 0.2, 266.9 }; p.modes[7] = { 2.197, 0.15, 244.8 };
                p.pitch_drop = 0.08; p.drop_ms = 55.0; p.cutoff_hz = 3000.0; p.level = 0.09;
            }
        };

        class ClosedHiHat : public PercussionModelInstrument {
        public:
            ClosedHiHat() : PercussionModelInstrument("Closed Hi-Hat") {
                auto& p = recipe.perc;
                p.dense_n = 40; p.dense_lo_hz = 3000; p.dense_hi_hz = 14000; p.dense_tilt = 0.0; p.dense_tau_ms = 55; p.dense_tau_hf = 0.2;
                p.dense_seed = 3; p.bloom_ms = 0.0; p.dense_jitter = 0.9; p.dense_level = 1.0; p.f_ref = 3000.0; p.click_db = -10.0; p.click_hz = 8000.0;
                p.click_ms = 1.0; recipe.stereo_width = 0.15; p.mode_vel = 0.6; p.level = 0.0715;
            }
        };

        using HiHat = ClosedHiHat;
        class OpenHiHat : public PercussionModelInstrument {
        public:
            OpenHiHat() : PercussionModelInstrument("Open Hi-Hat") {
                auto& p = recipe.perc;
                p.dense_n = 40; p.dense_lo_hz = 3000; p.dense_hi_hz = 14000; p.dense_tilt = 0.0; p.dense_tau_ms = 450; p.dense_tau_hf = 0.3;
                p.dense_seed = 3; p.bloom_ms = 20.0; p.dense_jitter = 0.9; p.dense_level = 1.0; p.f_ref = 3000.0; p.click_db = -12.0; p.click_hz = 8000.0;
                p.click_ms = 1.0; recipe.stereo_width = 0.3; p.mode_vel = 0.6; p.level = 0.09;
            }
        };

        class SuspendedCymbal : public PercussionModelInstrument {
        public:
            SuspendedCymbal() : PercussionModelInstrument("Suspended Cymbal") {
                auto& p = recipe.perc;
                p.dense_n = 64; p.dense_lo_hz = 600; p.dense_hi_hz = 14000; p.dense_tilt = 0.4; p.dense_tau_ms = 2200; p.dense_tau_hf = 0.55;
                p.dense_seed = 5; p.bloom_ms = 250.0; p.dense_jitter = 0.7; p.dense_level = 1.0; p.f_ref = 1000.0; p.click_db = -16.0; p.click_hz = 6000.0;
                p.click_ms = 2.0; recipe.stereo_width = 0.45; p.mode_vel = 0.6; p.level = 0.09;
            }
        };

        class CymbalRoll : public PercussionModelInstrument {
        public:
            CymbalRoll() : PercussionModelInstrument("Cymbal Roll") {
                auto& p = recipe.perc;
                p.dense_n = 64; p.dense_lo_hz = 600; p.dense_hi_hz = 14000; p.dense_tilt = 0.4; p.dense_tau_ms = 1800; p.dense_tau_hf = 0.5;
                p.dense_seed = 5; p.bloom_ms = 250.0; p.dense_jitter = 0.7; p.dense_level = 1.0; p.f_ref = 1000.0; p.roll = true; recipe.stereo_width = 0.45;
                p.mode_vel = 0.6; p.level = 0.09;
            }
        };

        class CrashCymbal : public PercussionModelInstrument {
        public:
            CrashCymbal() : PercussionModelInstrument("Crash Cymbal") {
                auto& p = recipe.perc;
                p.dense_n = 56; p.dense_lo_hz = 500; p.dense_hi_hz = 14000; p.dense_tilt = 0.4; p.dense_tau_ms = 1600; p.dense_tau_hf = 0.6;
                p.dense_seed = 7; p.bloom_ms = 120.0; p.dense_jitter = 0.7; p.dense_level = 1.0; p.f_ref = 1000.0; p.click_db = -10.0; p.click_hz = 7000.0;
                p.click_ms = 2.0; recipe.stereo_width = 0.4; p.mode_vel = 0.6; p.level = 0.09;
            }
        };

        class RideCymbal : public PercussionModelInstrument {
        public:
            RideCymbal() : PercussionModelInstrument("Ride Cymbal") {
                auto& p = recipe.perc;
                p.dense_n = 40; p.dense_lo_hz = 900; p.dense_hi_hz = 12000; p.dense_tilt = 0.4; p.dense_tau_ms = 1100; p.dense_tau_hf = 0.6;
                p.dense_seed = 11; p.bloom_ms = 60.0; p.dense_jitter = 0.7; p.dense_level = 0.6; p.f_ref = 2000.0; p.modes[0] = { 1.0, 1.0, 300.0 }; p.modes[1] = { 1.9, 0.6, 250.0 }; p.modes[2] = { 3.1, 0.4, 200.0 };
                p.click_db = -8.0; p.click_hz = 5500.0; p.click_ms = 2.0; recipe.stereo_width = 0.35; p.mode_vel = 0.5; p.level = 0.09;
            }
        };

        class RideBell : public PercussionModelInstrument {
        public:
            RideBell() : PercussionModelInstrument("Ride Bell") {
                auto& p = recipe.perc;
                p.dense_n = 20; p.dense_lo_hz = 1500; p.dense_hi_hz = 9000; p.dense_tilt = 0.5; p.dense_tau_ms = 500; p.dense_tau_hf = 0.5;
                p.dense_seed = 13; p.bloom_ms = 0.0; p.dense_jitter = 0.7; p.dense_level = 0.15; p.f_ref = 2600.0; p.modes[0] = { 1.0, 1.0, 700.0 }; p.modes[1] = { 1.5, 0.8, 600.0 }; p.modes[2] = { 2.2, 0.5, 450.0 }; p.modes[3] = { 3.4, 0.3, 300.0 };
                p.click_db = -10.0; p.click_hz = 5000.0; p.click_ms = 2.0; recipe.stereo_width = 0.3; p.level = 0.09;
            }
        };

        class ChinaCymbal : public PercussionModelInstrument {
        public:
            ChinaCymbal() : PercussionModelInstrument("China Cymbal") {
                auto& p = recipe.perc;
                p.dense_n = 48; p.dense_lo_hz = 700; p.dense_hi_hz = 13000; p.dense_tilt = 0.1; p.dense_tau_ms = 1000; p.dense_tau_hf = 0.4;
                p.dense_seed = 17; p.bloom_ms = 0.0; p.dense_jitter = 1.0; p.dense_level = 1.0; p.f_ref = 1000.0; p.click_db = -10.0; p.click_hz = 6500.0;
                recipe.stereo_width = 0.35; p.mode_vel = 0.6; p.noise[0] = { 7000.0, 0.5, -14.0, 400.0, 0.5, 0.0 };
                p.level = 0.09;
            }
        };

        class SplashCymbal : public PercussionModelInstrument {
        public:
            SplashCymbal() : PercussionModelInstrument("Splash Cymbal") {
                auto& p = recipe.perc;
                p.dense_n = 40; p.dense_lo_hz = 1200; p.dense_hi_hz = 14000; p.dense_tilt = 0.3; p.dense_tau_ms = 500; p.dense_tau_hf = 0.5;
                p.dense_seed = 19; p.bloom_ms = 30.0; p.dense_jitter = 0.8; p.dense_level = 1.0; p.f_ref = 1500.0; p.click_db = -10.0; p.click_hz = 8000.0;
                recipe.stereo_width = 0.3; p.mode_vel = 0.6; p.level = 0.09;
            }
        };

        class Gong : public PercussionModelInstrument {
        public:
            Gong() : PercussionModelInstrument("Gong") {
                auto& p = recipe.perc;
                p.dense_n = 48; p.dense_lo_hz = 150; p.dense_hi_hz = 7000; p.dense_tilt = 0.6; p.dense_tau_ms = 3500; p.dense_tau_hf = 0.6;
                p.dense_seed = 23; p.bloom_ms = 350.0; p.dense_jitter = 0.7; p.dense_level = 0.8; p.f_ref = 110.0; p.modes[0] = { 1.0, 1.0, 3500.0 }; p.modes[1] = { 1.52, 0.7, 3000.0 }; p.modes[2] = { 2.24, 0.55, 2500.0 }; p.modes[3] = { 2.76, 0.5, 2200.0 }; p.modes[4] = { 3.61, 0.35, 1800.0 };
                p.pitch_wobble_cents = 6.0; p.click_db = -22.0; p.click_hz = 700.0; p.click_ms = 8.0; recipe.stereo_width = 0.4; p.level = 0.09;
            }
        };

        using TamTam = Gong;
        class BrakeDrum : public PercussionModelInstrument {
        public:
            BrakeDrum() : PercussionModelInstrument("Brake Drum") {
                auto& p = recipe.perc;
                p.click_db = -12.0; p.click_hz = 5000.0; p.click_ms = 2.0; p.mode_vel = 0.4; p.cutoff_vel_gain = 0.5; p.f_ref = 1200.0; p.modes[0] = { 1.0, 1.0, 900.0 }; p.modes[1] = { 2.32, 0.7, 600.0 }; p.modes[2] = { 4.15, 0.5, 400.0 }; p.modes[3] = { 6.2, 0.3, 250.0 };
                p.cutoff_hz = 9000.0; p.level = 0.09;
            }
        };

        class Anvil : public PercussionModelInstrument {
        public:
            Anvil() : PercussionModelInstrument("Anvil") {
                auto& p = recipe.perc;
                p.click_db = -6.0; p.click_hz = 6000.0; p.click_ms = 2.0; p.mode_vel = 0.4; p.cutoff_vel_gain = 0.5; p.f_ref = 1800.0; p.modes[0] = { 1.0, 1.0, 550.0 }; p.modes[1] = { 2.4, 0.8, 380.0 }; p.modes[2] = { 4.1, 0.5, 260.0 }; p.modes[3] = { 6.4, 0.3, 160.0 }; p.modes[4] = { 8.9, 0.2, 100.0 };
                p.cutoff_hz = 10000.0; p.level = 0.09;
            }
        };

        class Ratchet : public PercussionModelInstrument {
        public:
            Ratchet() : PercussionModelInstrument("Ratchet") {
                auto& p = recipe.perc;
                p.grain_n = 22; p.grain_span_ms = 450; p.grain_shape = 3; p.grain_ms = 3.0; p.grain_hz = 3500.0; p.grain_q = 1.2; p.grain_db = -3.0;
                p.f_ref = 200.0; p.cutoff_hz = 12000.0; recipe.stereo_width = 0.15; p.level = 0.0715;
            }
        };

        class Whip : public PercussionModelInstrument {
        public:
            Whip() : PercussionModelInstrument("Whip") {
                auto& p = recipe.perc;
                p.f_ref = 400.0; p.modes[0] = { 1.0, 0.3, 25.0 };
                p.click_db = -2.0; p.click_hz = 6000.0; p.click_ms = 5.0; p.cutoff_hz = 14000.0; p.noise[0] = { 9000.0, 0.4, -6.0, 25.0, 0.2, 0.0 };
                p.level = 0.0715;
            }
        };

        class TempleBlocks : public PercussionModelInstrument {
        public:
            TempleBlocks() : PercussionModelInstrument("Temple Blocks") {
                auto& p = recipe.perc;
                p.click_db = -18.0; p.click_hz = 3500.0; p.click_ms = 1.5; p.mode_vel = 0.4; p.cutoff_vel_gain = 0.5; p.f_ref = 1100.0; p.modes[0] = { 1.0, 1.0, 110.0 }; p.modes[1] = { 2.2, 0.45, 70.0 }; p.modes[2] = { 3.8, 0.2, 45.0 };
                p.cutoff_hz = 6000.0; p.level = 0.09;
            }
        };

        class Woodblock : public PercussionModelInstrument {
        public:
            Woodblock() : PercussionModelInstrument("Woodblock") {
                auto& p = recipe.perc;
                p.click_db = -16.0; p.click_hz = 4000.0; p.click_ms = 1.5; p.mode_vel = 0.4; p.cutoff_vel_gain = 0.5; p.f_ref = 1400.0; p.modes[0] = { 1.0, 1.0, 60.0 }; p.modes[1] = { 2.3, 0.4, 40.0 }; p.modes[2] = { 3.9, 0.2, 25.0 };
                p.cutoff_hz = 6500.0; p.level = 0.0775;
            }
        };

        class Castanets : public PercussionModelInstrument {
        public:
            Castanets() : PercussionModelInstrument("Castanets") {
                auto& p = recipe.perc;
                p.click_db = -6.0; p.click_hz = 4500.0; p.click_ms = 2.0; p.mode_vel = 0.4; p.cutoff_vel_gain = 0.5; p.f_ref = 2200.0; p.modes[0] = { 1.0, 1.0, 30.0 }; p.modes[1] = { 2.1, 0.5, 20.0 }; p.modes[2] = { 3.4, 0.3, 12.0 };
                p.click_double_ms = 9.0; p.cutoff_hz = 8000.0; p.level = 0.0715;
            }
        };

        class FingerCymbals : public PercussionModelInstrument {
        public:
            FingerCymbals() : PercussionModelInstrument("Finger Cymbals") {
                auto& p = recipe.perc;
                p.dense_n = 10; p.dense_lo_hz = 4000; p.dense_hi_hz = 14000; p.dense_tilt = 0.3; p.dense_tau_ms = 1100; p.dense_tau_hf = 0.3;
                p.dense_seed = 29; p.bloom_ms = 0.0; p.dense_jitter = 0.8; p.dense_level = 0.12; p.f_ref = 6500.0; p.modes[0] = { 1.0, 1.0, 1500.0 }; p.modes[1] = { 1.012, 0.9, 1400.0 }; p.modes[2] = { 2.76, 0.4, 900.0 }; p.modes[3] = { 5.4, 0.2, 500.0 };
                p.click_db = -14.0; p.click_hz = 9000.0; recipe.stereo_width = 0.3; p.level = 0.09;
            }
        };

        class BellTree : public PercussionModelInstrument {
        public:
            BellTree() : PercussionModelInstrument("Bell Tree") {
                auto& p = recipe.perc;
                p.grain_n = 14; p.grain_span_ms = 450; p.grain_shape = 0; p.grain_ms = 6.0; p.grain_hz = 5000.0; p.grain_q = 0.8; p.grain_db = -18.0;
                p.grain_ring_hz = 1800.0; p.grain_ring_hz2 = 5200.0; p.grain_ring_rand = 0.0; p.grain_ring_db = -2.0; p.grain_ring_tau_ms = 1200.0;
                p.f_ref = 200.0; recipe.stereo_width = 0.4; p.level = 0.09;
            }
        };

        class WindChimes : public PercussionModelInstrument {
        public:
            WindChimes() : PercussionModelInstrument("Wind Chimes") {
                auto& p = recipe.perc;
                p.grain_n = 10; p.grain_span_ms = 1400; p.grain_shape = 0; p.grain_ms = 6.0; p.grain_hz = 5000.0; p.grain_q = 0.8; p.grain_db = -22.0;
                p.grain_ring_hz = 1500.0; p.grain_ring_hz2 = 4200.0; p.grain_ring_rand = 1.0; p.grain_ring_db = -2.0; p.grain_ring_tau_ms = 1800.0;
                p.grain_seed = 3; p.f_ref = 200.0; recipe.stereo_width = 0.5; p.level = 0.09;
            }
        };

        using MarkTree = WindChimes;
        class RainStick : public PercussionModelInstrument {
        public:
            RainStick() : PercussionModelInstrument("Rain Stick") {
                auto& p = recipe.perc;
                p.grain_n = 260; p.grain_span_ms = 1800; p.grain_shape = 2; p.grain_ms = 6.0; p.grain_hz = 4500.0; p.grain_q = 0.5; p.grain_db = -3.0;
                p.f_ref = 200.0; p.cutoff_hz = 7000.0; recipe.stereo_width = 0.4; p.level = 0.075;
            }
        };

        class ThunderSheet : public PercussionModelInstrument {
        public:
            ThunderSheet() : PercussionModelInstrument("Thunder Sheet") {
                auto& p = recipe.perc;
                p.dense_n = 30; p.dense_lo_hz = 60; p.dense_hi_hz = 1500; p.dense_tilt = 0.5; p.dense_tau_ms = 2500; p.dense_tau_hf = 0.4;
                p.dense_seed = 31; p.bloom_ms = 200.0; p.dense_jitter = 0.8; p.dense_level = 1.0; p.f_ref = 100.0; recipe.stereo_width = 0.5;
                p.level = 0.075; p.noise[0] = { 300.0, 0.5, -4.0, 1500.0, 20.0, 150.0 };
            }
        };

        class Tambourine : public PercussionModelInstrument {
        public:
            Tambourine() : PercussionModelInstrument("Tambourine") {
                auto& p = recipe.perc;
                p.grain_n = 22; p.grain_span_ms = 120; p.grain_shape = 1; p.grain_ms = 10.0; p.grain_hz = 7000.0; p.grain_q = 0.7; p.grain_db = -8.0;
                p.grain_ring_hz = 4500.0; p.grain_ring_hz2 = 9000.0; p.grain_ring_rand = 1.0; p.grain_ring_db = -10.0; p.grain_ring_tau_ms = 160.0;
                p.f_ref = 300.0; p.modes[0] = { 1.0, 1.0, 60.0 }; p.modes[1] = { 1.6, 0.6, 40.0 };
                p.click_db = -14.0; p.click_hz = 5000.0; p.level = 0.09;
            }
        };

        class Shaker : public PercussionModelInstrument {
        public:
            Shaker() : PercussionModelInstrument("Shaker") {
                auto& p = recipe.perc;
                p.grain_n = 36; p.grain_span_ms = 100; p.grain_shape = 2; p.grain_ms = 7.0; p.grain_hz = 7000.0; p.grain_q = 0.6; p.grain_db = -2.0;
                p.f_ref = 200.0; p.level = 0.0715;
            }
        };

        class Maracas : public PercussionModelInstrument {
        public:
            Maracas() : PercussionModelInstrument("Maracas") {
                auto& p = recipe.perc;
                p.grain_n = 28; p.grain_span_ms = 80; p.grain_shape = 2; p.grain_ms = 6.0; p.grain_hz = 6000.0; p.grain_q = 0.6; p.grain_db = -2.0;
                p.f_ref = 200.0; p.level = 0.0715;
            }
        };

        class Cowbell : public PercussionModelInstrument {
        public:
            Cowbell() : PercussionModelInstrument("Cowbell") {
                auto& p = recipe.perc;
                p.click_db = -14.0; p.click_hz = 2500.0; p.click_ms = 2.0; p.mode_vel = 0.4; p.cutoff_vel_gain = 0.5; p.f_ref = 560.0; p.modes[0] = { 1.0, 1.0, 220.0 }; p.modes[1] = { 1.51, 0.8, 120.0 }; p.modes[2] = { 2.6, 0.3, 60.0 }; p.modes[3] = { 3.9, 0.15, 40.0 };
                p.cutoff_hz = 6000.0; p.level = 0.09;
            }
        };

        class Triangle : public PercussionModelInstrument {
        public:
            Triangle() : PercussionModelInstrument("Triangle") {
                auto& p = recipe.perc;
                p.click_db = -16.0; p.click_hz = 8000.0; p.click_ms = 1.0; p.mode_vel = 0.4; p.cutoff_vel_gain = 0.5; p.f_ref = 2600.0; p.modes[0] = { 1.0, 1.0, 1800.0 }; p.modes[1] = { 1.005, 0.9, 1700.0 }; p.modes[2] = { 2.73, 0.7, 1300.0 }; p.modes[3] = { 2.74, 0.6, 1200.0 }; p.modes[4] = { 5.35, 0.5, 900.0 }; p.modes[5] = { 8.8, 0.4, 600.0 }; p.modes[6] = { 13.1, 0.25, 400.0 }; p.modes[7] = { 18.4, 0.15, 250.0 };
                p.cutoff_hz = 14000.0; p.level = 0.09;
            }
        };

        class Cabasa : public PercussionModelInstrument {
        public:
            Cabasa() : PercussionModelInstrument("Cabasa") {
                auto& p = recipe.perc;
                p.grain_n = 70; p.grain_span_ms = 150; p.grain_shape = 2; p.grain_ms = 4.0; p.grain_hz = 6500.0; p.grain_q = 0.5; p.grain_db = -2.0;
                p.f_ref = 200.0; p.level = 0.074;
            }
        };

        class Guiro : public PercussionModelInstrument {
        public:
            Guiro() : PercussionModelInstrument("Guiro") {
                auto& p = recipe.perc;
                p.grain_n = 16; p.grain_span_ms = 300; p.grain_shape = 3; p.grain_ms = 4.0; p.grain_hz = 2500.0; p.grain_q = 1.5; p.grain_db = -2.0;
                p.f_ref = 200.0; p.res[0] = { 1700.0, 5.0, 2.0 }; p.level = 0.0715;
            }
        };

    }
}