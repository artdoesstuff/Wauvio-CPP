// probe_plucked: measures the targets the plucked-string model is tuned against, per instrument, and writes plucked_probe.csv.
//
//   g++ -std=c++17 -O2 -I<repo root> wauvio/ext/tools/probe_plucked.cpp -o probe_plucked
//   ./probe_plucked [--out FILE] [--only TEXT]
//
// Only instruments whose recipe.plucked.kind != None are measured. Spectra use a clean copy (no twang, drive, extra strings or chord notes).
//   H1..H8_db             first 0.2 s partial levels at C4 mf relative to the strongest (shows the pluck-position / pickup comb)
//   t20_h1/h3/h5_ms       time for partial 1/3/5 (C3 mf, 4 s note) to fall 20 dB from its 20-60 ms level: frequency-dependent decay
//   slope_early/late_dBs  decay slope of partial 1 over 0.1-0.4 s and 0.8-1.6 s (two-stage decay: late slope shallower than early)
//   inharm_h10_cents      measured partial 10 of C3 vs 10 x f0 in cents (stiffness B: cents = 1731 ln sqrt(1 + 100 B))
//   hcent_pp/mf/ff_hz     harmonic centroid of the first 0.2 s at C4 (velocity-dependent brightness)
//   hcent_c2/c4/c6_hz     same at C2, C4 and C6 at mf (register)
//   pick_hf_db            energy above 3 kHz in the first 8 ms relative to 8-100 ms (pick / finger transient)
//   rms_dbfs              C4 mf RMS of the full instrument
#include "probe_common.hpp"

namespace {
    struct Out { std::ofstream f; std::string only; int count = 0; };
    double partial_db(const std::vector<float>& x, double fc, double f0, size_t a0, size_t L, int sr, double* freq_out = nullptr) {
        size_t N = 16384; while (N < L) N <<= 1; auto P = power_spectrum(x, a0, L, N); const double bn = static_cast<double>(sr) / N;
        size_t lo = static_cast<size_t>(std::max(1.0, (fc - 0.15 * f0) / bn)), hi = static_cast<size_t>((fc + 0.15 * f0) / bn) + 1, pk = lo;
        for (size_t k = lo; k <= hi && k + 1 < P.size(); ++k) if (P[k] > P[pk]) pk = k;
        if (freq_out && pk > 0 && pk + 1 < P.size()) { const double l = std::log(P[pk - 1] + 1e-30), m = std::log(P[pk] + 1e-30), r = std::log(P[pk + 1] + 1e-30); *freq_out = (pk + 0.5 * (l - r) / (l - 2 * m + r)) * bn; }
        return 10.0 * std::log10(std::max(1e-30, P[pk]));
    }
    template <class T> void visit(Out& o, const char* family, const char* cls, const char*) {
        if constexpr (std::is_base_of<music::ModeledInstrument, T>::value && std::is_default_constructible<T>::value && !std::is_abstract<T>::value) {
            auto probe = std::make_shared<T>();
            if (probe->recipe.plucked.kind == music::TimbreRecipe::Plucked::Kind::None) return;
            const std::string hay = lower(std::string(family) + " " + cls + " " + probe->name);
            if (!o.only.empty() && hay.find(lower(o.only)) == std::string::npos) return;
            const int sr = global_config().sample_rate; using music::Dynamics;
            auto real = std::make_shared<T>(); auto clean = std::make_shared<T>();
            clean->recipe.plucked.twang_cents = 0; clean->recipe.plucked.drive = 0; clean->recipe.plucked.extra_strings = 0; clean->recipe.plucked.chord_notes = 0;
            clean->recipe.art_pitch_shift.clear();
            auto render = [&](T& inst, int midi, double dur, Dynamics d) { return mono(inst.play(midi, dur, d, music::Articulation::Sustain).audio); };
            const auto c4 = render(*real, 60, 1.5, Dynamics::mf); const double rms = rms_db_of(c4);
            const double f4 = theory::midi_to_freq(60), f3 = theory::midi_to_freq(48);
            const auto cm = render(*clean, 60, 1.5, Dynamics::mf), cp = render(*clean, 60, 1.5, Dynamics::pp), cf = render(*clean, 60, 1.5, Dynamics::ff);
            const auto c2 = render(*clean, 36, 1.5, Dynamics::mf), c6 = render(*clean, 84, 1.5, Dynamics::mf), long3 = render(*clean, 48, 4.0, Dynamics::mf);
            const size_t a0 = static_cast<size_t>(0.01 * sr), L02 = static_cast<size_t>(0.2 * sr);
            double H[9] = {}, hmax = 1e-30;
            for (int h = 1; h <= 8; ++h) { H[h] = partial_db(cm, h * f4, f4, a0, L02, sr); hmax = std::max(hmax, H[h]); }
            auto t20 = [&](int h) { const double fc = h * f3; double ref = 0, tt = NAN; for (double t0 = 0.02; t0 < 3.9; t0 += 0.02) {
                const double d = partial_db(long3, fc, f3, static_cast<size_t>(t0 * sr), static_cast<size_t>(0.04 * sr), sr); if (t0 < 0.03) ref = d; else if (d < ref - 20.0) { tt = (t0 - 0.02) * 1000.0; break; } } return tt; };
            auto slope = [&](double ta, double tb) { const double d1 = partial_db(long3, f3, f3, static_cast<size_t>(ta * sr), static_cast<size_t>(0.05 * sr), sr), d2 = partial_db(long3, f3, f3, static_cast<size_t>(tb * sr), static_cast<size_t>(0.05 * sr), sr); return (d2 - d1) / (tb - ta); };
            double fh = NAN; partial_db(long3, 10 * f3, f3, static_cast<size_t>(0.01 * sr), static_cast<size_t>(0.25 * sr), sr, &fh);
            double e1 = 0, e2 = 0; { const size_t n8 = static_cast<size_t>(0.008 * sr), n100 = static_cast<size_t>(0.1 * sr);
                auto hf = [&](size_t a, size_t L) { auto P = power_spectrum(cm, a, L, 16384); double q = 0; const size_t k0 = static_cast<size_t>(3000.0 / (static_cast<double>(sr) / 16384)); for (size_t k = k0; k < P.size(); ++k) q += P[k]; return q / L; };
                (void)n100; e1 = hf(0, n8); e2 = hf(n8, static_cast<size_t>(0.092 * sr)); }
            o.f << o.count + 1 << ',' << family << ",\"" << probe->name << "\"," << cls;
            for (int h = 1; h <= 8; ++h) o.f << ',' << num(H[h] - hmax, 1);
            o.f << ',' << num(t20(1)) << ',' << num(t20(3)) << ',' << num(t20(5)) << ',' << num(slope(0.1, 0.4), 1) << ',' << num(slope(0.8, 1.6), 1)
                << ',' << num(std::isnan(fh) ? NAN : 1200.0 * std::log2(fh / (10.0 * f3)), 1)
                << ',' << num(harm_centroid(cp, a0, L02, f4, sr)) << ',' << num(harm_centroid(cm, a0, L02, f4, sr)) << ',' << num(harm_centroid(cf, a0, L02, f4, sr))
                << ',' << num(harm_centroid(c2, a0, L02, theory::midi_to_freq(36), sr)) << ',' << num(harm_centroid(cm, a0, L02, f4, sr)) << ',' << num(harm_centroid(c6, a0, L02, theory::midi_to_freq(84), sr))
                << ',' << num(10.0 * std::log10(std::max(1e-30, e1 / std::max(1e-30, e2))), 1) << ',' << num(rms, 1) << '\n';
            ++o.count;
        }
    }
}

int main(int argc, char** argv) {
    Out o; std::string path = "plucked_probe.csv";
    for (int i = 1; i < argc; ++i) { const std::string a = argv[i]; if (a == "--out" && i + 1 < argc) path = argv[++i]; else if (a == "--only" && i + 1 < argc) o.only = argv[++i]; }
    o.f.open(path);
    o.f << "index,family,name,class,H1_db,H2_db,H3_db,H4_db,H5_db,H6_db,H7_db,H8_db,t20_h1_ms,t20_h3_ms,t20_h5_ms,slope_early_dBs,slope_late_dBs,inharm_h10_cents,"
           "hcent_pp_hz,hcent_mf_hz,hcent_ff_hz,hcent_c2_hz,hcent_c4_hz,hcent_c6_hz,pick_hf_db,rms_dbfs\n";
#define WAUVIO_VISIT(family, cls, base) visit<instruments::cls>(o, #family, #cls, #base);
    WAUVIO_CLASS_CATALOG(WAUVIO_VISIT)
#undef WAUVIO_VISIT
    std::printf("%d instruments measured -> %s\n", o.count, path.c_str());
    return 0;
}
