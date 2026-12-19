// ab_audition: standardized V3.6 vs V3.7 A/B listening & objective spectral audition harness.
// Covers 4 canonical test phrases:
//   01_ballad        (Yune, 84 BPM, lyrical phrase peaks, vowel hiatus, phrase-final release)
//   02_fast_tempo    (Yune, 180 BPM, rapid 16th-note /s,sh,ts,ch,k,t,r/ articulation)
//   03_high_register (Yune, 118 BPM, ascending passaggio B4 -> G5 -> A5 with reg_auto)
//   04_male_range    (Itsuki, 104 BPM, baritone/tenor melody crossing male passaggio)
//
// Usage:
//   g++ -std=c++17 -O2 -Wall -Wextra -Werror -pthread ab_audition.cpp -o ab_audition
//   WAUVIO_VOICEBANKS_DIR=wauvio/vocal/yune-v3/voicebanks ./ab_audition [outdir=ab_out] [--ablation] [--only SUBSTR]
#include "../../v3_fx.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <functional>
#include <string>
#include <vector>

using namespace wauvio;
using namespace wauvio::vocal::v3;

struct Metrics {
    double rms_db = -120.0;
    double peak_db = -120.0;
    double crest_db = 0.0;
    double body_pct = 0.0;   // 180..350 Hz share of total band energy
    double honk_pct = 0.0;   // 1000..1450 Hz share
    double sib_pct  = 0.0;   // 5000..10000 Hz share
    bool finite = true;
};

static void fft_inplace(std::vector<double>& re, std::vector<double>& im) {
    const size_t n = re.size();
    for (size_t i = 1, j = 0; i < n; ++i) {
        size_t bit = n >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) { std::swap(re[i], re[j]); std::swap(im[i], im[j]); }
    }
    for (size_t len = 2; len <= n; len <<= 1) {
        const double ang = -TWO_PI / static_cast<double>(len);
        const double wr = std::cos(ang), wi = std::sin(ang);
        for (size_t i = 0; i < n; i += len) {
            double cr = 1.0, ci = 0.0;
            for (size_t k = 0; k < len / 2; ++k) {
                const size_t u = i + k, v = i + k + len / 2;
                const double xr = re[v] * cr - im[v] * ci;
                const double xi = re[v] * ci + im[v] * cr;
                re[v] = re[u] - xr; im[v] = im[u] - xi;
                re[u] += xr;        im[u] += xi;
                const double nr = cr * wr - ci * wi;
                ci = cr * wi + ci * wr; cr = nr;
            }
        }
    }
}

static Metrics analyze(const Buffer& b, int sr) {
    Metrics m;
    if (b.empty()) return m;
    double e2 = 0.0, pk = 0.0;
    for (float x : b) {
        if (!std::isfinite(x)) m.finite = false;
        const double ax = std::fabs(static_cast<double>(x));
        if (ax > pk) pk = ax;
        e2 += static_cast<double>(x) * static_cast<double>(x);
    }
    const double rms = std::sqrt(e2 / static_cast<double>(b.size()));
    m.rms_db = 20.0 * std::log10(std::max(1e-9, rms));
    m.peak_db = 20.0 * std::log10(std::max(1e-9, pk));
    m.crest_db = m.peak_db - m.rms_db;

    constexpr size_t N = 1024;
    constexpr size_t hop = 512;
    std::vector<double> win(N), re(N), im(N);
    for (size_t i = 0; i < N; ++i) win[i] = 0.5 * (1.0 - std::cos(TWO_PI * double(i) / double(N - 1)));

    double e_tot = 1e-12, e_body = 0.0, e_honk = 0.0, e_sib = 0.0;
    const double bin_hz = double(sr) / double(N);
    for (size_t pos = 0; pos + N <= b.size(); pos += hop) {
        for (size_t i = 0; i < N; ++i) { re[i] = double(b[pos + i]) * win[i]; im[i] = 0.0; }
        fft_inplace(re, im);
        for (size_t k = 1; k <= N / 2; ++k) {
            const double hz = double(k) * bin_hz;
            const double p = re[k] * re[k] + im[k] * im[k];
            e_tot += p;
            if (hz >= 180.0 && hz <= 350.0) e_body += p;
            else if (hz >= 1000.0 && hz <= 1450.0) e_honk += p;
            else if (hz >= 5000.0 && hz <= 10000.0) e_sib += p;
        }
    }
    m.body_pct = 100.0 * e_body / e_tot;
    m.honk_pct = 100.0 * e_honk / e_tot;
    m.sib_pct  = 100.0 * e_sib  / e_tot;
    return m;
}

static void match_rms_and_peak(Buffer& b, float target_rms = 0.14f) {
    double e2 = 0.0;
    for (float x : b) e2 += double(x) * double(x);
    const double rms = std::sqrt(e2 / std::max<size_t>(1, b.size()));
    if (rms > 1e-6) {
        const float g = static_cast<float>(double(target_rms) / rms);
        for (float& x : b) x *= g;
    }
    float pk = 0.f;
    for (float x : b) pk = std::max(pk, std::fabs(x));
    if (pk > 0.92f) {
        const float g = 0.92f / pk;
        for (float& x : b) x *= g;
    }
}

static Buffer stitch_ab(Buffer a, Buffer b, int sr) {
    match_rms_and_peak(a);
    match_rms_and_peak(b);
    Buffer out;
    out.reserve(a.size() + b.size() + static_cast<size_t>(0.45 * sr));
    out.insert(out.end(), a.begin(), a.end());
    out.insert(out.end(), static_cast<size_t>(0.45 * sr), 0.f);
    out.insert(out.end(), b.begin(), b.end());
    return out;
}

struct AuditionConfig {
    std::string tag;
    std::function<void(Singer&)> apply;
};

struct Scenario {
    std::string name;
    std::string voice_id;
    double bpm;
    std::function<void(Singer&, bool shortcuts)> write_notes;
};

int main(int argc, char** argv) {
    std::string outdir = "ab_out", only;
    bool ablation = false;
    for (int i = 1; i < argc; ++i) {
        if (!std::strcmp(argv[i], "--ablation")) ablation = true;
        else if (!std::strcmp(argv[i], "--only") && i + 1 < argc) only = argv[++i];
        else if (argv[i][0] != '-') outdir = argv[i];
    }
    std::filesystem::create_directories(outdir);
    const int sr = global_config().sample_rate;

    const std::vector<Scenario> scenarios = {
        {
            "01_ballad", "yune", 84.0,
            [](Singer& s, bool sc) {
                s.parse_options().particles = true;
                const char* lyr_plain[] = { "あ", "お", "い", "そ", "ら", "へ", "ゆ", "め", "を", "の", "せ", "て" };
                const char* lyr_short[] = { "~あ", "お", "い", "/そ", "ら", "へ\\", "~ゆ", "め", "を", "/の", "せ", "て\\" };
                const int pit[] = { 64, 67, 69, 71, 74, 71, 67, 69, 71, 74, 76, 72 };
                const int dur[] = { 480, 480, 480, 480, 720, 960, 480, 480, 480, 480, 720, 1200 };
                for (int i = 0; i < 12; ++i) {
                    if (i == 6) s.rest(480);
                    s.note(pit[i], dur[i], sc ? lyr_short[i] : lyr_plain[i], 0.76f);
                }
            }
        },
        {
            "02_fast_tempo", "yune", 180.0,
            [](Singer& s, bool sc) {
                // 16th notes at 180 BPM (~83 ms each) packed with Japanese sibilants, affricates, stops & taps
                const char* lyr[] = { "さ", "し", "す", "せ", "そ", "た", "ち", "つ", "て", "と", "ら", "り", "る", "れ", "ろ", "か" };
                const int pit[] = { 69, 71, 72, 74, 76, 74, 72, 71, 69, 71, 72, 74, 76, 79, 76, 74 };
                for (int i = 0; i < 16; ++i) {
                    std::string l = lyr[i];
                    if (sc && (i == 0 || i == 5)) l = "!" + l;
                    if (sc && i == 15) l += "\\";
                    s.note(pit[i], (i == 15) ? 480 : 120, l, 0.82f);
                }
            }
        },
        {
            "03_high_register", "yune", 118.0,
            [](Singer& s, bool sc) {
                s.style().reg_auto = 0.55f;
                const char* lyr[] = { "ひ", "か", "り", "の", "さ", "き", "へ", "と", "ぶ" };
                const int pit[] = { 69, 71, 74, 76, 78, 79, 81, 83, 81 };
                const int dur[] = { 480, 480, 480, 480, 480, 480, 720, 720, 1200 };
                for (int i = 0; i < 9; ++i) {
                    std::string l = lyr[i];
                    if (sc && i == 6) l = "/" + l;
                    if (sc && i == 8) l += "\\";
                    s.note(pit[i], dur[i], l, 0.80f);
                }
            }
        },
        {
            "04_male_range", "itsuki", 104.0,
            [](Singer& s, bool sc) {
                s.style().reg_auto = 0.55f;
                const char* lyr[] = { "よ", "る", "の", "か", "ぜ", "に", "き", "え", "る" };
                const int pit[] = { 55, 57, 59, 60, 62, 64, 67, 65, 64 };
                const int dur[] = { 480, 480, 480, 480, 480, 720, 720, 480, 1200 };
                for (int i = 0; i < 9; ++i) {
                    std::string l = lyr[i];
                    if (sc && i == 0) l = "~" + l;
                    if (sc && i == 6) l = "/" + l;
                    if (sc && i == 8) l += "\\";
                    s.note(pit[i], dur[i], l, 0.78f);
                }
            }
        }
    };

    auto set_v36 = [](Singer& s) {
        s.phrase_shaping(0.f).fast_clarity(0.f).fricative_polish(0.f).body_warmth(0.f);
    };

    std::vector<AuditionConfig> configs = {
        { "v36_baseline", set_v36 },
        { "v37_full",     [](Singer&) {} }
    };
    if (ablation) {
        configs.push_back({ "ablate_1_phrase_shaping",   [&](Singer& s) { set_v36(s); s.phrase_shaping(0.60f); } });
        configs.push_back({ "ablate_2_fast_clarity",     [&](Singer& s) { set_v36(s); s.fast_clarity(0.65f); } });
        configs.push_back({ "ablate_3_fricative_polish", [&](Singer& s) { set_v36(s); s.fricative_polish(0.65f); } });
        configs.push_back({ "ablate_4_body_warmth",      [&](Singer& s) { set_v36(s); s.body_warmth(0.55f); } });
    }

    std::printf("%-40s | %7s | %7s | %6s | %6s | %6s | %6s\n",
                "Clip", "RMS dB", "Peak dB", "Crest", "Body%", "Honk%", "Sib%");
    std::printf("-----------------------------------------+---------+---------+--------+--------+--------+-------\n");

    for (const auto& sc : scenarios) {
        if (!only.empty() && sc.name.find(only) == std::string::npos) continue;
        VoiceProfile vp; std::string err;
        if (!make_voice(sc.voice_id, vp, &err)) {
            std::fprintf(stderr, "Failed to load voice '%s': %s\n", sc.voice_id.c_str(), err.c_str());
            return 1;
        }
        Buffer b_v36, b_v37;
        for (const auto& cfg : configs) {
            Singer s(vp);
            s.set_tempo(sc.bpm);
            cfg.apply(s);
            sc.write_notes(s, false);
            Buffer b = s.render(sr);
            const Metrics m = analyze(b, sr);
            const std::string label = sc.name + "_" + cfg.tag;
            std::printf("%-40s | %7.2f | %7.2f | %6.2f | %5.2f%% | %5.2f%% | %5.2f%%%s\n",
                        label.c_str(), m.rms_db, m.peak_db, m.crest_db, m.body_pct, m.honk_pct, m.sib_pct,
                        m.finite ? "" : " [NON-FINITE!]");
            if (cfg.tag == "v36_baseline") b_v36 = b;
            if (cfg.tag == "v37_full") b_v37 = b;
            match_rms_and_peak(b);
            save_wav(b, outdir + "/" + label + ".wav", sr);
        }
        Buffer ab = stitch_ab(b_v36, b_v37, sr);
        save_wav(ab, outdir + "/" + sc.name + "_AB_v36_then_v37.wav", sr);

        if (ablation) {
            Singer s(vp);
            s.set_tempo(sc.bpm);
            sc.write_notes(s, true);
            Buffer b = s.render(sr);
            const Metrics m = analyze(b, sr);
            const std::string label = sc.name + "_v37_with_shortcuts";
            std::printf("%-40s | %7.2f | %7.2f | %6.2f | %5.2f%% | %5.2f%% | %5.2f%%%s\n",
                        label.c_str(), m.rms_db, m.peak_db, m.crest_db, m.body_pct, m.honk_pct, m.sib_pct,
                        m.finite ? "" : " [NON-FINITE!]");
            match_rms_and_peak(b);
            save_wav(b, outdir + "/" + label + ".wav", sr);
        }
    }
    std::printf("\nWrote A/B audition WAVs to %s/\n", outdir.c_str());
    return 0;
}
