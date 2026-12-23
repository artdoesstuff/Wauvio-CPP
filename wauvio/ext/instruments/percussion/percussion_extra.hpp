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
                p.mode_vel = 0.4; p.cutoff_vel_gain = 0.5; p.grain_n = 16; p.grain_span_ms = 140;
                p.grain_shape = 1; p.grain_ms = 10.0; p.grain_hz = 6000.0; p.grain_q = 0.7; p.grain_db = -10.0; p.grain_ring_hz = 3500.0;
                p.grain_ring_hz2 = 6500.0; p.grain_ring_rand = 1.0; p.grain_ring_db = -10.0; p.grain_ring_tau_ms = 300.0; p.f_ref = 200.0;
                p.modes[0] = { 0.628, 0.45, 230.0 }; p.modes[1] = { 1.0, 1.0, 209.0 }; p.modes[2] = { 1.34, 0.213, 174.0 }; p.modes[3] = { 1.441, 0.16, 165.0 }; p.modes[4] = { 1.665, 0.124, 149.0 }; p.modes[5] = { 1.831, 0.106, 139.0 }; p.modes[6] = { 1.98, 0.071, 132.0 }; p.modes[7] = { 2.197, 0.053, 122.0 };
                p.cutoff_hz = 16000.0;
                p.wash_db = 0.0;
                p.wash[0] = { -31.4, 6.3, -40.8, 81.0 }; p.wash[1] = { -22.6, 36.2, -30.9, 144.0 }; p.wash[2] = { -11.0, 51.8, -25.6, 159.0 }; p.wash[3] = { -7.2, 16.2, -28.6, 89.0 }; p.wash[4] = { -16.1, 11.5, -33.0, 73.0 }; p.wash[5] = { -22.4, 4.9, -35.0, 92.0 }; p.wash[6] = { -24.6, 4.9, -39.1, 92.0 }; p.wash[7] = { -25.9, 5.2, -47.4, 165.0 }; p.wash[8] = { -26.4, 5.8, -52.4, 275.0 };
                recipe.stereo_width = 0.2; p.level = 0.0764;
            }
        };

        class Bodhran : public PercussionModelInstrument {
        public:
            Bodhran() : PercussionModelInstrument("Bodhran") {
                auto& p = recipe.perc;
                p.mode_vel = 0.4; p.cutoff_vel_gain = 0.5; p.f_ref = 110.0; p.modes[0] = { 0.628, 0.45, 213.0 }; p.modes[1] = { 1.0, 1.0, 194.0 }; p.modes[2] = { 1.34, 0.19, 161.0 }; p.modes[3] = { 1.441, 0.142, 153.0 }; p.modes[4] = { 1.665, 0.111, 138.0 }; p.modes[5] = { 1.831, 0.095, 129.0 }; p.modes[6] = { 1.98, 0.063, 122.0 }; p.modes[7] = { 2.197, 0.047, 113.0 };
                p.cutoff_hz = 16000.0;
                p.wash_db = 0.0;
                p.wash[0] = { -29.1, 10.1, -36.8, 98.0 }; p.wash[1] = { -18.0, 75.5, -27.0, 166.0 }; p.wash[2] = { -5.5, 16.3, -28.4, 94.0 }; p.wash[3] = { -14.6, 15.9, -33.9, 52.0 }; p.wash[4] = { -23.4, 4.8, -36.6, 80.0 }; p.wash[5] = { -25.9, 4.9, -37.7, 80.0 }; p.wash[6] = { -27.5, 4.8, -46.1, 80.0 }; p.wash[7] = { -28.4, 5.8, -54.4, 238.0 }; p.wash[8] = { -28.4, 5.8, -54.4, 238.0 };
                recipe.stereo_width = 0.2; p.level = 0.0763;
            }
        };

        class Tumba : public PercussionModelInstrument {
        public:
            Tumba() : PercussionModelInstrument("Tumba") {
                auto& p = recipe.perc;
                p.mode_vel = 0.4; p.cutoff_vel_gain = 0.5; p.f_ref = 150.0; p.modes[0] = { 0.628, 0.45, 173.0 }; p.modes[1] = { 1.0, 1.0, 158.0 }; p.modes[2] = { 1.34, 0.151, 127.0 }; p.modes[3] = { 1.441, 0.113, 120.0 }; p.modes[4] = { 1.665, 0.088, 107.0 }; p.modes[5] = { 1.831, 0.075, 100.0 }; p.modes[6] = { 1.98, 0.05, 93.0 }; p.modes[7] = { 2.197, 0.038, 86.0 };
                p.pitch_drop = 0.03; p.drop_ms = 35.0; p.cutoff_hz = 16000.0;
                p.wash_db = 0.0;
                p.wash[0] = { -28.7, 6.9, -39.8, 58.0 }; p.wash[1] = { -19.5, 42.8, -29.9, 101.0 }; p.wash[2] = { -7.8, 45.9, -25.7, 100.0 }; p.wash[3] = { -6.1, 16.1, -29.2, 56.0 }; p.wash[4] = { -15.0, 10.3, -33.3, 51.0 }; p.wash[5] = { -20.7, 4.9, -35.1, 61.0 }; p.wash[6] = { -22.7, 4.9, -39.9, 61.0 }; p.wash[7] = { -24.0, 5.3, -48.3, 122.0 }; p.wash[8] = { -24.4, 5.8, -52.4, 183.0 };
                recipe.stereo_width = 0.15; p.level = 0.072;
            }
        };

        class Dhol : public PercussionModelInstrument {
        public:
            Dhol() : PercussionModelInstrument("Dhol") {
                auto& p = recipe.perc;
                p.mode_vel = 0.4; p.cutoff_vel_gain = 0.5; p.f_ref = 90.0; p.modes[0] = { 0.628, 0.45, 198.0 }; p.modes[1] = { 1.0, 1.0, 180.0 }; p.modes[2] = { 1.34, 0.239, 145.0 }; p.modes[3] = { 1.441, 0.179, 138.0 }; p.modes[4] = { 1.665, 0.139, 123.0 }; p.modes[5] = { 1.831, 0.119, 114.0 }; p.modes[6] = { 1.98, 0.08, 107.0 }; p.modes[7] = { 2.197, 0.06, 98.0 };
                p.cutoff_hz = 16000.0;
                p.wash_db = 0.0;
                p.wash[0] = { -15.0, 44.2, -30.1, 491.0 }; p.wash[1] = { -12.4, 16.4, -20.4, 374.0 }; p.wash[2] = { -10.0, 9.0, -26.6, 167.0 }; p.wash[3] = { -7.6, 26.8, -23.5, 134.0 }; p.wash[4] = { -6.4, 21.8, -24.2, 52.0 }; p.wash[5] = { -11.1, 11.1, -26.5, 57.0 }; p.wash[6] = { -15.9, 4.5, -32.7, 56.0 }; p.wash[7] = { -19.5, 2.1, -44.9, 50.0 }; p.wash[8] = { -22.7, 2.0, -58.0, 50.0 };
                recipe.stereo_width = 0.15; p.level = 0.0798;
            }
        };

        class Dholak : public PercussionModelInstrument {
        public:
            Dholak() : PercussionModelInstrument("Dholak") {
                auto& p = recipe.perc;
                p.mode_vel = 0.4; p.cutoff_vel_gain = 0.5; p.f_ref = 140.0; p.modes[0] = { 0.628, 0.45, 182.0 }; p.modes[1] = { 1.0, 1.0, 165.0 }; p.modes[2] = { 1.34, 0.239, 133.0 }; p.modes[3] = { 1.441, 0.179, 126.0 }; p.modes[4] = { 1.665, 0.139, 113.0 }; p.modes[5] = { 1.831, 0.119, 104.0 }; p.modes[6] = { 1.98, 0.08, 98.0 }; p.modes[7] = { 2.197, 0.06, 90.0 };
                p.cutoff_hz = 16000.0;
                p.wash_db = 0.0;
                p.wash[0] = { -30.1, 5.7, -41.8, 51.0 }; p.wash[1] = { -21.8, 29.7, -31.9, 91.0 }; p.wash[2] = { -10.3, 57.8, -25.4, 111.0 }; p.wash[3] = { -4.2, 16.2, -28.1, 63.0 }; p.wash[4] = { -13.3, 12.6, -32.7, 46.0 }; p.wash[5] = { -20.2, 4.8, -34.9, 61.0 }; p.wash[6] = { -22.4, 4.9, -38.2, 61.0 }; p.wash[7] = { -23.8, 5.1, -46.6, 98.0 }; p.wash[8] = { -24.4, 5.8, -52.4, 183.0 };
                recipe.stereo_width = 0.15; p.level = 0.078;
            }
        };

        class Mridangam : public PercussionModelInstrument {
        public:
            Mridangam() : PercussionModelInstrument("Mridangam") {
                auto& p = recipe.perc;
                p.mode_vel = 0.4; p.cutoff_vel_gain = 0.5; p.f_ref = 165.0; p.modes[0] = { 1.0, 1.0, 312.0 }; p.modes[1] = { 2.006, 0.566, 250.0 }; p.modes[2] = { 3.018, 0.425, 208.0 }; p.modes[3] = { 4.036, 0.319, 178.0 }; p.modes[4] = { 5.06, 0.212, 156.0 }; p.modes[5] = { 6.09, 0.142, 139.0 };
                p.cutoff_hz = 16000.0;
                p.wash_db = 0.0;
                p.wash[0] = { -36.3, 3.8, -48.8, 40.0 }; p.wash[1] = { -29.1, 10.1, -38.8, 75.0 }; p.wash[2] = { -18.0, 75.5, -29.0, 128.0 }; p.wash[3] = { -5.5, 16.3, -30.4, 73.0 }; p.wash[4] = { -14.6, 15.9, -35.9, 40.0 }; p.wash[5] = { -23.4, 4.8, -38.6, 61.0 }; p.wash[6] = { -25.9, 4.9, -39.7, 61.0 }; p.wash[7] = { -27.5, 4.8, -48.1, 61.0 }; p.wash[8] = { -28.4, 5.8, -56.4, 183.0 };
                recipe.stereo_width = 0.15; p.level = 0.0793;
            }
        };

        class Ghatam : public PercussionModelInstrument {
        public:
            Ghatam() : PercussionModelInstrument("Ghatam") {
                auto& p = recipe.perc;
                p.mode_vel = 0.4; p.cutoff_vel_gain = 0.5; p.f_ref = 400.0; p.modes[0] = { 0.5, 0.5, 105.0 }; p.modes[1] = { 1.0, 1.0, 84.0 }; p.modes[2] = { 2.2, 0.397, 52.0 }; p.modes[3] = { 3.4, 0.238, 35.0 };
                p.cutoff_hz = 16000.0;
                p.wash_db = 0.0;
                p.wash[0] = { -33.3, 3.8, -46.8, 40.0 }; p.wash[1] = { -31.9, 5.1, -44.8, 47.0 }; p.wash[2] = { -23.9, 23.2, -34.8, 86.0 }; p.wash[3] = { -12.5, 63.7, -27.3, 117.0 }; p.wash[4] = { -4.3, 16.2, -29.5, 66.0 }; p.wash[5] = { -13.4, 13.7, -34.5, 44.0 }; p.wash[6] = { -20.9, 4.8, -36.8, 61.0 }; p.wash[7] = { -23.2, 4.9, -39.4, 61.0 }; p.wash[8] = { -24.7, 5.0, -47.8, 86.0 };
                recipe.stereo_width = 0.15; p.level = 0.0751;
            }
        };

        class Kanjira : public PercussionModelInstrument {
        public:
            Kanjira() : PercussionModelInstrument("Kanjira") {
                auto& p = recipe.perc;
                p.mode_vel = 0.4; p.cutoff_vel_gain = 0.5; p.grain_n = 4; p.grain_span_ms = 60;
                p.grain_shape = 1; p.grain_ms = 10.0; p.grain_hz = 6000.0; p.grain_q = 0.7; p.grain_db = -14.0; p.grain_ring_hz = 4500.0;
                p.grain_ring_hz2 = 7000.0; p.grain_ring_rand = 1.0; p.grain_ring_db = -14.0; p.grain_ring_tau_ms = 200.0; p.f_ref = 330.0;
                p.modes[0] = { 0.628, 0.45, 143.0 }; p.modes[1] = { 1.0, 1.0, 130.0 }; p.modes[2] = { 1.34, 0.268, 102.0 }; p.modes[3] = { 1.441, 0.201, 96.0 }; p.modes[4] = { 1.665, 0.156, 85.0 }; p.modes[5] = { 1.831, 0.134, 78.0 }; p.modes[6] = { 1.98, 0.089, 73.0 }; p.modes[7] = { 2.197, 0.067, 66.0 };
                p.cutoff_hz = 16000.0;
                p.wash_db = 0.0;
                p.wash[0] = { -33.3, 3.8, -46.8, 40.0 }; p.wash[1] = { -28.2, 8.2, -39.8, 65.0 }; p.wash[2] = { -18.3, 55.9, -29.9, 112.0 }; p.wash[3] = { -6.3, 34.1, -28.0, 89.0 }; p.wash[4] = { -8.9, 16.0, -32.3, 50.0 }; p.wash[5] = { -17.8, 8.1, -35.8, 55.0 }; p.wash[6] = { -22.2, 4.9, -37.4, 61.0 }; p.wash[7] = { -24.1, 4.8, -43.6, 61.0 }; p.wash[8] = { -25.1, 5.5, -51.9, 146.0 };
                recipe.stereo_width = 0.15; p.level = 0.0764;
            }
        };

        class SlitDrum : public PercussionModelInstrument {
        public:
            SlitDrum() : PercussionModelInstrument("Slit Drum") {
                auto& p = recipe.perc;
                p.mode_vel = 0.4; p.cutoff_vel_gain = 0.5; p.f_ref = 330.0; p.modes[0] = { 1.0, 1.0, 260.0 }; p.modes[1] = { 2.1, 0.283, 150.0 }; p.modes[2] = { 3.4, 0.142, 100.0 };
                p.cutoff_hz = 16000.0;
                p.wash_db = 0.0;
                p.wash[0] = { -21.8, 6.8, -60.0, 50.0 }; p.wash[1] = { -19.4, 7.1, -48.1, 60.0 }; p.wash[2] = { -10.4, 7.8, -34.5, 120.0 }; p.wash[3] = { -3.4, 10.2, -46.2, 154.0 }; p.wash[4] = { -0.2, 2.4, -46.4, 45.0 }; p.wash[5] = { -4.6, 2.1, -28.3, 55.0 }; p.wash[6] = { -18.1, 2.5, -47.4, 50.0 }; p.wash[7] = { -27.5, 3.7, -58.6, 50.0 }; p.wash[8] = { -27.5, 3.7, -58.6, 50.0 };
                recipe.stereo_width = 0.15; p.level = 0.0743;
            }
        };

        class SleighBells : public PercussionModelInstrument {
        public:
            SleighBells() : PercussionModelInstrument("Sleigh Bells") {
                auto& p = recipe.perc;
                p.grain_n = 36; p.grain_span_ms = 320.0; p.grain_shape = 1; p.grain_ms = 12.0; p.grain_hz = 7500.0; p.grain_q = 0.6; p.grain_db = -8.0;
                p.grain_ring_hz = 4000.0; p.grain_ring_hz2 = 10800.0; p.grain_ring_rand = 1.0; p.grain_ring_db = -4.0; p.grain_ring_tau_ms = 170.0;
                p.f_ref = 200.0; recipe.stereo_width = 0.3; p.level = 0.0749;
            }
        };

    }
}
