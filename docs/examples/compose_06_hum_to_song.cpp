// Hum a tune and get a song: Wauvio finds the beat, the key and fitting chords, and writes a band around your melody.
// Usage: ./compose_06_hum_to_song hum.wav
#include "wauvio/compose.hpp"
#include "wauvio/fx/core/fx_io.hpp"
#include <iostream>
using namespace wauvio;
using namespace wauvio::compose;

int main(int argc, char** argv) {
    if (argc < 2) { std::cout << "usage: " << argv[0] << " hum.wav\n"; return 0; }

    // 1. Listen, and put the notes on beats and bars.
    const fx::AudioData recording = fx::read_wav(argv[1]);
    const analyze::HumTake hum = analyze::transcribe_hum(recording.to_stereo(), recording.sample_rate);
    if (hum.notes.empty()) { std::cout << "no tune found\n"; return 1; }
    const HumTune tune = read_tune(hum);
    std::cout << tune.key.name() << ", " << tune.bpm << " bpm, " << tune.bars << " bars\n";

    // 2. A song around it. Change the mood for another band.
    Composer composer;
    composer.tune(tune).mood(Mood::Chill);
    ComposedSong song = composer.compose();
    song.save("compose_06_hum_to_song.wav");

    // 3. The chords it chose, as text. Edit the line and give it back with chords().
    const std::string chords = chords_to_text(song.config.progression, song.config.key, song.config.meter);
    std::cout << chords << "\n";
    composer.chords(chords).mood(Mood::Bright).compose().save("compose_06_other_band.wav");
}
