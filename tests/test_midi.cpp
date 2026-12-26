// MIDI files in and out, and Melovio projects.
#include "check.hpp"
#include "wauvio/compose/midi.hpp"
#include "wauvio/fx/ext.hpp"
#include "wauvio/melovio.hpp"
#include "wauvio/midi.hpp"
#include "wauvio/score.hpp"

#include <fstream>
#include <vector>

using namespace wauvio;
namespace mvp = wauvio::melovio;   // plain `melovio` would also name the global file-format namespace

namespace {
    void channel_setup_applies_across_tracks() {
        // Format 1: one track sets program 56 and pan hard left on channel 0, another plays on it.
        const std::vector<unsigned char> bytes = {
            'M','T','h','d', 0,0,0,6, 0,1, 0,2, 1,0xE0,
            'M','T','r','k', 0,0,0,11, 0,0xC0,56, 0,0xB0,10,0, 0,0xFF,0x2F,0,
            'M','T','r','k', 0,0,0,13, 0,0x90,60,100, 0x83,0x60,0x80,60,0, 0,0xFF,0x2F,0 };
        const std::string path = temp_file("setup.mid");
        std::ofstream(path, std::ios::binary).write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
        const auto music = midi::track::load_midi(path);
        CHECK(music.parts.size() == 1);
        if (!music.parts.empty()) CHECK(music.parts[0].gm_program == 56);
        const auto audio = midi::track::render_to_buffer(music);
        CHECK(peak(audio.L) > 0.05 && peak(audio.R) < 0.001);
        std::filesystem::remove(path);
    }

    void instruments_survive_saving() {
        music::Arrangement a;
        a.add(std::make_shared<instruments::Trumpet>(), { { 60, 0.5 } });
        a.add(std::make_shared<instruments::SoloViolin>(), { { 64, 0.5 } });
        const std::string path = temp_file("save.mid");
        midi::track::save_midi(a, path);
        const auto music = midi::track::load_midi(path);
        CHECK(music.parts.size() == 2);
        if (music.parts.size() == 2) CHECK(music.parts[0].gm_program == 56 && music.parts[1].gm_program == 40);
        std::filesystem::remove(path);
    }

    using Bytes = std::vector<uint8_t>;

    /// One event `ticks` after the last (480 a quarter, 960 a second).
    void after(Bytes& track, int ticks, const Bytes& event) {
        if (ticks > 127) track.push_back(static_cast<uint8_t>(0x80 | (ticks >> 7)));
        track.push_back(static_cast<uint8_t>(ticks & 0x7F));
        track.insert(track.end(), event.begin(), event.end());
    }

    midi::track::MidiMusic load_tracks(const std::vector<Bytes>& tracks, const midi::track::LoadOptions& options = {}) {
        Bytes f = { 'M','T','h','d', 0,0,0,6, 0,1, 0, static_cast<uint8_t>(tracks.size()), 1,0xE0 };
        for (const Bytes& t : tracks) {
            const size_t n = t.size() + 4;
            for (int c : std::initializer_list<int>{ 'M','T','r','k', 0, 0, static_cast<int>(n >> 8), static_cast<int>(n & 255) }) f.push_back(static_cast<uint8_t>(c));
            f.insert(f.end(), t.begin(), t.end());
            f.insert(f.end(), { 0, 0xFF, 0x2F, 0 });
        }
        const std::string path = temp_file("events.mid");
        std::ofstream(path, std::ios::binary).write(reinterpret_cast<const char*>(f.data()), static_cast<std::streamsize>(f.size()));
        auto music = midi::track::load_midi(path, options);
        std::filesystem::remove(path);
        return music;
    }

    void ports_have_their_own_channels() {
        // More than 16 channels: a file puts tracks on ports (meta 0x21), and channel 0 of port 1 is another instrument
        Bytes tracks[2];
        for (int port = 0; port < 2; ++port) {
            Bytes& t = tracks[port];
            after(t, 0, { 0xFF, 0x21, 1, static_cast<uint8_t>(port) }); after(t, 0, { 0xC0, static_cast<uint8_t>(port ? 38 : 73) });
            after(t, 0, { 0xB0, 7, static_cast<uint8_t>(port ? 50 : 100) }); after(t, 0, { 0x90, 60, 100 }); after(t, 480, { 0x80, 60, 0 });
        }
        const auto music = load_tracks({ tracks[0], tracks[1] });
        CHECK(music.parts.size() == 2);
        if (music.parts.size() == 2) {
            CHECK(music.parts[0].gm_program == 73 && music.parts[1].gm_program == 38);
            CHECK(near(music.parts[0].notes[0].volume, 100 / 127.0) && near(music.parts[1].notes[0].volume, 50 / 127.0));
        }
        // a track sets up a channel it never plays: the program of the track that plays it stays
        Bytes piano; after(piano, 0, { 0xC0, 0 }); after(piano, 0, { 0x90, 60, 100 }); after(piano, 480, { 0x80, 60, 0 });
        Bytes pad; after(pad, 0, { 0xC1, 88 }); after(pad, 0, { 0xC0, 95 }); after(pad, 0, { 0x91, 60, 100 }); after(pad, 480, { 0x81, 60, 0 });
        const auto shared = load_tracks({ piano, pad });
        CHECK(shared.parts.size() == 2 && shared.parts[0].gm_program == 0 && shared.parts[1].gm_program == 88);
    }

    void a_setup_track_counts() {
        // volume, pan, expression and bend range from a track that plays nothing, while the playing track picks its program
        Bytes setup;
        for (const Bytes& e : { Bytes{ 0xB0, 0, 5 }, { 0xC0, 95 }, { 0xB0, 7, 40 }, { 0xB0, 10, 1 }, { 0xB0, 11, 60 }, { 0xB0, 101, 0 }, { 0xB0, 100, 0 }, { 0xB0, 6, 12 } }) after(setup, 0, e);
        for (bool own_volume : { false, true })
            for (bool setup_first : { true, false }) {
                Bytes t; after(t, 0, { 0xC0, 48 });
                if (own_volume) after(t, 0, { 0xB0, 7, 90 });
                after(t, 0, { 0xE0, 127, 127 }); after(t, 0, { 0x90, 60, 100 }); after(t, 480, { 0x80, 60, 0 });
                const auto music = load_tracks(setup_first ? std::vector<Bytes>{ setup, t } : std::vector<Bytes>{ t, setup });
                CHECK(music.parts.size() == 1);
                const auto& n = music.parts.at(0).notes.at(0);
                CHECK(music.parts[0].gm_program == 48 && music.parts[0].bank_msb == 0);
                CHECK(near(n.volume, (own_volume ? 90 : 40) / 127.0) && near(n.pan, -1.0) && near(n.expression, 60 / 127.0));
                if (setup_first) CHECK(near(n.pitch_bend_semitones, 12.0, 0.01));
            }
    }

    double energy(const Buffer& b, double from, double to) {
        double e = 0.0;
        for (size_t i = static_cast<size_t>(from * 44100); i < std::min(b.size(), static_cast<size_t>(to * 44100)); ++i) e += static_cast<double>(b[i]) * b[i];
        return 10.0 * std::log10(e / ((to - from) * 44100) + 1e-12);
    }

    StereoBuffer first_part(const midi::track::MidiMusic& m) { return m.render_part(0, 44100, m.total_samples(44100)); }

    void every_velocity_counts() {
        Bytes t;
        for (int v = 1; v <= 127; ++v) { after(t, 0, { 0x90, 60, static_cast<uint8_t>(v) }); after(t, 10, { 0x80, 60, 0 }); }
        auto music = load_tracks({ t });
        const std::string path = temp_file("velocities.mid");
        midi::track::save_midi(music, path);
        const auto again = midi::track::load_midi(path);
        std::filesystem::remove(path);
        CHECK(again.parts.size() == 1 && again.parts[0].notes.size() == 127);
        double before = 0.0;
        for (size_t i = 0; i < 127 && i < music.parts[0].notes.size(); ++i) {
            const auto& n = music.parts[0].notes[i];
            const double v = music::dynamics_to_velocity(n.dyn) * n.strength;
            CHECK(v > before && near(v, (i + 1) / 127.0, 0.004));
            CHECK(n.expression == 1.0);                          // saved as velocity, not as controller messages
            CHECK(near(again.parts[0].notes[i].strength, n.strength) && again.parts[0].notes[i].dyn == n.dyn);
            before = v;
        }
        // drums too: hit harder, never quieter
        double last = -200.0;
        for (int v = 20; v <= 127; v += 3) {
            Bytes d; after(d, 0, { 0x99, 38, static_cast<uint8_t>(v) }); after(d, 100, { 0x89, 38, 0 });
            const double e = energy(first_part(load_tracks({ d })).L, 0.0, 0.5);
            CHECK(e > last);
            last = e;
        }
    }

    void volume_is_a_fader() {
        for (int program : { 16, 6, 0 }) {   // organ and harpsichord barely follow how hard they are played
            double level[2];
            for (int k = 0; k < 2; ++k) {
                Bytes t; after(t, 0, { 0xC0, static_cast<uint8_t>(program) }); after(t, 0, { 0xB0, 7, static_cast<uint8_t>(k ? 32 : 127) });
                after(t, 0, { 0x90, 60, 100 }); after(t, 960, { 0x80, 60, 0 });
                level[k] = energy(first_part(load_tracks({ t })).L, 0.0, 1.0);
            }
            CHECK(near(level[0] - level[1], 23.94, 0.1));   // 40 log10(127 / 32), the General MIDI curve
        }
    }

    void controllers_move_held_notes() {
        for (int controller : { 7, 11 }) {
            Bytes t; after(t, 0, { 0xC0, 48 }); after(t, 0, { 0x90, 60, 100 });
            for (int i = 1; i <= 40; ++i) after(t, 48, { 0xB0, static_cast<uint8_t>(controller), static_cast<uint8_t>(127 - 3 * i) });
            after(t, 48, { 0x80, 60, 0 });
            auto music = load_tracks({ t });
            const auto a = first_part(music);
            CHECK(energy(a.L, 0.6, 0.9) - energy(a.L, 1.7, 1.9) > 8.0);
            const std::string path = temp_file("fade.mid");
            midi::track::save_midi(music, path);
            const auto b = first_part(midi::track::load_midi(path));
            std::filesystem::remove(path);
            for (double at : { 0.5, 1.0, 1.5 }) CHECK(near(energy(a.L, at, at + 0.2), energy(b.L, at, at + 0.2), 0.5));
        }
        // a jump happens when it is sent, not gradually from the start of the note
        Bytes t; after(t, 0, { 0x90, 60, 100 }); after(t, 960, { 0xE0, 0, 96 }); after(t, 0, { 0xB0, 11, 20 }); after(t, 960, { 0x80, 60, 0 });
        const auto music = load_tracks({ t });
        const auto& n = music.parts[0].notes[0];
        CHECK(near(midi::track::detail::curve_at(n.pitch_bend_curve, 0.95), 0.0) && near(midi::track::detail::curve_at(n.pitch_bend_curve, 1.0), 1.0));
        CHECK(near(n.expression * midi::track::detail::curve_at(n.level_curve, 0.95), 1.0) && near(n.expression * midi::track::detail::curve_at(n.level_curve, 1.0), 20.0 / 127.0));
        CHECK(n.expression > 0.5 && n.expression < 0.65);        // played as strongly as it is on average
        // messages in the same tick as the note are its starting point, not a move
        Bytes s; after(s, 0, { 0xB0, 11, 64 }); after(s, 0, { 0x90, 60, 100 }); after(s, 960, { 0x80, 60, 0 });
        CHECK(load_tracks({ s }).parts[0].notes[0].level_curve.empty());
    }

    void breath_control_from_notation_programs() {
        // velocity 80 with CC 2 at 80: a notation program, its CC 2 is the level. CC 2 unrelated to velocity: ignored, as before
        for (int start : { 80, 20 }) {
            Bytes t; after(t, 0, { 0xB0, 2, static_cast<uint8_t>(start) }); after(t, 0, { 0x90, 60, 80 });
            for (int i = 1; i <= 20; ++i) after(t, 48, { 0xB0, 2, static_cast<uint8_t>(start - i / 2) });
            after(t, 0, { 0x80, 60, 0 });
            const auto n = load_tracks({ t }).parts[0].notes[0];
            CHECK(n.level_curve.empty() == (start == 20));
            const double velocity = music::dynamics_to_velocity(n.dyn) * n.strength * n.expression;
            CHECK(near(velocity, (start == 80 ? 75.0 : 80.0) / 127.0, 0.03));
        }
    }

    double played_velocity(const midi::track::ResolvedNote& n) { return music::dynamics_to_velocity(n.dyn) * n.strength * n.expression * 127.0; }

    void breath_control_ends_with_a_reset() {
        Bytes t; after(t, 0, { 0xB0, 2, 80 }); after(t, 0, { 0x90, 60, 80 }); after(t, 240, { 0xB0, 121, 0 }); after(t, 240, { 0x80, 60, 0 });
        after(t, 0, { 0x90, 62, 50 }); after(t, 480, { 0x80, 62, 0 });
        after(t, 0, { 0xB0, 2, 70 }); after(t, 0, { 0xB0, 11, 64 }); after(t, 0, { 0x90, 64, 70 }); after(t, 480, { 0x80, 64, 0 });
        const auto notes = load_tracks({ t }).parts.at(0).notes;
        CHECK(notes.size() == 3);
        CHECK(near(played_velocity(notes[0]), 80, 0.5) && notes[0].level_curve.empty());   // held over the reset
        CHECK(near(played_velocity(notes[1]), 50, 0.5));
        CHECK(near(played_velocity(notes[2]), 70 * 64 / 127.0, 0.5));                      // breath and expression together
    }

    void breath_control_is_judged_by_channel() {
        Bytes t; after(t, 0, { 0xB0, 2, 64 }); after(t, 0, { 0x90, 60, 64 }); after(t, 480, { 0x80, 60, 0 });
        after(t, 0, { 0xB1, 2, 0 }); after(t, 0, { 0x91, 60, 100 }); after(t, 480, { 0x81, 60, 0 });
        const auto music = load_tracks({ t });
        CHECK(music.parts.size() == 2);
        CHECK(near(played_velocity(music.parts.at(0).notes.at(0)), 64, 0.5) && near(played_velocity(music.parts.at(1).notes.at(0)), 100, 0.5));
    }

    void reset_and_all_notes_off() {
        Bytes t; after(t, 0, { 0xB0, 64, 127 }); after(t, 0, { 0x90, 60, 100 }); after(t, 100, { 0x80, 60, 0 });
        after(t, 380, { 0xB0, 120, 0 }); after(t, 9600, { 0xB0, 64, 0 });
        CHECK(near(load_tracks({ t }).parts[0].notes[0].dur, 0.5, 1e-3));
        Bytes u; after(u, 0, { 0x90, 60, 100 }); after(u, 480, { 0xB0, 123, 0 }); after(u, 9600, { 0x80, 60, 0 });
        CHECK(near(load_tracks({ u }).parts[0].notes[0].dur, 0.5, 1e-3));
        Bytes w; after(w, 0, { 0xB0, 11, 40 }); after(w, 0, { 0xE0, 0, 96 }); after(w, 0, { 0xB0, 121, 0 }); after(w, 0, { 0x90, 60, 100 }); after(w, 480, { 0x80, 60, 0 });
        const auto reset = load_tracks({ w });
        CHECK(reset.parts[0].notes[0].expression == 1.0 && reset.parts[0].notes[0].pitch_bend_semitones == 0.0);
        // NRPN data is not the bend range, even after the bend range was set
        Bytes r; for (Bytes cc : std::vector<Bytes>{ { 0xB0, 101, 0 }, { 0xB0, 100, 0 }, { 0xB0, 6, 2 }, { 0xB0, 99, 1 }, { 0xB0, 98, 8 }, { 0xB0, 6, 64 }, { 0xE0, 0, 96 }, { 0x90, 60, 100 } }) after(r, 0, cc);
        after(r, 480, { 0x80, 60, 0 });
        CHECK(near(load_tracks({ r }).parts[0].notes[0].pitch_bend_semitones, 1.0));
    }

    void a_closed_hat_stops_an_open_one() {
        Bytes open, closed, both;
        after(open, 0, { 0x99, 46, 100 });   after(open, 120, { 0x89, 46, 0 });
        after(closed, 240, { 0x99, 42, 1 }); after(closed, 60, { 0x89, 42, 0 });
        after(both, 0, { 0x99, 46, 100 }); after(both, 120, { 0x89, 46, 0 }); after(both, 120, { 0x99, 42, 1 }); after(both, 60, { 0x89, 42, 0 });
        const double free_ring = energy(midi::track::render_to_buffer(load_tracks({ open })).L, 0.35, 0.5);
        CHECK(energy(first_part(load_tracks({ open, closed })).L, 0.35, 0.5) < -100.0);
        CHECK(energy(midi::track::render_to_buffer(load_tracks({ both })).L, 0.35, 0.5) < free_ring - 10.0);
    }

    void kits_fill_in_missing_drums() {
        const auto with_kit = [](int note, std::shared_ptr<music::DrumKit> kit) {
            Bytes t; after(t, 0, { 0x99, static_cast<uint8_t>(note), 100 }); after(t, 240, { 0x89, static_cast<uint8_t>(note), 0 });
            auto music = load_tracks({ t });
            music.set_drum_kit(0, kit);
            return first_part(music).L;
        };
        const auto rock = std::make_shared<instruments::RockKit>();
        CHECK(!rock->has(57) && !rock->has(56));
        CHECK(peak(with_kit(57, rock)) > 0.01);
        CHECK(near(energy(with_kit(44, rock), 0.0, 0.1), energy(with_kit(42, rock), 0.0, 0.1), 1.5));   // pedal hat: the kit's own closed hat
        CHECK(peak(with_kit(56, rock)) > 0.01);                  // cowbell: General MIDI sound
        CHECK(!rock->has(57) && !rock->has(56));                 // the kit itself stays as it was
        auto quiet = std::make_shared<instruments::RockKit>();
        quiet->map(56, nullptr);
        CHECK(peak(with_kit(56, quiet)) == 0.0);                 // left out on purpose
    }

    void hats_on_another_port_ring_on() {
        const auto tail = [](int port) {
            Bytes open, closed;
            after(open, 0, { 0x99, 46, 100 }); after(open, 960, { 0x89, 46, 0 });
            after(closed, 0, { 0xFF, 0x21, 1, static_cast<uint8_t>(port) }); after(closed, 240, { 0x99, 42, 100 }); after(closed, 100, { 0x89, 42, 0 });
            const auto b = load_tracks({ open, closed }).render_part(0, 44100, 44100).L;
            return peak(Buffer(b.begin() + 13230, b.end()));
        };
        CHECK(tail(0) == 0.0 && tail(1) > 0.001);
    }

    void filled_in_drums_keep_their_level() {
        Bytes t; after(t, 0, { 0x99, 42, 100 }); after(t, 480, { 0x89, 42, 0 });
        for (bool balance : { true, false }) {
            midi::track::LoadOptions o; o.resolver.set_balance(balance);
            auto music = load_tracks({ t }, o);
            const double from_file = energy(first_part(music).L, 0.0, 0.5);
            auto kit = std::make_shared<music::DrumKit>("kick only"); kit->map(36, midi::make_gm_percussion_instrument(36));
            music.set_drum_kit(0, kit);
            CHECK(near(energy(first_part(music).L, 0.0, 0.5), from_file, 0.01));
        }
    }

    void stems_do_not_clip() {
        for (int notes : { 1, 8 }) {
            Bytes t, soft;
            for (int k = 0; k < notes; ++k) after(t, 0, { 0x90, static_cast<uint8_t>(36 + 4 * k), 127 });
            for (int k = 0; k < notes; ++k) after(t, k == 0 ? 480 : 0, { 0x80, static_cast<uint8_t>(36 + 4 * k), 0 });
            after(soft, 0, { 0x91, 60, 60 }); after(soft, 480, { 0x81, 60, 0 });
            const auto music = load_tracks({ t, soft });
            RenderOptions o; o.bit_depth = 24; o.watermark_enabled = false;
            const std::string dir = temp_file("stems");
            const auto files = midi::track::render_stems(music, dir, o);
            const auto mix = midi::track::render_to_buffer(music, o);
            CHECK(files.size() == 2);
            const auto a = fx::read_wav(files[0]).channels, b = fx::read_wav(files[1]).channels;
            std::filesystem::remove_all(dir);
            const double loud = std::max(peak(first_part(music).L), peak(first_part(music).R));
            const double gain = loud > 0.95 ? 0.95 / loud : 1.0;
            CHECK((notes == 8) == (gain < 1.0));
            CHECK(peak(a[0]) < 0.951 && peak(a[1]) < 0.951);
            double off = 0.0;
            for (size_t i = 0; i < mix.size() && i < a[0].size(); ++i) off = std::max(off, std::fabs(a[0][i] + b[0][i] - gain * mix.L[i]));
            CHECK(off < 1e-5);                                   // the stems still add up to the song
        }
    }

    void other_paths_keep_velocities() {
        for (const char* name : { "AcousticGrandPiano", "Rock Kit" }) {
            double last = -200.0;
            for (float velocity : { 0.50f, 0.54f, 0.58f, 0.62f }) {
                mvp::Document doc;
                mvp::Track track;
                track.type = 2;
                track.midi.instrument_name = name;
                track.midi.notes.push_back({ 0.0, 0.4, 36, velocity });
                doc.tracks.push_back(track);
                const double e = energy(mvp::render_mvp(doc, 44100).L, 0.0, 0.4);
                CHECK(e > last + 0.05);
                last = e;
            }
        }
        const music::Note quiet = music::Note::from_hz(440.0, 1.0, 0.57);
        CHECK(quiet.expression <= 1.0 && near(music::dynamics_to_velocity(quiet.dynamics) * quiet.expression, 0.57));
        compose::ComposedSong song;
        music::Note soft(60, 0.5); soft.expression = 0.5;
        song.arrangement.add(std::make_shared<instruments::AcousticGrandPiano>(), { soft });
        const std::string path = temp_file("compose.mid");
        compose::save_midi(song, path);
        const auto n = midi::track::load_midi(path).parts.at(0).notes.at(0);
        std::filesystem::remove(path);
        CHECK(near(music::dynamics_to_velocity(n.dyn) * n.strength, 0.33, 0.005));
    }

    void a_ringing_end_fades() {
        Bytes t; after(t, 0, { 0x99, 49, 120 }); after(t, 120, { 0x89, 49, 0 });
        const auto b = midi::track::render_to_buffer(load_tracks({ t })).L;
        CHECK(peak(Buffer(b.end() - 100, b.end())) < 1e-3 * peak(b));
    }

    void padded_tracks_load() {
        for (int padding : { 1, 4 }) {
            Bytes t; after(t, 0, { 0x90, 60, 100 }); after(t, 480, { 0x80, 60, 0 });
            after(t, 0, { 0xFF, 0x2F, 0 });
            t.insert(t.end(), static_cast<size_t>(padding), 0);
            CHECK(load_tracks({ t }).parts.at(0).notes.size() == 1);
        }
    }

    void swells_follow_the_genre_tempo() {
        Bytes t; after(t, 0, { 0xB0, 11, 20 }); after(t, 0, { 0x90, 60, 100 });
        after(t, 240, { 0xB0, 11, 120 }); after(t, 240, { 0x80, 60, 0 });
        auto music = load_tracks({ t });
        const double before = music.parts.at(0).notes.at(0).level_curve.back().first;
        const auto punk = midi::genre::presets::punk();
        music.setGenre(punk);
        CHECK(near(music.parts.at(0).notes.at(0).level_curve.back().first, before / punk->base->tempo_scale));
    }

    void long_scenes_fit_in_a_melovio_project() {
        const auto sc = score::parse("tempo 60\nscene \"rainy street at night\"\ntrack a : Flute {\n [C4/1]*15\n}\n");
        const std::string path = temp_file("scene.mvp");
        score::export_mvp(sc, path, 44100);
        const auto back = ::melovio::format::loadMvpDocument(path);
        CHECK(back && !back.value().embedded_assets.empty() && back.value().embedded_assets[0].left.size() > 50 * 44100);
        std::filesystem::remove(path);
    }

    void melovio_midi_tracks_sound() {
        for (const char* name : { "AcousticGrandPiano", "Kit808", "no such instrument" }) {
            mvp::Document doc;
            mvp::Track track;
            track.type = 2;
            track.midi.instrument_name = name;
            track.midi.notes.push_back({ 0.0, 0.4, 36, 0.8f });
            doc.tracks.push_back(track);
            CHECK(peak(mvp::render_mvp(doc, 44100).L) > 0.01);
        }
    }
}

int main() {
    channel_setup_applies_across_tracks();
    ports_have_their_own_channels();
    a_setup_track_counts();
    instruments_survive_saving();
    every_velocity_counts();
    volume_is_a_fader();
    controllers_move_held_notes();
    breath_control_from_notation_programs();
    breath_control_ends_with_a_reset();
    breath_control_is_judged_by_channel();
    reset_and_all_notes_off();
    a_closed_hat_stops_an_open_one();
    kits_fill_in_missing_drums();
    hats_on_another_port_ring_on();
    filled_in_drums_keep_their_level();
    stems_do_not_clip();
    other_paths_keep_velocities();
    a_ringing_end_fades();
    padded_tracks_load();
    swells_follow_the_genre_tempo();
    long_scenes_fit_in_a_melovio_project();
    melovio_midi_tracks_sound();
    return finish();
}
