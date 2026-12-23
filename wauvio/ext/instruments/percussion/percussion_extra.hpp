#pragma once
#include "../../core/model_instruments.hpp"

namespace wauvio {
    namespace instruments {
        using namespace wauvio::music;

        class Saron : public MalletInstrument {
        public:
            Saron() : MalletInstrument("Saron") {
                recipe.use_fm = false; recipe.percussive = false; recipe.envelope = wauvio::env::DAHDSR{0.0, 0.0008, 0.0, 0.0, 1.0, 0.06};
                recipe.modes = { {1.0, 1.0, 3.0}, {2.756, 0.6, 1.5}, {5.404, 0.3, 0.7}, {8.933, 0.12, 0.3} };
                recipe.filter_cutoff = 12000.0; recipe.gain = 1.0;
                recipe.nuance.split_cents = 2.0;
            }
        };

        class Peking : public MalletInstrument {
        public:
            Peking() : MalletInstrument("Peking") {
                recipe.use_fm = false; recipe.percussive = false; recipe.envelope = wauvio::env::DAHDSR{0.0, 0.0008, 0.0, 0.0, 1.0, 0.06};
                recipe.modes = { {1.0, 1.0, 1.8}, {2.756, 0.66, 0.9}, {5.404, 0.33, 0.42}, {8.933, 0.132, 0.18} };
                recipe.filter_cutoff = 13000.0; recipe.gain = 1.0;
                recipe.nuance.split_cents = 2.0;
            }
        };

        class Demung : public MalletInstrument {
        public:
            Demung() : MalletInstrument("Demung") {
                recipe.use_fm = false; recipe.percussive = false; recipe.envelope = wauvio::env::DAHDSR{0.0, 0.0008, 0.0, 0.0, 1.0, 0.06};
                recipe.modes = { {1.0, 1.0, 4.2}, {2.756, 0.54, 2.1}, {5.404, 0.27, 0.98}, {8.933, 0.108, 0.42} };
                recipe.filter_cutoff = 10000.0; recipe.gain = 1.0;
                recipe.nuance.split_cents = 2.5;
            }
        };

        class Slentem : public MalletInstrument {
        public:
            Slentem() : MalletInstrument("Slentem") {
                recipe.use_fm = false; recipe.percussive = false; recipe.envelope = wauvio::env::DAHDSR{0.0, 0.0008, 0.0, 0.0, 1.0, 0.06};
                recipe.modes = { {1.0, 1.0, 5.0}, {2.756, 0.35, 2.4}, {5.404, 0.12, 1.0} };
                recipe.filter_cutoff = 6000.0; recipe.gain = 1.0;
                recipe.nuance.split_cents = 2.5;
            }
        };

        class Gender : public MalletInstrument {
        public:
            Gender() : MalletInstrument("Gender") {
                recipe.use_fm = false; recipe.percussive = false; recipe.envelope = wauvio::env::DAHDSR{0.0, 0.0008, 0.0, 0.0, 1.0, 0.06};
                recipe.modes = { {1.0, 1.0, 4.5}, {2.756, 0.35, 2.0}, {5.404, 0.1, 0.8} };
                recipe.filter_cutoff = 7000.0; recipe.vibrato_rate_hz = 0.0; recipe.gain = 1.0;
                recipe.nuance.split_cents = 3.0;
            }
        };

        class Bonang : public MalletInstrument {
        public:
            Bonang() : MalletInstrument("Bonang") {
                recipe.use_fm = false; recipe.percussive = false; recipe.envelope = wauvio::env::DAHDSR{0.0, 0.0008, 0.0, 0.0, 1.0, 0.06};
                recipe.modes = { {1.0, 1.0, 2.0}, {2.04, 0.55, 1.2}, {2.87, 0.4, 0.7}, {4.13, 0.22, 0.35} };
                recipe.filter_cutoff = 9000.0; recipe.gain = 1.0;
                recipe.nuance.split_cents = 2.0;
            }
        };

        class Kenong : public MalletInstrument {
        public:
            Kenong() : MalletInstrument("Kenong") {
                recipe.use_fm = false; recipe.percussive = false; recipe.envelope = wauvio::env::DAHDSR{0.0, 0.0008, 0.0, 0.0, 1.0, 0.06};
                recipe.modes = { {1.0, 1.0, 2.5}, {2.04, 0.5, 1.5}, {2.87, 0.35, 0.8}, {4.13, 0.2, 0.4} };
                recipe.filter_cutoff = 6000.0; recipe.gain = 1.0;
                recipe.nuance.split_cents = 2.5;
            }
        };

        class Kempul : public MalletInstrument {
        public:
            Kempul() : MalletInstrument("Kempul") {
                recipe.use_fm = false; recipe.percussive = false; recipe.envelope = wauvio::env::DAHDSR{0.0, 0.0008, 0.0, 0.0, 1.0, 0.06};
                recipe.modes = { {1.0, 1.0, 5.0}, {2.04, 0.5, 3.0}, {2.87, 0.35, 1.8}, {4.13, 0.2, 0.9}, {5.36, 0.1, 0.5} };
                recipe.filter_cutoff = 5000.0; recipe.gain = 1.0;
                recipe.nuance.split_cents = 5.0;
            }
        };

        class GongAgeng : public MalletInstrument {
        public:
            GongAgeng() : MalletInstrument("Gong Ageng") {
                recipe.use_fm = false; recipe.percussive = false; recipe.envelope = wauvio::env::DAHDSR{0.0, 0.0008, 0.0, 0.0, 1.0, 0.06};
                recipe.modes = { {1.0, 1.0, 8.0}, {2.04, 0.55, 5.0}, {2.87, 0.4, 3.0}, {4.13, 0.25, 1.8}, {5.36, 0.12, 1.0} };
                recipe.filter_cutoff = 4500.0; recipe.stereo_width = 0.4; recipe.gain = 1.0;
                recipe.nuance.split_cents = 9.0;
            }
        };

        class ChurchBell : public MalletInstrument {
        public:
            ChurchBell() : MalletInstrument("Church Bell") {
                recipe.use_fm = false; recipe.percussive = false; recipe.envelope = wauvio::env::DAHDSR{0.0, 0.0008, 0.0, 0.0, 1.0, 0.06};
                recipe.modes = { {0.5, 0.7, 12.0}, {1.0, 1.0, 9.0}, {1.2, 0.6, 6.0}, {1.5, 0.45, 5.0}, {2.0, 0.9, 4.0}, {2.5, 0.25, 3.0}, {3.0, 0.3, 2.5}, {4.0, 0.2, 1.5} };
                recipe.filter_cutoff = 9000.0; recipe.stereo_width = 0.3; recipe.mode_decay_pitch_exp = 0.4; recipe.gain = 1.0;
                recipe.nuance.split_cents = 3.0;
            }
        };

        class Carillon : public MalletInstrument {
        public:
            Carillon() : MalletInstrument("Carillon") {
                recipe.use_fm = false; recipe.percussive = false; recipe.envelope = wauvio::env::DAHDSR{0.0, 0.0008, 0.0, 0.0, 1.0, 0.06};
                recipe.modes = { {0.5, 0.7, 4.2}, {1.0, 1.0, 3.15}, {1.2, 0.6, 2.1}, {1.5, 0.45, 1.75}, {2.0, 0.9, 1.4}, {2.5, 0.25, 1.05}, {3.0, 0.3, 0.875}, {4.0, 0.2, 0.525} };
                recipe.filter_cutoff = 10000.0; recipe.stereo_width = 0.3; recipe.gain = 1.0;
                recipe.nuance.split_cents = 2.0;
            }
        };

        class SingingBowl : public MalletInstrument {
        public:
            SingingBowl() : MalletInstrument("Singing Bowl") {
                recipe.use_fm = false; recipe.percussive = false; recipe.envelope = wauvio::env::DAHDSR{0.0, 0.0008, 0.0, 0.0, 1.0, 0.06};
                recipe.modes = { {1.0, 1.0, 10.0}, {1.004, 0.5, 9.0}, {2.71, 0.45, 6.0}, {5.15, 0.2, 3.5} };
                recipe.filter_cutoff = 8000.0; recipe.gain = 1.0;
                recipe.nuance.split_cents = 4.0;
            }
        };

        class Daf : public PercussionModelInstrument {
        public:
            Daf() : PercussionModelInstrument("Daf") {
                auto& p = recipe.perc;
                p.click_db = -16.0; p.click_hz = 3000.0; p.click_ms = 2.0; p.mode_vel = 0.4; p.cutoff_vel_gain = 0.5; p.grain_n = 16; p.grain_span_ms = 140;
                p.grain_shape = 1; p.grain_ms = 10.0; p.grain_hz = 6000.0; p.grain_q = 0.7; p.grain_db = -10.0; p.grain_ring_hz = 3500.0;
                p.grain_ring_hz2 = 6500.0; p.grain_ring_rand = 1.0; p.grain_ring_db = -10.0; p.grain_ring_tau_ms = 300.0; p.f_ref = 200.0;
                p.modes[0] = { 0.628, 0.45, 418.0 }; p.modes[1] = { 1.0, 1.0, 380.0 }; p.modes[2] = { 1.34, 0.6, 315.6 }; p.modes[3] = { 1.441, 0.45, 300.5 }; p.modes[4] = { 1.665, 0.35, 271.6 }; p.modes[5] = { 1.831, 0.3, 253.6 }; p.modes[6] = { 1.98, 0.2, 239.3 }; p.modes[7] = { 2.197, 0.15, 221.2 };
                p.cutoff_hz = 5000.0; p.level = 0.09;
            }
        };

        class Bodhran : public PercussionModelInstrument {
        public:
            Bodhran() : PercussionModelInstrument("Bodhran") {
                auto& p = recipe.perc;
                p.click_db = -22.0; p.click_hz = 1800.0; p.click_ms = 3.0; p.mode_vel = 0.4; p.cutoff_vel_gain = 0.5; p.f_ref = 110.0; p.modes[0] = { 0.628, 0.45, 473.0 }; p.modes[1] = { 1.0, 1.0, 430.0 }; p.modes[2] = { 1.34, 0.6, 357.1 }; p.modes[3] = { 1.441, 0.45, 340.0 }; p.modes[4] = { 1.665, 0.35, 307.4 }; p.modes[5] = { 1.831, 0.3, 286.9 }; p.modes[6] = { 1.98, 0.2, 270.8 }; p.modes[7] = { 2.197, 0.15, 250.3 };
                p.cutoff_hz = 2400.0; p.level = 0.09;
            }
        };

        class Tumba : public PercussionModelInstrument {
        public:
            Tumba() : PercussionModelInstrument("Tumba") {
                auto& p = recipe.perc;
                p.click_db = -16.0; p.click_hz = 3000.0; p.click_ms = 2.0; p.mode_vel = 0.4; p.cutoff_vel_gain = 0.5; p.f_ref = 150.0; p.modes[0] = { 0.628, 0.45, 495.0 }; p.modes[1] = { 1.0, 1.0, 450.0 }; p.modes[2] = { 1.34, 0.6, 363.5 }; p.modes[3] = { 1.441, 0.45, 343.9 }; p.modes[4] = { 1.665, 0.35, 307.1 }; p.modes[5] = { 1.831, 0.3, 284.5 }; p.modes[6] = { 1.98, 0.2, 266.9 }; p.modes[7] = { 2.197, 0.15, 244.8 };
                p.pitch_drop = 0.03; p.drop_ms = 35.0; p.cutoff_hz = 2500.0; p.level = 0.09;
            }
        };

        class Dhol : public PercussionModelInstrument {
        public:
            Dhol() : PercussionModelInstrument("Dhol") {
                auto& p = recipe.perc;
                p.click_db = -10.0; p.click_hz = 3000.0; p.click_ms = 2.0; p.mode_vel = 0.4; p.cutoff_vel_gain = 0.5; p.f_ref = 90.0; p.modes[0] = { 0.628, 0.45, 396.0 }; p.modes[1] = { 1.0, 1.0, 360.0 }; p.modes[2] = { 1.34, 0.6, 290.8 }; p.modes[3] = { 1.441, 0.45, 275.1 }; p.modes[4] = { 1.665, 0.35, 245.6 }; p.modes[5] = { 1.831, 0.3, 227.6 }; p.modes[6] = { 1.98, 0.2, 213.5 }; p.modes[7] = { 2.197, 0.15, 195.9 };
                p.cutoff_hz = 4500.0; p.level = 0.09;
            }
        };

        class Dholak : public PercussionModelInstrument {
        public:
            Dholak() : PercussionModelInstrument("Dholak") {
                auto& p = recipe.perc;
                p.click_db = -14.0; p.click_hz = 3000.0; p.click_ms = 2.0; p.mode_vel = 0.4; p.cutoff_vel_gain = 0.5; p.f_ref = 140.0; p.modes[0] = { 0.628, 0.45, 330.0 }; p.modes[1] = { 1.0, 1.0, 300.0 }; p.modes[2] = { 1.34, 0.6, 242.3 }; p.modes[3] = { 1.441, 0.45, 229.2 }; p.modes[4] = { 1.665, 0.35, 204.7 }; p.modes[5] = { 1.831, 0.3, 189.7 }; p.modes[6] = { 1.98, 0.2, 177.9 }; p.modes[7] = { 2.197, 0.15, 163.2 };
                p.cutoff_hz = 4000.0; p.level = 0.09;
            }
        };

        class Mridangam : public PercussionModelInstrument {
        public:
            Mridangam() : PercussionModelInstrument("Mridangam") {
                auto& p = recipe.perc;
                p.click_db = -16.0; p.click_hz = 3500.0; p.click_ms = 2.0; p.mode_vel = 0.4; p.cutoff_vel_gain = 0.5; p.f_ref = 165.0; p.modes[0] = { 1.0, 1.0, 520.0 }; p.modes[1] = { 2.006, 0.8, 416.0 }; p.modes[2] = { 3.018, 0.6, 346.7 }; p.modes[3] = { 4.036, 0.45, 297.1 }; p.modes[4] = { 5.06, 0.3, 260.0 }; p.modes[5] = { 6.09, 0.2, 231.1 };
                p.cutoff_hz = 5500.0; p.level = 0.09;
            }
        };

        class Ghatam : public PercussionModelInstrument {
        public:
            Ghatam() : PercussionModelInstrument("Ghatam") {
                auto& p = recipe.perc;
                p.click_db = -12.0; p.click_hz = 3500.0; p.click_ms = 2.0; p.mode_vel = 0.4; p.cutoff_vel_gain = 0.5; p.f_ref = 400.0; p.modes[0] = { 0.5, 0.5, 300.0 }; p.modes[1] = { 1.0, 1.0, 240.0 }; p.modes[2] = { 2.2, 0.5, 150.0 }; p.modes[3] = { 3.4, 0.3, 100.0 };
                p.cutoff_hz = 6000.0; p.level = 0.09;
            }
        };

        class Kanjira : public PercussionModelInstrument {
        public:
            Kanjira() : PercussionModelInstrument("Kanjira") {
                auto& p = recipe.perc;
                p.click_db = -12.0; p.click_hz = 3000.0; p.click_ms = 2.0; p.mode_vel = 0.4; p.cutoff_vel_gain = 0.5; p.grain_n = 4; p.grain_span_ms = 60;
                p.grain_shape = 1; p.grain_ms = 10.0; p.grain_hz = 6000.0; p.grain_q = 0.7; p.grain_db = -14.0; p.grain_ring_hz = 4500.0;
                p.grain_ring_hz2 = 7000.0; p.grain_ring_rand = 1.0; p.grain_ring_db = -14.0; p.grain_ring_tau_ms = 200.0; p.f_ref = 330.0;
                p.modes[0] = { 0.628, 0.45, 286.0 }; p.modes[1] = { 1.0, 1.0, 260.0 }; p.modes[2] = { 1.34, 0.6, 204.4 }; p.modes[3] = { 1.441, 0.45, 192.2 }; p.modes[4] = { 1.665, 0.35, 169.7 }; p.modes[5] = { 1.831, 0.3, 156.2 }; p.modes[6] = { 1.98, 0.2, 145.7 }; p.modes[7] = { 2.197, 0.15, 132.8 };
                p.cutoff_hz = 6000.0; p.level = 0.09;
            }
        };

        class SlitDrum : public PercussionModelInstrument {
        public:
            SlitDrum() : PercussionModelInstrument("Slit Drum") {
                auto& p = recipe.perc;
                p.click_db = -16.0; p.click_hz = 2500.0; p.click_ms = 2.0; p.mode_vel = 0.4; p.cutoff_vel_gain = 0.5; p.f_ref = 330.0; p.modes[0] = { 1.0, 1.0, 520.0 }; p.modes[1] = { 2.1, 0.4, 300.0 }; p.modes[2] = { 3.4, 0.2, 200.0 };
                p.cutoff_hz = 3500.0; p.level = 0.09;
            }
        };

        class SleighBells : public PercussionModelInstrument {
        public:
            SleighBells() : PercussionModelInstrument("Sleigh Bells") {
                auto& p = recipe.perc;
                p.grain_n = 36; p.grain_span_ms = 450; p.grain_shape = 1; p.grain_ms = 12.0; p.grain_hz = 7500.0; p.grain_q = 0.6; p.grain_db = -8.0;
                p.grain_ring_hz = 3200.0; p.grain_ring_hz2 = 8000.0; p.grain_ring_rand = 1.0; p.grain_ring_db = -4.0; p.grain_ring_tau_ms = 320.0;
                p.f_ref = 200.0; recipe.stereo_width = 0.3; p.level = 0.09;
            }
        };

    }
}
