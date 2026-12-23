#pragma once
#include "../../core/model_instruments.hpp"

namespace wauvio {
    namespace instruments {
        using namespace wauvio::music;

        class Choir : public VocalModelInstrument {
        public:
            Choir() : VocalModelInstrument("Choir") {
                auto& v = recipe.vocal;
                v.F[0] = 660.0; v.F[1] = 1090.0; v.F[2] = 2440.0; v.F[3] = 3500.0; v.F[4] = 4500.0;
                v.B[0] = 51.52; v.B[1] = 73.6; v.B[2] = 110.0; v.B[3] = 147.0; v.B[4] = 184.0;
                v.A[0] = 0.0; v.A[1] = -5.2; v.A[2] = -19.4; v.A[3] = -17.95; v.A[4] = -34.4;
                v.ensemble_voices = 8; v.ensemble_cents = 20.0; v.ensemble_stagger_ms = 40.0; v.ensemble_drift_cents = 4.0; v.ensemble_formant_scatter = 0.06;
                v.attack_ms = 122.0; v.vib_depth_cents = 20.0; v.formant_scale = 0.93; v.singer_db = 3.0; recipe.stereo_width = 0.45; v.ensemble_vib_spread = 0.15;
                v.level = 0.2518;
                v.cutoff_order = 1.08; v.breath_db = -29.0;
            }
        };

        using VocalEnsemble = Choir;
        class MaleChoir : public VocalModelInstrument {
        public:
            MaleChoir() : VocalModelInstrument("Male Choir") {
                auto& v = recipe.vocal;
                v.F[0] = 730.0; v.F[1] = 1090.0; v.F[2] = 2440.0; v.F[3] = 3500.0; v.F[4] = 4500.0;
                v.B[0] = 51.52; v.B[1] = 73.6; v.B[2] = 110.0; v.B[3] = 147.0; v.B[4] = 184.0;
                v.A[0] = 0.0; v.A[1] = -5.2; v.A[2] = -19.4; v.A[3] = -17.95; v.A[4] = -34.4;
                v.ensemble_voices = 8; v.ensemble_cents = 16.0; v.ensemble_stagger_ms = 35.0; v.ensemble_drift_cents = 4.0; v.ensemble_formant_scatter = 0.05;
                v.attack_ms = 80.0; v.vib_depth_cents = 18.0; v.formant_scale = 0.93; v.singer_hz = 2800.0; v.singer_db = 5.0; recipe.stereo_width = 0.4;
                v.level = 0.2518;
                v.cutoff_order = 1.08; v.breath_db = -29.0;
            }
        };

        class FemaleChoir : public VocalModelInstrument {
        public:
            FemaleChoir() : VocalModelInstrument("Female Choir") {
                auto& v = recipe.vocal;
                v.F[0] = 730.0; v.F[1] = 1090.0; v.F[2] = 2440.0; v.F[3] = 3500.0; v.F[4] = 4500.0;
                v.B[0] = 51.52; v.B[1] = 73.6; v.B[2] = 110.0; v.B[3] = 147.0; v.B[4] = 184.0;
                v.A[0] = 0.0; v.A[1] = -5.2; v.A[2] = -19.4; v.A[3] = -17.95; v.A[4] = -34.4;
                v.ensemble_voices = 8; v.ensemble_cents = 16.0; v.ensemble_stagger_ms = 35.0; v.ensemble_drift_cents = 4.0; v.ensemble_formant_scatter = 0.05;
                v.attack_ms = 80.0; v.vib_depth_cents = 18.0; v.formant_scale = 1.12; v.f1_track = 0.8; v.singer_hz = 3100.0; v.singer_db = 2.0;
                recipe.stereo_width = 0.4; v.level = 0.2127;
                v.cutoff_order = 1.08; v.breath_db = -28.0;
            }
        };

        class ChildrensChoir : public VocalModelInstrument {
        public:
            ChildrensChoir() : VocalModelInstrument("Children's Choir") {
                auto& v = recipe.vocal;
                v.F[0] = 730.0; v.F[1] = 1090.0; v.F[2] = 2440.0; v.F[3] = 3500.0; v.F[4] = 4500.0;
                v.B[0] = 51.52; v.B[1] = 73.6; v.B[2] = 110.0; v.B[3] = 147.0; v.B[4] = 184.0;
                v.A[0] = 0.0; v.A[1] = -5.2; v.A[2] = -19.4; v.A[3] = -17.95; v.A[4] = -34.4;
                v.ensemble_voices = 6; v.ensemble_cents = 14.0; v.ensemble_stagger_ms = 30.0; v.ensemble_drift_cents = 3.0; v.ensemble_formant_scatter = 0.05;
                v.attack_ms = 70.0; v.vib_depth_cents = 8.0; v.formant_scale = 1.3; v.f1_track = 1.0; v.tilt_soft = 2.4; v.tilt_loud = 1.6;
                recipe.stereo_width = 0.35; v.level = 0.2438;
                v.cutoff_order = 1.08; v.breath_db = -27.0;
            }
        };

        class SATBChoir : public VocalModelInstrument {
        public:
            SATBChoir() : VocalModelInstrument("SATB Choir") {
                auto& v = recipe.vocal;
                v.F[0] = 730.0; v.F[1] = 1090.0; v.F[2] = 2440.0; v.F[3] = 3500.0; v.F[4] = 4500.0;
                v.B[0] = 51.52; v.B[1] = 73.6; v.B[2] = 110.0; v.B[3] = 147.0; v.B[4] = 184.0;
                v.A[0] = 0.0; v.A[1] = -5.2; v.A[2] = -19.4; v.A[3] = -17.95; v.A[4] = -34.4;
                v.ensemble_voices = 12; v.ensemble_cents = 24.0; v.ensemble_stagger_ms = 55.0; v.ensemble_drift_cents = 5.0; v.ensemble_formant_scatter = 0.14;
                v.attack_ms = 120.0; v.vib_depth_cents = 20.0; v.formant_scale = 0.95; v.singer_db = 3.0; recipe.stereo_width = 0.55; v.level = 0.2464;
                v.cutoff_order = 1.08; v.breath_db = -29.0;
            }
        };

        class GregorianChoir : public VocalModelInstrument {
        public:
            GregorianChoir() : VocalModelInstrument("Gregorian Choir") {
                auto& v = recipe.vocal;
                v.F[0] = 570.0; v.F[1] = 840.0; v.F[2] = 2410.0; v.F[3] = 3500.0; v.F[4] = 4500.0;
                v.B[0] = 57.06; v.B[1] = 81.52; v.B[2] = 122.0; v.B[3] = 163.0; v.B[4] = 204.0;
                v.A[0] = 0.0; v.A[1] = -7.8; v.A[2] = -18.6; v.A[3] = -21.3; v.A[4] = -35.6;
                v.ensemble_voices = 8; v.ensemble_cents = 10.0; v.ensemble_stagger_ms = 80.0; v.ensemble_drift_cents = 3.0; v.ensemble_formant_scatter = 0.05;
                v.attack_ms = 250.0; v.attack_shape = 1.2; v.release_ms = 600.0; v.vib_depth_cents = 6.0; v.vib_delay_s = 0.6; v.formant_scale = 0.96;
                v.tilt_soft = 2.2; v.tilt_loud = 1.6; v.scoop_cents = 15.0; recipe.stereo_width = 0.6; v.level = 0.3484;
                v.cutoff_order = 1.22; v.breath_db = -30.0;
            }
        };

        class VocalPad : public VocalModelInstrument {
        public:
            VocalPad() : VocalModelInstrument("Vocal Pad") {
                auto& v = recipe.vocal;
                v.F[0] = 730.0; v.F[1] = 1090.0; v.F[2] = 2440.0; v.F[3] = 3500.0; v.F[4] = 4500.0;
                v.B[0] = 72.13; v.B[1] = 103.0; v.B[2] = 155.0; v.B[3] = 206.0; v.B[4] = 258.0;
                v.A[0] = 0.0; v.A[1] = -5.2; v.A[2] = -19.4; v.A[3] = -17.95; v.A[4] = -34.4;
                v.ensemble_voices = 8; v.ensemble_cents = 22.0; v.ensemble_stagger_ms = 100.0; v.ensemble_drift_cents = 6.0; v.ensemble_formant_scatter = 0.05;
                v.attack_ms = 600.0; v.release_ms = 1000.0; v.vib_depth_cents = 8.0; v.vib_delay_s = 1.0; v.formant_scale = 1.05; v.tilt_soft = 2.4;
                v.tilt_loud = 1.8; recipe.stereo_width = 0.55; v.level = 0.3691;
                v.cutoff_order = 1.08; v.breath_db = -28.0;
            }
        };

        class SoloVocal : public VocalModelInstrument {
        public:
            SoloVocal() : VocalModelInstrument("Solo Vocal") {
                auto& v = recipe.vocal;
                v.F[0] = 730.0; v.F[1] = 1090.0; v.F[2] = 2440.0; v.F[3] = 3500.0; v.F[4] = 4500.0;
                v.B[0] = 57.06; v.B[1] = 81.52; v.B[2] = 122.0; v.B[3] = 163.0; v.B[4] = 204.0;
                v.A[0] = 0.0; v.A[1] = -5.8; v.A[2] = -17.6; v.A[3] = -19.3; v.A[4] = -33.6;
                v.formant_scale = 1.05; v.singer_db = 6.0; v.vib_depth_cents = 30.0; v.level = 0.2436;
                v.cutoff_order = 1.22; v.jitter_cents = 2.2; v.shimmer = 0.035; recipe.nuance.motion_db = 1.6;
            }
        };

        class SoloMale : public VocalModelInstrument {
        public:
            SoloMale() : VocalModelInstrument("Solo Male") {
                auto& v = recipe.vocal;
                v.F[0] = 730.0; v.F[1] = 1090.0; v.F[2] = 2440.0; v.F[3] = 3500.0; v.F[4] = 4500.0;
                v.B[0] = 57.06; v.B[1] = 81.52; v.B[2] = 122.0; v.B[3] = 163.0; v.B[4] = 204.0;
                v.A[0] = 0.0; v.A[1] = -5.8; v.A[2] = -17.6; v.A[3] = -19.3; v.A[4] = -33.6;
                v.formant_scale = 0.97; v.singer_hz = 2800.0; v.singer_db = 8.0; v.vib_depth_cents = 28.0; v.level = 0.2518;
                v.cutoff_order = 1.22; v.jitter_cents = 2.2; v.shimmer = 0.035; recipe.nuance.motion_db = 1.6;
            }
        };

        class SoloFemale : public VocalModelInstrument {
        public:
            SoloFemale() : VocalModelInstrument("Solo Female") {
                auto& v = recipe.vocal;
                v.F[0] = 730.0; v.F[1] = 1090.0; v.F[2] = 2440.0; v.F[3] = 3500.0; v.F[4] = 4500.0;
                v.B[0] = 57.06; v.B[1] = 81.52; v.B[2] = 122.0; v.B[3] = 163.0; v.B[4] = 204.0;
                v.A[0] = 0.0; v.A[1] = -5.8; v.A[2] = -17.6; v.A[3] = -19.3; v.A[4] = -33.6;
                v.formant_scale = 1.16; v.f1_track = 0.6; v.singer_hz = 3100.0; v.singer_db = 4.0; v.vib_depth_cents = 32.0; v.level = 0.2510;
                v.cutoff_order = 1.22; v.jitter_cents = 2.2; v.shimmer = 0.035; recipe.nuance.motion_db = 1.6;
            }
        };

        class Soprano : public VocalModelInstrument {
        public:
            Soprano() : VocalModelInstrument("Soprano") {
                auto& v = recipe.vocal;
                v.F[0] = 730.0; v.F[1] = 1090.0; v.F[2] = 2440.0; v.F[3] = 3500.0; v.F[4] = 4500.0;
                v.B[0] = 57.06; v.B[1] = 81.52; v.B[2] = 122.0; v.B[3] = 163.0; v.B[4] = 204.0;
                v.A[0] = 0.0; v.A[1] = -5.8; v.A[2] = -17.6; v.A[3] = -19.3; v.A[4] = -33.6;
                v.formant_scale = 1.2; v.f1_track = 1.0; v.vib_depth_cents = 45.0; v.vib_rate_hz = 6.0; v.attack_ms = 60.0; v.level = 0.2589;
                v.cutoff_order = 1.22; v.jitter_cents = 2.2; v.shimmer = 0.035; recipe.nuance.motion_db = 1.6;
            }
        };

        class Alto : public VocalModelInstrument {
        public:
            Alto() : VocalModelInstrument("Alto") {
                auto& v = recipe.vocal;
                v.F[0] = 730.0; v.F[1] = 1090.0; v.F[2] = 2440.0; v.F[3] = 3500.0; v.F[4] = 4500.0;
                v.B[0] = 57.06; v.B[1] = 81.52; v.B[2] = 122.0; v.B[3] = 163.0; v.B[4] = 204.0;
                v.A[0] = 0.0; v.A[1] = -5.8; v.A[2] = -17.6; v.A[3] = -19.3; v.A[4] = -33.6;
                v.formant_scale = 1.1; v.f1_track = 0.3; v.singer_hz = 3000.0; v.singer_db = 3.0; v.vib_depth_cents = 35.0; v.vib_rate_hz = 5.7;
                v.level = 0.2607;
                v.cutoff_order = 1.22; v.jitter_cents = 2.2; v.shimmer = 0.035; recipe.nuance.motion_db = 1.6;
            }
        };

        class Tenor : public VocalModelInstrument {
        public:
            Tenor() : VocalModelInstrument("Tenor") {
                auto& v = recipe.vocal;
                v.F[0] = 730.0; v.F[1] = 1090.0; v.F[2] = 2440.0; v.F[3] = 3500.0; v.F[4] = 4500.0;
                v.B[0] = 57.06; v.B[1] = 81.52; v.B[2] = 122.0; v.B[3] = 163.0; v.B[4] = 204.0;
                v.A[0] = 0.0; v.A[1] = -5.8; v.A[2] = -17.6; v.A[3] = -19.3; v.A[4] = -33.6;
                v.formant_scale = 1.0; v.singer_hz = 2900.0; v.singer_db = 9.0; v.vib_depth_cents = 32.0; v.level = 0.2449;
                v.cutoff_order = 1.22; v.jitter_cents = 2.2; v.shimmer = 0.035; recipe.nuance.motion_db = 1.6;
            }
        };

        class Baritone : public VocalModelInstrument {
        public:
            Baritone() : VocalModelInstrument("Baritone") {
                auto& v = recipe.vocal;
                v.F[0] = 730.0; v.F[1] = 1090.0; v.F[2] = 2440.0; v.F[3] = 3500.0; v.F[4] = 4500.0;
                v.B[0] = 57.06; v.B[1] = 81.52; v.B[2] = 122.0; v.B[3] = 163.0; v.B[4] = 204.0;
                v.A[0] = 0.0; v.A[1] = -5.8; v.A[2] = -17.6; v.A[3] = -19.3; v.A[4] = -33.6;
                v.formant_scale = 0.94; v.singer_hz = 2700.0; v.singer_db = 9.0; v.vib_depth_cents = 28.0; v.vib_rate_hz = 5.6; v.level = 0.2643;
                v.cutoff_order = 1.22; v.jitter_cents = 2.2; v.shimmer = 0.035; recipe.nuance.motion_db = 1.6;
            }
        };

        class BassVoice : public VocalModelInstrument {
        public:
            BassVoice() : VocalModelInstrument("Bass") {
                auto& v = recipe.vocal;
                v.F[0] = 730.0; v.F[1] = 1090.0; v.F[2] = 2440.0; v.F[3] = 3500.0; v.F[4] = 4500.0;
                v.B[0] = 57.06; v.B[1] = 81.52; v.B[2] = 122.0; v.B[3] = 163.0; v.B[4] = 204.0;
                v.A[0] = 0.0; v.A[1] = -5.8; v.A[2] = -17.6; v.A[3] = -19.3; v.A[4] = -33.6;
                v.formant_scale = 0.88; v.singer_hz = 2500.0; v.singer_db = 7.0; v.vib_depth_cents = 22.0; v.vib_rate_hz = 5.3; v.attack_ms = 70.0;
                v.level = 0.2495;
                v.cutoff_order = 1.22; v.jitter_cents = 2.2; v.shimmer = 0.035; recipe.nuance.motion_db = 1.6;
            }
        };

        class VocalAah : public VocalModelInstrument {
        public:
            VocalAah() : VocalModelInstrument("Vocal Aah") {
                auto& v = recipe.vocal;
                v.F[0] = 730.0; v.F[1] = 1090.0; v.F[2] = 2440.0; v.F[3] = 3500.0; v.F[4] = 4500.0;
                v.B[0] = 57.06; v.B[1] = 81.52; v.B[2] = 122.0; v.B[3] = 163.0; v.B[4] = 204.0;
                v.A[0] = 0.0; v.A[1] = -5.8; v.A[2] = -17.6; v.A[3] = -19.3; v.A[4] = -33.6;
                v.singer_db = 4.0; v.vib_depth_cents = 30.0; v.level = 0.2407;
                v.cutoff_order = 1.22; v.jitter_cents = 2.2; v.shimmer = 0.035; recipe.nuance.motion_db = 1.6;
            }
        };

        using VocalAh = VocalAah;
        class VocalOoh : public VocalModelInstrument {
        public:
            VocalOoh() : VocalModelInstrument("Vocal Ooh") {
                auto& v = recipe.vocal;
                v.F[0] = 292.0; v.F[1] = 895.0; v.F[2] = 2240.0; v.F[3] = 3500.0; v.F[4] = 4500.0;
                v.B[0] = 99.75; v.B[1] = 143.0; v.B[2] = 214.0; v.B[3] = 285.0; v.B[4] = 356.0;
                v.A[0] = 0.0; v.A[1] = -14.0; v.A[2] = -18.0; v.A[3] = -26.0; v.A[4] = -36.0;
                v.tilt_soft = 2.46; v.tilt_loud = 1.66; v.vib_depth_cents = 28.0; v.level = 0.3141;
                v.formant_scale = 1.04; v.breath_db = -30.8; v.attack_ms = 44.95;
            }
        };

        using VocalOo = VocalOoh;
        class VocalEeh : public VocalModelInstrument {
        public:
            VocalEeh() : VocalModelInstrument("Vocal Eeh") {
                auto& v = recipe.vocal;
                v.F[0] = 270.0; v.F[1] = 2290.0; v.F[2] = 3010.0; v.F[3] = 3500.0; v.F[4] = 4500.0;
                v.B[0] = 94.03; v.B[1] = 134.0; v.B[2] = 202.0; v.B[3] = 269.0; v.B[4] = 336.0;
                v.A[0] = 0.0; v.A[1] = -12.0; v.A[2] = -16.0; v.A[3] = -24.0; v.A[4] = -34.0;
                v.singer_db = 3.0; v.vib_depth_cents = 28.0; v.level = 0.3105;
                v.breath_db = -31.0; v.tilt_soft = 1.45; v.tilt_loud = 0.85; v.jitter_cents = 2.2; v.shimmer = 0.035;
            }
        };

        class VocalMmm : public VocalModelInstrument {
        public:
            VocalMmm() : VocalModelInstrument("Vocal Mmm") {
                auto& v = recipe.vocal;
                v.F[0] = 730.0; v.F[1] = 1090.0; v.F[2] = 2440.0; v.F[3] = 3500.0; v.F[4] = 4500.0;
                v.B[0] = 70.0; v.B[1] = 100.0; v.B[2] = 150.0; v.B[3] = 200.0; v.B[4] = 250.0;
                v.A[0] = 0.0; v.A[1] = -7.0; v.A[2] = -14.0; v.A[3] = -22.0; v.A[4] = -32.0;
                v.nasal = true; v.cutoff_hz = 1800.0; v.vib_depth_cents = 24.0; v.breath_db = -42.0; v.level = 0.3035;
                v.jitter_cents = 2.2; v.shimmer = 0.035;
            }
        };

        using VocalMm = VocalMmm;
        class VocalHumming : public VocalModelInstrument {
        public:
            VocalHumming() : VocalModelInstrument("Vocal Humming") {
                auto& v = recipe.vocal;
                v.F[0] = 730.0; v.F[1] = 1090.0; v.F[2] = 2440.0; v.F[3] = 3500.0; v.F[4] = 4500.0;
                v.B[0] = 70.0; v.B[1] = 100.0; v.B[2] = 150.0; v.B[3] = 200.0; v.B[4] = 250.0;
                v.A[0] = 0.0; v.A[1] = -7.0; v.A[2] = -14.0; v.A[3] = -22.0; v.A[4] = -32.0;
                v.nasal = true; v.cutoff_hz = 1500.0; v.vib_depth_cents = 20.0; v.tilt_soft = 2.4; v.tilt_loud = 1.8; v.breath_db = -42.0;
                v.level = 0.3035;
                v.jitter_cents = 2.2; v.shimmer = 0.035;
            }
            StereoBuffer render_note(const wauvio::music::Note& note, int sample_rate = 0) const override {
                wauvio::music::Note n = note;
                if (n.articulation == Articulation::Sustain) n.articulation = Articulation::Humming;
                return VocalInstrument::render_note(n, sample_rate);
            }
        };

        class VocalStaccato : public VocalModelInstrument {
        public:
            VocalStaccato() : VocalModelInstrument("Vocal Staccato") {
                auto& v = recipe.vocal;
                v.F[0] = 730.0; v.F[1] = 1090.0; v.F[2] = 2440.0; v.F[3] = 3500.0; v.F[4] = 4500.0;
                v.B[0] = 57.06; v.B[1] = 81.52; v.B[2] = 122.0; v.B[3] = 163.0; v.B[4] = 204.0;
                v.A[0] = 0.0; v.A[1] = -5.8; v.A[2] = -17.6; v.A[3] = -19.3; v.A[4] = -33.6;
                v.singer_db = 4.0; v.vib_depth_cents = 20.0; v.level = 0.4798;
                v.cutoff_order = 1.22; v.jitter_cents = 2.2; v.shimmer = 0.035; recipe.nuance.motion_db = 1.6;
            }
            StereoBuffer render_note(const wauvio::music::Note& note, int sample_rate = 0) const override {
                wauvio::music::Note n = note;
                if (n.articulation == Articulation::Sustain) n.articulation = Articulation::Staccato;
                return VocalInstrument::render_note(n, sample_rate);
            }
        };

        class Whisper : public VocalModelInstrument {
        public:
            Whisper() : VocalModelInstrument("Whisper") {
                auto& v = recipe.vocal;
                v.F[0] = 730.0; v.F[1] = 1090.0; v.F[2] = 2440.0; v.F[3] = 3500.0; v.F[4] = 4500.0;
                v.B[0] = 70.0; v.B[1] = 100.0; v.B[2] = 150.0; v.B[3] = 200.0; v.B[4] = 250.0;
                v.A[0] = 0.0; v.A[1] = -7.0; v.A[2] = -14.0; v.A[3] = -22.0; v.A[4] = -32.0;
                v.formant_scale = 1.05; v.voicing = 0.06; v.vib_depth_cents = 0.0; v.breath_follow = 0.3; v.attack_ms = 40.0; v.scoop_cents = 0.0;
                v.jitter_cents = 0.0; v.shimmer = 0.0; v.level = 0.0982;
            }
            StereoBuffer render_note(const wauvio::music::Note& note, int sample_rate = 0) const override {
                wauvio::music::Note n = note;
                if (n.articulation == Articulation::Sustain) n.articulation = Articulation::Whisper;
                return VocalInstrument::render_note(n, sample_rate);
            }
        };

        class Breath : public VocalModelInstrument {
        public:
            Breath() : VocalModelInstrument("Breath") {
                auto& v = recipe.vocal;
                v.F[0] = 730.0; v.F[1] = 1090.0; v.F[2] = 2440.0; v.F[3] = 3500.0; v.F[4] = 4500.0;
                v.B[0] = 126.0; v.B[1] = 180.0; v.B[2] = 270.0; v.B[3] = 360.0; v.B[4] = 450.0;
                v.A[0] = 0.0; v.A[1] = -7.0; v.A[2] = -14.0; v.A[3] = -22.0; v.A[4] = -32.0;
                v.formant_scale = 0.9; v.voicing = 0.15; v.vib_depth_cents = 0.0; v.breath_follow = 0.3; v.attack_ms = 80.0; v.scoop_cents = 0.0;
                v.jitter_cents = 0.0; v.shimmer = 0.0; v.level = 0.0993;
            }
            StereoBuffer render_note(const wauvio::music::Note& note, int sample_rate = 0) const override {
                wauvio::music::Note n = note;
                if (n.articulation == Articulation::Sustain) n.articulation = Articulation::Breath;
                return VocalInstrument::render_note(n, sample_rate);
            }
        };

    }
}