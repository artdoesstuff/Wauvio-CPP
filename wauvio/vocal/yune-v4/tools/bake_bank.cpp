// bake_bank: renders a Yune V3 voice into a compact WVB2 Spectral HNM voicebank (.wvb).
// build: g++ -std=c++17 -O2 -pthread -I../../../.. bake_bank.cpp -o bake_bank
// usage: bake_bank --out yune_v4.wvb [--voice yune] [--step 4] [--threads 4] [--progress]
#include "bake.hpp"
#include <chrono>
#include <cstdio>
#include <cstdlib>

using namespace wauvio::vocal::v4;

int main(int argc, char** argv) {
    bake::Options o;
    std::string out = "yune_v4.wvb";
    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i];
        auto val = [&]() -> std::string {
            if (i + 1 >= argc) { std::fprintf(stderr, "missing value for %s\n", a.c_str()); std::exit(2); }
            return argv[++i];
        };
        if (a == "--out") out = val();
        else if (a == "--voice") o.voice = val();
        else if (a == "--step") o.step = std::atoi(val().c_str());
        else if (a == "--threads") o.threads = std::atoi(val().c_str());
        else if (a == "--max-pitches") o.max_pitches = std::atoi(val().c_str());
        else if (a == "--imprint-vowels") o.imprint_vowels_dir = val();
        else if (a == "--imprint-strength") o.imprint_strength = float(std::atof(val().c_str()));
        else if (a == "--progress") o.progress = true;
        else { std::fprintf(stderr, "unknown option %s\n", a.c_str()); return 2; }
    }
    const auto t0 = std::chrono::steady_clock::now();
    bake::Result r;
    std::string err;
    if (!bake::bake(o, r, &err)) { std::fprintf(stderr, "bake failed: %s\n", err.c_str()); return 1; }
    if (!r.writer.write(out, &err)) { std::fprintf(stderr, "write failed: %s\n", err.c_str()); return 1; }
    const double sec = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    std::printf("Baked %zu units (%zu frames) -> %s in %.2f s\n", r.unit_count, r.total_frames, out.c_str(), sec);
    return 0;
}
