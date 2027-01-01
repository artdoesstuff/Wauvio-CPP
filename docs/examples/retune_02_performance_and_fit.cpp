// Retune example 2: automatically retune a Singer's vocal parameters & Yune 3.11 Realism
// to fit a melody, and seed a custom voicebank from a reference vocal recording.
//
// Compile:
//   g++ -std=c++17 -O2 -I. docs/examples/retune_02_performance_and_fit.cpp -o retune_02 -pthread

#include "wauvio/retune.hpp"
#include <cstdio>

int main() {
    using namespace wauvio;
    using namespace wauvio::vocal::v3;
    using namespace wauvio::retune;

    // 1. Create a voice and build a vocal phrase
    SeedOptions so;
    so.id = "kaze";
    so.display = "Kaze";
    so.archetype = Archetype::WarmMezzo;
    const VoiceProfile kaze = seed_voice(2026ULL, so);

    Singer singer(kaze);
    const char* phrase1[] = { "よ", "る", "の", "そ", "ら", "へ" };
    const int   midi1[]   = { 64, 66, 68, 71, 73, 76 };
    for (int i = 0; i < 6; ++i) {
        singer.note_sec(midi1[i], (i == 5 ? 1.10 : 0.42), phrase1[i], 0.78f);
    }
    singer.rest_sec(0.40);
    const char* phrase2[] = { "う", "た", "を", "の", "せ", "て" };
    const int   midi2[]   = { 73, 71, 68, 66, 68, 64 };
    for (int i = 0; i < 6; ++i) {
        singer.note_sec(midi2[i], (i == 5 ? 1.25 : 0.40), phrase2[i], 0.74f);
    }

    // 2. Automatically retune Style, Yune 3.11 Realism, per-note expression, and lanes
    PerformanceOptions popt;
    popt.style            = PerformanceStyle::Ballad;
    popt.intensity        = 0.85f;
    popt.realism_strength = 0.80f;
    popt.auto_transpose   = true;

    const PerformanceReport rep = retune_singer(singer, popt);
    std::printf("Retuned %zu notes across %zu phrases (%zu automation lanes added)\n",
                rep.analysis.note_count, rep.analysis.phrase_count, rep.lanes_added);

    const Buffer rendered = singer.render();
    singer.save("kaze_ballad.wav");

    // 3. Demonstrate audio-guided voice fitting from a vocal buffer
    FitOptions fopt;
    fopt.id = "kaze_fitted";
    fopt.display = "Kaze Fitted";
    AudioVoiceAnalysis analysis;
    const VoiceProfile fitted = seed_from_audio(rendered, global_config().sample_rate, fopt, &analysis);

    std::printf("Audio fit: median F0=%.1f Hz, tract_scale=%.3f, range=%s..%s\n",
                analysis.median_f0_hz, analysis.estimated_tract_scale,
                midi_note_name(fitted.model.range_low).c_str(),
                midi_note_name(fitted.model.range_high).c_str());
    save_profile(fitted, "voice-kaze-fitted.wvc");
    return 0;
}
