// A vocoder: Yune sings the words, the strings play the notes, and the strings end up saying the words.
#include "wauvio/fx/ext.hpp"
#include "wauvio/vocal/v3.hpp"
using namespace wauvio;

int main() {
    const int sr = global_config().sample_rate;

    // The voice stays on one low note: the melody comes from the strings, and a low voice gives clearer vowels.
    vocal::v3::VoiceProfile voice;
    if (!vocal::v3::make_voice("yune", voice)) return 1;      // run it from the Wauvio folder, where the voicebanks are
    vocal::v3::Singer yune(voice);
    const char* words[] = {"し", "ず", "か", "な", "う", "み"};
    yune.rest_sec(0.5);
    for (int i = 0; i < 6; ++i) yune.note_sec(57, i == 5 ? 2.0 : 0.5, words[i]);

    instruments::StringEnsemble strings; music::Arrangement a;
    a.add(strings, {{69, 1.0}, {69, 0.5}, {67, 0.5}, {64, 0.5}, {66, 0.5}, {67, 2.2}});
    a.add(strings, {{52, 3.0}, {48, 2.2}});
    a.add(strings, {{59, 3.0}, {55, 2.2}});

    fx::Mixer mix(sr);
    size_t iStrings = mix.add_source({"strings", a.render(), 0.0, 1.0f});
    size_t iVoice   = mix.add_source({"yune", yune.render_stereo(sr), 0.0, 0.0f});   // gain 0: only heard through the strings

    fx::Vocoder v;                     // the defaults are tuned for clear words
    v.mix = 0.9;                       // a little of the plain strings underneath
    mix.vocode(iStrings, iVoice, v);

    size_t hall = mix.add_bus("hall");
    mix.bus(hall).add<fx::FdnReverb>().mix = 1.0;
    mix.send(iStrings, hall, 0.2);
    mix.set_mastering(fx::master_for_genre("ambient"));
    fx::write_wav(mix.render(), "fx_06_vocoder.wav");
}
