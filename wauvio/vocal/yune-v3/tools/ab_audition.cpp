// Yune V3.7 vs V3.8 (and V3.6 baseline) standardized A/B audition harness.
//
// Build:
//   g++ -std=c++17 -O2 -Wall -Wextra -Werror -pthread -I. wauvio/vocal/yune-v3/tools/ab_audition.cpp -o ab_audition
//
// Usage:
//   ./ab_audition [out_dir=ab_out] [--ablation] [--with-backing]
//
// Renders 6 standardized scenarios:
//   01_ballad              (Yune, 84 BPM)
//   02_fast_tempo          (Yune, 180 BPM)
//   03_high_register       (Yune, 118 BPM, soprano passaggio)
//   04_male_range          (Itsuki, 104 BPM)
//   05_yune_low_register   (Yune, 96 BPM, E3-B3 low-register identity check)
//   06_events_and_whisper       (Yune, 108 BPM, <whisper> + <giggle> + <laugh> + <sob> + <kyaa> + <hm?> + <waa>)
//   07_akari_upper_mid_bridge   (Akari, 132 BPM, upper-mid close/nasal hooks + quiet bridge de-stuffing check)

#include "wauvio/vocal/v3.hpp"
#include "wauvio/core/io.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <functional>
#include <iostream>
#include <string>
#include <vector>

namespace {

using namespace wauvio;
using namespace wauvio::vocal::v3;

struct AuditionConfig {
    std::string label;
    float phrase_shaping   = 0.60f;
    float fast_clarity     = 0.65f;
    float fricative_polish = 0.65f;
    float body_warmth      = 0.55f;
    float low_reg_identity = 0.65f;
    float transition_glue  = 0.60f;
    float glottal_realism  = 0.60f;
    float open_tract       = 0.65f;
    float source_realism   = 0.60f;
    float coart_bursts     = 0.65f;
    float head_bloom       = 0.65f;
    float micro_prosody    = 0.60f;
    bool  use_shortcuts    = false;
};

struct Metrics {
    double rms_db   = -120.0;
    double peak_db  = -120.0;
    double crest_db = 0.0;
    double body_pct = 0.0;  // 150-350 Hz energy share
    double honk_pct = 0.0;  // 950-1450 Hz energy share
    double pres_pct = 0.0;  // 2500-4500 Hz energy share (identity/presence)
    double sib_pct  = 0.0;  // 5500-12000 Hz energy share
};

double band_energy(const Buffer& x, int sr, double f_lo, double f_hi) {
    if (x.size() < 256) return 0.0;
    constexpr int N = 2048;
    constexpr int HOP = 1024;
    const int k0 = std::max(1, static_cast<int>(std::floor(f_lo * N / sr)));
    const int k1 = std::min(N / 2 - 1, static_cast<int>(std::ceil(f_hi * N / sr)));
    double acc = 0.0;
    for (size_t off = 0; off + N <= x.size(); off += HOP) {
        for (int k = k0; k <= k1; k += 2) {
            const double w = TWO_PI * static_cast<double>(k) / N;
            double re = 0.0, im = 0.0;
            for (int n = 0; n < N; ++n) {
                const double win = 0.5 - 0.5 * std::cos(TWO_PI * n / (N - 1));
                const double v = static_cast<double>(x[off + n]) * win;
                re += v * std::cos(w * n);
                im -= v * std::sin(w * n);
            }
            acc += re * re + im * im;
        }
    }
    return acc;
}

Metrics measure(const Buffer& x, int sr) {
    Metrics m;
    if (x.empty()) return m;
    double s2 = 0.0, pk = 0.0;
    for (float v : x) {
        const double dv = static_cast<double>(v);
        s2 += dv * dv;
        pk = std::max(pk, std::fabs(dv));
    }
    const double rms = std::sqrt(s2 / static_cast<double>(x.size()));
    m.rms_db   = 20.0 * std::log10(std::max(1e-9, rms));
    m.peak_db  = 20.0 * std::log10(std::max(1e-9, pk));
    m.crest_db = m.peak_db - m.rms_db;

    const double e_tot  = std::max(1e-12, band_energy(x, sr, 80.0, 12000.0));
    m.body_pct = 100.0 * band_energy(x, sr, 150.0, 350.0) / e_tot;
    m.honk_pct = 100.0 * band_energy(x, sr, 950.0, 1450.0) / e_tot;
    m.pres_pct = 100.0 * band_energy(x, sr, 2500.0, 4500.0) / e_tot;
    m.sib_pct  = 100.0 * band_energy(x, sr, 5500.0, 12000.0) / e_tot;
    return m;
}

Buffer match_rms(const Buffer& x, double target_rms_db) {
    if (x.empty()) return x;
    double s2 = 0.0;
    for (float v : x) s2 += static_cast<double>(v) * v;
    const double cur = 20.0 * std::log10(std::max(1e-9, std::sqrt(s2 / x.size())));
    const float g = static_cast<float>(std::pow(10.0, (target_rms_db - cur) / 20.0));
    Buffer out = x;
    for (float& v : out) v = std::max(-0.98f, std::min(0.98f, v * g));
    return out;
}

Buffer stitch_ab(const Buffer& a, const Buffer& b, int sr) {
    const Buffer am = match_rms(a, -18.0);
    const Buffer bm = match_rms(b, -18.0);
    const size_t gap = static_cast<size_t>(0.45 * sr);
    Buffer out;
    out.reserve(am.size() + gap + bm.size());
    out.insert(out.end(), am.begin(), am.end());
    out.insert(out.end(), gap, 0.f);
    out.insert(out.end(), bm.begin(), bm.end());
    return out;
}

Buffer add_simple_backing(const Buffer& vocal, double bpm, int sr) {
    Buffer out = vocal;
    const double beat_s = 60.0 / std::max(40.0, bpm);
    const double chords[4][3] = {
        { 220.00, 261.63, 329.63 }, // Am
        { 174.61, 220.00, 261.63 }, // F
        { 130.81, 196.00, 261.63 }, // C
        { 196.00, 246.94, 293.66 }  // G
    };
    for (size_t i = 0; i < out.size(); ++i) {
        const double t = static_cast<double>(i) / sr;
        const int beat_idx = static_cast<int>(t / beat_s);
        const double bt = t - beat_idx * beat_s;
        const int ch = (beat_idx / 4) % 4;
        // Soft warm electric-piano pad
        double pad = 0.0;
        const double env_p = std::min(1.0, bt / 0.03) * std::exp(-1.4 * bt);
        for (int k = 0; k < 3; ++k) pad += std::sin(TWO_PI * chords[ch][k] * t) * 0.33;
        // Gentle kick on beats 0 & 2
        double kick = 0.0;
        if (beat_idx % 2 == 0 && bt < 0.14) {
            const double kf = 52.0 + 95.0 * std::exp(-38.0 * bt);
            kick = std::sin(TWO_PI * kf * bt) * std::exp(-24.0 * bt);
        }
        const float mix = out[i] + static_cast<float>(0.09 * pad * env_p + 0.11 * kick);
        out[i] = std::max(-0.98f, std::min(0.98f, mix));
    }
    return out;
}

void apply_cfg(Singer& s, const AuditionConfig& c) {
    s.phrase_shaping(c.phrase_shaping);
    s.fast_clarity(c.fast_clarity);
    s.fricative_polish(c.fricative_polish);
    s.body_warmth(c.body_warmth);
    s.low_reg_identity(c.low_reg_identity);
    s.transition_glue(c.transition_glue);
    s.glottal_realism(c.glottal_realism);
    s.open_tract(c.open_tract);
    s.source_realism(c.source_realism);
    s.coart_bursts(c.coart_bursts);
    s.head_bloom(c.head_bloom);
    s.micro_prosody(c.micro_prosody);
}

struct Scenario {
    std::string name;
    std::string voice_id;
    double bpm;
    std::function<void(Singer&, bool)> build;
};

} // namespace

int main(int argc, char** argv) {
    std::string out_dir = "ab_out";
    bool ablation = false;
    bool with_backing = false;
    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        if (a == "--ablation") ablation = true;
        else if (a == "--with-backing") with_backing = true;
        else out_dir = a;
    }
    std::filesystem::create_directories(out_dir);

    constexpr int SR = 48000;
    std::vector<Scenario> scenarios = {
        { "01_ballad", "yune", 84.0, [](Singer& s, bool sc) {
            s.set_tempo(84.0).seed(101).natural(-1.f, 1).auto_expression(true);
            s.style().reg_auto = 0.45f;
            s.note(64, 480, sc ? "~さ" : "さ", 0.65f);
            s.note(66, 480, "く", 0.70f);
            s.note(68, 720, sc ? "/ら" : "ら", 0.78f);
            s.note(71, 480, "の", 0.80f);
            s.note(69, 960, sc ? "かぜ\\" : "かぜ", 0.74f);
            s.rest(360);
            s.note(68, 480, sc ? "~そ" : "そ", 0.66f);
            s.note(69, 480, "っ", 0.68f);
            s.note(71, 480, "と", 0.75f);
            s.note(73, 720, sc ? "/ゆ" : "ゆ", 0.82f);
            s.note(71, 960, sc ? "れる\\" : "れる", 0.70f);
        }},
        { "02_fast_tempo", "yune", 180.0, [](Singer& s, bool sc) {
            s.set_tempo(180.0).seed(202).natural(-1.f, 1).auto_expression(true);
            s.style().reg_auto = 0.40f;
            const char* ly[] = { "は", "し", "り", "だ", "す", "か", "ぜ", "を", "つ", "か", "ん", "で", "さ", "き", "へ", "!" };
            const int md[]   = { 69, 71, 73, 74, 73, 71, 69, 68, 69, 71, 73, 76, 74, 73, 71, 69 };
            for (int i = 0; i < 15; ++i) {
                std::string l = ly[i];
                if (sc && i == 0) l = "!" + l;
                if (sc && i == 14) l += "\\";
                s.note(md[i], (i == 14 ? 480 : 240), l, 0.78f);
            }
        }},
        { "03_high_register", "yune", 118.0, [](Singer& s, bool sc) {
            s.set_tempo(118.0).seed(303).natural(-1.f, 1).auto_expression(true);
            s.style().reg_auto = 0.70f;
            s.note(71, 480, "ひ", 0.76f);
            s.note(74, 480, "か", 0.80f);
            s.note(76, 720, sc ? "/り" : "り", 0.85f);
            s.note(78, 720, "の", 0.88f);
            s.note(81, 960, "う", 0.90f);
            s.note(79, 480, "み", 0.84f);
            s.note(76, 960, sc ? "へ\\" : "へ", 0.74f);
        }},
        { "04_male_range", "itsuki", 104.0, [](Singer& s, bool sc) {
            s.set_tempo(104.0).seed(404).natural(-1.f, 1).auto_expression(true);
            s.style().reg_auto = 0.45f;
            s.note(52, 480, sc ? "~よ" : "よ", 0.72f);
            s.note(55, 480, "る", 0.74f);
            s.note(57, 720, "の", 0.78f);
            s.note(60, 480, "ま", 0.80f);
            s.note(59, 720, "ち", 0.76f);
            s.note(55, 960, sc ? "で\\" : "で", 0.68f);
        }},
        { "05_yune_low_register", "yune", 96.0, [](Singer& s, bool sc) {
            // Directly probes Yune's bottom octave (E3=52 .. B3=59) for character identity retention
            s.set_tempo(96.0).seed(505).natural(-1.f, 1).auto_expression(true);
            s.style().reg_auto = 0.35f;
            s.note(57, 480, sc ? "~し" : "し", 0.68f);
            s.note(55, 480, "ず", 0.70f);
            s.note(54, 720, "か", 0.72f);
            s.note(52, 960, "な", 0.70f);
            s.rest(240);
            s.note(54, 480, "こ", 0.70f);
            s.note(55, 480, "え", 0.74f);
            s.note(59, 720, "の", 0.76f);
            s.note(57, 960, sc ? "まま\\" : "まま", 0.66f);
        }},
        { "06_events_and_whisper", "yune", 108.0, [](Singer& s, bool /*sc*/) {
            // Directly tests clean <whisper> + overhauled V3.8 vocal events
            s.set_tempo(108.0).seed(606).natural(-1.f, 1).auto_expression(true);
            s.note(64, 480, "そ", 0.65f).articulation(wauvio::music::Articulation::Whisper);
            s.note(66, 480, "っ", 0.65f).articulation(wauvio::music::Articulation::Whisper);
            s.note(68, 720, "と", 0.65f).articulation(wauvio::music::Articulation::Whisper);
            s.rest(240);
            s.event("giggle", 69, 0.65, 0.65f);
            s.rest(200);
            s.event("laugh", 66, 0.75, 0.70f);
            s.rest(200);
            s.event("hm?", 64, 0.45, 0.60f);
            s.rest(200);
            s.event("waa", 68, 0.50, 0.75f);
            s.rest(200);
            s.event("sob", 64, 0.85, 0.65f);
            s.rest(200);
            s.event("kyaa", 74, 0.55, 0.75f);
        }},
        { "07_akari_upper_mid_bridge", "akari", 132.0, [](Singer& s, bool /*sc*/) {
            // Stress-tests Akari upper-mid close/nasal vowels (い/う/ん/に/み) + quiet bridge + high hook leap
            s.set_tempo(132.0).seed(707).natural(-1.f, 1).auto_expression(true);
            s.style().reg_auto = 0.50f;
            s.note(72, 240, "つ", 0.84f);
            s.note(74, 240, "ぎ", 0.86f);
            s.note(79, 480, "い", 0.90f);
            s.note(76, 240, "に", 0.82f);
            s.note(74, 240, "み", 0.80f);
            s.note(79, 720, "う", 0.88f);
            s.rest(240);
            // Quiet bridge passage (~C5-E5 close/nasal vowels)
            s.note(72, 480, "き", 0.42f);
            s.note(74, 480, "み", 0.40f);
            s.note(76, 480, "ん", 0.38f);
            s.note(74, 720, "い", 0.36f);
        }}
    };

    std::vector<AuditionConfig> cfgs;
    cfgs.push_back({ "v38_baseline", 0.60f, 0.65f, 0.65f, 0.55f, 0.65f, 0.60f, 0.60f, 0.f, 0.f, 0.f, 0.f, 0.f, false });
    cfgs.push_back({ "v39_full",     0.60f, 0.65f, 0.65f, 0.55f, 0.65f, 0.60f, 0.60f, 0.65f, 0.60f, 0.65f, 0.65f, 0.60f, false });
    if (ablation) {
        cfgs.push_back({ "ablate_1_open_tract",     0.60f, 0.65f, 0.65f, 0.55f, 0.65f, 0.60f, 0.60f, 0.65f, 0.f, 0.f, 0.f, 0.f, false });
        cfgs.push_back({ "ablate_2_source_realism", 0.60f, 0.65f, 0.65f, 0.55f, 0.65f, 0.60f, 0.60f, 0.f, 0.60f, 0.f, 0.f, 0.f, false });
        cfgs.push_back({ "ablate_3_coart_bursts",   0.60f, 0.65f, 0.65f, 0.55f, 0.65f, 0.60f, 0.60f, 0.f, 0.f, 0.65f, 0.f, 0.f, false });
        cfgs.push_back({ "ablate_4_head_bloom",     0.60f, 0.65f, 0.65f, 0.55f, 0.65f, 0.60f, 0.60f, 0.f, 0.f, 0.f, 0.65f, 0.f, false });
        cfgs.push_back({ "ablate_5_micro_prosody",  0.60f, 0.65f, 0.65f, 0.55f, 0.65f, 0.60f, 0.60f, 0.f, 0.f, 0.f, 0.f, 0.60f, false });
    }

    std::printf("%-44s | %7s | %7s | %6s | %6s | %6s | %6s | %6s\n",
                "Clip", "RMS dB", "Peak dB", "Crest", "Body%", "Honk%", "Pres%", "Sib%");
    std::printf("---------------------------------------------+---------+---------+--------+--------+--------+--------+-------\n");

    for (const auto& sc : scenarios) {
        VoiceProfile vp;
        std::string err;
        if (!make_voice(sc.voice_id, vp, &err)) {
            std::cerr << "Failed to load voice '" << sc.voice_id << "': " << err << "\n";
            return 1;
        }
        Buffer buf_v38, buf_v39;
        for (const auto& cfg : cfgs) {
            Singer s(vp);
            apply_cfg(s, cfg);
            sc.build(s, cfg.use_shortcuts);
            Buffer wav = s.render(SR);
            const Metrics m = measure(wav, SR);
            const std::string tag = sc.name + "_" + cfg.label;
            std::printf("%-44s | %7.2f | %7.2f | %6.2f | %5.2f%% | %5.2f%% | %5.2f%% | %5.2f%%\n",
                        tag.c_str(), m.rms_db, m.peak_db, m.crest_db, m.body_pct, m.honk_pct, m.pres_pct, m.sib_pct);
            save_wav_tagged(wav, out_dir + "/" + tag + ".wav", SUB_VOCAL, { make_singer_tag(vp.id, VOCAL_GEN_V3) }, SR);
            if (with_backing && (cfg.label == "v38_baseline" || cfg.label == "v39_full")) {
                save_wav_tagged(add_simple_backing(wav, sc.bpm, SR), out_dir + "/" + tag + "_mix.wav", SUB_VOCAL, { make_singer_tag(vp.id, VOCAL_GEN_V3) }, SR);
            }
            if (cfg.label == "v38_baseline") buf_v38 = wav;
            if (cfg.label == "v39_full")     buf_v39 = wav;
        }
        save_wav_tagged(stitch_ab(buf_v38, buf_v39, SR), out_dir + "/" + sc.name + "_AB_v38_then_v39.wav", SUB_VOCAL, { make_singer_tag(vp.id, VOCAL_GEN_V3) }, SR);
    }
    std::cout << "\nWrote V3.9 A/B audition WAVs to " << out_dir << "/\n";
    return 0;
}
