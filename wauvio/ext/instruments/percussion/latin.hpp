#pragma once
#include "../../core/model_instruments.hpp"

namespace wauvio {
    namespace instruments {
        using namespace wauvio::music;

        class Surdo : public PercussionModelInstrument {
        public:
            Surdo() : PercussionModelInstrument("Surdo") {
                auto& p = recipe.perc;
                p.click_db = -22.0; p.click_hz = 1500.0; p.click_ms = 3.0; p.mode_vel = 0.4; p.cutoff_vel_gain = 0.5; p.f_ref = 120.0; p.modes[0] = { 0.628, 0.45, 550.0 }; p.modes[1] = { 1.0, 1.0, 500.0 }; p.modes[2] = { 1.34, 0.6, 393.1 }; p.modes[3] = { 1.441, 0.45, 369.6 }; p.modes[4] = { 1.665, 0.35, 326.4 }; p.modes[5] = { 1.831, 0.3, 300.3 }; p.modes[6] = { 1.98, 0.2, 280.3 }; p.modes[7] = { 2.197, 0.15, 255.4 };
                p.pitch_drop = 0.04; p.drop_ms = 60.0; p.cutoff_hz = 2500.0; p.level = 0.09;
            }
        };

        class Repinique : public PercussionModelInstrument {
        public:
            Repinique() : PercussionModelInstrument("Repinique") {
                auto& p = recipe.perc;
                p.click_db = -14.0; p.click_hz = 3500.0; p.click_ms = 2.0; p.mode_vel = 0.4; p.cutoff_vel_gain = 0.5; p.f_ref = 260.0; p.modes[0] = { 0.628, 0.45, 242.0 }; p.modes[1] = { 1.0, 1.0, 220.0 }; p.modes[2] = { 1.34, 0.6, 173.0 }; p.modes[3] = { 1.441, 0.45, 162.6 }; p.modes[4] = { 1.665, 0.35, 143.6 }; p.modes[5] = { 1.831, 0.3, 132.1 }; p.modes[6] = { 1.98, 0.2, 123.3 }; p.modes[7] = { 2.197, 0.15, 112.4 };
                p.pitch_drop = 0.03; p.drop_ms = 30.0; p.cutoff_hz = 5500.0; p.level = 0.0793;
            }
        };

        class Timbales : public PercussionModelInstrument {
        public:
            Timbales() : PercussionModelInstrument("Timbales") {
                auto& p = recipe.perc;
                p.click_db = -10.0; p.click_hz = 4500.0; p.click_ms = 2.0; p.mode_vel = 0.4; p.cutoff_vel_gain = 0.5; p.f_ref = 420.0; p.modes[0] = { 0.628, 0.45, 220.0 }; p.modes[1] = { 1.0, 1.0, 200.0 }; p.modes[2] = { 1.34, 0.6, 166.1 }; p.modes[3] = { 1.441, 0.45, 158.2 }; p.modes[4] = { 1.665, 0.35, 143.0 }; p.modes[5] = { 1.831, 0.3, 133.5 }; p.modes[6] = { 1.98, 0.2, 125.9 }; p.modes[7] = { 2.197, 0.15, 116.4 }; p.modes[8] = { 4.3, 0.25, 350.0 }; p.modes[9] = { 6.8, 0.15, 250.0 };
                p.cutoff_hz = 8000.0; p.level = 0.0766;
            }
        };

        class Agogo : public PercussionModelInstrument {
        public:
            Agogo() : PercussionModelInstrument("Agogo") {
                auto& p = recipe.perc;
                p.click_db = -14.0; p.click_hz = 4000.0; p.click_ms = 2.0; p.mode_vel = 0.4; p.cutoff_vel_gain = 0.5; p.f_ref = 900.0; p.modes[0] = { 1.0, 1.0, 320.0 }; p.modes[1] = { 2.52, 0.45, 200.0 }; p.modes[2] = { 4.07, 0.25, 130.0 };
                p.cutoff_hz = 7000.0; p.level = 0.09;
            }
        };

        class Claves : public PercussionModelInstrument {
        public:
            Claves() : PercussionModelInstrument("Claves") {
                auto& p = recipe.perc;
                p.click_db = -12.0; p.click_hz = 4500.0; p.click_ms = 1.5; p.mode_vel = 0.4; p.cutoff_vel_gain = 0.5; p.f_ref = 2500.0; p.modes[0] = { 1.0, 1.0, 70.0 }; p.modes[1] = { 2.4, 0.3, 35.0 }; p.modes[2] = { 4.2, 0.15, 20.0 };
                p.cutoff_hz = 7000.0; p.level = 0.09;
            }
        };

        class Cuica : public PercussionModelInstrument {
        public:
            Cuica() : PercussionModelInstrument("Cuica") {
                auto& p = recipe.perc;
                p.f_ref = 250.0; p.modes[0] = { 1.0, 1.0, 420.0 }; p.modes[1] = { 2.0, 0.6, 336.0 }; p.modes[2] = { 3.0, 0.45, 280.0 }; p.modes[3] = { 4.0, 0.3, 240.0 }; p.modes[4] = { 5.0, 0.2, 210.0 };
                p.pitch_drop = -0.35; p.drop_ms = 150.0; p.pitch_wobble_cents = 25.0; p.cutoff_hz = 3500.0; p.noise[0] = { 1200.0, 1.0, -14.0, 500.0, 10.0, 0.0 };
                p.level = 0.09;
            }
        };

        class Pandeiro : public PercussionModelInstrument {
        public:
            Pandeiro() : PercussionModelInstrument("Pandeiro") {
                auto& p = recipe.perc;
                p.click_db = -12.0; p.click_hz = 3000.0; p.click_ms = 2.0; p.mode_vel = 0.4; p.cutoff_vel_gain = 0.5; p.grain_n = 14; p.grain_span_ms = 100;
                p.grain_shape = 1; p.grain_ms = 8.0; p.grain_hz = 6500.0; p.grain_q = 0.7; p.grain_db = -9.0; p.grain_ring_hz = 5000.0; p.grain_ring_hz2 = 8500.0;
                p.grain_ring_rand = 1.0; p.grain_ring_db = -9.0; p.grain_ring_tau_ms = 120.0; p.f_ref = 200.0; p.modes[0] = { 0.628, 0.45, 132.0 }; p.modes[1] = { 1.0, 1.0, 120.0 }; p.modes[2] = { 1.34, 0.6, 94.3 }; p.modes[3] = { 1.441, 0.45, 88.7 }; p.modes[4] = { 1.665, 0.35, 78.3 }; p.modes[5] = { 1.831, 0.3, 72.1 }; p.modes[6] = { 1.98, 0.2, 67.3 }; p.modes[7] = { 2.197, 0.15, 61.3 };
                p.cutoff_hz = 8000.0; p.level = 0.0784;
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
                p.click_db = -12.0; p.click_hz = 4000.0; p.click_ms = 2.0; p.mode_vel = 0.4; p.cutoff_vel_gain = 0.5; p.f_ref = 340.0; p.modes[0] = { 0.628, 0.45, 209.0 }; p.modes[1] = { 1.0, 1.0, 190.0 }; p.modes[2] = { 1.34, 0.6, 149.4 }; p.modes[3] = { 1.441, 0.45, 140.4 }; p.modes[4] = { 1.665, 0.35, 124.0 }; p.modes[5] = { 1.831, 0.3, 114.1 }; p.modes[6] = { 1.98, 0.2, 106.5 }; p.modes[7] = { 2.197, 0.15, 97.1 };
                p.pitch_drop = 0.02; p.drop_ms = 25.0; p.cutoff_hz = 6000.0; p.level = 0.0775;
            }
        };

        using Bongos = Bongo;
        class Conga : public PercussionModelInstrument {
        public:
            Conga() : PercussionModelInstrument("Conga") {
                auto& p = recipe.perc;
                p.click_db = -16.0; p.click_hz = 3000.0; p.click_ms = 2.0; p.mode_vel = 0.4; p.cutoff_vel_gain = 0.5; p.f_ref = 220.0; p.modes[0] = { 0.628, 0.45, 286.0 }; p.modes[1] = { 1.0, 1.0, 260.0 }; p.modes[2] = { 1.34, 0.6, 210.0 }; p.modes[3] = { 1.441, 0.45, 198.7 }; p.modes[4] = { 1.665, 0.35, 177.4 }; p.modes[5] = { 1.831, 0.3, 164.4 }; p.modes[6] = { 1.98, 0.2, 154.2 }; p.modes[7] = { 2.197, 0.15, 141.5 };
                p.pitch_drop = 0.03; p.drop_ms = 30.0; p.cutoff_hz = 4500.0; p.level = 0.09;
            }
        };

        using Congas = Conga;
        class BataDrums : public PercussionModelInstrument {
        public:
            BataDrums() : PercussionModelInstrument("Bata Drums") {
                auto& p = recipe.perc;
                p.click_db = -14.0; p.click_hz = 3000.0; p.click_ms = 2.0; p.mode_vel = 0.4; p.cutoff_vel_gain = 0.5; p.f_ref = 260.0; p.modes[0] = { 0.628, 0.45, 253.0 }; p.modes[1] = { 1.0, 1.0, 230.0 }; p.modes[2] = { 1.34, 0.6, 180.8 }; p.modes[3] = { 1.441, 0.45, 170.0 }; p.modes[4] = { 1.665, 0.35, 150.1 }; p.modes[5] = { 1.831, 0.3, 138.2 }; p.modes[6] = { 1.98, 0.2, 128.9 }; p.modes[7] = { 2.197, 0.15, 117.5 };
                p.cutoff_hz = 5000.0; p.level = 0.09;
            }
        };

        class FrameDrum : public PercussionModelInstrument {
        public:
            FrameDrum() : PercussionModelInstrument("Frame Drum") {
                auto& p = recipe.perc;
                p.click_db = -20.0; p.click_hz = 2000.0; p.click_ms = 2.0; p.mode_vel = 0.4; p.cutoff_vel_gain = 0.5; p.f_ref = 130.0; p.modes[0] = { 0.628, 0.45, 462.0 }; p.modes[1] = { 1.0, 1.0, 420.0 }; p.modes[2] = { 1.34, 0.6, 348.8 }; p.modes[3] = { 1.441, 0.45, 332.1 }; p.modes[4] = { 1.665, 0.35, 300.2 }; p.modes[5] = { 1.831, 0.3, 280.3 }; p.modes[6] = { 1.98, 0.2, 264.5 }; p.modes[7] = { 2.197, 0.15, 244.4 };
                p.cutoff_hz = 3000.0; p.level = 0.09;
            }
        };

        class Darbuka : public PercussionModelInstrument {
        public:
            Darbuka() : PercussionModelInstrument("Darbuka") {
                auto& p = recipe.perc;
                p.click_db = -10.0; p.click_hz = 4500.0; p.click_ms = 2.0; p.mode_vel = 0.4; p.cutoff_vel_gain = 0.5; p.f_ref = 220.0; p.modes[0] = { 0.628, 0.45, 220.0 }; p.modes[1] = { 1.0, 1.0, 200.0 }; p.modes[2] = { 1.34, 0.6, 157.2 }; p.modes[3] = { 1.441, 0.45, 147.8 }; p.modes[4] = { 1.665, 0.35, 130.5 }; p.modes[5] = { 1.831, 0.3, 120.1 }; p.modes[6] = { 1.98, 0.2, 112.1 }; p.modes[7] = { 2.197, 0.15, 102.2 }; p.modes[8] = { 3.1, 0.2, 100.0 };
                p.cutoff_hz = 7000.0; p.level = 0.0766;
            }
        };

        using Doumbek = Darbuka;
        class Riq : public PercussionModelInstrument {
        public:
            Riq() : PercussionModelInstrument("Riq") {
                auto& p = recipe.perc;
                p.click_db = -14.0; p.click_hz = 5000.0; p.click_ms = 2.0; p.mode_vel = 0.4; p.cutoff_vel_gain = 0.5; p.grain_n = 18; p.grain_span_ms = 110;
                p.grain_shape = 1; p.grain_ms = 9.0; p.grain_hz = 7500.0; p.grain_q = 0.7; p.grain_db = -6.0; p.grain_ring_hz = 5500.0; p.grain_ring_hz2 = 9500.0;
                p.grain_ring_rand = 1.0; p.grain_ring_db = -8.0; p.grain_ring_tau_ms = 180.0; p.f_ref = 300.0; p.modes[0] = { 1.0, 0.5, 50.0 };
                p.level = 0.09;
            }
        };

        class Bendir : public PercussionModelInstrument {
        public:
            Bendir() : PercussionModelInstrument("Bendir") {
                auto& p = recipe.perc;
                p.click_db = -20.0; p.click_hz = 1800.0; p.click_ms = 2.0; p.mode_vel = 0.4; p.cutoff_vel_gain = 0.5; p.f_ref = 110.0; p.modes[0] = { 0.628, 0.45, 550.0 }; p.modes[1] = { 1.0, 1.0, 500.0 }; p.modes[2] = { 1.34, 0.6, 415.3 }; p.modes[3] = { 1.441, 0.45, 395.4 }; p.modes[4] = { 1.665, 0.35, 357.4 }; p.modes[5] = { 1.831, 0.3, 333.6 }; p.modes[6] = { 1.98, 0.2, 314.9 }; p.modes[7] = { 2.197, 0.15, 291.0 };
                p.cutoff_hz = 2800.0; p.noise[0] = { 3000.0, 0.6, -16.0, 250.0, 0.5, 0.0 };
                p.level = 0.09;
            }
        };

        class Tabla : public PercussionModelInstrument {
        public:
            Tabla() : PercussionModelInstrument("Tabla") {
                auto& p = recipe.perc;
                p.click_db = -18.0; p.click_hz = 3500.0; p.click_ms = 2.0; p.mode_vel = 0.4; p.cutoff_vel_gain = 0.5; p.f_ref = 180.0; p.modes[0] = { 1.0, 1.0, 450.0 }; p.modes[1] = { 2.008, 0.8, 360.0 }; p.modes[2] = { 3.024, 0.6, 300.0 }; p.modes[3] = { 4.048, 0.45, 257.1 }; p.modes[4] = { 5.08, 0.3, 225.0 }; p.modes[5] = { 6.12, 0.2, 200.0 };
                p.cutoff_hz = 5000.0; p.level = 0.09;
            }
        };

        class Udu : public PercussionModelInstrument {
        public:
            Udu() : PercussionModelInstrument("Udu") {
                auto& p = recipe.perc;
                p.click_db = -22.0; p.click_hz = 3000.0; p.click_ms = 2.0; p.mode_vel = 0.4; p.cutoff_vel_gain = 0.5; p.f_ref = 130.0; p.modes[0] = { 0.5, 1.0, 400.0 }; p.modes[1] = { 1.0, 0.6, 250.0 }; p.modes[2] = { 1.9, 0.35, 180.0 }; p.modes[3] = { 2.8, 0.2, 120.0 };
                p.pitch_drop = 0.04; p.drop_ms = 40.0; p.cutoff_hz = 1800.0; p.level = 0.09;
            }
        };

        class Cajon : public PercussionModelInstrument {
        public:
            Cajon() : PercussionModelInstrument("Cajon") {
                auto& p = recipe.perc;
                p.click_db = -10.0; p.click_hz = 2500.0; p.click_ms = 3.0; p.mode_vel = 0.4; p.cutoff_vel_gain = 0.5; p.f_ref = 100.0; p.modes[0] = { 0.9, 1.0, 200.0 }; p.modes[1] = { 1.8, 0.5, 120.0 }; p.modes[2] = { 3.2, 0.4, 80.0 }; p.modes[3] = { 5.5, 0.25, 50.0 };
                p.cutoff_hz = 6000.0; p.noise[0] = { 4000.0, 0.7, -14.0, 120.0, 0.5, 0.0 };
                p.level = 0.09;
            }
        };

        class Djembe : public PercussionModelInstrument {
        public:
            Djembe() : PercussionModelInstrument("Djembe") {
                auto& p = recipe.perc;
                p.click_db = -14.0; p.click_hz = 3500.0; p.click_ms = 2.0; p.mode_vel = 0.4; p.cutoff_vel_gain = 0.5; p.f_ref = 180.0; p.modes[0] = { 0.628, 0.45, 308.0 }; p.modes[1] = { 1.0, 1.0, 280.0 }; p.modes[2] = { 1.34, 0.6, 226.2 }; p.modes[3] = { 1.441, 0.45, 214.0 }; p.modes[4] = { 1.665, 0.35, 191.1 }; p.modes[5] = { 1.831, 0.3, 177.0 }; p.modes[6] = { 1.98, 0.2, 166.1 }; p.modes[7] = { 2.197, 0.15, 152.3 }; p.modes[8] = { 0.5, 0.6, 350.0 };
                p.cutoff_hz = 5000.0; p.level = 0.09;
            }
        };

        class Taiko : public PercussionModelInstrument {
        public:
            Taiko() : PercussionModelInstrument("Taiko") {
                auto& p = recipe.perc;
                p.click_db = -12.0; p.click_hz = 1800.0; p.click_ms = 4.0; p.mode_vel = 0.4; p.cutoff_vel_gain = 0.5; p.f_ref = 105.0; p.modes[0] = { 0.628, 1.0, 715.0 }; p.modes[1] = { 1.0, 0.6, 650.0 }; p.modes[2] = { 1.34, 0.3, 511.0 }; p.modes[3] = { 1.441, 0.25, 480.5 }; p.modes[4] = { 1.665, 0.15, 424.3 }; p.modes[5] = { 1.831, 0.1, 390.4 }; p.modes[6] = { 1.98, 0.06, 364.3 }; p.modes[7] = { 2.197, 0.04, 332.0 };
                p.pitch_drop = 0.05; p.drop_ms = 60.0; p.cutoff_hz = 2500.0; recipe.stereo_width = 0.25; p.level = 0.09;
            }
        };

    }
}