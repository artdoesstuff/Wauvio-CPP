// Hum a tune, type the Japanese lyrics, and Yune sings them with your timing, slides, vibrato and dynamics.
// Usage: ./vocal_10_sing_a_hum hum.wav [voice-id-or-file.wvc]
#include "wauvio/vocal/v3.hpp"
#include "wauvio/fx/core/fx_io.hpp"
#include <cstdio>
using namespace wauvio;
using namespace wauvio::vocal::v3;

int main(int argc, char** argv) {
    if (argc < 2) { std::printf("usage: %s hum.wav [voice]\n", argv[0]); return 0; }

    // 1. Listen: which notes, when, how loud, and the exact pitch in between.
    const fx::AudioData recording = fx::read_wav(argv[1]);
    const analyze::HumTake take = analyze::transcribe_hum(recording.to_stereo(), recording.sample_rate);

    // 2. Sing. One line of lyrics per breath of the hum.
    VoiceProfile voice; std::string err;
    Singer s;
    if (make_voice(argc > 2 ? argv[2] : "yune", voice, &err)) s.set_profile(voice);   // set the voice BEFORE adding notes

    HumOptions options;
    options.tune = 1.0f;        // 1 = land in tune, 0 = exactly the pitch you hummed
    options.dynamics = 0.7f;    // how much of your loud and soft is kept
    const HumFit fit = sing_hum(s, take, "さくらのはなが\nちるよるに", options);

    for (size_t i = 0; i < take.notes.size(); ++i)
        std::printf("%6.2f s  %s\n", take.notes[i].start_sec, fit.lyrics[i].c_str());
    for (const std::string& warning : fit.warnings) std::printf("warning: %s\n", warning.c_str());

    s.save("vocal_10_sing_a_hum.wav");
}
