#pragma once
#include "../../core/model_instruments.hpp"

namespace wauvio {
    namespace instruments {
        using namespace wauvio::music;

        class Kick : public PercussionModelInstrument {
        public:
            Kick() : PercussionModelInstrument("Kick") {
                auto& p = recipe.perc;
                p.f_ref = 61.4; p.pitch_drop = 0.425; p.drop_ms = 11.0; p.mode_vel = 0.4;
                p.modes[0] = { 1.0, 1.6, 57.0 };
                p.wash_db = 0.0;
                p.wash[0] = { -13.0, 33.0, -27.7, 204.0 }; p.wash[1] = { -13.0, 9.7, -24.0, 94.0 }; p.wash[2] = { -14.0, 12.5, -22.4, 50.0 }; p.wash[3] = { -16.8, 12.8, -29.7, 56.0 }; p.wash[4] = { -21.5, 27.0, -36.8, 40.0 }; p.wash[5] = { -25.9, 14.1, -43.1, 122.0 }; p.wash[6] = { -34.9, 6.8, -49.8, 50.0 }; p.wash[7] = { -44.9, 5.3, -50.8, 50.0 }; p.wash[8] = { -56.0, 3.8, -47.2, 50.0 };
                recipe.stereo_width = 0.12; p.level = 0.0773;
            }
        };

        using KickDrum = Kick;
        class ConcertBassDrum : public PercussionModelInstrument {
        public:
            ConcertBassDrum() : PercussionModelInstrument("Concert Bass Drum") {
                auto& p = recipe.perc;
                p.f_ref = 48.0; p.mode_vel = 0.4;
                p.modes[0] = { 1.0, 0.543, 600.0 }; p.modes[1] = { 3.04, 0.271, 239.0 }; p.modes[2] = { 4.9, 0.045, 344.0 }; p.modes[3] = { 6.6, 0.031, 220.0 };
                p.wash_db = 0.0;
                p.wash[0] = { -13.0, 2.0, -27.4, 599.0 }; p.wash[1] = { -13.0, 120.0, -21.0, 480.0 }; p.wash[2] = { -36.4, 90.0, -14.8, 271.0 }; p.wash[3] = { -60.0, 17.0, -14.6, 121.0 }; p.wash[4] = { -60.0, 3.8, -20.4, 66.0 }; p.wash[5] = { -43.2, 2.0, -40.3, 40.0 }; p.wash[6] = { -26.6, 13.0, -60.0, 50.0 }; p.wash[7] = { -32.8, 4.6, -60.0, 275.0 }; p.wash[8] = { -39.5, 2.0, -60.0, 50.0 };
                recipe.stereo_width = 0.3; p.level = 0.0658;
            }
        };

        class Snare : public PercussionModelInstrument {
        public:
            Snare() : PercussionModelInstrument("Snare") {
                auto& p = recipe.perc;
                p.f_ref = 190.0; p.pitch_drop = 0.025; p.drop_ms = 15.0; p.mode_vel = 0.4;
                p.modes[0] = { 1.0, 1.151, 36.0 }; p.modes[1] = { 1.48, 0.249, 60.0 }; p.modes[2] = { 2.05, 0.042, 86.0 }; p.modes[3] = { 4.4, 0.206, 61.0 };
                p.wash_db = 0.0;
                p.wash[0] = { -22.5, 13.7, -47.9, 60.0 }; p.wash[1] = { -17.4, 28.2, -35.1, 50.0 }; p.wash[2] = { -13.0, 23.0, -21.7, 101.0 }; p.wash[3] = { -9.6, 37.2, -22.0, 102.0 }; p.wash[4] = { -12.6, 49.0, -21.8, 84.0 }; p.wash[5] = { -13.5, 50.9, -17.4, 68.0 }; p.wash[6] = { -13.0, 61.3, -29.9, 62.0 }; p.wash[7] = { -33.5, 114.1, -40.8, 60.0 }; p.wash[8] = { -55.2, 90.0, -41.2, 94.0 };
                recipe.stereo_width = 0.18; p.level = 0.081;
            }
        };

        class ConcertSnare : public PercussionModelInstrument {
        public:
            ConcertSnare() : PercussionModelInstrument("Concert Snare") {
                auto& p = recipe.perc;
                p.f_ref = 183.0; p.pitch_drop = 0.018; p.drop_ms = 15.0; p.mode_vel = 0.4;
                p.modes[0] = { 1.0, 0.256, 51.0 }; p.modes[1] = { 1.48, 0.6, 73.0 }; p.modes[2] = { 2.05, 0.142, 101.0 }; p.modes[3] = { 2.6, 0.237, 86.0 }; p.modes[4] = { 3.5, 0.088, 55.0 }; p.modes[5] = { 4.4, 0.037, 104.0 };
                p.wash_db = 0.0;
                p.wash[0] = { -29.8, 11.9, -49.5, 60.0 }; p.wash[1] = { -24.1, 21.6, -39.4, 45.0 }; p.wash[2] = { -19.4, 54.6, -29.5, 359.0 }; p.wash[3] = { -18.1, 46.6, -27.1, 85.0 }; p.wash[4] = { -15.5, 58.6, -26.1, 127.0 }; p.wash[5] = { -11.5, 52.8, -24.8, 170.0 }; p.wash[6] = { -10.1, 61.9, -32.4, 177.0 }; p.wash[7] = { -9.9, 58.1, -43.0, 245.0 }; p.wash[8] = { -14.2, 60.9, -56.4, 296.0 };
                recipe.stereo_width = 0.25; p.level = 0.0755;
            }
        };

        class MarchingSnare : public PercussionModelInstrument {
        public:
            MarchingSnare() : PercussionModelInstrument("Marching Snare") {
                auto& p = recipe.perc;
                p.f_ref = 250.0; p.mode_vel = 0.4;
                p.modes[0] = { 0.59, 0.024, 80.0 }; p.modes[1] = { 0.82, 0.107, 5.0 }; p.modes[2] = { 1.86, 0.212, 20.0 }; p.modes[3] = { 2.0, 0.429, 20.0 }; p.modes[4] = { 2.24, 0.133, 53.0 }; p.modes[5] = { 3.1, 0.184, 34.0 };
                p.wash_db = 0.0;
                p.wash[0] = { -16.3, 5.2, -50.2, 134.0 }; p.wash[1] = { -15.4, 2.0, -43.6, 95.0 }; p.wash[2] = { -13.0, 3.0, -39.7, 67.0 }; p.wash[3] = { 13.0, 4.3, -30.1, 103.0 }; p.wash[4] = { 9.9, 4.6, -22.6, 58.0 }; p.wash[5] = { -0.5, 9.0, -22.3, 55.0 }; p.wash[6] = { -8.2, 15.8, -23.6, 50.0 }; p.wash[7] = { -16.0, 17.3, -35.5, 40.0 }; p.wash[8] = { -28.6, 36.5, -48.0, 40.0 };
                recipe.stereo_width = 0.18; p.level = 0.0655;
            }
        };

        class FieldDrum : public PercussionModelInstrument {
        public:
            FieldDrum() : PercussionModelInstrument("Field Drum") {
                auto& p = recipe.perc;
                p.mode_vel = 0.4; p.cutoff_vel_gain = 0.5; p.f_ref = 200.0; p.modes[0] = { 0.628, 0.2, 176.0 }; p.modes[1] = { 1.0, 1.0, 160.0 }; p.modes[2] = { 1.34, 0.301, 123.0 }; p.modes[3] = { 1.441, 0.226, 115.0 }; p.modes[4] = { 1.665, 0.175, 100.0 }; p.modes[5] = { 1.831, 0.15, 92.0 }; p.modes[6] = { 1.98, 0.1, 85.0 }; p.modes[7] = { 2.197, 0.075, 77.0 };
                p.cutoff_hz = 16000.0;
                p.wash_db = 0.0;
                p.wash[0] = { -31.1, 14.8, -49.5, 78.0 }; p.wash[1] = { -25.7, 31.5, -39.4, 195.0 }; p.wash[2] = { -22.0, 52.2, -31.8, 388.0 }; p.wash[3] = { -20.3, 50.2, -29.8, 137.0 }; p.wash[4] = { -17.3, 56.8, -28.7, 196.0 }; p.wash[5] = { -14.1, 55.6, -30.1, 241.0 }; p.wash[6] = { -13.1, 60.8, -38.6, 277.0 }; p.wash[7] = { -14.2, 58.9, -50.0, 365.0 }; p.wash[8] = { -17.2, 60.9, -59.4, 415.0 };
                recipe.stereo_width = 0.2; p.level = 0.0749;
            }
        };

        class TenorDrum : public PercussionModelInstrument {
        public:
            TenorDrum() : PercussionModelInstrument("Tenor Drum") {
                auto& p = recipe.perc;
                p.mode_vel = 0.4; p.cutoff_vel_gain = 0.5; p.f_ref = 260.0; p.modes[0] = { 0.628, 0.45, 182.0 }; p.modes[1] = { 1.0, 1.0, 165.0 }; p.modes[2] = { 1.34, 0.239, 126.0 }; p.modes[3] = { 1.441, 0.179, 118.0 }; p.modes[4] = { 1.665, 0.139, 103.0 }; p.modes[5] = { 1.831, 0.119, 94.0 }; p.modes[6] = { 1.98, 0.08, 88.0 }; p.modes[7] = { 2.197, 0.06, 79.0 };
                p.cutoff_hz = 16000.0;
                p.wash_db = 0.0;
                p.wash[0] = { -16.0, 44.2, -30.1, 491.0 }; p.wash[1] = { -15.0, 33.1, -26.2, 444.0 }; p.wash[2] = { -12.4, 13.4, -22.9, 291.0 }; p.wash[3] = { -10.0, 16.1, -25.3, 154.0 }; p.wash[4] = { -8.1, 24.8, -23.8, 101.0 }; p.wash[5] = { -9.3, 17.6, -25.1, 54.0 }; p.wash[6] = { -14.1, 8.5, -29.0, 57.0 }; p.wash[7] = { -18.3, 3.5, -37.6, 54.0 }; p.wash[8] = { -21.8, 2.0, -50.1, 50.0 };
                recipe.stereo_width = 0.2; p.level = 0.0768;
            }
        };

        class Rimshot : public PercussionModelInstrument {
        public:
            Rimshot() : PercussionModelInstrument("Rimshot") {
                auto& p = recipe.perc;
                p.f_ref = 900.0; p.mode_vel = 0.4;
                p.modes[0] = { 0.21, 0.087, 60.0 }; p.modes[1] = { 0.48, 0.204, 45.0 }; p.modes[2] = { 0.8, 0.455, 22.0 }; p.modes[3] = { 1.0, 0.222, 31.0 }; p.modes[4] = { 1.35, 0.33, 39.0 }; p.modes[5] = { 2.3, 0.331, 22.0 };
                p.wash_db = 0.0;
                p.wash[0] = { -14.8, 17.0, -40.4, 40.0 }; p.wash[1] = { 0.6, 8.4, -33.6, 176.0 }; p.wash[2] = { 9.4, 7.8, -32.1, 179.0 }; p.wash[3] = { -4.0, 13.9, -30.9, 69.0 }; p.wash[4] = { -16.7, 71.2, -28.8, 98.0 }; p.wash[5] = { -8.1, 43.4, -60.0, 73.0 }; p.wash[6] = { 6.7, 6.6, -13.7, 50.0 }; p.wash[7] = { -6.8, 2.5, -34.1, 40.0 }; p.wash[8] = { -20.4, 26.2, -53.6, 50.0 };
                recipe.stereo_width = 0.15; p.level = 0.0512;
            }
        };

        class Tom : public PercussionModelInstrument {
        public:
            Tom() : PercussionModelInstrument("Tom") {
                auto& p = recipe.perc;
                p.f_ref = 108.0; p.pitch_drop = 0.086; p.drop_ms = 37.0; p.mode_vel = 0.4;
                p.modes[0] = { 1.0, 1.0, 145.0 }; p.modes[1] = { 1.55, 0.035, 344.0 }; p.modes[2] = { 2.0, 0.111, 110.0 }; p.modes[3] = { 2.4, 0.724, 17.0 }; p.modes[4] = { 3.4, 0.111, 96.0 };
                p.wash_db = 0.0;
                p.wash[0] = { -18.0, 44.2, -32.1, 491.0 }; p.wash[1] = { -15.4, 16.4, -22.4, 374.0 }; p.wash[2] = { -13.0, 9.0, -28.6, 167.0 }; p.wash[3] = { -10.6, 26.8, -25.5, 134.0 }; p.wash[4] = { -9.4, 21.8, -26.2, 52.0 }; p.wash[5] = { -14.1, 11.1, -28.5, 57.0 }; p.wash[6] = { -18.9, 4.5, -34.7, 56.0 }; p.wash[7] = { -22.5, 2.1, -46.9, 50.0 }; p.wash[8] = { -25.7, 2.0, -60.0, 50.0 };
                recipe.stereo_width = 0.15; p.level = 0.0754;
            }
        };

        using RackTom = Tom;
        class FloorTom : public PercussionModelInstrument {
        public:
            FloorTom() : PercussionModelInstrument("Floor Tom") {
                auto& p = recipe.perc;
                p.f_ref = 67.6; p.pitch_drop = 0.033; p.drop_ms = 60.0; p.mode_vel = 0.4;
                p.modes[0] = { 1.0, 1.0, 226.0 }; p.modes[1] = { 1.6, 0.105, 430.0 }; p.modes[2] = { 2.25, 0.64, 90.0 }; p.modes[3] = { 2.6, 0.15, 50.0 }; p.modes[4] = { 3.4, 0.084, 172.0 }; p.modes[5] = { 4.8, 0.133, 165.0 };
                p.wash_db = 0.0;
                p.wash[0] = { -34.4, 26.8, -34.6, 268.0 }; p.wash[1] = { -19.4, 29.0, -25.8, 551.0 }; p.wash[2] = { -5.8, 30.6, -19.4, 234.0 }; p.wash[3] = { -8.5, 67.3, -19.8, 97.0 }; p.wash[4] = { -9.5, 27.6, -19.5, 58.0 }; p.wash[5] = { -9.6, 8.5, -22.4, 61.0 }; p.wash[6] = { -15.2, 3.5, -37.3, 50.0 }; p.wash[7] = { -22.7, 2.2, -47.2, 56.0 }; p.wash[8] = { -30.1, 2.0, -57.6, 50.0 };
                recipe.stereo_width = 0.15; p.level = 0.0808;
            }
        };

        class ClosedHiHat : public PercussionModelInstrument {
        public:
            ClosedHiHat() : PercussionModelInstrument("Closed Hi-Hat") {
                auto& p = recipe.perc;
                p.dense_n = 70; p.dense_lo_hz = 300; p.dense_hi_hz = 9000; p.dense_jitter = 1.0; p.dense_seed = 3;
                p.wash_db = 0.0; p.wash_tone_db = 0.0;
                p.wash[0] = { -51.0, 20.9, -56.0, 95.0 }; p.wash[1] = { -33.9, 8.7, -40.8, 66.0 }; p.wash[2] = { -16.1, 4.5, -25.9, 65.0 }; p.wash[3] = { -7.3, 9.5, -39.7, 40.0 }; p.wash[4] = { -14.2, 41.5, -50.0, 41.0 }; p.wash[5] = { -15.7, 51.7, -38.8, 40.0 }; p.wash[6] = { -13.2, 61.5, -27.5, 54.0 }; p.wash[7] = { -5.5, 50.2, -42.1, 72.0 }; p.wash[8] = { 4.1, 39.4, -58.0, 96.0 };
                recipe.stereo_width = 0.2; p.level = 0.0677;
            }
        };

        using HiHat = ClosedHiHat;
        class OpenHiHat : public PercussionModelInstrument {
        public:
            OpenHiHat() : PercussionModelInstrument("Open Hi-Hat") {
                auto& p = recipe.perc;
                p.dense_n = 90; p.dense_lo_hz = 300; p.dense_hi_hz = 11000; p.dense_jitter = 1.0; p.dense_seed = 3;
                p.wash_db = 0.0; p.wash_tone_db = -4.5; p.wash_rise_ms = 18.0;
                p.wash[0] = { -6.8, 9.1, -44.3, 43.0 }; p.wash[1] = { -30.7, 48.3, -40.3, 359.0 }; p.wash[2] = { -27.0, 120.0, -36.2, 232.0 }; p.wash[3] = { -9.0, 9.7, -11.6, 202.0 }; p.wash[4] = { -34.6, 2.0, -12.8, 172.0 }; p.wash[5] = { -60.0, 2.0, -14.8, 204.0 }; p.wash[6] = { -60.0, 2.4, -7.8, 202.0 }; p.wash[7] = { -26.4, 7.3, -5.8, 161.0 }; p.wash[8] = { 7.3, 19.1, 1.6, 154.0 };
                recipe.stereo_width = 0.3; p.level = 0.0819;
            }
        };

        class SuspendedCymbal : public PercussionModelInstrument {
        public:
            SuspendedCymbal() : PercussionModelInstrument("Suspended Cymbal") {
                auto& p = recipe.perc;
                p.dense_n = 90; p.dense_lo_hz = 200; p.dense_hi_hz = 9000; p.dense_jitter = 1.0; p.dense_seed = 5;
                p.wash_db = 0.0; p.wash_tone_db = -17.1; p.wash_rise_ms = 44.0;
                p.wash[0] = { -41.1, 3.7, -54.1, 856.0 }; p.wash[1] = { -39.6, 5.7, -48.0, 428.0 }; p.wash[2] = { -46.2, 6.7, -27.4, 131.0 }; p.wash[3] = { -53.6, 7.9, -19.6, 194.0 }; p.wash[4] = { -60.0, 4.5, -26.9, 754.0 }; p.wash[5] = { -60.0, 3.0, -22.1, 706.0 }; p.wash[6] = { -60.0, 2.0, -16.5, 527.0 }; p.wash[7] = { -60.0, 2.0, -11.9, 239.0 }; p.wash[8] = { -60.0, 2.0, 0.4, 51.0 };
                recipe.stereo_width = 0.45; p.level = 0.0669;
            }
        };

        class CymbalRoll : public PercussionModelInstrument {
        public:
            CymbalRoll() : PercussionModelInstrument("Cymbal Roll") {
                auto& p = recipe.perc;
                p.roll = true; p.dense_n = 90; p.dense_lo_hz = 200; p.dense_hi_hz = 9000; p.dense_jitter = 1.0; p.dense_seed = 5;
                p.wash_db = 0.0; p.wash_tone_db = -10.0;
                p.wash[0] = { -60.0, 20.0, -45.0, 2567.0 }; p.wash[1] = { -60.0, 20.0, -45.0, 1500.0 }; p.wash[2] = { -60.0, 20.0, -27.4, 1500.0 }; p.wash[3] = { -60.0, 20.0, -19.6, 1500.0 }; p.wash[4] = { -60.0, 20.0, -26.9, 2262.0 }; p.wash[5] = { -60.0, 20.0, -22.1, 2118.0 }; p.wash[6] = { -60.0, 20.0, -16.5, 1580.0 }; p.wash[7] = { -60.0, 20.0, -11.9, 1500.0 }; p.wash[8] = { -60.0, 20.0, -10.0, 1500.0 };
                recipe.stereo_width = 0.45; p.level = 0.0783;
            }
        };

        class CrashCymbal : public PercussionModelInstrument {
        public:
            CrashCymbal() : PercussionModelInstrument("Crash Cymbal") {
                auto& p = recipe.perc;
                p.dense_n = 90; p.dense_lo_hz = 250; p.dense_hi_hz = 9000; p.dense_jitter = 1.0; p.dense_seed = 7;
                p.wash_db = 0.0; p.wash_tone_db = -3.0; p.wash_rise_ms = 15.0;
                p.wash[0] = { -44.5, 51.8, -47.0, 1174.0 }; p.wash[1] = { -33.9, 60.0, -39.8, 2153.0 }; p.wash[2] = { -24.9, 90.0, -30.8, 407.0 }; p.wash[3] = { -4.9, 120.0, -23.5, 809.0 }; p.wash[4] = { -27.4, 15.4, -21.2, 651.0 }; p.wash[5] = { -49.6, 2.0, -17.7, 687.0 }; p.wash[6] = { -60.0, 2.0, -9.4, 703.0 }; p.wash[7] = { -36.8, 7.3, -16.1, 315.0 }; p.wash[8] = { -12.5, 27.9, -23.5, 189.0 };
                recipe.stereo_width = 0.4; p.level = 0.0744;
            }
        };

        class RideCymbal : public PercussionModelInstrument {
        public:
            RideCymbal() : PercussionModelInstrument("Ride Cymbal") {
                auto& p = recipe.perc;
                p.dense_n = 90; p.dense_lo_hz = 300; p.dense_hi_hz = 11000; p.dense_jitter = 1.0; p.dense_seed = 11;
                p.wash_db = 0.0; p.wash_tone_db = 9.6;
                p.wash[0] = { -27.7, 36.2, -42.5, 206.0 }; p.wash[1] = { -11.2, 5.7, -37.0, 183.0 }; p.wash[2] = { -21.5, 13.0, -32.2, 205.0 }; p.wash[3] = { -22.7, 35.6, -29.9, 791.0 }; p.wash[4] = { -19.4, 32.7, -35.0, 568.0 }; p.wash[5] = { -14.6, 49.1, -33.6, 809.0 }; p.wash[6] = { -10.1, 29.0, -24.2, 578.0 }; p.wash[7] = { -7.2, 36.9, -10.8, 217.0 }; p.wash[8] = { 13.5, 11.5, -9.4, 66.0 };
                recipe.stereo_width = 0.35; p.level = 0.0682;
            }
        };

        class RideBell : public PercussionModelInstrument {
        public:
            RideBell() : PercussionModelInstrument("Ride Bell") {
                auto& p = recipe.perc;
                p.dense_n = 40; p.dense_lo_hz = 600; p.dense_hi_hz = 11000; p.dense_jitter = 1.0; p.dense_seed = 13;
                p.f_ref = 458.0; p.mode_vel = 0.4;
                p.modes[0] = { 1.0, 0.759, 138.0 }; p.modes[1] = { 1.14, 1.236, 20.0 }; p.modes[2] = { 2.8, 0.123, 500.0 }; p.modes[3] = { 3.77, 0.047, 500.0 }; p.modes[4] = { 4.44, 0.149, 765.0 }; p.modes[5] = { 7.6, 0.111, 450.0 }; p.modes[6] = { 7.75, 0.222, 392.0 }; p.modes[7] = { 8.4, 0.885, 300.0 }; p.modes[8] = { 10.4, 0.572, 220.0 }; p.modes[9] = { 12.6, 0.316, 200.0 };
                p.wash_db = 0.0; p.wash_tone_db = 3.3;
                p.wash[0] = { -19.1, 18.5, -60.0, 41.0 }; p.wash[1] = { -20.4, 17.9, -49.3, 55.0 }; p.wash[2] = { -21.5, 37.7, -37.5, 70.0 }; p.wash[3] = { -23.4, 26.8, -24.2, 762.0 }; p.wash[4] = { -15.8, 28.6, -24.9, 371.0 }; p.wash[5] = { -3.1, 31.3, -21.9, 849.0 }; p.wash[6] = { 10.0, 33.1, -17.6, 683.0 }; p.wash[7] = { 7.3, 41.9, -23.3, 348.0 }; p.wash[8] = { 9.1, 10.5, -31.2, 202.0 };
                recipe.stereo_width = 0.3; p.level = 0.0755;
            }
        };

        class ChinaCymbal : public PercussionModelInstrument {
        public:
            ChinaCymbal() : PercussionModelInstrument("China Cymbal") {
                auto& p = recipe.perc;
                p.dense_n = 90; p.dense_lo_hz = 250; p.dense_hi_hz = 9000; p.dense_jitter = 1.0; p.dense_seed = 17;
                p.wash_db = 0.0; p.wash_tone_db = -5.4; p.wash_rise_ms = 13.0;
                p.wash[0] = { -34.4, 2.0, -38.3, 1196.0 }; p.wash[1] = { -26.9, 9.5, -32.5, 674.0 }; p.wash[2] = { -22.7, 47.0, -28.3, 607.0 }; p.wash[3] = { -21.9, 57.9, -30.4, 722.0 }; p.wash[4] = { -33.2, 73.5, -20.7, 500.0 }; p.wash[5] = { -43.9, 40.0, -9.4, 293.0 }; p.wash[6] = { -53.6, 12.9, -4.5, 247.0 }; p.wash[7] = { -58.0, 3.8, -11.8, 148.0 }; p.wash[8] = { -60.0, 2.0, -19.8, 58.0 };
                recipe.stereo_width = 0.35; p.level = 0.0728;
            }
        };

        class SplashCymbal : public PercussionModelInstrument {
        public:
            SplashCymbal() : PercussionModelInstrument("Splash Cymbal") {
                auto& p = recipe.perc;
                p.dense_n = 90; p.dense_lo_hz = 350; p.dense_hi_hz = 9000; p.dense_jitter = 1.0; p.dense_seed = 19;
                p.wash_db = 0.0; p.wash_tone_db = -3.0; p.wash_rise_ms = 15.0;
                p.wash[0] = { -37.0, 51.9, -46.6, 913.0 }; p.wash[1] = { -34.1, 41.8, -43.0, 554.0 }; p.wash[2] = { -32.4, 53.1, -36.3, 791.0 }; p.wash[3] = { -21.6, 71.0, -29.9, 376.0 }; p.wash[4] = { -9.5, 90.0, -21.5, 487.0 }; p.wash[5] = { -32.1, 90.0, -15.3, 367.0 }; p.wash[6] = { -53.6, 17.2, -9.4, 299.0 }; p.wash[7] = { -58.0, 3.8, -8.3, 254.0 }; p.wash[8] = { -60.0, 2.0, -10.1, 255.0 };
                recipe.stereo_width = 0.3; p.level = 0.0834;
            }
        };

        class Gong : public PercussionModelInstrument {
        public:
            Gong() : PercussionModelInstrument("Gong") {
                auto& p = recipe.perc;
                p.dense_n = 70; p.dense_lo_hz = 150; p.dense_hi_hz = 7000; p.dense_seed = 23; p.dense_jitter = 1.0; p.f_ref = 110.0; p.modes[0] = { 1.0, 1.0, 3500.0 }; p.modes[1] = { 1.52, 0.7, 3000.0 }; p.modes[2] = { 2.24, 0.55, 2500.0 }; p.modes[3] = { 2.76, 0.5, 2200.0 }; p.modes[4] = { 3.61, 0.35, 1800.0 };
                p.pitch_wobble_cents = 6.0; p.click_db = -22.0; p.click_hz = 700.0; p.click_ms = 8.0; recipe.stereo_width = 0.4; p.level = 0.0909;
                p.wash_db = 0.0; p.wash_tone_db = 0.0; p.wash_rise_ms = 300.0;
                p.wash[0] = { -53.7, 7.0, -42.0, 900.0 }; p.wash[1] = { -60.0, 7.2, -42.0, 900.0 }; p.wash[2] = { -60.0, 4.2, -30.9, 1638.0 }; p.wash[3] = { -60.0, 2.8, -26.0, 1474.0 }; p.wash[4] = { -60.0, 2.0, -20.6, 1032.0 }; p.wash[5] = { -60.0, 2.0, -14.4, 900.0 }; p.wash[6] = { -60.0, 2.0, -4.6, 900.0 }; p.wash[7] = { -60.0, 2.0, -4.6, 900.0 }; p.wash[8] = { -60.0, 2.0, -4.6, 900.0 };
            }
        };

        using TamTam = Gong;
        class BrakeDrum : public PercussionModelInstrument {
        public:
            BrakeDrum() : PercussionModelInstrument("Brake Drum") {
                auto& p = recipe.perc;
                p.mode_vel = 0.4; p.cutoff_vel_gain = 0.5; p.f_ref = 1200.0; p.modes[0] = { 1.0, 1.0, 450.0 }; p.modes[1] = { 2.32, 0.7, 300.0 }; p.modes[2] = { 4.15, 0.5, 200.0 }; p.modes[3] = { 6.2, 0.3, 125.0 };
                p.cutoff_hz = 16000.0;
                p.wash_db = 0.0;
                p.wash[0] = { -15.1, 21.8, -60.0, 200.0 }; p.wash[1] = { -14.0, 3.9, -55.4, 200.0 }; p.wash[2] = { -14.3, 12.4, -56.0, 207.0 }; p.wash[3] = { -21.0, 36.8, -60.0, 200.0 }; p.wash[4] = { -27.5, 27.1, -60.0, 209.0 }; p.wash[5] = { -14.6, 37.9, -35.5, 200.0 }; p.wash[6] = { -7.1, 12.5, -28.4, 200.0 }; p.wash[7] = { -4.2, 4.3, -32.5, 163.0 }; p.wash[8] = { -3.8, 5.1, -21.9, 200.0 };
                recipe.stereo_width = 0.15; p.level = 0.0798;
            }
        };

        class Anvil : public PercussionModelInstrument {
        public:
            Anvil() : PercussionModelInstrument("Anvil") {
                auto& p = recipe.perc;
                p.mode_vel = 0.4; p.cutoff_vel_gain = 0.5; p.f_ref = 1800.0; p.modes[0] = { 1.0, 1.0, 385.0 }; p.modes[1] = { 2.4, 0.8, 266.0 }; p.modes[2] = { 4.1, 0.5, 182.0 }; p.modes[3] = { 6.4, 0.3, 112.0 }; p.modes[4] = { 8.9, 0.2, 70.0 };
                p.cutoff_hz = 16000.0;
                p.wash_db = 0.0;
                p.wash[0] = { -15.1, 21.8, -60.0, 200.0 }; p.wash[1] = { -14.3, 9.3, -58.6, 200.0 }; p.wash[2] = { -14.2, 9.9, -55.8, 205.0 }; p.wash[3] = { -19.0, 29.5, -60.0, 202.0 }; p.wash[4] = { -25.6, 30.0, -60.0, 206.0 }; p.wash[5] = { -18.5, 34.6, -44.6, 203.0 }; p.wash[6] = { -9.3, 20.1, -30.5, 200.0 }; p.wash[7] = { -5.1, 6.8, -31.3, 174.0 }; p.wash[8] = { -3.9, 4.9, -25.1, 189.0 };
                recipe.stereo_width = 0.15; p.level = 0.0806;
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
                p.f_ref = 400.0; p.modes[0] = { 1.0, 0.06, 10.0 }; p.wash_db = 0.0; p.wash_attack_ms = 0.6;
                p.wash[0] = { -30.0, 8.0, -60.0, 60.0 }; p.wash[1] = { -24.0, 8.0, -50.0, 60.0 }; p.wash[2] = { -16.0, 9.0, -40.0, 80.0 }; p.wash[3] = { -9.0, 9.0, -32.0, 90.0 }; p.wash[4] = { -1.0, 9.0, -25.0, 90.0 }; p.wash[5] = { 0.0, 8.0, -24.0, 80.0 }; p.wash[6] = { -3.0, 7.0, -27.0, 70.0 }; p.wash[7] = { -8.0, 5.0, -34.0, 50.0 }; p.wash[8] = { -14.0, 4.0, -44.0, 40.0 };
                recipe.stereo_width = 0.2; p.level = 0.0900;
            }
        };

        class TempleBlocks : public PercussionModelInstrument {
        public:
            TempleBlocks() : PercussionModelInstrument("Temple Blocks") {
                auto& p = recipe.perc;
                p.mode_vel = 0.4; p.cutoff_vel_gain = 0.5; p.f_ref = 1100.0; p.modes[0] = { 1.0, 1.0, 66.0 }; p.modes[1] = { 2.2, 0.357, 42.0 }; p.modes[2] = { 3.8, 0.159, 27.0 };
                p.cutoff_hz = 16000.0;
                p.wash_db = 0.0;
                p.wash[0] = { -18.0, 6.8, -60.0, 50.0 }; p.wash[1] = { -18.9, 6.9, -60.0, 50.0 }; p.wash[2] = { -15.5, 6.9, -45.8, 64.0 }; p.wash[3] = { -6.6, 8.6, -35.5, 132.0 }; p.wash[4] = { 0.1, 9.1, -47.7, 137.0 }; p.wash[5] = { 2.8, 2.3, -43.0, 47.0 }; p.wash[6] = { -2.9, 2.1, -30.4, 54.0 }; p.wash[7] = { -16.5, 2.7, -49.0, 50.0 }; p.wash[8] = { -24.5, 3.7, -58.6, 50.0 };
                recipe.stereo_width = 0.15; p.level = 0.088;
            }
        };

        class Woodblock : public PercussionModelInstrument {
        public:
            Woodblock() : PercussionModelInstrument("Woodblock") {
                auto& p = recipe.perc;
                p.f_ref = 850.0; p.mode_vel = 0.4;
                p.modes[0] = { 1.0, 1.6, 13.0 }; p.modes[1] = { 0.95, 1.061, 26.0 }; p.modes[2] = { 2.2, 0.089, 45.0 }; p.modes[3] = { 4.85, 0.029, 18.0 };
                p.wash_db = 0.0;
                p.wash[0] = { -13.5, 7.1, -60.0, 50.0 }; p.wash[1] = { -14.7, 6.3, -60.0, 50.0 }; p.wash[2] = { -15.2, 7.9, -55.3, 50.0 }; p.wash[3] = { -5.8, 5.3, -31.4, 84.0 }; p.wash[4] = { 2.2, 13.5, -41.7, 202.0 }; p.wash[5] = { 7.0, 2.4, -56.8, 40.0 }; p.wash[6] = { 6.5, 2.2, -22.2, 57.0 }; p.wash[7] = { -7.1, 2.0, -42.5, 50.0 }; p.wash[8] = { -20.5, 3.7, -58.6, 50.0 };
                recipe.stereo_width = 0.12; p.level = 0.0646;
            }
        };

        class Castanets : public PercussionModelInstrument {
        public:
            Castanets() : PercussionModelInstrument("Castanets") {
                auto& p = recipe.perc;
                p.f_ref = 1800.0; p.mode_vel = 0.4;
                p.modes[0] = { 1.0, 1.6, 10.0 }; p.modes[1] = { 0.84, 0.737, 10.0 }; p.modes[2] = { 1.03, 1.398, 8.0 }; p.modes[3] = { 1.1, 0.025, 8.0 }; p.modes[4] = { 1.31, 0.026, 8.0 };
                p.wash_db = 0.0;
                p.wash[0] = { -0.2, 3.6, -60.0, 50.0 }; p.wash[1] = { -10.9, 2.0, -60.0, 50.0 }; p.wash[2] = { -21.1, 4.5, -60.0, 50.0 }; p.wash[3] = { -27.5, 7.1, -60.0, 50.0 }; p.wash[4] = { -20.3, 5.8, -60.0, 50.0 }; p.wash[5] = { -1.3, 10.5, -60.0, 50.0 }; p.wash[6] = { -3.5, 12.6, -60.0, 50.0 }; p.wash[7] = { -6.4, 13.6, -60.0, 41.0 }; p.wash[8] = { -21.3, 3.3, -57.4, 40.0 };
                recipe.stereo_width = 0.12; p.level = 0.0683;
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
                p.grain_ring_hz = 2600.0; p.grain_ring_hz2 = 10500.0; p.grain_ring_rand = 0.0; p.grain_ring_db = -2.0; p.grain_ring_tau_ms = 1200.0;
                p.f_ref = 200.0; recipe.stereo_width = 0.4; p.level = 0.0867;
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
                p.f_ref = 300.0;
                p.modes[0] = { 1.0, 1.0, 60.0 }; p.modes[1] = { 1.6, 0.6, 40.0 };
                p.grain_n = 22; p.grain_span_ms = 63.9; p.grain_shape = 1; p.grain_ms = 9.7; p.grain_hz = 10500.0; p.grain_q = 1.4; p.grain_db = -5.3; p.grain_ring_hz = 4500.0; p.grain_ring_hz2 = 9000.0; p.grain_ring_rand = 1.0; p.grain_ring_db = -5.2; p.grain_ring_tau_ms = 53.2;
                p.wash_db = 0.0;
                p.wash[0] = { -25.4, 9.7, -60.0, 400.0 }; p.wash[1] = { -28.1, 10.5, -60.0, 50.0 }; p.wash[2] = { -31.3, 15.7, -60.0, 66.0 }; p.wash[3] = { -33.6, 12.8, -60.0, 281.0 }; p.wash[4] = { -34.1, 9.5, -60.0, 400.0 }; p.wash[5] = { -25.0, 8.2, -36.0, 400.0 }; p.wash[6] = { -16.0, 24.0, -26.4, 290.0 }; p.wash[7] = { -10.0, 120.0, -18.0, 161.0 }; p.wash[8] = { -10.0, 120.0, -18.0, 88.0 };
                recipe.stereo_width = 0.15; p.level = 0.0752;
            }
        };

        class Shaker : public PercussionModelInstrument {
        public:
            Shaker() : PercussionModelInstrument("Shaker") {
                auto& p = recipe.perc;
                p.grain_n = 36; p.grain_span_ms = 135.0; p.grain_shape = 2; p.grain_ms = 11.3; p.grain_hz = 10500.0; p.grain_q = 1.4; p.grain_db = -2.0;
                p.wash_db = 0.0;
                p.wash[0] = { -59.8, 2.0, -60.0, 40.0 }; p.wash[1] = { -60.0, 2.0, -60.0, 40.0 }; p.wash[2] = { -60.0, 2.0, -60.0, 61.0 }; p.wash[3] = { -60.0, 2.0, -60.0, 108.0 }; p.wash[4] = { -60.0, 3.0, -60.0, 290.0 }; p.wash[5] = { -60.0, 14.0, -38.9, 400.0 }; p.wash[6] = { -60.0, 60.0, -32.8, 157.0 }; p.wash[7] = { -60.0, 12.9, -18.0, 214.0 }; p.wash[8] = { -60.0, 2.0, -19.2, 400.0 };
                recipe.stereo_width = 0.12; p.level = 0.0688;
            }
        };

        class Maracas : public PercussionModelInstrument {
        public:
            Maracas() : PercussionModelInstrument("Maracas") {
                auto& p = recipe.perc;
                p.grain_n = 28; p.grain_span_ms = 59.3; p.grain_shape = 2; p.grain_ms = 11.3; p.grain_hz = 10500.0; p.grain_q = 1.4; p.grain_db = -2.0;
                p.wash_db = 0.0;
                p.wash[0] = { -32.2, 58.2, -60.0, 52.0 }; p.wash[1] = { -42.5, 70.0, -60.0, 50.0 }; p.wash[2] = { -51.6, 34.6, -60.0, 50.0 }; p.wash[3] = { -43.7, 120.0, -60.0, 50.0 }; p.wash[4] = { -38.9, 120.0, -60.0, 50.0 }; p.wash[5] = { -39.4, 120.0, -60.0, 50.0 }; p.wash[6] = { -28.2, 61.5, -60.0, 50.0 }; p.wash[7] = { -20.4, 46.0, -60.0, 50.0 }; p.wash[8] = { -10.0, 38.8, -60.0, 50.0 };
                recipe.stereo_width = 0.12; p.level = 0.0681;
            }
        };

        class Cowbell : public PercussionModelInstrument {
        public:
            Cowbell() : PercussionModelInstrument("Cowbell") {
                auto& p = recipe.perc;
                p.f_ref = 540.0; p.mode_vel = 0.4;
                p.modes[0] = { 1.0, 0.569, 30.0 }; p.modes[1] = { 0.91, 1.6, 45.0 }; p.modes[2] = { 2.1, 0.104, 76.0 }; p.modes[3] = { 2.5, 0.08, 27.0 }; p.modes[4] = { 4.2, 0.134, 45.0 };
                p.wash_db = 0.0;
                p.wash[0] = { -15.1, 21.8, -60.0, 50.0 }; p.wash[1] = { -14.0, 3.9, -60.0, 50.0 }; p.wash[2] = { -14.3, 12.4, -60.0, 52.0 }; p.wash[3] = { -21.0, 36.8, -60.0, 50.0 }; p.wash[4] = { -27.5, 27.1, -60.0, 52.0 }; p.wash[5] = { -14.6, 37.9, -41.5, 50.0 }; p.wash[6] = { -7.1, 12.5, -34.4, 50.0 }; p.wash[7] = { -4.2, 4.3, -38.5, 41.0 }; p.wash[8] = { -3.8, 5.1, -27.9, 50.0 };
                recipe.stereo_width = 0.12; p.level = 0.0828;
            }
        };

        class Triangle : public PercussionModelInstrument {
        public:
            Triangle() : PercussionModelInstrument("Triangle") {
                auto& p = recipe.perc;
                p.f_ref = 2165.0; p.mode_vel = 0.4;
                p.modes[0] = { 1.0, 0.01, 1000.0 }; p.modes[1] = { 1.003, 0.107, 417.0 }; p.modes[2] = { 1.82, 0.013, 800.0 }; p.modes[3] = { 2.04, 0.064, 604.0 }; p.modes[4] = { 2.2, 0.01, 1200.0 }; p.modes[5] = { 2.75, 0.068, 355.0 }; p.modes[6] = { 3.63, 0.066, 217.0 }; p.modes[7] = { 4.86, 0.955, 145.0 }; p.modes[8] = { 5.18, 0.019, 209.0 }; p.modes[9] = { 7.17, 0.088, 150.0 };
                p.wash_db = 0.0;
                p.wash[0] = { -60.0, 2.0, -60.0, 50.0 }; p.wash[1] = { -60.0, 3.0, -60.0, 50.0 }; p.wash[2] = { -60.0, 3.8, -60.0, 50.0 }; p.wash[3] = { -56.9, 2.8, -60.0, 233.0 }; p.wash[4] = { -50.6, 2.0, -43.3, 1287.0 }; p.wash[5] = { -42.4, 4.5, -44.5, 238.0 }; p.wash[6] = { -33.8, 9.3, -43.5, 216.0 }; p.wash[7] = { -24.4, 6.7, -42.9, 40.0 }; p.wash[8] = { -16.3, 3.8, 1.6, 40.0 };
                recipe.stereo_width = 0.2; p.level = 0.0564;
            }
        };

        class Cabasa : public PercussionModelInstrument {
        public:
            Cabasa() : PercussionModelInstrument("Cabasa") {
                auto& p = recipe.perc;
                p.grain_n = 70; p.grain_span_ms = 57.4; p.grain_shape = 2; p.grain_ms = 10.5; p.grain_hz = 10500.0; p.grain_q = 1.4; p.grain_db = -6.8;
                p.wash_db = 0.0;
                p.wash[0] = { -25.3, 7.6, -33.9, 80.0 }; p.wash[1] = { -28.9, 18.0, -60.0, 50.0 }; p.wash[2] = { -40.5, 30.2, -60.0, 50.0 }; p.wash[3] = { -47.0, 43.9, -60.0, 50.0 }; p.wash[4] = { -36.2, 43.4, -60.0, 50.0 }; p.wash[5] = { -27.5, 35.6, -60.0, 50.0 }; p.wash[6] = { -18.4, 40.1, -60.0, 50.0 }; p.wash[7] = { -16.4, 28.3, -60.0, 50.0 }; p.wash[8] = { -21.2, 69.0, -60.0, 50.0 };
                recipe.stereo_width = 0.12; p.level = 0.0714;
            }
        };

        class Guiro : public PercussionModelInstrument {
        public:
            Guiro() : PercussionModelInstrument("Guiro") {
                auto& p = recipe.perc;
                p.grain_n = 16; p.grain_span_ms = 300.0; p.grain_shape = 3; p.grain_ms = 5.9; p.grain_hz = 2500.0; p.grain_q = 6.9; p.grain_db = -6.8;
                p.res[0] = { 1700.0, 5.0, 2.0 };
                p.wash_db = 0.0;
                p.wash[0] = { -44.1, 76.1, -49.6, 185.0 }; p.wash[1] = { -33.5, 25.3, -49.6, 323.0 }; p.wash[2] = { -27.0, 20.8, -49.4, 3247.0 }; p.wash[3] = { -19.8, 7.7, -46.7, 179.0 }; p.wash[4] = { -8.6, 3.0, -29.9, 268.0 }; p.wash[5] = { 10.7, 17.6, -28.1, 243.0 }; p.wash[6] = { 8.7, 21.3, -20.1, 198.0 }; p.wash[7] = { -2.4, 13.3, -36.3, 311.0 }; p.wash[8] = { -13.8, 7.5, -53.2, 452.0 };
                recipe.stereo_width = 0.12; p.level = 0.0541;
            }
        };

    }
}