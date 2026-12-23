#pragma once
#include "../../core/model_instruments.hpp"
#include "orchestral.hpp"
#include "machine.hpp"
#include "latin.hpp"
#include "tuned.hpp"

namespace wauvio {
    namespace instruments {
        using namespace wauvio::music;

        // Acoustic drums as they are chosen and tuned for a style: a jazz kit is small and open, a rock kit big, deep and roomy.
        namespace kit_piece {
            // the same drum tuned higher or lower
            template <class T> std::shared_ptr<T> tuned(double ratio) { auto d = std::make_shared<T>(); d->recipe.perc.f_ref *= ratio; return d; }
            // the same drum louder or softer. Alone, every instrument plays about equally loud; in a kit the kick leads and the hats sit behind the snare.
            template <class T> std::shared_ptr<T> mixed(double db, std::shared_ptr<T> d = std::make_shared<T>()) { d->recipe.gain *= std::pow(10.0, db / 20.0); return d; }
            // the same drum with a hand resting on the skin
            template <class T> std::shared_ptr<T> muted(double ratio) {
                auto d = tuned<T>(ratio);
                for (auto& m : d->recipe.perc.modes) m.tau_ms *= 0.4;
                for (auto& w : d->recipe.perc.wash) w.tail_db -= 8.0;
                return d;
            }

            inline std::shared_ptr<Kick> jazz_kick() {
                auto d = std::make_shared<Kick>(); auto& p = d->recipe.perc;
                p.f_ref = 62.6; p.pitch_drop = 0.14; p.drop_ms = 12.0; for (auto& m : p.modes) m = {};
                p.modes[0] = { 1.0, 1.6, 40.0 };
                p.wash[0] = { -15.0, 32.9, -30.7, 204.0 }; p.wash[1] = { -13.0, 29.0, -27.0, 94.0 }; p.wash[2] = { -9.9, 20.3, -25.4, 50.0 }; p.wash[3] = { -15.3, 19.3, -32.7, 56.0 }; p.wash[4] = { -19.7, 24.8, -39.8, 40.0 }; p.wash[5] = { -18.0, 20.8, -46.1, 122.0 }; p.wash[6] = { -32.3, 11.9, -52.8, 50.0 }; p.wash[7] = { -46.4, 5.5, -53.8, 50.0 }; p.wash[8] = { -60.0, 3.0, -50.2, 50.0 };
                p.level = 0.08;
                return d;
            }

            inline std::shared_ptr<Snare> jazz_snare() {
                auto d = std::make_shared<Snare>(); auto& p = d->recipe.perc;
                p.f_ref = 190.0; p.pitch_drop = 0.024; p.drop_ms = 20.0; for (auto& m : p.modes) m = {};
                p.modes[0] = { 1.0, 0.754, 33.0 }; p.modes[1] = { 1.48, 1.6, 26.0 }; p.modes[2] = { 2.05, 0.506, 55.0 }; p.modes[3] = { 2.6, 0.067, 24.0 }; p.modes[4] = { 3.5, 0.064, 90.0 }; p.modes[5] = { 4.4, 0.345, 69.0 };
                p.wash[0] = { -27.1, 21.7, -50.9, 60.0 }; p.wash[1] = { -20.1, 20.1, -38.1, 50.0 }; p.wash[2] = { -13.0, 25.2, -24.7, 101.0 }; p.wash[3] = { -10.2, 37.0, -25.0, 102.0 }; p.wash[4] = { -8.9, 49.4, -24.8, 84.0 }; p.wash[5] = { -4.1, 37.2, -20.4, 68.0 }; p.wash[6] = { -6.2, 37.9, -15.6, 50.0 }; p.wash[7] = { -32.5, 120.0, -34.1, 50.0 }; p.wash[8] = { -58.3, 59.8, -44.2, 94.0 };
                p.level = 0.075;
                return d;
            }

            inline std::shared_ptr<Kick> rock_kick() {
                auto d = std::make_shared<Kick>(); auto& p = d->recipe.perc;
                p.f_ref = 60.0; p.pitch_drop = 0.104; p.drop_ms = 12.0; for (auto& m : p.modes) m = {};
                p.modes[0] = { 1.0, 0.295, 109.0 }; p.modes[1] = { 1.59, 0.5, 96.0 };
                p.wash[0] = { -26.4, 3.0, -21.8, 160.0 }; p.wash[1] = { -25.8, 6.0, -23.0, 92.0 }; p.wash[2] = { -24.1, 5.9, -30.4, 40.0 }; p.wash[3] = { -22.3, 6.2, -30.7, 95.0 }; p.wash[4] = { -19.9, 7.8, -29.6, 106.0 }; p.wash[5] = { -17.7, 7.3, -26.4, 91.0 }; p.wash[6] = { -16.5, 6.8, -22.7, 79.0 }; p.wash[7] = { -32.6, 3.8, -44.2, 64.0 }; p.wash[8] = { -48.5, 3.5, -60.0, 50.0 };
                p.level = 0.1;
                return d;
            }

            inline std::shared_ptr<Snare> rock_snare() {
                auto d = std::make_shared<Snare>(); auto& p = d->recipe.perc;
                p.f_ref = 190.0; p.pitch_drop = 0.091; p.drop_ms = 24.0; for (auto& m : p.modes) m = {};
                p.modes[0] = { 1.0, 0.791, 96.0 }; p.modes[1] = { 1.48, 0.33, 115.0 }; p.modes[2] = { 2.05, 0.4, 105.0 }; p.modes[3] = { 2.6, 0.171, 55.0 }; p.modes[4] = { 3.5, 0.078, 45.0 }; p.modes[5] = { 4.4, 0.107, 50.0 };
                p.wash[0] = { -14.2, 18.3, -34.1, 198.0 }; p.wash[1] = { -13.0, 15.4, -27.9, 180.0 }; p.wash[2] = { -13.0, 12.7, -21.1, 45.0 }; p.wash[3] = { -10.4, 14.5, -13.9, 135.0 }; p.wash[4] = { -6.1, 16.2, -7.7, 129.0 }; p.wash[5] = { -2.9, 13.8, -6.1, 126.0 }; p.wash[6] = { -11.1, 9.8, -2.7, 101.0 }; p.wash[7] = { -24.2, 6.2, -28.4, 84.0 }; p.wash[8] = { -37.6, 3.8, -55.3, 68.0 };
                p.level = 0.085;
                return d;
            }
        }

        class JazzKit : public DrumKit {
        public:
            JazzKit() : DrumKit("Jazz Kit") {
                map(36, kit_piece::mixed(4.0, kit_piece::jazz_kick()));
                map(38, kit_piece::jazz_snare());
                map(40, std::make_shared<Rimshot>());
                map(42, kit_piece::mixed<ClosedHiHat>(-6.0));
                map(46, kit_piece::mixed<OpenHiHat>(-6.0));
                map(49, std::make_shared<CrashCymbal>());
                map(51, kit_piece::mixed<RideCymbal>(-4.5));
                map(53, kit_piece::mixed<RideBell>(-4.0));
                map(45, kit_piece::mixed(1.5, kit_piece::tuned<Tom>(1.3)));
                map(41, kit_piece::mixed(1.5, kit_piece::tuned<FloorTom>(1.25)));
            }
        };

        class RockKit : public DrumKit {
        public:
            RockKit() : DrumKit("Rock Kit") {
                map(36, kit_piece::mixed(3.5, kit_piece::rock_kick()));
                map(38, kit_piece::rock_snare());
                map(40, std::make_shared<Rimshot>());
                map(42, kit_piece::mixed<ClosedHiHat>(-6.0));
                map(46, kit_piece::mixed<OpenHiHat>(-6.0));
                map(49, std::make_shared<CrashCymbal>());
                map(51, kit_piece::mixed<RideCymbal>(-4.5));
                map(45, kit_piece::mixed<Tom>(1.5));
                map(47, kit_piece::mixed(1.5, kit_piece::tuned<Tom>(1.25)));
                map(41, kit_piece::mixed<FloorTom>(1.5));
                map(43, kit_piece::mixed(1.5, kit_piece::tuned<FloorTom>(1.18)));
                map(52, std::make_shared<ChinaCymbal>());
                map(55, std::make_shared<SplashCymbal>());
            }
        };

        class StudioKit : public DrumKit {
        public:
            StudioKit() : DrumKit("Studio Kit") {
                map(36, kit_piece::mixed<Kick>(4.5));
                map(38, std::make_shared<Snare>());
                map(40, std::make_shared<ConcertSnare>());
                map(42, kit_piece::mixed<ClosedHiHat>(-6.0));
                map(46, kit_piece::mixed<OpenHiHat>(-6.0));
                map(49, std::make_shared<CrashCymbal>());
                map(51, kit_piece::mixed<RideCymbal>(-4.5));
                map(45, kit_piece::mixed<Tom>(1.5));
                map(41, kit_piece::mixed<FloorTom>(1.5));
                map(56, std::make_shared<Cowbell>());
                map(54, std::make_shared<Tambourine>());
            }
        };

        class VintageKit : public DrumKit {
        public:
            VintageKit() : DrumKit("Vintage Kit") {
                auto kick = machine::kick();
                kick->recipe.filter_cutoff = 180.0; kick->recipe.noise_mix = 0.12;
                kick->recipe.perc.cutoff_hz = 1200.0; kick->recipe.perc.click_db = -18.0;
                map(36, kick);
                auto snare = machine::snare();
                snare->recipe.filter_cutoff = 2600.0;
                snare->recipe.perc.cutoff_hz = 4500.0;
                map(38, snare);
                map(42, machine::closed_hat());
                map(46, machine::open_hat());
                map(49, machine::crash());
                map(51, machine::ride());
                map(45, machine::tom());
                map(41, machine::floor_tom());
            }
        };

        class ElectronicKit : public DrumKit {
        public:
            ElectronicKit() : DrumKit("Electronic Kit") {
                auto kick = machine::kick();
                kick->recipe.filter_cutoff = 320.0; kick->recipe.pitch_attack_cents = -2400.0;
                kick->recipe.perc.pitch_drop = 0.75; kick->recipe.perc.drop_ms = 25.0; kick->recipe.perc.cutoff_hz = 3200.0;
                map(36, kick);
                auto snare = machine::snare();
                snare->recipe.filter_cutoff = 5200.0; snare->recipe.pink_noise = false;
                snare->recipe.perc.cutoff_hz = 7500.0; snare->recipe.perc.noise[0].hz = 6500.0;
                map(38, snare);
                map(42, machine::closed_hat());
                map(46, machine::open_hat());
                map(49, machine::crash());
                map(39, machine::claves());
                map(37, machine::rimshot());
            }
        };

        class IndustrialKit : public DrumKit {
        public:
            IndustrialKit() : DrumKit("Industrial Kit") {
                map(36, std::make_shared<ConcertBassDrum>());
                map(38, std::make_shared<BrakeDrum>());
                map(42, std::make_shared<Anvil>());
                map(46, std::make_shared<Ratchet>());
                map(49, std::make_shared<ThunderSheet>());
                map(56, std::make_shared<Whip>());
            }
        };

        class OrchestralPercussionKit : public DrumKit {
        public:
            OrchestralPercussionKit() : DrumKit("Orchestral Percussion Kit") {
                map(35, std::make_shared<ConcertBassDrum>());
                map(36, std::make_shared<ConcertBassDrum>());
                map(38, std::make_shared<ConcertSnare>());
                map(49, std::make_shared<SuspendedCymbal>());
                map(52, std::make_shared<TamTam>());
                map(56, std::make_shared<Cowbell>());
                map(59, std::make_shared<RideCymbal>());
                map(60, std::make_shared<Bongo>());
                map(76, std::make_shared<Woodblock>());
                map(80, std::make_shared<Triangle>());
            }
        };

        class LoFiKit : public DrumKit {
        public:
            LoFiKit() : DrumKit("Lo-Fi Kit") {
                auto kick = machine::kick();
                kick->recipe.filter_cutoff = 140.0; kick->recipe.pitch_instability = 6.0;
                kick->recipe.perc.cutoff_hz = 800.0; kick->recipe.perc.f_ref = 78.0;
                map(36, kick);
                auto snare = machine::snare();
                snare->recipe.filter_cutoff = 2200.0; snare->recipe.pitch_instability = 8.0;
                snare->recipe.perc.cutoff_hz = 3200.0;
                map(38, snare);
                auto hat = machine::closed_hat();
                hat->recipe.filter_cutoff = 6000.0; hat->recipe.perc.cutoff_hz = 6000.0;
                map(42, hat);
                map(46, machine::open_hat());
            }
        };

        class Kit808 : public DrumKit {
        public:
            Kit808() : DrumKit("808 Kit") {
                auto kick = machine::kick();
                kick->recipe.fixed_pitch_hz = 45.0; kick->recipe.envelope.decay = 0.6;
                kick->recipe.pitch_attack_cents = -1800.0;
                kick->recipe.perc.f_ref = 72.0; kick->recipe.perc.modes[0].tau_ms = 600.0; kick->recipe.perc.modes[1].tau_ms = 420.0;
                kick->recipe.perc.pitch_drop = 0.65; kick->recipe.perc.drop_ms = 30.0;
                map(36, kick);
                auto snare = machine::snare();
                snare->recipe.filter_cutoff = 4000.0; snare->recipe.perc.cutoff_hz = 5500.0;
                map(38, snare);
                map(42, machine::closed_hat());
                map(46, machine::open_hat());
                map(39, machine::claves());
                map(56, machine::cowbell());
            }
        };

        class Kit909 : public DrumKit {
        public:
            Kit909() : DrumKit("909 Kit") {
                auto kick = machine::kick();
                kick->recipe.fixed_pitch_hz = 60.0; kick->recipe.envelope.decay = 0.32;
                kick->recipe.pitch_attack_cents = -1400.0;
                kick->recipe.perc.f_ref = 95.5; kick->recipe.perc.modes[0].tau_ms = 320.0;
                kick->recipe.perc.pitch_drop = 0.55; kick->recipe.perc.drop_ms = 22.0;
                map(36, kick);
                auto snare = machine::snare();
                snare->recipe.filter_cutoff = 4800.0; snare->recipe.noise_mix = 0.7;
                snare->recipe.perc.cutoff_hz = 6500.0; snare->recipe.perc.noise[0].db = -1.5;
                map(38, snare);
                map(42, machine::closed_hat());
                map(46, machine::open_hat());
                map(49, machine::crash());
                map(51, machine::ride());
            }
        };

    }
}