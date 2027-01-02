// wauvio_retune: seed, morph, mutate, fit, calibrate, audit, and retune Yune V3 voicebanks (.wvc / .mvc) & vocal performances.
//
// Compile:
//   g++ -std=c++17 -O2 -I. wauvio/retune/tools/wauvio_retune.cpp -o wauvio_retune -pthread
//
// Commands:
//   wauvio_retune archetypes
//   wauvio_retune seed      <out.wvc|.mvc> [options]
//   wauvio_retune morph     <out.wvc|.mvc> <voiceA[:w]> <voiceB[:w]> [...] [options]
//   wauvio_retune mutate    <base> <out_prefix> [--count N] [--amount 0..1] [--seed N|text] [--format wvc|mvc]
//   wauvio_retune fit       <audio.wav|...> <out.wvc|.mvc> [--base V] [--anchor 0..1] [--demo out.wav]
//   wauvio_retune calibrate <in> <out.wvc|.mvc> [--peak -9.0] [--iters 2] [--demo out.wav]
//   wauvio_retune audit     <in>
//   wauvio_retune tune      <in.mid> <out.wav> [--voice V] [--style NAME] [--intensity 0..1] [--realism 0..1] [--transpose auto|N]

#include "../melovio.hpp"
#include "../../vocal/v3_fx.hpp"
#include "../../ext/files/converter.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <random>
#include <string>
#include <vector>

using namespace wauvio;
using namespace wauvio::vocal::v3;
using namespace wauvio::retune;

namespace {

    uint64_t parse_seed_arg(const std::string& s) {
        if (s.empty()) return 1ULL;
        char* end = nullptr;
        const unsigned long long n = std::strtoull(s.c_str(), &end, 10);
        if (end && *end == '\0') return static_cast<uint64_t>(n);
        return hash_seed(s);
    }

    bool parse_float_arg(const std::string& s, float& out) {
        if (s.empty()) return false;
        char* end = nullptr;
        const float v = std::strtof(s.c_str(), &end);
        if (!end || *end != '\0' || !std::isfinite(v)) return false;
        out = v;
        return true;
    }

    fx::AudioData read_audio_file(const std::string& path) {
        std::string ext = std::filesystem::path(path).extension().string();
        for (char& c : ext) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        if (ext == ".wav") return fx::read_wav(path);
        const std::string tmp = (std::filesystem::temp_directory_path() /
            ("wauvio_retune_" + std::to_string(std::random_device{}()) + ".wav")).string();
        std::error_code ec;
        try {
            files::convert(path, tmp);
            fx::AudioData a = fx::read_wav(tmp);
            std::filesystem::remove(tmp, ec);
            return a;
        } catch (...) {
            std::filesystem::remove(tmp, ec);
            throw;
        }
    }

    void render_demo_wav(const VoiceProfile& p, const std::string& out_wav) {
        Singer s(p);
        s.realism(Realism::tuned());
        const int base = std::clamp(p.model.range_low + 10, p.model.range_low + 3, std::max(p.model.range_low + 3, p.model.range_high - 12));
        const int iv1[] = { 0, 2, 4, 7, 5, 4, 2, 0 };
        const char* ly1[] = { "さ", "く", "ら", "さ", "く", "ら", "あ", "お" };
        for (int i = 0; i < 8; ++i) {
            s.note_sec(base + iv1[i], (i == 7 ? 0.95 : 0.36), ly1[i], 0.78f);
        }
        s.rest_sec(0.32);
        if (p.personas.find("soft")) s.persona("soft", 0.75f);
        const int iv2[] = { 4, 5, 7, 9, 7 };
        const char* ly2[] = { "あ", "い", "う", "え", "お" };
        for (int i = 0; i < 5; ++i) {
            s.note_sec(base + iv2[i], (i == 4 ? 0.90 : 0.34), ly2[i], 0.72f);
        }
        Buffer buf = s.render();
        normalize(buf, 0.9f);
        save_wav_tagged(buf, out_wav, SUB_VOCAL, { make_singer_tag(p.id, VOCAL_GEN_V3) });
        std::printf("wrote demo %s\n", out_wav.c_str());
    }

    void print_traits(const VoiceTraits& t) {
        std::printf("  traits:\n");
        std::printf("    register=%+.2f  tract=%+.2f  age=%.2f  weight=%.2f\n",
                    t.pitch_register, t.tract_length, t.age, t.weight);
        std::printf("    brightness=%.2f  breathiness=%.2f  resonance=%.2f  nasality=%.2f\n",
                    t.brightness, t.breathiness, t.resonance, t.nasality);
        std::printf("    clarity=%.2f  vibrato=%.2f  expressiveness=%.2f  synthetic=%.2f\n",
                    t.clarity, t.vibrato, t.expressiveness, t.synthetic);
    }

    void print_calibration(const CalibrationReport& r) {
        static const char* kV[5] = { "a", "i", "u", "e", "o" };
        std::printf("  calibration (%d passes @ %s):\n", r.iterations_run, midi_note_name(r.probe_midi).c_str());
        std::printf("    vowel spread : %.2f dB -> %.2f dB\n", r.vowel_spread_db_before, r.vowel_spread_db_after);
        std::printf("    peak headroom: %.2f dBFS -> %.2f dBFS (out_scale %.3f -> %.3f)\n",
                    r.peak_db_before, r.peak_db_after, r.out_scale_before, r.out_scale_after);
        std::printf("    presence tilt: %.2f dB -> %.2f dB\n", r.presence_vs_body_before, r.presence_vs_body_after);
        std::printf("    vowels (dB)  :");
        for (int v = 0; v < 5; ++v) std::printf(" /%s/=%.1f", kV[v], r.vowel_db_after[static_cast<size_t>(v)]);
        std::printf("\n");
    }

    void print_usage(const char* prog) {
        std::fprintf(stderr,
            "wauvio_retune — automated Yune V3 voicebank & performance retuner (.wvc / .mvc)\n\n"
            "usage:\n"
            "  %s archetypes\n"
            "  %s seed <out.wvc|.mvc> [--archetype NAME] [--base VOICE] [--seed N|TEXT] [--variation 0..1]\n"
            "                         [--id ID] [--display NAME] [--notes TEXT] [--preserve-range]\n"
            "                         [--register -1..1] [--tract -1..1] [--age 0..1] [--weight 0..1]\n"
            "                         [--brightness 0..1] [--breathiness 0..1] [--resonance 0..1]\n"
            "                         [--nasality 0..1] [--clarity 0..1] [--vibrato 0..1]\n"
            "                         [--expressiveness 0..1] [--synthetic 0..1]\n"
            "                         [--no-personas] [--calibrate] [--demo out.wav]\n"
            "  %s morph <out.wvc|.mvc> <voiceA[:weight]> <voiceB[:weight]> [...] [--style-from VOICE]\n"
            "                          [--id ID] [--display NAME] [--linear] [--rebalance] [--calibrate] [--demo out.wav]\n"
            "  %s mutate <base> <out_prefix> [--count N] [--amount 0..1] [--seed N|TEXT] [--format wvc|mvc]\n"
            "                                [--preserve-range] [--calibrate] [--demo]\n"
            "  %s fit <audio.wav|...> <out.wvc|.mvc> [--base VOICE] [--anchor 0..1] [--vowel-fit 0..1]\n"
            "                                        [--id ID] [--display NAME] [--no-calibrate] [--check] [--demo out.wav]\n"
            "  %s calibrate <in> <out.wvc|.mvc> [--peak -9.0] [--iters 2] [--no-vowels] [--no-level] [--no-spectrum] [--demo out.wav]\n"
            "  %s audit <in>\n"
            "  %s tune <in.mid> <out.wav> [--voice VOICE] [--track N] [--style NAME] [--intensity 0..1]\n"
            "                             [--realism 0..1] [--transpose auto|N] [--chain NAME] [--check]\n",
            prog, prog, prog, prog, prog, prog, prog, prog);
    }

    int cmd_archetypes() {
        std::printf("%-10s  %-7s %-7s %-6s %-6s %-6s %-6s  %s\n",
                    "name", "reg", "tract", "wt", "bright", "breath", "synth", "summary");
        for (const auto& a : archetype_catalog()) {
            std::printf("%-10s  %+6.2f  %+6.2f  %5.2f  %5.2f   %5.2f  %5.2f  %s\n",
                        a.name, a.traits.pitch_register, a.traits.tract_length,
                        a.traits.weight, a.traits.brightness, a.traits.breathiness,
                        a.traits.synthetic, a.summary);
        }
        return 0;
    }

    int cmd_audit(int argc, char** argv) {
        if (argc < 3) { std::fprintf(stderr, "usage: %s audit <id|file.wvc|file.mvc>\n", argv[0]); return 1; }
        VoiceProfile p;
        std::string err;
        if (!load_voice_any(argv[2], p, &err)) {
            std::fprintf(stderr, "cannot load '%s': %s\n", argv[2], err.c_str());
            return 1;
        }
        const ProfileAudit a = audit_profile(p);
        const VoiceTraits t  = estimate_traits(p);
        std::printf("voice      : %s (%s)\n", p.id.c_str(), p.display.c_str());
        if (!p.notes.empty()) std::printf("notes      : %s\n", p.notes.c_str());
        std::printf("range      : %s..%s (MIDI %d..%d, %d st; hard %s..%s)\n",
                    midi_note_name(p.model.range_low).c_str(), midi_note_name(p.model.range_high).c_str(),
                    p.model.range_low, p.model.range_high, a.comfortable_span_st,
                    midi_note_name(p.model.hard_low).c_str(), midi_note_name(p.model.hard_high).c_str());
        std::printf("acoustics  : tract_scale=%.3f (~%.1f cm), vowel_area=%.2f Bark^2, min_gap=%.0f Hz, rd=%.2f\n",
                    a.tract_scale, a.estimated_tract_cm, a.vowel_triangle_bark2, a.min_formant_gap_hz, p.model.rd_base);
        std::printf("personas(%zu):", a.persona_count);
        for (const std::string& pn : p.personas.names()) std::printf(" %s", pn.c_str());
        std::printf("\n");
        print_traits(t);
        if (a.ok()) {
            std::printf("status     : ok (no acoustic warnings)\n");
        } else {
            std::printf("warnings   :\n");
            for (const std::string& w : a.warnings) std::printf("  - %s\n", w.c_str());
        }
        return a.ok() ? 0 : 2;
    }

    int cmd_seed(int argc, char** argv) {
        if (argc < 3) { std::fprintf(stderr, "usage: %s seed <out.wvc|.mvc> [options]\n", argv[0]); return 1; }
        const std::string out_path = argv[2];
        SeedOptions opt;
        opt.id = std::filesystem::path(out_path).stem().string();
        if (opt.id.rfind("voice-", 0) == 0 && opt.id.size() > 6) opt.id = opt.id.substr(6);
        opt.display = opt.id;

        uint64_t seed = 1ULL;
        std::string base_voice;
        std::string demo_wav;
        bool do_calibrate = false;
        bool explicit_variation = false;

        // Track individual trait overrides so they stack cleanly on top of --archetype or --base
        struct TraitOverrides {
            bool reg = false, tract = false, age = false, weight = false, bright = false, breath = false;
            bool res = false, nasal = false, clarity = false, vib = false, expr = false, synth = false;
            VoiceTraits v;
        } ov;

        for (int i = 3; i < argc; ++i) {
            const std::string a = argv[i];
            const bool more = i + 1 < argc;
            auto need_f = [&](float& dst, bool& flag) -> bool {
                if (!more || !parse_float_arg(argv[++i], dst)) {
                    std::fprintf(stderr, "bad number for %s\n", a.c_str());
                    return false;
                }
                flag = true;
                return true;
            };

            if (a == "--archetype" && more) {
                if (!archetype_from_name(argv[++i], opt.archetype)) {
                    std::fprintf(stderr, "unknown archetype '%s' (run '%s archetypes')\n", argv[i], argv[0]);
                    return 1;
                }
            } else if (a == "--base" && more) { base_voice = argv[++i]; }
            else if (a == "--seed" && more) { seed = parse_seed_arg(argv[++i]); }
            else if (a == "--variation" && more) {
                if (!parse_float_arg(argv[++i], opt.variation)) { std::fprintf(stderr, "bad --variation\n"); return 1; }
                explicit_variation = true;
            } else if (a == "--id" && more) { opt.id = argv[++i]; }
            else if (a == "--display" && more) { opt.display = argv[++i]; }
            else if (a == "--notes" && more) { opt.notes = argv[++i]; }
            else if (a == "--preserve-range") { opt.preserve_range = true; }
            else if (a == "--no-personas") { opt.derive_personas = false; }
            else if (a == "--calibrate") { do_calibrate = true; }
            else if (a == "--demo" && more) { demo_wav = argv[++i]; }
            else if (a == "--register")       { if (!need_f(ov.v.pitch_register, ov.reg)) return 1; }
            else if (a == "--tract")          { if (!need_f(ov.v.tract_length,   ov.tract)) return 1; }
            else if (a == "--age")            { if (!need_f(ov.v.age,            ov.age)) return 1; }
            else if (a == "--weight")         { if (!need_f(ov.v.weight,         ov.weight)) return 1; }
            else if (a == "--brightness")     { if (!need_f(ov.v.brightness,     ov.bright)) return 1; }
            else if (a == "--breathiness")    { if (!need_f(ov.v.breathiness,    ov.breath)) return 1; }
            else if (a == "--resonance")      { if (!need_f(ov.v.resonance,      ov.res)) return 1; }
            else if (a == "--nasality")       { if (!need_f(ov.v.nasality,       ov.nasal)) return 1; }
            else if (a == "--clarity")        { if (!need_f(ov.v.clarity,        ov.clarity)) return 1; }
            else if (a == "--vibrato")        { if (!need_f(ov.v.vibrato,        ov.vib)) return 1; }
            else if (a == "--expressiveness") { if (!need_f(ov.v.expressiveness, ov.expr)) return 1; }
            else if (a == "--synthetic")      { if (!need_f(ov.v.synthetic,      ov.synth)) return 1; }
            else { std::fprintf(stderr, "unknown or incomplete option '%s'\n", a.c_str()); return 1; }
        }

        VoiceProfile p;
        if (!base_voice.empty()) {
            VoiceProfile base;
            std::string err;
            if (!load_voice_any(base_voice, base, &err)) {
                std::fprintf(stderr, "cannot load --base '%s': %s\n", base_voice.c_str(), err.c_str());
                return 1;
            }
            VoiceTraits t = estimate_traits(base);
            if (ov.reg)     t.pitch_register = ov.v.pitch_register;
            if (ov.tract)   t.tract_length   = ov.v.tract_length;
            if (ov.age)     t.age            = ov.v.age;
            if (ov.weight)  t.weight         = ov.v.weight;
            if (ov.bright)  t.brightness     = ov.v.brightness;
            if (ov.breath)  t.breathiness    = ov.v.breathiness;
            if (ov.res)     t.resonance      = ov.v.resonance;
            if (ov.nasal)   t.nasality       = ov.v.nasality;
            if (ov.clarity) t.clarity        = ov.v.clarity;
            if (ov.vib)     t.vibrato        = ov.v.vibrato;
            if (ov.expr)    t.expressiveness = ov.v.expressiveness;
            if (ov.synth)   t.synthetic      = ov.v.synthetic;

            p = apply_traits(base, t, 1.0f, opt.derive_personas);
            const float var = explicit_variation ? opt.variation : 0.22f;
            if (var > 0.0f) p = mutate_voice(p, seed, var, opt.preserve_range, opt.id, opt.display);
            else { p.id = opt.id; p.display = opt.display; }
            if (!opt.notes.empty()) p.notes = opt.notes;
        } else {
            VoiceTraits t = archetype_traits(opt.archetype);
            if (ov.reg)     t.pitch_register = ov.v.pitch_register;
            if (ov.tract)   t.tract_length   = ov.v.tract_length;
            if (ov.age)     t.age            = ov.v.age;
            if (ov.weight)  t.weight         = ov.v.weight;
            if (ov.bright)  t.brightness     = ov.v.brightness;
            if (ov.breath)  t.breathiness    = ov.v.breathiness;
            if (ov.res)     t.resonance      = ov.v.resonance;
            if (ov.nasal)   t.nasality       = ov.v.nasality;
            if (ov.clarity) t.clarity        = ov.v.clarity;
            if (ov.vib)     t.vibrato        = ov.v.vibrato;
            if (ov.expr)    t.expressiveness = ov.v.expressiveness;
            if (ov.synth)   t.synthetic      = ov.v.synthetic;
            opt.use_custom_traits = true;
            opt.traits = t;
            p = seed_voice(seed, opt);
        }

        CalibrationReport cal;
        if (do_calibrate) cal = calibrate_voice(p);

        const VoiceTraits final_t = estimate_traits(p);
        std::string err;
        if (!save_voice_any(p, out_path, &final_t, &err)) {
            std::fprintf(stderr, "%s\n", err.c_str());
            return 1;
        }
        std::printf("wrote %s (%s, range %s..%s, %zu personas)\n",
                    out_path.c_str(), p.display.c_str(),
                    midi_note_name(p.model.range_low).c_str(), midi_note_name(p.model.range_high).c_str(),
                    p.personas.names().size());
        print_traits(final_t);
        if (do_calibrate) print_calibration(cal);
        if (!demo_wav.empty()) render_demo_wav(p, demo_wav);
        return 0;
    }

    int cmd_morph(int argc, char** argv) {
        if (argc < 5) {
            std::fprintf(stderr, "usage: %s morph <out.wvc|.mvc> <voiceA[:weight]> <voiceB[:weight]> [...] [options]\n", argv[0]);
            return 1;
        }
        const std::string out_path = argv[2];
        MorphOptions opt;
        opt.id = std::filesystem::path(out_path).stem().string();
        if (opt.id.rfind("voice-", 0) == 0 && opt.id.size() > 6) opt.id = opt.id.substr(6);
        opt.display = opt.id;

        std::vector<MorphEntry> entries;
        std::string style_from;
        std::string demo_wav;
        bool do_calibrate = false;

        for (int i = 3; i < argc; ++i) {
            const std::string a = argv[i];
            const bool more = i + 1 < argc;
            if (a == "--id" && more) { opt.id = argv[++i]; }
            else if (a == "--display" && more) { opt.display = argv[++i]; }
            else if (a == "--notes" && more) { opt.notes = argv[++i]; }
            else if (a == "--style-from" && more) { style_from = argv[++i]; }
            else if (a == "--linear") { opt.log_frequency = false; }
            else if (a == "--rebalance") { opt.rebalance_gains = true; }
            else if (a == "--calibrate") { do_calibrate = true; }
            else if (a == "--demo" && more) { demo_wav = argv[++i]; }
            else if (!a.empty() && a[0] == '-') {
                std::fprintf(stderr, "unknown or incomplete option '%s'\n", a.c_str());
                return 1;
            } else {
                // Parse voice[:weight], carefully ignoring Windows drive colon if at index 1
                std::string spec = a;
                float weight = 1.0f;
                const size_t colon = spec.rfind(':');
                if (colon != std::string::npos && colon > 1) {
                    float parsed = 1.0f;
                    if (parse_float_arg(spec.substr(colon + 1), parsed)) {
                        weight = parsed;
                        spec = spec.substr(0, colon);
                    }
                }
                VoiceProfile vp;
                std::string err;
                if (!load_voice_any(spec, vp, &err)) {
                    std::fprintf(stderr, "cannot load '%s': %s\n", spec.c_str(), err.c_str());
                    return 1;
                }
                entries.push_back({ std::move(vp), weight, -1.f, -1.f, -1.f });
            }
        }
        if (entries.size() < 2) {
            std::fprintf(stderr, "morph requires at least 2 input voices\n");
            return 1;
        }

        VoiceProfile out = morph_voices(entries, opt);
        if (!style_from.empty()) {
            VoiceProfile sv;
            std::string err;
            if (!load_voice_any(style_from, sv, &err)) {
                std::fprintf(stderr, "cannot load --style-from '%s': %s\n", style_from.c_str(), err.c_str());
                return 1;
            }
            out = transplant_style(out, sv, 1.0f, opt);
        }

        CalibrationReport cal;
        if (do_calibrate) cal = calibrate_voice(out);

        const VoiceTraits est = estimate_traits(out);
        std::string err;
        if (!save_voice_any(out, out_path, &est, &err)) {
            std::fprintf(stderr, "%s\n", err.c_str());
            return 1;
        }
        std::printf("wrote %s (%s, range %s..%s, %zu personas)\n",
                    out_path.c_str(), out.notes.c_str(),
                    midi_note_name(out.model.range_low).c_str(), midi_note_name(out.model.range_high).c_str(),
                    out.personas.names().size());
        if (do_calibrate) print_calibration(cal);
        if (!demo_wav.empty()) render_demo_wav(out, demo_wav);
        return 0;
    }

    int cmd_mutate(int argc, char** argv) {
        if (argc < 4) {
            std::fprintf(stderr, "usage: %s mutate <base> <out_prefix> [--count N] [--amount 0..1] [--seed N|TEXT] [--format wvc|mvc] [--preserve-range] [--calibrate] [--demo]\n", argv[0]);
            return 1;
        }
        const std::string base_arg = argv[2];
        const std::string prefix   = argv[3];
        int count = 3;
        float amount = 0.28f;
        uint64_t seed = 1ULL;
        std::string fmt = "wvc";
        bool preserve_range = false;
        bool do_calibrate   = false;
        bool do_demo        = false;

        for (int i = 4; i < argc; ++i) {
            const std::string a = argv[i];
            const bool more = i + 1 < argc;
            if (a == "--count" && more) { count = std::clamp(std::atoi(argv[++i]), 1, 32); }
            else if (a == "--amount" && more) { if (!parse_float_arg(argv[++i], amount)) return 1; }
            else if (a == "--seed" && more) { seed = parse_seed_arg(argv[++i]); }
            else if (a == "--format" && more) { fmt = argv[++i]; }
            else if (a == "--preserve-range") { preserve_range = true; }
            else if (a == "--calibrate") { do_calibrate = true; }
            else if (a == "--demo") { do_demo = true; }
            else { std::fprintf(stderr, "unknown or incomplete option '%s'\n", a.c_str()); return 1; }
        }
        if (fmt != "wvc" && fmt != "mvc") {
            std::fprintf(stderr, "--format must be wvc or mvc\n");
            return 1;
        }

        VoiceProfile base;
        std::string err;
        if (!load_voice_any(base_arg, base, &err)) {
            std::fprintf(stderr, "cannot load '%s': %s\n", base_arg.c_str(), err.c_str());
            return 1;
        }

        for (int k = 0; k < count; ++k) {
            const uint64_t s = seed + static_cast<uint64_t>(k) * 0x9E3779B97F4A7C15ULL;
            const std::string stem = std::filesystem::path(prefix).filename().string() + "_" + std::to_string(k + 1);
            VoiceProfile v = mutate_voice(base, s, amount, preserve_range, stem, base.display + " Var " + std::to_string(k + 1));
            if (do_calibrate) calibrate_voice(v);
            const std::string out_file = prefix + "_" + std::to_string(k + 1) + "." + fmt;
            const VoiceTraits est = estimate_traits(v);
            if (!save_voice_any(v, out_file, &est, &err)) {
                std::fprintf(stderr, "%s\n", err.c_str());
                return 1;
            }
            std::printf("wrote %s (range %s..%s, tract=%.3f, bright=%.2f, breath=%.2f)\n",
                        out_file.c_str(),
                        midi_note_name(v.model.range_low).c_str(), midi_note_name(v.model.range_high).c_str(),
                        v.model.tract_scale(), est.brightness, est.breathiness);
            if (do_demo) render_demo_wav(v, prefix + "_" + std::to_string(k + 1) + ".wav");
        }
        return 0;
    }

    int cmd_fit(int argc, char** argv) {
        if (argc < 4) {
            std::fprintf(stderr, "usage: %s fit <audio.wav|...> <out.wvc|.mvc> [--base VOICE] [--anchor 0..1] [--vowel-fit 0..1] [--id ID] [--display NAME] [--no-calibrate] [--check] [--demo out.wav]\n", argv[0]);
            return 1;
        }
        const std::string in_audio = argv[2];
        const std::string out_path = argv[3];

        FitOptions opt;
        opt.id = std::filesystem::path(out_path).stem().string();
        if (opt.id.rfind("voice-", 0) == 0 && opt.id.size() > 6) opt.id = opt.id.substr(6);
        opt.display = opt.id;

        std::string anchor_voice;
        std::string demo_wav;
        bool check_only = false;

        for (int i = 4; i < argc; ++i) {
            const std::string a = argv[i];
            const bool more = i + 1 < argc;
            if (a == "--base" && more) { anchor_voice = argv[++i]; }
            else if (a == "--anchor" && more) { if (!parse_float_arg(argv[++i], opt.anchor_strength)) return 1; }
            else if (a == "--vowel-fit" && more) { if (!parse_float_arg(argv[++i], opt.vowel_fit_strength)) return 1; }
            else if (a == "--id" && more) { opt.id = argv[++i]; }
            else if (a == "--display" && more) { opt.display = argv[++i]; }
            else if (a == "--notes" && more) { opt.notes = argv[++i]; }
            else if (a == "--no-calibrate") { opt.run_calibration = false; }
            else if (a == "--check") { check_only = true; }
            else if (a == "--demo" && more) { demo_wav = argv[++i]; }
            else { std::fprintf(stderr, "unknown or incomplete option '%s'\n", a.c_str()); return 1; }
        }

        if (!anchor_voice.empty()) {
            std::string err;
            if (!load_voice_any(anchor_voice, opt.anchor_profile, &err)) {
                std::fprintf(stderr, "cannot load --base '%s': %s\n", anchor_voice.c_str(), err.c_str());
                return 1;
            }
            opt.use_anchor_profile = true;
        }

        const fx::AudioData audio = read_audio_file(in_audio);
        AudioVoiceAnalysis an;
        CalibrationReport cal;
        const VoiceProfile p = seed_from_audio(audio.to_stereo(), audio.sample_rate, opt, &an, &cal);

        std::printf("audio analysis (%s, %.2fs, %.2fs voiced):\n", in_audio.c_str(), an.duration_sec, an.voiced_seconds);
        std::printf("  median F0   : %.1f Hz (p05=%.1f, p50=%.1f, p95=%.1f MIDI)\n",
                    an.median_f0_hz, an.p05_midi, an.p50_midi, an.p95_midi);
        std::printf("  median F1..3: %.0f / %.0f / %.0f Hz (tract_scale=%.3f)\n",
                    an.median_f1_hz, an.median_f2_hz, an.median_f3_hz, an.estimated_tract_scale);
        std::printf("  spectrum    : presence=%+.1f dB, air=%+.1f dB, flatness=%.2f\n",
                    an.presence_vs_body_db, an.air_vs_body_db, an.high_band_flatness);
        if (an.vibrato_detected) {
            std::printf("  vibrato     : %.2f Hz, +/-%.2f st\n", an.vibrato_rate_hz, an.vibrato_depth_st);
        }
        for (const std::string& w : an.warnings) std::fprintf(stderr, "warning: %s\n", w.c_str());
        print_traits(an.estimated_traits);
        if (opt.run_calibration) print_calibration(cal);

        if (check_only) return an.valid ? 0 : 2;

        std::string err;
        if (!save_voice_any(p, out_path, &an.estimated_traits, &err)) {
            std::fprintf(stderr, "%s\n", err.c_str());
            return 1;
        }
        std::printf("wrote %s (range %s..%s, %zu personas)\n",
                    out_path.c_str(),
                    midi_note_name(p.model.range_low).c_str(), midi_note_name(p.model.range_high).c_str(),
                    p.personas.names().size());
        if (!demo_wav.empty()) render_demo_wav(p, demo_wav);
        return 0;
    }

    int cmd_calibrate(int argc, char** argv) {
        if (argc < 4) {
            std::fprintf(stderr, "usage: %s calibrate <in> <out.wvc|.mvc> [--peak -9.0] [--iters 2] [--no-vowels] [--no-level] [--no-spectrum] [--demo out.wav]\n", argv[0]);
            return 1;
        }
        const std::string in_arg   = argv[2];
        const std::string out_path = argv[3];
        CalibrationOptions opt;
        std::string demo_wav;

        for (int i = 4; i < argc; ++i) {
            const std::string a = argv[i];
            const bool more = i + 1 < argc;
            if (a == "--peak" && more) { if (!parse_float_arg(argv[++i], opt.target_peak_db)) return 1; }
            else if (a == "--iters" && more) { opt.max_iterations = std::atoi(argv[++i]); }
            else if (a == "--no-vowels") { opt.balance_vowels = false; }
            else if (a == "--no-level") { opt.balance_level = false; }
            else if (a == "--no-spectrum") { opt.balance_spectrum = false; }
            else if (a == "--demo" && more) { demo_wav = argv[++i]; }
            else { std::fprintf(stderr, "unknown or incomplete option '%s'\n", a.c_str()); return 1; }
        }

        VoiceProfile p;
        std::string err;
        if (!load_voice_any(in_arg, p, &err)) {
            std::fprintf(stderr, "cannot load '%s': %s\n", in_arg.c_str(), err.c_str());
            return 1;
        }
        const CalibrationReport rep = calibrate_voice(p, opt);
        print_calibration(rep);

        const VoiceTraits est = estimate_traits(p);
        if (!save_voice_any(p, out_path, &est, &err)) {
            std::fprintf(stderr, "%s\n", err.c_str());
            return 1;
        }
        std::printf("wrote calibrated voicebank %s\n", out_path.c_str());
        if (!demo_wav.empty()) render_demo_wav(p, demo_wav);
        return 0;
    }

    int cmd_tune(int argc, char** argv) {
        if (argc < 4) {
            std::fprintf(stderr, "usage: %s tune <in.mid> <out.wav> [--voice VOICE] [--track N] [--style NAME] [--intensity 0..1] [--realism 0..1] [--transpose auto|N] [--chain NAME] [--check]\n", argv[0]);
            return 1;
        }
        const std::string midi_path = argv[2];
        const std::string out_wav   = argv[3];
        std::string voice_arg = "yune";
        std::string chain_name;
        int track_idx = -1;
        int manual_transpose = 0;
        bool check_only = false;
        PerformanceOptions opt;

        for (int i = 4; i < argc; ++i) {
            const std::string a = argv[i];
            const bool more = i + 1 < argc;
            if (a == "--voice" && more) { voice_arg = argv[++i]; }
            else if (a == "--track" && more) { track_idx = std::atoi(argv[++i]); }
            else if (a == "--style" && more) {
                if (!performance_style_from_name(argv[++i], opt.style)) {
                    std::fprintf(stderr, "unknown style '%s'\n", argv[i]);
                    return 1;
                }
            } else if (a == "--intensity" && more) { if (!parse_float_arg(argv[++i], opt.intensity)) return 1; }
            else if (a == "--realism" && more) {
                if (!parse_float_arg(argv[++i], opt.realism_strength)) return 1;
                opt.enable_realism = (opt.realism_strength > 0.0f);
            } else if (a == "--transpose" && more) {
                const std::string tv = argv[++i];
                if (tv == "auto") opt.auto_transpose = true;
                else manual_transpose = std::atoi(tv.c_str());
            } else if (a == "--chain" && more) { chain_name = argv[++i]; }
            else if (a == "--check") { check_only = true; }
            else { std::fprintf(stderr, "unknown or incomplete option '%s'\n", a.c_str()); return 1; }
        }

        VoiceProfile vp;
        std::string err;
        if (!load_voice_any(voice_arg, vp, &err)) {
            if (voice_arg == "yune") {
                vp = default_profile();
                std::fprintf(stderr, "note: voice 'yune' not found, using neutral template\n");
            } else {
                std::fprintf(stderr, "cannot load voice '%s': %s\n", voice_arg.c_str(), err.c_str());
                return 1;
            }
        }

        Singer singer(vp);
        const size_t loaded = singer.load_midi_file(midi_path, track_idx);
        if (loaded == 0) {
            std::fprintf(stderr, "no notes found in %s\n", midi_path.c_str());
            return 2;
        }
        if (manual_transpose != 0) {
            for (SynthNote& n : singer.mutable_notes()) {
                if (n.kind != NoteKind::Normal) continue;
                n.midi += manual_transpose;
                if (n.glide_from >= 0.0) n.glide_from += manual_transpose;
            }
        }
        // Supply fallback syllable "ら" on lyric-less MIDI notes so plain instrumental melodies still sing
        bool had_any_lyric = false;
        for (const SynthNote& n : singer.notes()) if (!n.morae.empty()) { had_any_lyric = true; break; }
        if (!had_any_lyric) {
            for (SynthNote& n : singer.mutable_notes()) {
                if (n.kind == NoteKind::Normal && n.event.empty()) n.morae = parse_lyric("ら", singer.parse_options());
            }
        }

        const PerformanceReport rep = retune_singer(singer, opt);
        std::printf("performance analysis (%s, voice=%s):\n", midi_path.c_str(), vp.display.c_str());
        std::printf("  notes      : %zu across %zu phrases (%.2f notes/sec, speed=%.2f)\n",
                    rep.analysis.note_count, rep.analysis.phrase_count,
                    rep.analysis.notes_per_second, rep.analysis.speed_factor);
        std::printf("  pitch range: %s..%s (median %s, tessitura=%.0f%%, out-of-comfort=%zu)\n",
                    midi_note_name(rep.analysis.min_midi).c_str(), midi_note_name(rep.analysis.max_midi).c_str(),
                    midi_note_name(rep.analysis.median_midi).c_str(),
                    rep.analysis.tessitura_ratio * 100.0f, rep.analysis.out_of_comfort_count);
        std::printf("  tuned      : fast_clarity=%.2f, elision=%.2f, portamento=%.3fs, reg_auto=%.2f, lanes=%zu\n",
                    rep.tuned_style.fast_clarity, rep.tuned_style.elision,
                    rep.tuned_style.portamento, rep.tuned_style.reg_auto, rep.lanes_added);
        for (const std::string& note : rep.notes) std::printf("  - %s\n", note.c_str());

        if (check_only) return 0;

        if (chain_name.empty()) {
            singer.save(out_wav);
        } else {
            StereoBuffer st = process_vocal(singer.render_stereo(), chain_name);
            float pk = 0.0f;
            for (size_t i = 0; i < st.size(); ++i) pk = std::max(pk, std::max(std::fabs(st.L[i]), std::fabs(st.R[i])));
            if (pk > 1e-6f) {
                const float g = 0.9f / pk;
                for (size_t i = 0; i < st.size(); ++i) { st.L[i] *= g; st.R[i] *= g; }
            }
            save_wav_stereo(st, out_wav);
        }
        std::printf("wrote %s\n", out_wav.c_str());
        return 0;
    }

} // namespace

int main(int argc, char** argv) {
    if (argc < 2) { print_usage(argv[0]); return 1; }
    const std::string cmd = argv[1];
    try {
        if (cmd == "archetypes") return cmd_archetypes();
        if (cmd == "audit")      return cmd_audit(argc, argv);
        if (cmd == "seed")       return cmd_seed(argc, argv);
        if (cmd == "morph")      return cmd_morph(argc, argv);
        if (cmd == "mutate")     return cmd_mutate(argc, argv);
        if (cmd == "fit")        return cmd_fit(argc, argv);
        if (cmd == "calibrate")  return cmd_calibrate(argc, argv);
        if (cmd == "tune")       return cmd_tune(argc, argv);
        if (cmd == "-h" || cmd == "--help" || cmd == "help") { print_usage(argv[0]); return 0; }
        std::fprintf(stderr, "unknown command '%s'\n", cmd.c_str());
        print_usage(argv[0]);
        return 1;
    } catch (const std::exception& e) {
        std::fprintf(stderr, "error: %s\n", e.what());
        return 1;
    }
}
