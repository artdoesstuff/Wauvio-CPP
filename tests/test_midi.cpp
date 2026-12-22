// MIDI files in and out, and Melovio projects.
#include "check.hpp"
#include "wauvio/melovio.hpp"
#include "wauvio/midi.hpp"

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
    instruments_survive_saving();
    melovio_midi_tracks_sound();
    return finish();
}
