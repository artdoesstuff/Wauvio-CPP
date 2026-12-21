// Quick V3 vs V4 listening comparison tool.
// Renders the exact same 2-phrase Japanese demo with both reworked Yune V3 and Spectral HNM Yune V4
// into /tmp/test_v3.wav and /tmp/test_v4.wav, printing bank & native-coverage diagnostics.
//
// Build & run from wauvio/vocal/yune-v4/tools:
//   g++ -std=c++17 -O2 -pthread -I../../../.. listen_v4.cpp -o listen_v4
//   ./listen_v4
//   aplay /tmp/test_v3.wav && sleep 0.4 && aplay /tmp/test_v4.wav
#include "../../v4.hpp"

#include <cstdio>
#include <memory>
#include <string>

namespace {

template <typename SingerT>
void sing_demo(SingerT& s) {
    s.set_tempo(120);
    // Phrase 1: さくら (A4 - A4 - B4)
    s.note(69, 480, "さ", 0.78f);
    s.note(69, 480, "く", 0.75f);
    s.note(71, 960, "ら", 0.80f);
    s.rest(240);
    // Phrase 2: かぜが ふく (E4 - F#4 - G#4 - A4 - B4)
    s.note(64, 360, "か", 0.75f);
    s.note(66, 360, "ぜ", 0.75f);
    s.note(68, 360, "が", 0.72f);
    s.note(69, 360, "ふ", 0.75f);
    s.note(71, 720, "く", 0.78f);
}

} // namespace

int main(int argc, char** argv) {
    using namespace wauvio::vocal;

    const std::string bank_path = (argc > 1) ? argv[1] : "../voicebanks/yune_v4.wvb";
    const std::string out_v3    = (argc > 2) ? argv[2] : "/tmp/test_v3.wav";
    const std::string out_v4    = (argc > 3) ? argv[3] : "/tmp/test_v4.wav";

    v3::VoiceProfile prof;
    std::string err;
    if (!v3::make_voice("yune", prof, &err)) {
        std::fprintf(stderr, "make_voice failed: %s\n", err.c_str());
        return 1;
    }

    auto bank = std::make_shared<v4::WvbBank>();
    if (!bank->open(bank_path, &err)) {
        std::fprintf(stderr, "failed to open bank '%s': %s\n", bank_path.c_str(), err.c_str());
        std::fprintf(stderr, "bake it first with:\n  ./bake_bank --voice yune --out %s --threads 4 --progress\n", bank_path.c_str());
        return 1;
    }
    std::printf("Loaded bank: %s (%u units, %u Hz, %u bins, %u ap)\n",
                bank_path.c_str(), bank->unit_count(), bank->sample_rate(), bank->n_bins(), bank->n_ap());

    // 1. Render reworked V3 reference
    v3::Singer s3(prof);
    sing_demo(s3);
    wauvio::Buffer b3 = s3.render(44100);
    wauvio::normalize(b3, 0.9f);
    wauvio::save_wav_tagged(b3, out_v3, wauvio::SUB_VOCAL, { wauvio::make_singer_tag(prof.id, wauvio::VOCAL_GEN_V3) }, 44100);

    // 2. Render Spectral HNM V4
    v4::Singer s4(prof, bank);
    sing_demo(s4);
    wauvio::Buffer b4 = s4.render(44100);
    wauvio::normalize(b4, 0.9f);
    wauvio::save_wav_tagged(b4, out_v4, wauvio::SUB_VOCAL, { wauvio::make_singer_tag(prof.id, s4.active_vocal_gen()) }, 44100);

    const auto& r = s4.report();
    std::printf("V4 report: %zu/%zu notes native V4, %zu V3 fallback (%zu units used)\n",
                r.notes_v4, r.notes_total, r.notes_v3, r.units_used);
    for (const auto& why : r.fallback_reasons)
        std::printf("  fallback: %s\n", why.c_str());
    std::printf("Wrote:\n  V3: %s\n  V4: %s\n", out_v3.c_str(), out_v4.c_str());
    return 0;
}
