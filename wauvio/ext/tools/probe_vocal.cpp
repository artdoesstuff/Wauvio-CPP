// probe_vocal: measures what the vocal model is tuned against and writes vocal_probe.csv and vocal_harmonics.csv.
//
//   g++ -std=c++17 -O2 -I<repo root> wauvio/ext/tools/probe_vocal.cpp -o probe_vocal
//   ./probe_vocal [--out FILE] [--only TEXT]
//
// Only instruments with recipe.vocal.kind != None are measured. Spectral measurements use a clean copy (vibrato, jitter, shimmer, scoop and
// ensemble off) so harmonics are sharp lines.
//   vocal_probe.csv      att_pp/mf/ff_ms (10->90% rise, real instrument), hcent_c3/c4/c5_hz (harmonic centroid), singer_db (mean harmonic level
//                        2.4-3.4 kHz minus the strongest harmonic below 1 kHz, C3 mf), floor_db (inter-harmonic energy / total, C3 mf), rms_dbfs
//   vocal_harmonics.csv  per instrument: harmonic amplitudes in dB (re strongest) at C3, C4 and C6, harmonics 1..40 (formants = envelope peaks)
#include "../../ext.hpp"
#include "instrument_catalog.hpp"
#include <algorithm>
#include <cmath>
#include <complex>
#include <cstdio>
#include <fstream>
#include <memory>
#include <string>
#include <vector>
using namespace wauvio;

namespace {
    std::string lower(std::string s) { for (auto& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c))); return s; }
    void fft(std::vector<std::complex<double>>& a) {
        const size_t n = a.size();
        for (size_t i = 1, j = 0; i < n; ++i) { size_t bit = n >> 1; for (; j & bit; bit >>= 1) j ^= bit; j ^= bit; if (i < j) std::swap(a[i], a[j]); }
        for (size_t len = 2; len <= n; len <<= 1) {
            const double ang = -2.0 * M_PI / static_cast<double>(len); const std::complex<double> wl(std::cos(ang), std::sin(ang));
            for (size_t i = 0; i < n; i += len) { std::complex<double> w(1); for (size_t k = 0; k < len / 2; ++k) {
                auto u = a[i + k], v = a[i + k + len / 2] * w; a[i + k] = u + v; a[i + k + len / 2] = u - v; w *= wl; } }
        }
    }
    std::vector<double> power_spectrum(const std::vector<float>& x, size_t from, size_t len, size_t N) {
        std::vector<std::complex<double>> a(N, 0.0);
        for (size_t i = 0; i < len && from + i < x.size(); ++i) a[i] = x[from + i] * (0.5 - 0.5 * std::cos(2.0 * M_PI * static_cast<double>(i) / static_cast<double>(len - 1)));
        fft(a); std::vector<double> p(N / 2); for (size_t k = 0; k < N / 2; ++k) p[k] = std::norm(a[k]); return p;
    }
    double centroid(const std::vector<float>& x, size_t from, size_t len, int sr) {
        size_t N = 16384; while (N < len) N <<= 1; auto p = power_spectrum(x, from, len, N); double num = 0, den = 0;
        for (size_t k = 1; k < p.size(); ++k) { const double m = std::sqrt(p[k]); num += m * (static_cast<double>(k) * sr / N); den += m; }
        return den > 1e-12 ? num / den : NAN;
    }
    std::vector<float> mono(const StereoBuffer& b) { std::vector<float> m(b.L.size()); for (size_t i = 0; i < m.size(); ++i) m[i] = 0.5f * (b.L[i] + b.R[i]); return m; }
    double attack_ms(const std::vector<float>& x, int sr) {
        const size_t hop = static_cast<size_t>(0.001 * sr), win = static_cast<size_t>(0.002 * sr), lim = std::min(x.size(), static_cast<size_t>(0.3 * sr));
        std::vector<double> env; for (size_t i = 0; i + win < lim; i += hop) { double s = 0; for (size_t k = 0; k < win; ++k) s += static_cast<double>(x[i + k]) * x[i + k]; env.push_back(std::sqrt(s / win)); }
        double ref = 0; for (double e : env) ref = std::max(ref, e);
        double t10 = -1, t90 = -1; for (size_t i = 0; i < env.size(); ++i) { if (t10 < 0 && env[i] >= 0.1 * ref) t10 = static_cast<double>(i); if (t90 < 0 && env[i] >= 0.9 * ref) { t90 = static_cast<double>(i); break; } }
        return (t10 >= 0 && t90 >= 0) ? (t90 - t10) * hop * 1000.0 / sr : NAN;
    }
    // centroid of the harmonic peaks only (amplitude-weighted), so breath noise does not inflate it
    double harm_centroid(const std::vector<float>& x, size_t from, size_t len, double f0, int sr) {
        const size_t N = 65536; auto P = power_spectrum(x, from, len, N); const double bin = static_cast<double>(sr) / N; double num = 0, den = 0;
        for (int h = 1; h <= 60; ++h) { const double fc = h * f0; if (fc > 0.45 * sr) break;
            const size_t lo = static_cast<size_t>(std::max(1.0, (fc - 0.12 * f0) / bin)), hi = static_cast<size_t>((fc + 0.12 * f0) / bin) + 1; double pk = 0;
            for (size_t k = lo; k <= hi && k < P.size(); ++k) pk = std::max(pk, P[k]);
            num += fc * std::sqrt(pk); den += std::sqrt(pk); }
        return den > 0 ? num / den : NAN;
    }
    double rms_db_of(const std::vector<float>& x) { double s = 0; for (float v : x) s += static_cast<double>(v) * v; return 10.0 * std::log10(std::max(1e-20, s / std::max<size_t>(1, x.size()))); }
    std::string num(double v, int p = 0) { char b[32]; if (std::isnan(v)) return ""; std::snprintf(b, sizeof b, "%.*f", p, v); return b; }
    double db(double x) { return 10.0 * std::log10(std::max(1e-30, x)); }

    struct Out { std::ofstream f, h; std::string only; int count = 0; };
    std::vector<double> harmonics(const std::vector<float>& x, double f0, size_t a0, size_t L, int sr, int nh) {
        size_t N = 16384; while (N < L) N <<= 1; auto P = power_spectrum(x, a0, L, N); const double bn = static_cast<double>(sr) / N; std::vector<double> d; double mx = 1e-30;
        for (int h = 1; h <= nh; ++h) { const double fc = h * f0; if (fc > 0.45 * sr) { d.push_back(-200.0); continue; }
            size_t lo = static_cast<size_t>(std::max(1.0, (fc - 0.15 * f0) / bn)), hi = static_cast<size_t>((fc + 0.15 * f0) / bn) + 1; double pk = 0;
            for (size_t k = lo; k <= hi && k < P.size(); ++k) pk = std::max(pk, P[k]); d.push_back(pk); mx = std::max(mx, pk); }
        for (auto& v : d) v = (v <= 0 ? -200.0 : 10.0 * std::log10(v / mx)); return d;
    }
    template <class T> void visit(Out& o, const char* family, const char* cls, const char*) {
        if constexpr (std::is_base_of<music::ModeledInstrument, T>::value && std::is_default_constructible<T>::value && !std::is_abstract<T>::value) {
            auto probe = std::make_shared<T>();
            if (probe->recipe.vocal.kind == music::TimbreRecipe::Vocal::Kind::None) return;
            const std::string hay = lower(std::string(family) + " " + cls + " " + probe->name);
            if (!o.only.empty() && hay.find(lower(o.only)) == std::string::npos) return;
            const int sr = global_config().sample_rate; using music::Dynamics;
            auto real = std::make_shared<T>(); auto clean = std::make_shared<T>();
            auto& v = clean->recipe.vocal; v.vib_depth_cents = 0; v.jitter_cents = 0; v.shimmer = 0; v.scoop_cents = 0; v.ensemble_voices = 1; v.ensemble_drift_cents = 0; v.vib_am = 0;
            auto render = [&](T& inst, int midi, double dur, Dynamics d) { return mono(inst.play(midi, dur, d, music::Articulation::Sustain).audio); };
            const auto rm = render(*real, 60, 1.5, Dynamics::mf);
            const double a_pp = attack_ms(render(*real, 60, 1.2, Dynamics::pp), sr), a_mf = attack_ms(rm, sr), a_ff = attack_ms(render(*real, 60, 1.2, Dynamics::ff), sr);
            const auto c3 = render(*clean, 48, 1.5, Dynamics::mf), c4 = render(*clean, 60, 1.5, Dynamics::mf), c5 = render(*clean, 72, 1.5, Dynamics::mf), c6 = render(*clean, 84, 1.5, Dynamics::mf);
            const double f3 = theory::midi_to_freq(48), f4 = theory::midi_to_freq(60), f5 = theory::midi_to_freq(72), f6 = theory::midi_to_freq(84);
            const size_t a0 = static_cast<size_t>(0.5 * sr), L = static_cast<size_t>(0.8 * sr);
            auto h3 = harmonics(c3, f3, a0, L, sr, 40), h4 = harmonics(c4, f4, a0, L, sr, 40), h6 = harmonics(c6, f6, a0, L, sr, 40);
            double sg = 0, sgn = 0, lowmax = -200; for (int h = 1; h <= 40; ++h) { const double f = h * f3; if (f < 1000) lowmax = std::max(lowmax, h3[h - 1]); if (f >= 2400 && f <= 3400) { sg += h3[h - 1]; ++sgn; } }
            const double singer = sgn > 0 ? sg / sgn - lowmax : NAN;
            size_t N = 65536; auto P = power_spectrum(c3, a0, L, N); double total = 0, harm = 0; for (size_t k = 1; k < P.size(); ++k) total += P[k];
            std::vector<char> nearh(P.size(), 0); const double bn = static_cast<double>(sr) / N;
            for (int h = 1; h <= 60; ++h) { const double fc = h * f3; if (fc > 0.45 * sr) break; for (size_t k = static_cast<size_t>((fc - 0.12 * f3) / bn); k <= static_cast<size_t>((fc + 0.12 * f3) / bn) + 1 && k < P.size(); ++k) { nearh[k] = 1; harm += P[k]; } }
            double fl = 0; for (size_t k = 1; k < P.size(); ++k) if (!nearh[k]) fl += P[k];
            o.f << o.count + 1 << ",\"" << probe->name << "\"," << cls << ',' << num(a_pp) << ',' << num(a_mf) << ',' << num(a_ff) << ',' << num(harm_centroid(c3, a0, L, f3, sr)) << ',' << num(harm_centroid(c4, a0, L, f4, sr))
                << ',' << num(harm_centroid(c5, a0, L, f5, sr)) << ',' << num(singer, 1) << ',' << num(10.0 * std::log10(std::max(1e-30, fl / total)), 1) << ',' << num(rms_db_of(rm), 1) << '\n';
            auto row = [&](const char* tag, double f0, const std::vector<double>& h) { o.h << "\"" << probe->name << "\"," << tag << ',' << num(f0, 1); for (double d : h) o.h << ',' << num(d, 1); o.h << '\n'; };
            row("C3", f3, h3); row("C4", f4, h4); row("C6", f6, h6);
            ++o.count;
        }
    }
}

int main(int argc, char** argv) {
    Out o; std::string path = "vocal_probe.csv", hpath = "vocal_harmonics.csv";
    for (int i = 1; i < argc; ++i) { const std::string a = argv[i]; if (a == "--out" && i + 1 < argc) { path = argv[++i]; } else if (a == "--harmonics" && i + 1 < argc) hpath = argv[++i]; else if (a == "--only" && i + 1 < argc) o.only = argv[++i]; }
    o.f.open(path); o.h.open(hpath);
    o.f << "index,name,class,att_pp_ms,att_mf_ms,att_ff_ms,hcent_c3_hz,hcent_c4_hz,hcent_c5_hz,singer_db,floor_db,rms_dbfs\n";
    o.h << "name,note,f0_hz"; for (int h = 1; h <= 40; ++h) o.h << ",H" << h; o.h << '\n';
#define WAUVIO_VISIT(family, cls, base) visit<instruments::cls>(o, #family, #cls, #base);
    WAUVIO_CLASS_CATALOG(WAUVIO_VISIT)
#undef WAUVIO_VISIT
    std::printf("%d instruments measured -> %s, %s\n", o.count, path.c_str(), hpath.c_str());
    return 0;
}
