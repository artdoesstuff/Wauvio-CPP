// wauvio_score: render or inspect a .wscore compact text-score file.
//
// Compile:
//   g++ -std=c++17 -O2 -I<repo root> wauvio/score/tools/wauvio_score.cpp -o wauvio_score
//
// Usage:
//   ./wauvio_score input.wscore out.wav [--sr 44100] [--info] [--check]

#include "../../score.hpp"

#include <cstdio>
#include <cstring>
#include <iostream>
#include <string>

int main(int argc, char** argv) {
    if (argc < 2) {
        std::fprintf(stderr, "usage: %s input.wscore [out.wav] [--sr 44100] [--info] [--check]\n", argv[0]);
        return 1;
    }

    std::string in_path = argv[1];
    std::string out_path;
    int sr = 44100;
    bool info_only = false;
    bool check_only = false;

    for (int i = 2; i < argc; ++i) {
        if (!std::strcmp(argv[i], "--sr") && i + 1 < argc) sr = std::atoi(argv[++i]);
        else if (!std::strcmp(argv[i], "--info")) info_only = true;
        else if (!std::strcmp(argv[i], "--check")) check_only = true;
        else if (argv[i][0] != '-' && out_path.empty()) out_path = argv[i];
        else {
            std::fprintf(stderr, "unknown option: %s\n", argv[i]);
            return 1;
        }
    }

    try {
        auto sc = wauvio::score::load(in_path);
        if (info_only || check_only || out_path.empty()) {
            std::printf("Score: %s\n", sc.title.empty() ? "(untitled)" : sc.title.c_str());
            std::printf("  Tempo: %.1f BPM  Meter: %d/%d  Key: %s  Length: %.2f beats (%.2f s)\n",
                        sc.tempo, sc.meter_num, sc.meter_den, sc.key_name.c_str(),
                        sc.total_beats(), sc.total_beats() * sc.beat_seconds());
            for (const auto& tr : sc.tracks) {
                const char* kind = (tr.kind == wauvio::score::TrackKind::Drums) ? "drums"
                                 : (tr.kind == wauvio::score::TrackKind::Vocal) ? "vocal" : "track";
                std::printf("  [%s] %-14s source=%-20s events=%zu  fx=%zu\n",
                            kind, tr.name.c_str(), tr.source.c_str(), tr.events.size(), tr.fx.size());
            }
            if (!sc.sfx_events.empty()) {
                std::printf("  SFX triggers: %zu\n", sc.sfx_events.size());
            }
            if (check_only || out_path.empty()) return 0;
        }

        wauvio::score::ScoreRenderOptions opts;
        opts.sample_rate = sr;
        wauvio::StereoBuffer buf = wauvio::score::render(sc, opts);
        wauvio::RenderOptions ro;
        ro.sample_rate = sr;
        ro.normalize   = false;
        wauvio::render(buf, out_path, ro);
        std::printf("wrote %s (%.2f s, %d Hz)\n", out_path.c_str(),
                    static_cast<double>(buf.size()) / static_cast<double>(sr), sr);
        return 0;
    } catch (const std::exception& ex) {
        std::fprintf(stderr, "error: %s\n", ex.what());
        return 2;
    }
}
