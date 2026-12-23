// wauvio_score: render, watch, export stems, or convert .wscore <-> .mvp / .mid.
//
// Compile:
//   g++ -std=c++17 -O2 -I<repo root> wauvio/score/tools/wauvio_score.cpp -o wauvio_score -pthread
//
// Usage:
//   ./wauvio_score input.wscore [out.wav] [--sr 44100] [--info] [--check] [--watch]
//                               [--stems <dir>] [--export-mvp out.mvp] [--export-mid out.mid]
//   ./wauvio_score --from-mvp project.mvp out.wscore
//   ./wauvio_score --from-mid song.mid out.wscore [--quantize 0.25]

#include "../../score.hpp"

#include <chrono>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <iostream>
#include <string>
#include <thread>

static void print_usage(const char* prog) {
    std::fprintf(stderr,
        "usage:\n"
        "  %s input.wscore [out.wav] [--sr 44100] [--info] [--check] [--watch]\n"
        "                            [--stems <dir>] [--export-mvp out.mvp] [--export-mid out.mid]\n"
        "  %s --from-mvp project.mvp out.wscore\n"
        "  %s --from-mid song.mid out.wscore [--quantize 0.25]\n",
        prog, prog, prog);
}

static void print_warnings(const wauvio::score::Score& sc) {
    for (const auto& w : sc.warnings) std::fprintf(stderr, "warning: %s\n", w.c_str());
}

static void print_info(const wauvio::score::Score& sc) {
    std::printf("Score: %s\n", sc.title.empty() ? "(untitled)" : sc.title.c_str());
    std::printf("  Tempo: %.1f BPM (%zu changes)  Meter: %d/%d  Key: %s  Length: %.2f beats (%.2f s)\n",
                sc.tempo, sc.tempo_events.size(), sc.meter_num, sc.meter_den, sc.key_name.c_str(),
                sc.total_beats(), sc.total_seconds());
    for (const auto& tr : sc.tracks) {
        const char* kind = (tr.kind == wauvio::score::TrackKind::Drums) ? "drums"
                         : (tr.kind == wauvio::score::TrackKind::Vocal) ? "vocal" : "track";
        std::printf("  [%s] %-14s source=%-20s events=%zu  fx=%zu  auto=%zu\n",
                    kind, tr.name.c_str(), tr.source.c_str(), tr.events.size(), tr.fx.size(), tr.automation.size());
    }
    if (!sc.sfx_events.empty()) {
        std::printf("  SFX triggers: %zu\n", sc.sfx_events.size());
    }
    for (const auto& s : sc.scene_events) {
        std::printf("  Scene: %s", s.text.empty() ? "off" : s.text.c_str());
        if (s.version != 1) std::printf(" (version %d)", s.version);
        std::printf("\n");
    }
}

int main(int argc, char** argv) {
    if (argc < 2) {
        print_usage(argv[0]);
        return 1;
    }

    // Conversion shortcuts: --from-mvp / --from-mid
    if (!std::strcmp(argv[1], "--from-mvp")) {
        if (argc < 4) { print_usage(argv[0]); return 1; }
        try {
            wauvio::score::mvp_to_wscore_file(argv[2], argv[3]);
            std::printf("converted %s -> %s\n", argv[2], argv[3]);
            return 0;
        } catch (const std::exception& ex) {
            std::fprintf(stderr, "error: %s\n", ex.what());
            return 2;
        }
    }
    if (!std::strcmp(argv[1], "--from-mid")) {
        if (argc < 4) { print_usage(argv[0]); return 1; }
        double quant = 0.0;
        for (int i = 4; i < argc; ++i) {
            if (!std::strcmp(argv[i], "--quantize") && i + 1 < argc) quant = std::atof(argv[++i]);
        }
        try {
            auto sc = wauvio::score::from_midi_file(argv[2], quant);
            wauvio::score::save_wscore(sc, argv[3]);
            std::printf("converted %s -> %s (%zu tracks)\n", argv[2], argv[3], sc.tracks.size());
            return 0;
        } catch (const std::exception& ex) {
            std::fprintf(stderr, "error: %s\n", ex.what());
            return 2;
        }
    }

    std::string in_path = argv[1];
    std::string out_path;
    std::string stems_dir;
    std::string export_mvp_path;
    std::string export_mid_path;
    int sr = 44100;
    bool info_only = false;
    bool check_only = false;
    bool watch = false;

    for (int i = 2; i < argc; ++i) {
        if (!std::strcmp(argv[i], "--sr") && i + 1 < argc) sr = std::atoi(argv[++i]);
        else if (!std::strcmp(argv[i], "--info")) info_only = true;
        else if (!std::strcmp(argv[i], "--check")) check_only = true;
        else if (!std::strcmp(argv[i], "--watch")) watch = true;
        else if (!std::strcmp(argv[i], "--stems") && i + 1 < argc) stems_dir = argv[++i];
        else if (!std::strcmp(argv[i], "--export-mvp") && i + 1 < argc) export_mvp_path = argv[++i];
        else if (!std::strcmp(argv[i], "--export-mid") && i + 1 < argc) export_mid_path = argv[++i];
        else if (argv[i][0] != '-' && out_path.empty()) out_path = argv[i];
        else {
            std::fprintf(stderr, "unknown option: %s\n", argv[i]);
            return 1;
        }
    }

    auto run_once = [&]() -> int {
        try {
            auto sc = wauvio::score::load(in_path);
            print_warnings(sc);
            const bool has_output_action = !out_path.empty() || !stems_dir.empty() ||
                                           !export_mvp_path.empty() || !export_mid_path.empty();
            if (info_only || check_only || !has_output_action) {
                print_info(sc);
                if (check_only || !has_output_action) return 0;
            }

            if (!export_mid_path.empty()) {
                wauvio::score::to_midi_file(sc, export_mid_path);
                std::printf("wrote %s\n", export_mid_path.c_str());
            }
            if (!export_mvp_path.empty()) {
                wauvio::score::export_mvp(sc, export_mvp_path, sr, true);
                std::printf("wrote %s\n", export_mvp_path.c_str());
            }
            if (!stems_dir.empty()) {
                wauvio::score::ScoreRenderOptions opts;
                opts.sample_rate = sr;
                auto files = wauvio::score::render_stems_to_dir(in_path, stems_dir, opts);
                std::printf("wrote %zu stem files into %s\n", files.size(), stems_dir.c_str());
            }
            if (!out_path.empty()) {
                wauvio::score::ScoreRenderOptions opts;
                opts.sample_rate = sr;
                wauvio::StereoBuffer buf = wauvio::score::render(sc, opts);
                wauvio::RenderOptions ro;
                ro.sample_rate = sr;
                ro.normalize   = false;
                wauvio::render(buf, out_path, ro);
                std::printf("wrote %s (%.2f s, %d Hz)\n", out_path.c_str(),
                            static_cast<double>(buf.size()) / static_cast<double>(sr), sr);
            }
            return 0;
        } catch (const std::exception& ex) {
            std::fprintf(stderr, "error: %s\n", ex.what());
            return 2;
        }
    };

    if (!watch) return run_once();

    namespace fs = std::filesystem;
    std::printf("watching %s (Ctrl-C to stop)...\n", in_path.c_str());
    fs::file_time_type last_mtime{};
    bool first = true;
    while (true) {
        std::error_code ec;
        auto mt = fs::last_write_time(in_path, ec);
        if (!ec && (first || mt != last_mtime)) {
            first = false;
            last_mtime = mt;
            run_once();
            std::fflush(stdout);
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(250));
    }
    return 0;
}
