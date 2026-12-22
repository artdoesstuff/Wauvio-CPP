// probe_wind: measures the targets the wind model is tuned against, per instrument, and writes wind_probe.csv.
//
//   g++ -std=c++17 -O2 -I<repo root> wauvio/ext/tools/probe_wind.cpp -o probe_wind
//   ./probe_wind [--out FILE] [--only TEXT]
//
// Only instruments whose recipe.wind.kind != None are measured (the retuned wind families). Spectral measurements are taken on a
// copy of the instrument with vibrato and random jitter switched off, so harmonics are sharp lines and the inter-harmonic floor is
// breath noise rather than vibrato sidebands.
//   att_pp/mf/ff/stac_ms  10%->90% rise of the 2 ms RMS envelope inside the first 300 ms (C4)
//   H1..H8_db             harmonic levels at C4 mf relative to the strongest harmonic
//   even_odd_db           mean of H2,H4,H6 minus mean of H1,H3,H5 (negative = odd-weighted)
//   cent_pp/mf/ff_hz      spectral centroid, C4 steady state (0.4-1.2 s)
//   cent_c3/c5_hz         same at C3 and C5 (mf), for register-dependent brightness
//   cent_early_hz         centroid of 5-45 ms of C4 mf; compare with cent_mf_hz (high partials should arrive later for brass/reeds)
//   floor_db              energy between harmonics relative to total, C4 mf (breath noise level, approximate)
//   rms_dbfs              C4 mf RMS of the full instrument (vibrato on)
//   hcent_*_hz            centroid of the harmonic peaks only (breath noise excluded); pp/mf/ff at C4, C3 and C5 at mf
//   loud_pp_db/loud_ff_db RMS of C4 pp / ff relative to C4 mf (vibrato off)
#include "probe_common.hpp"

namespace {
    struct Out { std::ofstream f; std::string only; int count = 0; };

    template <class T> void visit(Out& o, const char* family, const char* cls, const char*) {
        if constexpr (std::is_base_of<music::ModeledInstrument, T>::value && std::is_default_constructible<T>::value && !std::is_abstract<T>::value) {
            auto probe = std::make_shared<T>();
            if (probe->recipe.wind.kind == music::TimbreRecipe::Wind::Kind::None) return;
            const std::string hay = lower(std::string(family) + " " + cls + " " + probe->name);
            if (!o.only.empty() && hay.find(lower(o.only)) == std::string::npos) return;
            const int sr = global_config().sample_rate;
            using music::Dynamics; using music::Articulation;
            auto real = std::make_shared<T>();
            auto render = [&](T& inst, int midi, double dur, Dynamics d, Articulation a = Articulation::Sustain) { return mono(inst.play(midi, dur, d, a).audio); };
            const auto c4mf = render(*real, 60, 1.5, Dynamics::mf);
            double sumsq = 0; for (float v : c4mf) sumsq += static_cast<double>(v) * v;
            const double rms_db = 10.0 * std::log10(std::max(1e-20, sumsq / c4mf.size()));
            const double a_pp = attack_ms(render(*real, 60, 1.2, Dynamics::pp), sr), a_mf = attack_ms(c4mf, sr), a_ff = attack_ms(render(*real, 60, 1.2, Dynamics::ff), sr);
            double a_st = NAN;
            if (real->supports(Articulation::Staccato)) a_st = attack_ms(render(*real, 60, 0.8, Dynamics::mf, Articulation::Staccato), sr);

            auto clean = std::make_shared<T>();
            auto& w = clean->recipe.wind; w.vib_depth_cents = 0; w.jitter_cents = 0; w.amp_jitter = 0; w.vib_am = 0; w.pressure_pitch_cents = 0; w.scoop_cents = 0;
            const size_t s0 = static_cast<size_t>(0.4 * sr), L = static_cast<size_t>(0.8 * sr);
            const auto cl_mf = render(*clean, 60, 1.5, Dynamics::mf), cl_pp = render(*clean, 60, 1.5, Dynamics::pp), cl_ff = render(*clean, 60, 1.5, Dynamics::ff);
            const auto cl_c3 = render(*clean, 48, 1.5, Dynamics::mf), cl_c5 = render(*clean, 72, 1.5, Dynamics::mf);
            const double f0 = theory::midi_to_freq(60);
            const size_t N = 65536; auto P = power_spectrum(cl_mf, s0, L, N); const double bin = static_cast<double>(sr) / N;
            double H[9] = {}, hmax = 1e-30, total = 0, harm = 0;
            for (size_t k = 1; k < P.size(); ++k) total += P[k];
            std::vector<char> near(P.size(), 0);
            for (int h = 1; h <= 40; ++h) { const double fc = h * f0; if (fc > 0.45 * sr) break;
                const size_t lo = static_cast<size_t>(std::max(1.0, (fc - 0.12 * f0) / bin)), hi = static_cast<size_t>((fc + 0.12 * f0) / bin) + 1; double pk = 0;
                for (size_t k = lo; k <= hi && k < P.size(); ++k) { pk = std::max(pk, P[k]); near[k] = 1; harm += P[k]; }
                if (h <= 8) { H[h] = pk; hmax = std::max(hmax, pk); } }
            double floor_e = 0; for (size_t k = 1; k < P.size(); ++k) if (!near[k]) floor_e += P[k];
            const double eo = db(((H[2] + H[4] + H[6]) / 3.0) / ((H[1] + H[3] + H[5]) / 3.0));
            const size_t e0 = static_cast<size_t>(0.005 * sr), eL = static_cast<size_t>(0.040 * sr);
            o.f << o.count + 1 << ',' << family << ",\"" << probe->name << "\"," << cls << ',' << num(a_pp) << ',' << num(a_mf) << ',' << num(a_ff) << ',' << num(a_st);
            for (int h = 1; h <= 8; ++h) o.f << ',' << num(db(H[h] / hmax), 1);
            o.f << ',' << num(eo, 1) << ',' << num(centroid(cl_pp, s0, L, sr)) << ',' << num(centroid(cl_mf, s0, L, sr)) << ',' << num(centroid(cl_ff, s0, L, sr))
                << ',' << num(centroid(cl_c3, s0, L, sr)) << ',' << num(centroid(cl_c5, s0, L, sr)) << ',' << num(centroid(cl_mf, e0, eL, sr))
                << ',' << num(db(floor_e / std::max(1e-30, total)), 1) << ',' << num(rms_db, 1)
                << ',' << num(harm_centroid(cl_pp, s0, L, f0, sr)) << ',' << num(harm_centroid(cl_mf, s0, L, f0, sr)) << ',' << num(harm_centroid(cl_ff, s0, L, f0, sr))
                << ',' << num(harm_centroid(cl_c3, s0, L, theory::midi_to_freq(48), sr)) << ',' << num(harm_centroid(cl_c5, s0, L, theory::midi_to_freq(72), sr))
                << ',' << num(rms_db_of(cl_pp) - rms_db_of(cl_mf), 1) << ',' << num(rms_db_of(cl_ff) - rms_db_of(cl_mf), 1) << '\n';
            ++o.count;
        }
    }
}

int main(int argc, char** argv) {
    Out o; std::string path = "wind_probe.csv";
    for (int i = 1; i < argc; ++i) { const std::string a = argv[i]; if (a == "--out" && i + 1 < argc) path = argv[++i]; else if (a == "--only" && i + 1 < argc) o.only = argv[++i]; }
    o.f.open(path);
    o.f << "index,family,name,class,att_pp_ms,att_mf_ms,att_ff_ms,att_stac_ms,H1_db,H2_db,H3_db,H4_db,H5_db,H6_db,H7_db,H8_db,even_odd_db,"
           "cent_pp_hz,cent_mf_hz,cent_ff_hz,cent_c3_hz,cent_c5_hz,cent_early_hz,floor_db,rms_dbfs,hcent_pp_hz,hcent_mf_hz,hcent_ff_hz,hcent_c3_hz,hcent_c5_hz,loud_pp_db,loud_ff_db\n";
#define WAUVIO_VISIT(family, cls, base) visit<instruments::cls>(o, #family, #cls, #base);
    WAUVIO_CLASS_CATALOG(WAUVIO_VISIT)
#undef WAUVIO_VISIT
    std::printf("%d wind instruments measured -> %s\n", o.count, path.c_str());
    return 0;
}
