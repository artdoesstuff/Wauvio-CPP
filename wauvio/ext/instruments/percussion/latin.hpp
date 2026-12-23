#pragma once
#include "../../core/model_instruments.hpp"

namespace wauvio {
    namespace instruments {
        using namespace wauvio::music;

        class Surdo : public PercussionModelInstrument {
        public:
            Surdo() : PercussionModelInstrument("Surdo") {
                auto& p = recipe.perc;
                p.f_ref = 98.6; p.mode_vel = 0.4;
                p.modes[0] = { 1.0, 1.6, 203.0 }; p.modes[1] = { 2.75, 0.1, 287.0 }; p.modes[2] = { 3.3, 0.023, 225.0 };
                p.wash_db = 0.0;
                p.wash[0] = { -37.4, 7.1, -30.8, 107.0 }; p.wash[1] = { -34.6, 6.1, -22.4, 542.0 }; p.wash[2] = { -30.4, 4.9, -25.4, 258.0 }; p.wash[3] = { -28.2, 4.4, -23.3, 142.0 }; p.wash[4] = { -28.9, 7.3, -47.9, 40.0 }; p.wash[5] = { -30.1, 12.2, -54.8, 60.0 }; p.wash[6] = { -34.7, 3.9, -60.0, 50.0 }; p.wash[7] = { -42.3, 2.0, -60.0, 50.0 }; p.wash[8] = { -50.7, 2.0, -60.0, 96.0 };
                recipe.stereo_width = 0.15; p.level = 0.0761;
            }
        };

        class Repinique : public PercussionModelInstrument {
        public:
            Repinique() : PercussionModelInstrument("Repinique") {
                auto& p = recipe.perc;
                p.mode_vel = 0.4; p.cutoff_vel_gain = 0.5; p.f_ref = 260.0; p.modes[0] = { 0.628, 0.45, 121.0 }; p.modes[1] = { 1.0, 1.0, 110.0 }; p.modes[2] = { 1.34, 0.337, 86.0 }; p.modes[3] = { 1.441, 0.253, 81.0 }; p.modes[4] = { 1.665, 0.197, 72.0 }; p.modes[5] = { 1.831, 0.169, 66.0 }; p.modes[6] = { 1.98, 0.112, 62.0 }; p.modes[7] = { 2.197, 0.084, 56.0 };
                p.pitch_drop = 0.03; p.drop_ms = 30.0; p.cutoff_hz = 16000.0;
                p.wash_db = 0.0;
                p.wash[0] = { -28.8, 15.3, -47.4, 713.0 }; p.wash[1] = { -36.9, 9.5, -37.0, 445.0 }; p.wash[2] = { -36.7, 10.0, -29.1, 413.0 }; p.wash[3] = { -24.5, 18.5, -27.8, 369.0 }; p.wash[4] = { -13.0, 26.9, -25.5, 302.0 }; p.wash[5] = { -5.2, 23.3, -29.6, 179.0 }; p.wash[6] = { -8.9, 11.5, -47.2, 122.0 }; p.wash[7] = { -24.6, 5.5, -58.1, 73.0 }; p.wash[8] = { -34.1, 3.1, -60.0, 50.0 };
                recipe.stereo_width = 0.15; p.level = 0.0673;
            }
        };

        class Timbales : public PercussionModelInstrument {
        public:
            Timbales() : PercussionModelInstrument("Timbales") {
                auto& p = recipe.perc;
                p.f_ref = 430.0; p.mode_vel = 0.4;
                p.modes[0] = { 0.51, 1.0, 60.0 }; p.modes[1] = { 1.0, 0.281, 167.0 }; p.modes[2] = { 1.43, 0.224, 150.0 }; p.modes[3] = { 1.8, 0.239, 73.0 }; p.modes[4] = { 2.57, 0.216, 159.0 }; p.modes[5] = { 2.94, 0.136, 200.0 }; p.modes[6] = { 4.0, 0.587, 97.0 }; p.modes[7] = { 5.6, 0.737, 66.0 };
                p.wash_db = 0.0;
                p.wash[0] = { -22.6, 18.3, -45.3, 892.0 }; p.wash[1] = { -30.7, 10.9, -35.5, 446.0 }; p.wash[2] = { -38.6, 7.3, -24.4, 443.0 }; p.wash[3] = { -26.4, 14.0, -21.3, 370.0 }; p.wash[4] = { -14.2, 25.3, -22.6, 368.0 }; p.wash[5] = { -3.9, 29.2, -15.0, 203.0 }; p.wash[6] = { 0.3, 14.5, -36.6, 144.0 }; p.wash[7] = { -15.2, 7.1, -48.0, 89.0 }; p.wash[8] = { -31.1, 3.1, -58.3, 50.0 };
                recipe.stereo_width = 0.15; p.level = 0.0601;
            }
        };

        class Agogo : public PercussionModelInstrument {
        public:
            Agogo() : PercussionModelInstrument("Agogo") {
                auto& p = recipe.perc;
                p.f_ref = 1000.0; p.mode_vel = 0.4;
                p.modes[0] = { 1.0, 1.0, 33.0 }; p.modes[1] = { 2.55, 0.038, 97.0 }; p.modes[2] = { 3.8, 0.062, 65.0 }; p.modes[3] = { 5.6, 0.36, 50.0 };
                p.wash_db = 0.0;
                p.wash[0] = { -29.9, 19.6, -60.0, 50.0 }; p.wash[1] = { -32.9, 10.1, -60.0, 61.0 }; p.wash[2] = { -36.3, 10.9, -60.0, 92.0 }; p.wash[3] = { -37.0, 3.9, -51.0, 96.0 }; p.wash[4] = { -30.6, 5.3, -39.5, 191.0 }; p.wash[5] = { -18.4, 8.2, -52.7, 115.0 }; p.wash[6] = { -6.1, 15.3, -53.6, 96.0 }; p.wash[7] = { -1.5, 21.9, -53.6, 78.0 }; p.wash[8] = { -16.9, 15.5, -53.2, 50.0 };
                recipe.stereo_width = 0.12; p.level = 0.0672;
            }
        };

        class Claves : public PercussionModelInstrument {
        public:
            Claves() : PercussionModelInstrument("Claves") {
                auto& p = recipe.perc;
                p.f_ref = 2300.0; p.mode_vel = 0.4;
                p.modes[0] = { 1.0, 1.6, 15.0 }; p.modes[1] = { 1.1, 0.023, 12.0 }; p.modes[2] = { 2.4, 0.095, 10.0 };
                p.wash_db = 0.0;
                p.wash[0] = { -51.0, 89.8, -60.0, 50.0 }; p.wash[1] = { -49.7, 5.0, -60.0, 50.0 }; p.wash[2] = { -48.3, 8.6, -60.0, 50.0 }; p.wash[3] = { -43.8, 14.1, -60.0, 50.0 }; p.wash[4] = { -29.6, 5.8, -60.0, 50.0 }; p.wash[5] = { -22.3, 16.0, -60.0, 50.0 }; p.wash[6] = { -20.1, 4.8, -60.0, 50.0 }; p.wash[7] = { -17.8, 3.0, -45.9, 50.0 }; p.wash[8] = { -20.9, 2.0, -51.2, 40.0 };
                recipe.stereo_width = 0.12; p.level = 0.0743;
            }
        };

        class Cuica : public PercussionModelInstrument {
        public:
            Cuica() : PercussionModelInstrument("Cuica") {
                auto& p = recipe.perc;
                p.f_ref = 330.0; p.modes[0] = { 1.0, 1.0, 230.0 }; p.modes[1] = { 2.0, 0.22, 150.0 }; p.modes[2] = { 3.0, 0.09, 110.0 }; p.modes[3] = { 4.0, 0.05, 80.0 }; p.modes[4] = { 5.0, 0.03, 60.0 };
                p.pitch_drop = -0.35; p.drop_ms = 90.0; p.pitch_wobble_cents = 20.0; p.cutoff_hz = 3500.0; p.noise[0] = { 1200.0, 1.0, -24.0, 180.0, 10.0, 0.0 };
                p.level = 0.0867;
            }
        };

        class Pandeiro : public PercussionModelInstrument {
        public:
            Pandeiro() : PercussionModelInstrument("Pandeiro") {
                auto& p = recipe.perc;
                p.mode_vel = 0.4; p.cutoff_vel_gain = 0.5; p.grain_n = 14; p.grain_span_ms = 100;
                p.grain_shape = 1; p.grain_ms = 8.0; p.grain_hz = 6500.0; p.grain_q = 0.7; p.grain_db = -9.0; p.grain_ring_hz = 5000.0; p.grain_ring_hz2 = 8500.0;
                p.grain_ring_rand = 1.0; p.grain_ring_db = -9.0; p.grain_ring_tau_ms = 120.0; p.f_ref = 200.0; p.modes[0] = { 0.628, 0.45, 79.0 }; p.modes[1] = { 1.0, 1.0, 72.0 }; p.modes[2] = { 1.34, 0.301, 57.0 }; p.modes[3] = { 1.441, 0.226, 53.0 }; p.modes[4] = { 1.665, 0.175, 47.0 }; p.modes[5] = { 1.831, 0.15, 43.0 }; p.modes[6] = { 1.98, 0.1, 40.0 }; p.modes[7] = { 2.197, 0.075, 37.0 };
                p.cutoff_hz = 16000.0;
                p.wash_db = 0.0;
                p.wash[0] = { -33.3, 3.8, -47.8, 40.0 }; p.wash[1] = { -28.2, 8.2, -40.8, 65.0 }; p.wash[2] = { -18.3, 55.9, -30.9, 112.0 }; p.wash[3] = { -6.3, 34.1, -29.0, 89.0 }; p.wash[4] = { -8.9, 16.0, -33.3, 50.0 }; p.wash[5] = { -17.8, 8.1, -36.8, 55.0 }; p.wash[6] = { -22.2, 4.9, -38.4, 61.0 }; p.wash[7] = { -24.1, 4.8, -44.6, 61.0 }; p.wash[8] = { -25.1, 5.5, -52.9, 146.0 };
                recipe.stereo_width = 0.15; p.level = 0.0682;
            }
        };

        class Berimbau : public PercussionModelInstrument {
        public:
            Berimbau() : PercussionModelInstrument("Berimbau") {
                auto& p = recipe.perc;
                p.f_ref = 150.0; p.modes[0] = { 1.0, 1.0, 600.0 }; p.modes[1] = { 2.003, 0.55, 450.0 }; p.modes[2] = { 3.008, 0.4, 380.0 }; p.modes[3] = { 4.02, 0.25, 300.0 };
                p.pitch_wobble_cents = 4.0; p.cutoff_hz = 3000.0; p.click_db = -24.0; p.click_hz = 1500.0; p.noise[0] = { 2800.0, 3.0, -18.0, 350.0, 0.5, 0.0 };
                p.level = 0.09;
            }
        };

        class Bongo : public PercussionModelInstrument {
        public:
            Bongo() : PercussionModelInstrument("Bongo") {
                auto& p = recipe.perc;
                p.f_ref = 575.4; p.mode_vel = 0.4;
                p.modes[0] = { 1.0, 0.034, 23.0 }; p.modes[1] = { 1.05, 1.6, 11.0 }; p.modes[2] = { 1.5, 0.189, 60.0 }; p.modes[3] = { 2.1, 0.45, 33.0 }; p.modes[4] = { 2.3, 1.6, 14.0 };
                p.wash_db = 0.0;
                p.wash[0] = { -30.4, 20.5, -50.6, 52.0 }; p.wash[1] = { -23.6, 9.1, -43.2, 50.0 }; p.wash[2] = { -19.5, 6.1, -35.9, 40.0 }; p.wash[3] = { -17.0, 25.2, -24.5, 50.0 }; p.wash[4] = { -15.3, 13.9, -23.4, 50.0 }; p.wash[5] = { -13.8, 15.7, -23.3, 50.0 }; p.wash[6] = { -17.0, 6.5, -33.8, 60.0 }; p.wash[7] = { -20.9, 6.4, -42.9, 45.0 }; p.wash[8] = { -25.3, 5.5, -50.9, 122.0 };
                recipe.stereo_width = 0.12; p.level = 0.0514;
            }
        };

        using Bongos = Bongo;
        class Conga : public PercussionModelInstrument {
        public:
            Conga() : PercussionModelInstrument("Conga") {
                auto& p = recipe.perc;
                p.f_ref = 287.7; p.mode_vel = 0.4;
                p.modes[0] = { 1.0, 1.6, 75.0 }; p.modes[1] = { 0.82, 0.236, 104.0 }; p.modes[2] = { 1.6, 0.104, 40.0 }; p.modes[3] = { 2.1, 0.157, 80.0 };
                p.wash_db = 0.0;
                p.wash[0] = { -31.3, 3.8, -44.8, 40.0 }; p.wash[1] = { -24.1, 10.1, -34.8, 75.0 }; p.wash[2] = { -13.0, 75.5, -25.0, 128.0 }; p.wash[3] = { -0.5, 16.3, -26.4, 73.0 }; p.wash[4] = { -9.6, 15.9, -31.9, 40.0 }; p.wash[5] = { -18.4, 4.8, -34.6, 61.0 }; p.wash[6] = { -20.9, 4.9, -35.7, 61.0 }; p.wash[7] = { -22.5, 4.8, -44.1, 61.0 }; p.wash[8] = { -23.4, 5.8, -52.4, 183.0 };
                recipe.stereo_width = 0.12; p.level = 0.0725;
            }
        };

        using Congas = Conga;
        class BataDrums : public PercussionModelInstrument {
        public:
            BataDrums() : PercussionModelInstrument("Bata Drums") {
                auto& p = recipe.perc;
                p.mode_vel = 0.4; p.cutoff_vel_gain = 0.5; p.f_ref = 260.0; p.modes[0] = { 0.628, 0.45, 139.0 }; p.modes[1] = { 1.0, 1.0, 127.0 }; p.modes[2] = { 1.34, 0.301, 99.0 }; p.modes[3] = { 1.441, 0.226, 94.0 }; p.modes[4] = { 1.665, 0.175, 83.0 }; p.modes[5] = { 1.831, 0.15, 76.0 }; p.modes[6] = { 1.98, 0.1, 71.0 }; p.modes[7] = { 2.197, 0.075, 65.0 };
                p.cutoff_hz = 16000.0;
                p.wash_db = 0.0;
                p.wash[0] = { -32.3, 3.8, -44.8, 40.0 }; p.wash[1] = { -25.1, 10.1, -34.8, 75.0 }; p.wash[2] = { -14.0, 75.5, -25.0, 128.0 }; p.wash[3] = { -1.5, 16.3, -26.4, 73.0 }; p.wash[4] = { -10.6, 15.9, -31.9, 40.0 }; p.wash[5] = { -19.4, 4.8, -34.6, 61.0 }; p.wash[6] = { -21.9, 4.9, -35.7, 61.0 }; p.wash[7] = { -23.5, 4.8, -44.1, 61.0 }; p.wash[8] = { -24.4, 5.8, -52.4, 183.0 };
                recipe.stereo_width = 0.15; p.level = 0.0778;
            }
        };

        class FrameDrum : public PercussionModelInstrument {
        public:
            FrameDrum() : PercussionModelInstrument("Frame Drum") {
                auto& p = recipe.perc;
                p.mode_vel = 0.4; p.cutoff_vel_gain = 0.5; p.f_ref = 130.0; p.modes[0] = { 0.628, 0.45, 254.0 }; p.modes[1] = { 1.0, 1.0, 231.0 }; p.modes[2] = { 1.34, 0.19, 192.0 }; p.modes[3] = { 1.441, 0.142, 183.0 }; p.modes[4] = { 1.665, 0.111, 165.0 }; p.modes[5] = { 1.831, 0.095, 154.0 }; p.modes[6] = { 1.98, 0.063, 145.0 }; p.modes[7] = { 2.197, 0.047, 134.0 };
                p.cutoff_hz = 16000.0;
                p.wash_db = 0.0;
                p.wash[0] = { -29.2, 8.2, -38.8, 97.0 }; p.wash[1] = { -19.3, 55.9, -28.9, 168.0 }; p.wash[2] = { -7.3, 34.1, -27.0, 134.0 }; p.wash[3] = { -9.9, 16.0, -31.3, 75.0 }; p.wash[4] = { -18.8, 8.1, -34.8, 82.0 }; p.wash[5] = { -23.2, 4.9, -36.4, 92.0 }; p.wash[6] = { -25.1, 4.8, -42.6, 92.0 }; p.wash[7] = { -26.1, 5.5, -50.9, 220.0 }; p.wash[8] = { -26.4, 5.8, -53.4, 275.0 };
                recipe.stereo_width = 0.2; p.level = 0.0777;
            }
        };

        class Darbuka : public PercussionModelInstrument {
        public:
            Darbuka() : PercussionModelInstrument("Darbuka") {
                auto& p = recipe.perc;
                p.mode_vel = 0.4; p.cutoff_vel_gain = 0.5; p.f_ref = 220.0; p.modes[0] = { 0.628, 0.45, 110.0 }; p.modes[1] = { 1.0, 1.0, 100.0 }; p.modes[2] = { 1.34, 0.337, 79.0 }; p.modes[3] = { 1.441, 0.253, 74.0 }; p.modes[4] = { 1.665, 0.197, 65.0 }; p.modes[5] = { 1.831, 0.169, 60.0 }; p.modes[6] = { 1.98, 0.112, 56.0 }; p.modes[7] = { 2.197, 0.084, 51.0 }; p.modes[8] = { 3.1, 0.112, 50.0 };
                p.cutoff_hz = 16000.0;
                p.wash_db = 0.0;
                p.wash[0] = { -29.3, 3.8, -43.8, 40.0 }; p.wash[1] = { -25.0, 7.6, -37.8, 61.0 }; p.wash[2] = { -15.4, 49.3, -27.9, 107.0 }; p.wash[3] = { -3.5, 40.0, -24.9, 95.0 }; p.wash[4] = { -4.0, 16.1, -28.7, 53.0 }; p.wash[5] = { -12.9, 9.2, -32.5, 53.0 }; p.wash[6] = { -17.9, 4.9, -34.3, 61.0 }; p.wash[7] = { -19.9, 4.8, -39.8, 61.0 }; p.wash[8] = { -21.0, 5.4, -48.1, 134.0 };
                recipe.stereo_width = 0.15; p.level = 0.0658;
            }
        };

        using Doumbek = Darbuka;
        class Riq : public PercussionModelInstrument {
        public:
            Riq() : PercussionModelInstrument("Riq") {
                auto& p = recipe.perc;
                p.mode_vel = 0.4; p.cutoff_vel_gain = 0.5; p.grain_n = 18; p.grain_span_ms = 110;
                p.grain_shape = 1; p.grain_ms = 9.0; p.grain_hz = 7500.0; p.grain_q = 0.7; p.grain_db = -6.0; p.grain_ring_hz = 5500.0; p.grain_ring_hz2 = 9500.0;
                p.grain_ring_rand = 1.0; p.grain_ring_db = -8.0; p.grain_ring_tau_ms = 180.0; p.f_ref = 300.0; p.modes[0] = { 1.0, 0.5, 50.0 };
                p.wash_db = 0.0;
                p.wash[0] = { -37.3, 3.8, -50.8, 40.0 }; p.wash[1] = { -35.9, 5.1, -48.8, 47.0 }; p.wash[2] = { -27.9, 23.2, -38.8, 86.0 }; p.wash[3] = { -16.5, 63.7, -31.3, 117.0 }; p.wash[4] = { -8.3, 16.2, -33.5, 66.0 }; p.wash[5] = { -17.4, 13.7, -38.5, 44.0 }; p.wash[6] = { -24.9, 4.8, -40.8, 61.0 }; p.wash[7] = { -27.2, 4.9, -43.4, 61.0 }; p.wash[8] = { -28.7, 5.0, -51.8, 86.0 };
                recipe.stereo_width = 0.15; p.level = 0.0862;
            }
        };

        class Bendir : public PercussionModelInstrument {
        public:
            Bendir() : PercussionModelInstrument("Bendir") {
                auto& p = recipe.perc;
                p.mode_vel = 0.4; p.cutoff_vel_gain = 0.5; p.f_ref = 110.0; p.modes[0] = { 0.628, 0.45, 302.0 }; p.modes[1] = { 1.0, 1.0, 275.0 }; p.modes[2] = { 1.34, 0.19, 228.0 }; p.modes[3] = { 1.441, 0.142, 217.0 }; p.modes[4] = { 1.665, 0.111, 197.0 }; p.modes[5] = { 1.831, 0.095, 183.0 }; p.modes[6] = { 1.98, 0.063, 173.0 }; p.modes[7] = { 2.197, 0.047, 160.0 };
                p.cutoff_hz = 16000.0;
                p.wash_db = 0.0;
                p.wash[0] = { -29.2, 8.2, -35.8, 129.0 }; p.wash[1] = { -19.3, 55.9, -25.9, 224.0 }; p.wash[2] = { -7.3, 34.1, -24.0, 178.0 }; p.wash[3] = { -9.9, 16.0, -28.3, 100.0 }; p.wash[4] = { -18.8, 8.1, -31.8, 110.0 }; p.wash[5] = { -23.2, 4.9, -33.4, 122.0 }; p.wash[6] = { -25.1, 4.8, -39.6, 122.0 }; p.wash[7] = { -26.1, 5.5, -47.9, 293.0 }; p.wash[8] = { -26.4, 5.8, -50.4, 366.0 };
                recipe.stereo_width = 0.2; p.level = 0.08;
            }
        };

        class Tabla : public PercussionModelInstrument {
        public:
            Tabla() : PercussionModelInstrument("Tabla") {
                auto& p = recipe.perc;
                p.mode_vel = 0.4; p.cutoff_vel_gain = 0.5; p.f_ref = 180.0; p.modes[0] = { 1.0, 1.0, 360.0 }; p.modes[1] = { 2.008, 0.566, 288.0 }; p.modes[2] = { 3.024, 0.425, 240.0 }; p.modes[3] = { 4.048, 0.319, 206.0 }; p.modes[4] = { 5.08, 0.212, 180.0 }; p.modes[5] = { 6.12, 0.142, 160.0 };
                p.cutoff_hz = 16000.0;
                p.wash_db = 0.0;
                p.wash[0] = { -37.3, 3.8, -49.8, 40.0 }; p.wash[1] = { -30.1, 10.1, -39.8, 75.0 }; p.wash[2] = { -19.0, 75.5, -30.0, 128.0 }; p.wash[3] = { -6.5, 16.3, -31.4, 73.0 }; p.wash[4] = { -15.6, 15.9, -36.9, 40.0 }; p.wash[5] = { -24.4, 4.8, -39.6, 61.0 }; p.wash[6] = { -26.9, 4.9, -40.7, 61.0 }; p.wash[7] = { -28.5, 4.8, -49.1, 61.0 }; p.wash[8] = { -29.4, 5.8, -57.4, 183.0 };
                recipe.stereo_width = 0.15; p.level = 0.0833;
            }
        };

        class Udu : public PercussionModelInstrument {
        public:
            Udu() : PercussionModelInstrument("Udu") {
                auto& p = recipe.perc;
                p.mode_vel = 0.4; p.cutoff_vel_gain = 0.5; p.f_ref = 130.0; p.modes[0] = { 0.5, 1.0, 240.0 }; p.modes[1] = { 1.0, 0.6, 150.0 }; p.modes[2] = { 1.9, 0.248, 108.0 }; p.modes[3] = { 2.8, 0.142, 72.0 };
                p.pitch_drop = 0.04; p.drop_ms = 40.0; p.cutoff_hz = 16000.0;
                p.wash_db = 0.0;
                p.wash[0] = { -33.7, 6.9, -42.8, 81.0 }; p.wash[1] = { -24.5, 42.8, -32.9, 142.0 }; p.wash[2] = { -12.8, 45.9, -28.7, 140.0 }; p.wash[3] = { -11.1, 16.1, -32.2, 79.0 }; p.wash[4] = { -20.0, 10.3, -36.3, 71.0 }; p.wash[5] = { -25.7, 4.9, -38.1, 86.0 }; p.wash[6] = { -27.7, 4.9, -42.9, 86.0 }; p.wash[7] = { -29.0, 5.3, -51.3, 171.0 }; p.wash[8] = { -29.4, 5.8, -55.4, 256.0 };
                recipe.stereo_width = 0.15; p.level = 0.0808;
            }
        };

        class Cajon : public PercussionModelInstrument {
        public:
            Cajon() : PercussionModelInstrument("Cajon") {
                auto& p = recipe.perc;
                p.mode_vel = 0.4; p.cutoff_vel_gain = 0.5; p.f_ref = 100.0; p.modes[0] = { 0.9, 1.0, 90.0 }; p.modes[1] = { 1.8, 0.354, 54.0 }; p.modes[2] = { 3.2, 0.283, 36.0 }; p.modes[3] = { 5.5, 0.177, 22.0 };
                p.cutoff_hz = 16000.0;
                p.wash_db = 0.0;
                p.wash[0] = { -16.0, 57.5, -29.1, 393.0 }; p.wash[1] = { -13.4, 21.3, -19.4, 299.0 }; p.wash[2] = { -11.0, 11.7, -25.6, 134.0 }; p.wash[3] = { -8.6, 34.9, -22.5, 107.0 }; p.wash[4] = { -7.4, 28.4, -23.2, 42.0 }; p.wash[5] = { -12.1, 14.5, -25.5, 46.0 }; p.wash[6] = { -16.9, 5.9, -31.7, 45.0 }; p.wash[7] = { -20.5, 2.7, -43.9, 40.0 }; p.wash[8] = { -23.7, 2.6, -57.0, 40.0 };
                recipe.stereo_width = 0.15; p.level = 0.0834;
            }
        };

        class Djembe : public PercussionModelInstrument {
        public:
            Djembe() : PercussionModelInstrument("Djembe") {
                auto& p = recipe.perc;
                p.f_ref = 413.8; p.mode_vel = 0.4;
                p.modes[0] = { 0.18, 0.048, 110.0 }; p.modes[1] = { 0.76, 1.6, 18.0 }; p.modes[2] = { 1.0, 1.6, 33.0 }; p.modes[3] = { 1.56, 0.59, 30.0 }; p.modes[4] = { 2.0, 0.035, 32.0 }; p.modes[5] = { 2.76, 0.089, 68.0 };
                p.wash_db = 0.0;
                p.wash[0] = { -13.1, 17.9, -40.6, 367.0 }; p.wash[1] = { -14.1, 21.3, -38.4, 89.0 }; p.wash[2] = { -17.4, 25.6, -39.2, 69.0 }; p.wash[3] = { -13.0, 13.9, -28.5, 57.0 }; p.wash[4] = { -7.2, 19.3, -18.6, 51.0 }; p.wash[5] = { -11.4, 22.6, -25.9, 56.0 }; p.wash[6] = { -15.7, 7.3, -34.9, 96.0 }; p.wash[7] = { -20.4, 6.5, -40.9, 203.0 }; p.wash[8] = { -25.3, 5.0, -47.7, 50.0 };
                recipe.stereo_width = 0.12; p.level = 0.0703;
            }
        };

        class Taiko : public PercussionModelInstrument {
        public:
            Taiko() : PercussionModelInstrument("Taiko") {
                auto& p = recipe.perc;
                p.mode_vel = 0.4; p.cutoff_vel_gain = 0.5; p.f_ref = 105.0; p.modes[0] = { 0.628, 1.0, 429.0 }; p.modes[1] = { 1.0, 0.6, 390.0 }; p.modes[2] = { 1.34, 0.119, 307.0 }; p.modes[3] = { 1.441, 0.1, 288.0 }; p.modes[4] = { 1.665, 0.06, 255.0 }; p.modes[5] = { 1.831, 0.04, 234.0 }; p.modes[6] = { 1.98, 0.024, 219.0 }; p.modes[7] = { 2.197, 0.016, 199.0 };
                p.pitch_drop = 0.05; p.drop_ms = 60.0; p.cutoff_hz = 16000.0;
                p.wash_db = 0.0;
                p.wash[0] = { -15.7, 39.4, -25.2, 649.0 }; p.wash[1] = { -13.2, 16.5, -23.5, 406.0 }; p.wash[2] = { -10.8, 23.3, -25.0, 226.0 }; p.wash[3] = { -9.0, 31.6, -23.8, 140.0 }; p.wash[4] = { -10.8, 21.4, -25.3, 82.0 }; p.wash[5] = { -15.5, 10.2, -29.6, 85.0 }; p.wash[6] = { -19.7, 4.3, -38.8, 80.0 }; p.wash[7] = { -23.1, 2.7, -51.4, 75.0 }; p.wash[8] = { -24.7, 2.6, -58.0, 75.0 };
                recipe.stereo_width = 0.3; p.level = 0.0715;
            }
        };

    }
}