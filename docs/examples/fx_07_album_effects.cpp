// Album effects: a softer s on the voice, punchier drums, keys on tape, a shimmering hall, and the whole song on an old record.
#include "wauvio/fx/ext.hpp"
#include "wauvio/vocal/v3.hpp"
using namespace wauvio;

int main() {
    const int sr = global_config().sample_rate;
    const double beat = 60.0 / 80.0;

    vocal::v3::VoiceProfile voice;
    if (!vocal::v3::make_voice("yune", voice)) return 1;      // run it from the Wauvio folder, where the voicebanks are
    vocal::v3::Singer yune(voice);
    const char* words[] = {"し", "ず", "か", "な", "そ", "ら", "の", "ほ", "し"};
    const int   tune[]  = {64, 67, 69, 67, 72, 71, 67, 64, 67};
    for (int i = 0; i < 9; ++i) yune.note_sec(tune[i], beat * (i % 4 == 3 || i == 8 ? 2.5 : 1.0), words[i]);

    instruments::ElectricPiano piano; music::Arrangement keys;
    const std::vector<std::vector<int>> chords = {{53, 57, 60, 64}, {52, 55, 59, 62}, {50, 53, 57, 60}, {48, 55, 59, 64}};
    for (int note = 0; note < 4; ++note) {
        music::Melody line;
        for (const auto& chord : chords) line.push_back({chord[note], beat * 4});
        keys.add(piano, line);
    }

    instruments::StudioKit kit;
    std::vector<std::pair<double, int>> hits;
    for (int b = 0; b < 16; ++b) {
        hits.push_back({b * beat, b % 2 ? 38 : 36});
        hits.push_back({b * beat, 42}); hits.push_back({(b + 0.5) * beat, 42});
    }

    fx::Mixer mix(sr);
    size_t iVoice = mix.add_source({"yune",  yune.render_stereo(sr), 0.0, 1.0f});
    size_t iKeys  = mix.add_source({"keys",  keys.render(), 0.0, 0.5f});
    size_t iDrums = mix.add_source({"drums", kit.render_pattern(hits, 16 * beat, music::Dynamics::mf), 0.0, 0.5f});

    mix.insert(iVoice).add<fx::DeEsser>();                        // only acts while she sings s, sh or ts
    auto& tape = mix.insert(iKeys).add<fx::Tape>();
    tape.wow_cents = 10.0;                                        // how far the pitch drifts
    auto& hit = mix.insert(iDrums).add<fx::TransientShaper>();
    hit.attack_db = 5.0; hit.sustain_db = -6.0;                   // harder and shorter

    size_t hall = mix.add_bus("shimmer");
    mix.bus(hall).add<fx::ShimmerReverb>().mix = 1.0;             // 100% wet on a bus
    mix.send(iVoice, hall, 0.35);
    mix.send(iKeys,  hall, 0.3);

    mix.master().add<fx::Vinyl>();                                // before the mastering, so the loudness target stays right
    mix.set_mastering(fx::master_for_genre("lofi"));
    fx::write_wav(mix.render(), "fx_07_album_effects.wav");
}
