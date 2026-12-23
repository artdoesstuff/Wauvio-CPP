#pragma once
#include "../../core/model_instruments.hpp"

namespace wauvio {
    namespace instruments {
        // Drum-machine sounds: hats and cymbals made of steady tones, long booming kicks. The 808, 909, Trap, Electronic, Vintage and Lo-Fi kits
        // are built from these; the plain classes (Kick, Snare, ClosedHiHat...) are the acoustic ones.
        namespace machine {
            using Drum = std::shared_ptr<wauvio::music::PercussionModelInstrument>;

            inline Drum kick() {
                auto d = std::make_shared<wauvio::music::PercussionModelInstrument>("Kick");
                auto& p = d->recipe.perc;
                p.click_db = -14.0; p.click_hz = 2500.0; p.click_ms = 3.0; p.mode_vel = 0.4; p.cutoff_vel_gain = 0.5; p.f_ref = 92.0; p.modes[0] = { 0.628, 1.0, 286.0 }; p.modes[1] = { 1.0, 0.5, 260.0 }; p.modes[2] = { 1.34, 0.2, 204.4 }; p.modes[3] = { 1.441, 0.2, 192.2 }; p.modes[4] = { 1.665, 0.12, 169.7 }; p.modes[5] = { 1.831, 0.08, 156.2 }; p.modes[6] = { 1.98, 0.05, 145.7 }; p.modes[7] = { 2.197, 0.03, 132.8 };
                p.pitch_drop = 0.35; p.drop_ms = 35.0; p.cutoff_hz = 2500.0; d->recipe.stereo_width = 0.05; p.level = 0.09;
                return d;
            }

            inline Drum snare() {
                auto d = std::make_shared<wauvio::music::PercussionModelInstrument>("Snare");
                auto& p = d->recipe.perc;
                p.click_db = -16.0; p.click_hz = 4000.0; p.click_ms = 1.5; p.mode_vel = 0.4; p.cutoff_vel_gain = 0.5; p.f_ref = 190.0; p.modes[0] = { 0.628, 0.2, 176.0 }; p.modes[1] = { 1.0, 1.0, 160.0 }; p.modes[2] = { 1.34, 0.6, 122.5 }; p.modes[3] = { 1.441, 0.45, 114.5 }; p.modes[4] = { 1.665, 0.35, 100.1 }; p.modes[5] = { 1.831, 0.3, 91.5 }; p.modes[6] = { 1.98, 0.2, 85.0 }; p.modes[7] = { 2.197, 0.15, 77.0 };
                p.cutoff_hz = 9000.0; p.rim_noise_gain = 1.4; p.noise[0] = { 5500.0, 0.5, -4.0, 140, 0.5, 0.0 };
                p.noise[1] = { 2200.0, 0.8, -12.0, 112.0, 0.5, 0.0 };
                p.level = 0.0793;
                return d;
            }

            inline Drum closed_hat() {
                auto d = std::make_shared<wauvio::music::PercussionModelInstrument>("Closed Hi-Hat");
                auto& p = d->recipe.perc;
                p.dense_n = 40; p.dense_lo_hz = 3000; p.dense_hi_hz = 14000; p.dense_tilt = 0.0; p.dense_tau_ms = 55; p.dense_tau_hf = 0.2;
                p.dense_seed = 3; p.bloom_ms = 0.0; p.dense_jitter = 0.9; p.dense_level = 1.0; p.f_ref = 3000.0; p.click_db = -10.0; p.click_hz = 8000.0;
                p.click_ms = 1.0; d->recipe.stereo_width = 0.15; p.mode_vel = 0.6; p.level = 0.0715;
                return d;
            }

            inline Drum open_hat() {
                auto d = std::make_shared<wauvio::music::PercussionModelInstrument>("Open Hi-Hat");
                auto& p = d->recipe.perc;
                p.dense_n = 40; p.dense_lo_hz = 3000; p.dense_hi_hz = 14000; p.dense_tilt = 0.0; p.dense_tau_ms = 450; p.dense_tau_hf = 0.3;
                p.dense_seed = 3; p.bloom_ms = 20.0; p.dense_jitter = 0.9; p.dense_level = 1.0; p.f_ref = 3000.0; p.click_db = -12.0; p.click_hz = 8000.0;
                p.click_ms = 1.0; d->recipe.stereo_width = 0.3; p.mode_vel = 0.6; p.level = 0.09;
                return d;
            }

            inline Drum crash() {
                auto d = std::make_shared<wauvio::music::PercussionModelInstrument>("Crash Cymbal");
                auto& p = d->recipe.perc;
                p.dense_n = 56; p.dense_lo_hz = 500; p.dense_hi_hz = 14000; p.dense_tilt = 0.4; p.dense_tau_ms = 1600; p.dense_tau_hf = 0.6;
                p.dense_seed = 7; p.bloom_ms = 120.0; p.dense_jitter = 0.7; p.dense_level = 1.0; p.f_ref = 1000.0; p.click_db = -10.0; p.click_hz = 7000.0;
                p.click_ms = 2.0; d->recipe.stereo_width = 0.4; p.mode_vel = 0.6; p.level = 0.09;
                return d;
            }

            inline Drum ride() {
                auto d = std::make_shared<wauvio::music::PercussionModelInstrument>("Ride Cymbal");
                auto& p = d->recipe.perc;
                p.dense_n = 40; p.dense_lo_hz = 900; p.dense_hi_hz = 12000; p.dense_tilt = 0.4; p.dense_tau_ms = 1100; p.dense_tau_hf = 0.6;
                p.dense_seed = 11; p.bloom_ms = 60.0; p.dense_jitter = 0.7; p.dense_level = 0.6; p.f_ref = 2000.0; p.modes[0] = { 1.0, 1.0, 300.0 }; p.modes[1] = { 1.9, 0.6, 250.0 }; p.modes[2] = { 3.1, 0.4, 200.0 };
                p.click_db = -8.0; p.click_hz = 5500.0; p.click_ms = 2.0; d->recipe.stereo_width = 0.35; p.mode_vel = 0.5; p.level = 0.09;
                return d;
            }

            inline Drum tom() {
                auto d = std::make_shared<wauvio::music::PercussionModelInstrument>("Tom");
                auto& p = d->recipe.perc;
                p.click_db = -20.0; p.click_hz = 3000.0; p.click_ms = 2.0; p.mode_vel = 0.4; p.cutoff_vel_gain = 0.5; p.f_ref = 150.0; p.modes[0] = { 0.628, 0.45, 385.0 }; p.modes[1] = { 1.0, 1.0, 350.0 }; p.modes[2] = { 1.34, 0.6, 282.7 }; p.modes[3] = { 1.441, 0.45, 267.4 }; p.modes[4] = { 1.665, 0.35, 238.8 }; p.modes[5] = { 1.831, 0.3, 221.3 }; p.modes[6] = { 1.98, 0.2, 207.6 }; p.modes[7] = { 2.197, 0.15, 190.4 };
                p.pitch_drop = 0.06; p.drop_ms = 45.0; p.cutoff_hz = 4500.0; p.level = 0.09;
                return d;
            }

            inline Drum floor_tom() {
                auto d = std::make_shared<wauvio::music::PercussionModelInstrument>("Floor Tom");
                auto& p = d->recipe.perc;
                p.click_db = -20.0; p.click_hz = 3000.0; p.click_ms = 2.0; p.mode_vel = 0.4; p.cutoff_vel_gain = 0.5; p.f_ref = 90.0; p.modes[0] = { 0.628, 0.45, 495.0 }; p.modes[1] = { 1.0, 1.0, 450.0 }; p.modes[2] = { 1.34, 0.6, 363.5 }; p.modes[3] = { 1.441, 0.45, 343.9 }; p.modes[4] = { 1.665, 0.35, 307.1 }; p.modes[5] = { 1.831, 0.3, 284.5 }; p.modes[6] = { 1.98, 0.2, 266.9 }; p.modes[7] = { 2.197, 0.15, 244.8 };
                p.pitch_drop = 0.08; p.drop_ms = 55.0; p.cutoff_hz = 3000.0; p.level = 0.09;
                return d;
            }

            inline Drum rimshot() {
                auto d = std::make_shared<wauvio::music::PercussionModelInstrument>("Rimshot");
                auto& p = d->recipe.perc;
                p.click_db = -4.0; p.click_hz = 4500.0; p.click_ms = 3.0; p.mode_vel = 0.4; p.cutoff_vel_gain = 0.5; p.f_ref = 900.0; p.modes[0] = { 1.0, 1.0, 18.0 }; p.modes[1] = { 1.8, 0.7, 12.0 }; p.modes[2] = { 2.9, 0.5, 9.0 }; p.modes[3] = { 0.21, 0.5, 70.0 }; p.modes[4] = { 0.33, 0.35, 55.0 };
                p.cutoff_hz = 9000.0; p.level = 0.0715;
                return d;
            }

            inline Drum cowbell() {
                auto d = std::make_shared<wauvio::music::PercussionModelInstrument>("Cowbell");
                auto& p = d->recipe.perc;
                p.click_db = -14.0; p.click_hz = 2500.0; p.click_ms = 2.0; p.mode_vel = 0.4; p.cutoff_vel_gain = 0.5; p.f_ref = 560.0; p.modes[0] = { 1.0, 1.0, 220.0 }; p.modes[1] = { 1.51, 0.8, 120.0 }; p.modes[2] = { 2.6, 0.3, 60.0 }; p.modes[3] = { 3.9, 0.15, 40.0 };
                p.cutoff_hz = 6000.0; p.level = 0.09;
                return d;
            }

            inline Drum claves() {
                auto d = std::make_shared<wauvio::music::PercussionModelInstrument>("Claves");
                auto& p = d->recipe.perc;
                p.click_db = -12.0; p.click_hz = 4500.0; p.click_ms = 1.5; p.mode_vel = 0.4; p.cutoff_vel_gain = 0.5; p.f_ref = 2500.0; p.modes[0] = { 1.0, 1.0, 70.0 }; p.modes[1] = { 2.4, 0.3, 35.0 }; p.modes[2] = { 4.2, 0.15, 20.0 };
                p.cutoff_hz = 7000.0; p.level = 0.09;
                return d;
            }
        }
    }
}
