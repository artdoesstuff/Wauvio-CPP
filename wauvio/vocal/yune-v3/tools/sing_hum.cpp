// sing_hum: hum a tune, give the Japanese lyrics as text, and the V3 singer sings them with your timing, slides,
// vibrato and dynamics.
// usage: sing_hum hum.wav out.wav "lyrics"|lyrics.txt [--voice id|file.wvc] [--transpose N] [--tune 0..1]
//                 [--dynamics 0..1] [--chain natural|pop|intimate|hall] [--check]
//
//   Hum on "la la la" (or "da"), one syllable per note, alone and close to the microphone. On a plain "mmm" repeated
//   notes run together. Phone recordings (.m4a, .mp3, ...) need ffmpeg; .wav does not.
//   lyrics        kana, kanji or romaji. One line per breath: line breaks (or | 、 。) are matched to the pauses of the hum.
//                 Leave them out ("") to hear the tune on "ra".
//   --transpose   semitones, after the tune has been moved by octaves into the voice's range
//   --tune        1 = notes land in tune (default), 0 = exactly as hummed
//   --dynamics    how much of your loud and soft is kept (default 0.7)
//   --check       only list the notes and what each one sings
#include "../../v3_fx.hpp"
#include "../../../ext/files/converter.hpp"
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <random>
#include <sstream>

using namespace wauvio;
using namespace wauvio::vocal::v3;

static fx::AudioData read_recording(const std::string& path) {
    std::string ext = std::filesystem::path(path).extension().string();
    for (char& c : ext) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    if (ext == ".wav") return fx::read_wav(path);
    const std::string tmp = (std::filesystem::temp_directory_path() / ("sing_hum_" + std::to_string(std::random_device{}()) + ".wav")).string();
    std::error_code ec;
    try {
        files::convert(path, tmp);
        fx::AudioData a = fx::read_wav(tmp);
        std::filesystem::remove(tmp, ec);
        return a;
    } catch (...) { std::filesystem::remove(tmp, ec); throw; }
}

int main(int argc, char** argv) {
    if (argc < 4) {
        std::fprintf(stderr, "usage: %s hum.wav out.wav \"lyrics\"|lyrics.txt [--voice id|file.wvc] [--transpose N] [--tune 0..1] [--dynamics 0..1] [--chain NAME] [--check]\n", argv[0]);
        return 1;
    }
    const std::string in = argv[1], out = argv[2];
    std::string lyrics = argv[3], voice = "yune", chain;
    HumOptions opt; bool check = false;
    for (int i = 4; i < argc; ++i) {
        const std::string a = argv[i];
        const bool more = i + 1 < argc;
        if (a == "--check") check = true;
        else if (a == "--voice" && more) voice = argv[++i];
        else if (a == "--transpose" && more) opt.transpose = std::atoi(argv[++i]);
        else if (a == "--tune" && more) opt.tune = static_cast<float>(std::atof(argv[++i]));
        else if (a == "--dynamics" && more) opt.dynamics = static_cast<float>(std::atof(argv[++i]));
        else if (a == "--chain" && more) chain = argv[++i];
        else { std::fprintf(stderr, "unknown or incomplete option '%s'\n", a.c_str()); return 1; }
    }
    if (lyrics.size() > 4 && lyrics.compare(lyrics.size() - 4, 4, ".txt") == 0) {
        std::ifstream f(lyrics);
        if (!f) { std::fprintf(stderr, "cannot open %s\n", lyrics.c_str()); return 1; }
        std::ostringstream text; text << f.rdbuf(); lyrics = text.str();
    }
    try {
        VoiceProfile p; std::string err;
        if (!make_voice(voice, p, &err)) { std::fprintf(stderr, "voice '%s': %s\n", voice.c_str(), err.c_str()); return 1; }
        const fx::AudioData a = read_recording(in);
        const analyze::HumTake take = analyze::transcribe_hum(a.to_stereo(), a.sample_rate);
        Singer s(p);
        const HumFit fit = sing_hum(s, take, lyrics, opt);
        for (const std::string& w : fit.warnings) std::fprintf(stderr, "warning: %s\n", w.c_str());
        if (take.notes.empty()) return 2;
        for (const std::string& w : s.diagnostics())
            if (w.find("no lyric") == std::string::npos) std::fprintf(stderr, "warning: %s\n", w.c_str());   // a note without one is held on purpose

        static const char* names[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        std::printf("  time  length  note  sings   (moved %+d semitones)\n", fit.transpose);
        for (size_t i = 0; i < take.notes.size(); ++i) {
            const auto& n = take.notes[i];
            const int m = n.midi + fit.transpose;
            if (i > 0 && n.phrase_start) std::printf("\n");
            std::printf("%6.2f  %5.2f   %-4s  %s\n", n.start_sec, n.duration_sec, (names[((m % 12) + 12) % 12] + std::to_string(m / 12 - 1)).c_str(), fit.lyrics[i].c_str());
        }
        if (check) return 0;
        if (chain.empty()) s.save(out);
        else {
            StereoBuffer st = process_vocal(s.render_stereo(), chain);
            float pk = 0.f; for (size_t i = 0; i < st.size(); ++i) pk = std::max(pk, std::max(std::fabs(st.L[i]), std::fabs(st.R[i])));
            if (pk > 1e-6f) for (size_t i = 0; i < st.size(); ++i) { st.L[i] *= 0.9f / pk; st.R[i] *= 0.9f / pk; }
            save_wav_stereo(st, out);
        }
        std::printf("wrote %s\n", out.c_str());
    } catch (const std::exception& e) { std::fprintf(stderr, "%s\n", e.what()); return 1; }
    return 0;
}
