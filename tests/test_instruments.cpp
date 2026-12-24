// Modeled instruments: repeated notes differ but stay repeatable, notes end the way the real ones do, and every instrument sounds.
#include "check.hpp"
#include "wauvio/ext.hpp"
#include "wauvio/ext/core/builtin_registry.hpp"

#include <atomic>
#include <thread>
#include <vector>

using namespace wauvio;
using music::Note;

namespace {
    constexpr int sr = 22050;

    StereoBuffer play(const char* name, Note n) {
        return instruments::ensure_builtin_instruments_registered().create_instrument(name)->render_note(n, sr);
    }

    /// Loudest sample between two times.
    double level(const Buffer& b, double from, double to) {
        const size_t first = std::min(b.size(), static_cast<size_t>(from * sr)), last = std::min(b.size(), static_cast<size_t>(to * sr));
        return peak(Buffer(b.begin() + static_cast<std::ptrdiff_t>(first), b.begin() + static_cast<std::ptrdiff_t>(last)));
    }

    void takes_differ_but_repeat() {
        for (const char* name : { "Trumpet", "SoloViolin", "AcousticGuitar", "Marimba", "Snare" }) {
            Note n(57, 0.5);
            const Buffer plain = play(name, n).L, plain_again = play(name, n).L;
            n.take = 1; const Buffer first = play(name, n).L, first_again = play(name, n).L;
            n.take = 2; const Buffer second = play(name, n).L;
            CHECK(plain == plain_again);
            CHECK(first == first_again);
            CHECK(first != second);
            CHECK(std::fabs(20.0 * std::log10(peak(first) / peak(second))) < 6.0);
        }
    }

    void tracks_number_their_takes() {
        music::Arrangement song;
        song.add(std::make_shared<instruments::Marimba>(), { { 60, 0.5 }, { 60, 0.5 } });
        RenderOptions opts;
        opts.sample_rate = sr; opts.normalize = false;
        const Buffer out = music::render_to_buffer(song, opts).L;
        const size_t half = sr / 2, look = sr / 20;
        double apart = 0.0;
        for (size_t i = 0; i < look; ++i) apart = std::max(apart, static_cast<double>(std::fabs(out[i] - out[half + i])));
        CHECK(apart > 1e-3);
    }

    void struck_notes_ring_past_their_end() {
        for (const char* name : { "Harp", "TubularBells", "CrashCymbal" }) {
            const Buffer b = play(name, Note(72, 0.3)).L;
            CHECK(b.size() > static_cast<size_t>(0.6 * sr));
            CHECK(level(b, 0.4, 0.5) > 0.02 * peak(b));
            CHECK(level(b, static_cast<double>(b.size()) / sr - 0.01, 1e9) < 0.01 * peak(b));    // faded, not cut
        }
        // A piano damper stops the string soon after the key comes up.
        const Buffer piano = play("AcousticGrandPiano", Note(60, 0.3)).L;
        CHECK(level(piano, 0.32, 0.36) > 0.02 * peak(piano));
        CHECK(level(piano, 0.8, 1e9) < 0.02 * peak(piano));
    }

    void blown_notes_reach_their_written_end() {
        for (const char* name : { "Trumpet", "Flute", "SoloCello", "PipeOrgan" }) {
            const Buffer b = play(name, Note(60, 1.0)).L;
            CHECK(level(b, 0.94, 1.0) > 0.35 * level(b, 0.4, 0.8));
            CHECK(level(b, static_cast<double>(b.size()) / sr - 0.005, 1e9) < 0.05 * peak(b));
        }
    }

    void chords_keep_their_tails() {
        const auto harp = instruments::ensure_builtin_instruments_registered().create_instrument("Harp");
        const auto chord = harp->play_chord(music::Chord({ 60, 64, 67 }, 0.3), sr).audio;
        CHECK(chord.size() > static_cast<size_t>(0.6 * sr));
        CHECK(level(chord.L, 0.4, 0.5) > 0.02 * peak(chord.L));
    }

    void world_instruments_play_in_tune() {
        for (const char* name : { "Erhu", "Sitar", "Koto", "Bansuri", "Duduk", "Sheng", "Kalimba", "Handpan", "Timpani", "GlassHarmonica" }) {
            const Buffer b = play(name, Note(57, 1.0)).L;    // A3: 220 Hz
            const Buffer part(b.begin() + sr / 4, b.begin() + sr);
            const auto near_harmonic = [&](double ratio) {
                double best = 0.0;
                for (int h = 1; h <= 4; ++h) best = std::max(best, tone_level(part, 220.0 * h * ratio, sr));
                return best;
            };
            CHECK(near_harmonic(1.0) > 2.0 * near_harmonic(std::exp2(0.5 / 12.0)));
            CHECK(near_harmonic(1.0) > 2.0 * near_harmonic(std::exp2(-0.5 / 12.0)));
        }
    }

    /// How much a hit lingers: loudness from 0.25 to 0.4 s against the first 50 ms.
    double boom(const music::Instrument& drum) {
        const Buffer b = drum.render_note(Note(36, 0.4), sr).L;
        return level(b, 0.25, 0.4) / level(b, 0.0, 0.05);
    }

    void acoustic_drums_are_not_drum_machines() {
        using namespace instruments;
        const auto washed = [](const music::DrumKit& kit, int note) {
            return std::dynamic_pointer_cast<music::ModeledInstrument>(kit.get(note))->recipe.perc.wash_db > -90.0;
        };
        for (int note : { 36, 38, 42, 46, 49, 51 }) {
            CHECK(washed(JazzKit(), note));
            CHECK(washed(RockKit(), note));
            CHECK(washed(StudioKit(), note));
            CHECK(!washed(Kit909(), note));
            CHECK(!washed(VintageKit(), note));
        }
        for (int note : { 36, 38, 42, 46 }) {
            CHECK(!washed(Kit808(), note));
            CHECK(!washed(TrapKit(), note));
            CHECK(!washed(ElectronicKit(), note));
            CHECK(!washed(LoFiKit(), note));
        }
        CHECK(boom(Kick()) < 0.5 * boom(*machine::kick()));

        // a crash is loud at once, instead of swelling up
        const Buffer crash = play("CrashCymbal", Note(60, 0.4)).L;
        CHECK(level(crash, 0.0, 0.03) > 0.6 * peak(crash));
    }

    void paired_drums_are_high_and_low() {
        const instruments::LatinKit latin; const instruments::RockKit rock;
        const auto pitch = [](const music::DrumKit& kit, int note) {
            return std::dynamic_pointer_cast<music::ModeledInstrument>(kit.get(note))->recipe.perc.f_ref;
        };
        CHECK(pitch(latin, 60) > pitch(latin, 61));   // bongos
        CHECK(pitch(latin, 63) > pitch(latin, 64));   // congas
        CHECK(pitch(latin, 65) > pitch(latin, 66));   // timbales
        CHECK(pitch(latin, 67) > pitch(latin, 68));   // agogos
        CHECK(pitch(rock, 47) > pitch(rock, 45) && pitch(rock, 45) > pitch(rock, 43) && pitch(rock, 43) > pitch(rock, 41));   // toms
    }

    /// Loudest harmonics 2 to 8 against the fundamental.
    double overtones(const music::Instrument& piano, int midi, music::Dynamics dyn) {
        const Buffer b = piano.render_note(Note(midi, 0.8, dyn), sr).L;
        const Buffer part(b.begin() + sr / 10, b.begin() + sr / 2);
        const double f = theory::midi_to_freq(midi);
        double most = 0.0;
        for (int h = 2; h <= 8; ++h) most = std::max(most, tone_level(part, f * h, sr));
        return most / tone_level(part, f, sr);
    }

    void electric_pianos_bark() {
        const instruments::RhodesMarkI rhodes;
        CHECK(overtones(rhodes, 40, music::Dynamics::ff) > 1.5 * overtones(rhodes, 40, music::Dynamics::pp));
        CHECK(overtones(rhodes, 40, music::Dynamics::mf) > 1.5 * overtones(rhodes, 76, music::Dynamics::mf));
    }

    /// Tines and reeds are struck, not plucked: soft notes are round, the bell of the tine is there, and the body follows it.
    void electric_pianos_are_not_strings() {
        const instruments::RhodesMarkI rhodes;
        const instruments::TineGuitar guitar;
        CHECK(overtones(rhodes, 60, music::Dynamics::mf) < 0.7 * overtones(guitar, 60, music::Dynamics::mf));
        const double f = theory::midi_to_freq(60);
        auto start = [&](const music::Instrument& i) { const Buffer b = i.render_note(Note(60, 1.0), sr).L; return Buffer(b.begin(), b.begin() + sr / 5); };
        const Buffer tine = start(rhodes), string = start(guitar);
        CHECK(tone_level(tine, 6.27 * f, sr) > 0.05 * tone_level(tine, f, sr));
        CHECK(tone_level(tine, 6.27 * f, sr) > 3.0 * tone_level(string, 6.27 * f, sr));
    }

    void machine_hats_do_not_whistle() {
        const auto hat = instruments::machine::closed_hat();
        Buffer pattern(4 * 44100, 0.0f);
        for (uint32_t k = 0; k < 28; ++k) {
            Note n(42, 0.07); n.take = k + 1;
            const Buffer b = hat->render_note(n, 44100).L;
            CHECK(b[0] == 0.0f);
            for (size_t i = 0, at = k * 6300; i < b.size() && at + i < pattern.size(); ++i) pattern[at + i] += b[i];
        }
        pattern.resize(2 * 44100);
        std::vector<double> levels;
        for (double f = 7000.0; f < 13000.0; f += 4.0) levels.push_back(tone_level(pattern, f, 44100));
        std::sort(levels.begin(), levels.end());
        CHECK(levels.back() < 25.0 * levels[levels.size() / 2]);   // it was about 70 times when every hit had the same tones
    }

    void long_releases_ring_past_the_note() {
        for (const char* name : { "SynthPad", "AtmosphericSynth", "Drone" }) {
            const Buffer b = play(name, Note(60, 1.0)).L;
            CHECK(level(b, 1.005, 1.02) > 0.3 * level(b, 0.98, 1.0));
            CHECK(level(b, static_cast<double>(b.size()) / sr - 0.005, 1e9) < 0.02 * peak(b));   // and fade out by themselves
        }
        CHECK(play("SynthPad", Note(60, 4.0)).size() == static_cast<size_t>(4 * sr));   // the release fits: nothing changes
    }

    void paired_oscillators_are_in_tune() {
        for (const char* name : { "SupersawLead", "ReeseBass", "SweepPad" }) {
            const Buffer b = play(name, Note(72, 3.0)).L;
            const Buffer held(b.begin() + sr / 2, b.begin() + 2 * sr);
            double best = 0.0, at = -99.0;
            for (double cents = -30.0; cents <= 30.0; cents += 1.0) {
                const double l = tone_level(held, theory::midi_to_freq(72) * std::exp2(cents / 1200.0), sr);
                if (l > best) { best = l; at = cents; }
            }
            CHECK(std::fabs(at) <= 4.0);
        }
    }

    void loud_bells_are_not_cut_flat() {
        for (const char* name : { "TubularBells", "Kalimba", "SteelPan" }) {
            const Buffer b = play(name, Note(60, 1.0, music::Dynamics::ff)).L;
            const double top = peak(b);
            CHECK(std::count_if(b.begin(), b.end(), [&](float x) { return std::fabs(x) > 0.99999 * top; }) < 10);
        }
    }

    void bowed_metal_keeps_sounding() {
        for (const char* name : { "BowedCymbal", "BowedGong" }) {
            const Buffer b = play(name, Note(60, 3.0)).L;
            CHECK(level(b, 0.0, 0.1) < 0.3 * level(b, 1.5, 2.5));    // speaks slowly
            CHECK(level(b, 2.6, 3.0) > 0.4 * level(b, 1.5, 2.5));    // lasts as long as the bow moves
            CHECK(level(b, 3.2, 3.6) > 0.02 * level(b, 1.5, 2.5));   // and rings on
            const double tone = std::string(name) == "BowedCymbal" ? 1046.0 : 246.4;
            const Buffer middle(b.begin() + sr, b.begin() + 2 * sr);
            double sings = 0.0;
            for (double cents = -40.0; cents <= 40.0; cents += 2.0) sings = std::max(sings, tone_level(middle, tone * std::exp2(cents / 1200.0), sr));
            CHECK(sings > 0.1 * peak(middle));                       // a tone, not only a hiss
        }
    }

    void every_instrument_sounds() {
        auto& registry = instruments::ensure_builtin_instruments_registered();
        std::vector<std::string> names;
        for (const auto& e : registry.all_instruments()) names.push_back(e.id);
        CHECK(names.size() > 400);
        std::atomic<size_t> next{ 0 };
        std::vector<int> ok(names.size(), 0);
        std::vector<std::thread> pool;
        for (unsigned t = 0; t < std::max(1u, std::thread::hardware_concurrency()); ++t)
            pool.emplace_back([&] {
                for (size_t i; (i = next++) < names.size();) {
                    Note n(60, 0.4); n.take = 3;
                    const StereoBuffer b = registry.create_instrument(names[i])->render_note(n, sr);
                    bool finite = b.size() >= static_cast<size_t>(0.39 * sr);
                    for (size_t k = 0; k < b.size(); ++k) finite = finite && std::isfinite(b.L[k]) && std::isfinite(b.R[k]);
                    const double p = std::max(peak(b.L), peak(b.R));
                    ok[i] = finite && p > 0.005 && p < 1.5;
                }
            });
        for (auto& t : pool) t.join();
        for (size_t i = 0; i < names.size(); ++i) {
            if (!ok[i]) std::printf("  %s\n", names[i].c_str());
            CHECK(ok[i]);
        }
    }
}

int main() {
    takes_differ_but_repeat();
    tracks_number_their_takes();
    struck_notes_ring_past_their_end();
    blown_notes_reach_their_written_end();
    chords_keep_their_tails();
    world_instruments_play_in_tune();
    acoustic_drums_are_not_drum_machines();
    paired_drums_are_high_and_low();
    electric_pianos_bark();
    electric_pianos_are_not_strings();
    machine_hats_do_not_whistle();
    long_releases_ring_past_the_note();
    paired_oscillators_are_in_tune();
    loud_bells_are_not_cut_flat();
    bowed_metal_keeps_sounding();
    every_instrument_sounds();
    return finish();
}
