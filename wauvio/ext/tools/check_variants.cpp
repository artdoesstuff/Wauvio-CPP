// check_variants: levels the .winst variants in wauvio/ext/presets/instruments and finds the ones that sound like something that exists already.
//
//   g++ -std=c++17 -O2 -I<repo root> wauvio/ext/tools/check_variants.cpp -o check_variants -pthread
//   ./check_variants <repo root>/wauvio/ext/presets/instruments [--write] [--near 1.5]
//
// Every variant plays a few notes softly, normally and loudly. The table shows
//   gain     what the `gain` line has to be multiplied by to be as loud as the instrument it extends; --write puts that into the file
//   peak     loudest sample of the loud notes, after that gain
//   nearest  the most similar instrument of the same family (built-in or variant) and how far away it is. The distance mixes the difference in
//            spectrum, in how notes start and end, and in vibrato, roughly in dB. Below --near the line is marked SAME?.
// After --write, run gen_instrument_pack.py. Exit code 1 if a file can't be read, has unknown settings, is silent, or is off by more than 0.5 dB.
#include "../../core/fft.hpp"
#include "../../ext.hpp"
#include "../../fx.hpp"

#include <atomic>
#include <cstdio>
#include <map>
#include <thread>

using namespace wauvio;
using music::Note;
namespace winst = music::winst;

namespace {
    constexpr int sr = 32000;

    struct Sound {
        std::string name, family, parent, file, error;
        bool variant = false;
        music::InstrumentPtr instrument;
        double lufs = -120.0, peak = 0.0;
        std::vector<double> spectrum, shape;
        double vibrato = 0.0;
    };

    double loudest(const Buffer& b) { float top = 0.0f; for (const float x : b) top = std::max(top, std::fabs(x)); return top; }

    /// Notes in the middle of an instrument's range.
    std::vector<int> notes_for(const std::string& name, const std::string& family) {
        const auto has = [&](const char* s) { return winst::detail::lower_ascii(name).find(s) != std::string::npos; };
        if (family == "keyboards") return { 43, 60, 76 };
        if (has("contra") || has("doublebass") || has("octobass")) return { 31, 38, 45 };
        if (has("cello") || has("bass") || has("bariton") || has("tuba")) return { 41, 50, 57 };
        if (has("viola") || has("tenor") || has("altosax") || has("altoflute") || has("lowwhistle") || has("english")) return { 52, 60, 67 };
        if (has("male") && !has("female")) return { 45, 52, 60 };
        if (has("baritone") || has("trombone") || has("horn") || has("euphonium")) return { 46, 53, 62 };
        if (family == "guitars") return { 48, 57, 67 };
        if (has("string") || has("quartet") || has("clarinet")) return { 55, 64, 72 };
        return { 62, 69, 77 };
    }

    void measure(Sound& s, const std::vector<int>& notes) {
        using D = music::Dynamics;
        StereoBuffer phrase;
        for (const auto dyn : { D::p, D::mf, D::ff }) {
            for (const int midi : notes) {
                Note n(midi, 0.9);
                n.dynamics = dyn;
                const auto b = s.instrument->render_note(n, sr);
                Buffer mono(static_cast<size_t>(1.4 * sr), 0.0f);
                for (size_t i = 0; i < std::min(mono.size(), b.size()); ++i) mono[i] = 0.5f * (b.L[i] + b.R[i]);
                if (dyn == D::mf) { phrase.L.insert(phrase.L.end(), mono.begin(), mono.end()); phrase.R.insert(phrase.R.end(), mono.begin(), mono.end()); }
                if (dyn == D::ff) s.peak = std::max(s.peak, loudest(mono));

                // half-octave bands relative to the whole note, not counting what is more than 45 dB down
                const size_t size = 16384;
                std::vector<std::complex<double>> x(size);
                for (size_t i = 0; i < size; ++i) x[i] = mono[i + sr / 20] * (0.5 - 0.5 * std::cos(TWO_PI * static_cast<double>(i) / size));
                wauvio::detail::fft(x);
                std::vector<double> bands;
                double total = 1e-20;
                for (double f = 62.5; f < 12000.0; f *= std::sqrt(2.0)) {
                    double e = 0.0;
                    for (size_t k = static_cast<size_t>(f * size / sr); k < static_cast<size_t>(f * std::sqrt(2.0) * size / sr); ++k) e += std::norm(x[k]);
                    bands.push_back(e); total += e;
                }
                for (const double e : bands) s.spectrum.push_back(std::max(-45.0, 10.0 * std::log10(e / total + 1e-12)));

                const double times[] = { 0.0, 0.03, 0.08, 0.2, 0.45, 0.85, 0.97, 1.15, 1.35 };
                std::vector<double> level;
                double top = 1e-9;
                for (int i = 0; i < 8; ++i) {
                    double e = 0.0; const size_t from = static_cast<size_t>(times[i] * sr), to = static_cast<size_t>(times[i + 1] * sr);
                    for (size_t j = from; j < to; ++j) e += mono[j] * mono[j];
                    level.push_back(std::sqrt(e / static_cast<double>(to - from))); top = std::max(top, level.back());
                }
                for (const double l : level) s.shape.push_back(std::max(-40.0, 20.0 * std::log10(l / top + 1e-9)));
            }
        }
        s.lufs = fx::measure_loudness(phrase, sr).integrated_lufs;
        if (const auto* m = dynamic_cast<const music::ModeledInstrument*>(s.instrument.get()))
            s.vibrato = m->recipe.vocal.kind != music::TimbreRecipe::Vocal::Kind::None ? m->recipe.vocal.vib_depth_cents : m->recipe.wind.kind != music::TimbreRecipe::Wind::Kind::None ? m->recipe.wind.vib_depth_cents : m->recipe.bowed.kind != music::TimbreRecipe::Bowed::Kind::None ? m->recipe.bowed.vib_depth_cents : 0.0;
    }

    double distance(const Sound& a, const Sound& b) {
        const auto mean_gap = [](const std::vector<double>& x, const std::vector<double>& y) {
            double d = 0.0; for (size_t i = 0; i < x.size(); ++i) d += std::fabs(x[i] - y[i]); return d / static_cast<double>(x.size());
        };
        return mean_gap(a.spectrum, b.spectrum) + 0.5 * mean_gap(a.shape, b.shape) + std::fabs(a.vibrato - b.vibrato) / 15.0;
    }

    template <class Fn> void in_parallel(size_t n, Fn fn) {
        std::atomic<size_t> next{ 0 };
        std::vector<std::thread> pool;
        for (unsigned t = 0; t < std::max(1u, std::thread::hardware_concurrency()); ++t) pool.emplace_back([&] { for (size_t i; (i = next++) < n;) fn(i); });
        for (auto& t : pool) t.join();
    }

    /// Replaces or adds the `gain` line (after `extends`, which brings the parent's gain).
    void write_gain(const std::string& path, double gain) {
        std::ifstream in(path);
        std::string out, line; char text[32];
        std::snprintf(text, sizeof text, "gain %.3g\n", gain);
        while (std::getline(in, line)) {
            if (line.rfind("gain ", 0) == 0) continue;
            out += line + "\n";
            if (line.rfind("extends ", 0) == 0) out += text;
        }
        in.close();
        std::ofstream(path) << out;
    }
}

int main(int argc, char** argv) {
    std::string dir; bool write = false; double near_limit = 1.5;
    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i];
        if (a == "--write") write = true;
        else if (a == "--near" && i + 1 < argc) near_limit = std::stod(argv[++i]);
        else dir = a;
    }
    if (dir.empty() || !std::filesystem::is_directory(dir)) { std::fprintf(stderr, "usage: check_variants <folder with .winst files> [--write] [--near 1.5]\n"); return 2; }

    std::vector<Sound> sounds;
    std::map<std::string, std::vector<int>> notes;
    std::vector<std::string> files;
    for (const auto& f : std::filesystem::recursive_directory_iterator(dir)) if (winst::is_winst_path(f.path().string())) files.push_back(f.path().string());
    std::sort(files.begin(), files.end());
    int bad = 0;
    std::map<std::string, bool> families;
    for (const auto& path : files) {
        winst::WinstPreset p; std::string error;
        if (!winst::load(path, p, &error)) { std::printf("%s: %s\n", path.c_str(), error.c_str()); ++bad; continue; }
        for (const auto& key : p.unknown_keys) { std::printf("%s: there is no setting called %s\n", path.c_str(), key.c_str()); ++bad; }
        Sound s; s.name = p.id; s.family = p.family; s.parent = p.extends_name; s.file = path; s.variant = true; s.instrument = winst::instantiate(p);
        sounds.push_back(std::move(s)); families[p.family] = true;
    }
    for (const auto& e : instruments::ensure_builtin_instruments_registered().all_instruments()) {
        if (!e.is_builtin || e.base_type == "Winst" || !families.count(e.family)) continue;
        Sound s; s.name = e.class_name; s.family = e.family; s.instrument = e.factory();
        sounds.push_back(std::move(s));
    }
    // A variant and everything it is compared with must play the same notes, so each sound is measured on every set of notes in use.
    std::map<std::vector<int>, std::vector<size_t>> sets;
    for (size_t i = 0; i < sounds.size(); ++i) if (sounds[i].variant) sets[notes_for(sounds[i].parent, sounds[i].family)].push_back(i);
    for (const auto& [set, members] : sets) {
        std::vector<Sound> here = sounds;
        std::map<std::string, bool> used;
        for (const size_t i : members) used[sounds[i].family] = true;
        in_parallel(here.size(), [&, &set = set](size_t i) { if (used.count(here[i].family)) measure(here[i], set); });
        for (const size_t i : members) {
            const Sound& v = here[i];
            const Sound* nearest = nullptr; const Sound* parent = nullptr; double best = 1e9;
            for (size_t j = 0; j < here.size(); ++j) {
                const Sound& o = here[j];
                if (!o.variant && o.name == v.parent) parent = &o;
                if (j == i || o.family != v.family) continue;
                if (const double d = distance(v, o); d < best) { best = d; nearest = &o; }
            }
            if (!parent || v.lufs < -70.0) { std::printf("%-26s SILENT, or extends something that is not in its family\n", v.name.c_str()); ++bad; continue; }
            const auto* m = dynamic_cast<const music::ModeledInstrument*>(v.instrument.get());
            const auto* pm = dynamic_cast<const music::ModeledInstrument*>(parent->instrument.get());
            const double want = pm->gain * std::pow(10.0, (parent->lufs - v.lufs) / 20.0), change = want / m->gain;
            const bool off = std::fabs(20.0 * std::log10(change)) > 0.5;
            if (off && !write) ++bad;
            if (write) write_gain(v.file, want);
            std::printf("%-26s gain x%.2f%s  peak %.2f  nearest %-26s %.1f%s\n", v.name.c_str(), change, off ? (write ? " written" : " OFF") : "", v.peak * want, nearest ? nearest->name.c_str() : "-", best, best < near_limit ? "  SAME?" : "");
        }
    }
    std::printf("%zu variants, %d problem%s\n", files.size(), bad, bad == 1 ? "" : "s");
    return bad ? 1 : 0;
}
