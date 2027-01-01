// Retune example 1: seed a custom Yune V3 voicebank from high-level traits,
// calibrate its vowel loudness & headroom, morph two voices, and export .wvc / .mvc.
//
// Compile:
//   g++ -std=c++17 -O2 -I. docs/examples/retune_01_seed_and_morph.cpp -o retune_01 -pthread

#include "wauvio/retune/melovio.hpp"
#include <cstdio>

int main() {
    using namespace wauvio;
    using namespace wauvio::vocal::v3;
    using namespace wauvio::retune;

    // 1. Seed a bright, airy soprano voicebank deterministically from traits + seed
    SeedOptions sop_opt;
    sop_opt.id = "haruka";
    sop_opt.display = "Haruka";
    sop_opt.archetype = Archetype::BrightSoprano;
    sop_opt.use_custom_traits = true;
    sop_opt.traits = archetype_traits(Archetype::BrightSoprano);
    sop_opt.traits.breathiness = 0.34f;
    sop_opt.traits.brightness  = 0.80f;
    sop_opt.variation = 0.30f;

    VoiceProfile haruka = seed_voice("haruka-spring", sop_opt);

    // 2. Run closed-loop acoustic calibration (balances /a,i,u,e,o/ loudness & headroom)
    const CalibrationReport cal = calibrate_voice(haruka);
    std::printf("Haruka calibrated: vowel spread %.2f -> %.2f dB, peak %.1f dBFS\n",
                cal.vowel_spread_db_before, cal.vowel_spread_db_after, cal.peak_db_after);

    // 3. Seed a warm tenor and morph the two using log-frequency formant interpolation
    SeedOptions ten_opt;
    ten_opt.id = "ren";
    ten_opt.display = "Ren";
    ten_opt.archetype = Archetype::CrispTenor;
    const VoiceProfile ren = seed_voice("ren-autumn", ten_opt);

    MorphOptions mopt;
    mopt.id = "sora";
    mopt.display = "Sora";
    mopt.rebalance_gains = true;
    VoiceProfile sora = blend_voices(haruka, ren, 0.35f, mopt);
    calibrate_voice(sora);

    // 4. Save as plain-text .wvc and Melovio Studio .mvc, then render a quick phrase
    save_voice_any(sora, "voice-sora.wvc");
    save_voice_any(sora, "sora.mvc");

    Singer s(sora);
    s.realism(Realism::tuned());
    const int base = sora.model.range_low + 10;
    const char* lyrics[] = { "さ", "く", "ら", "の", "か", "ぜ" };
    const int   notes[]  = { 0, 2, 4, 7, 5, 4 };
    for (int i = 0; i < 6; ++i) {
        s.note_sec(base + notes[i], (i == 5 ? 0.9 : 0.38), lyrics[i], 0.78f);
    }
    s.save("sora_demo.wav");
    return 0;
}
