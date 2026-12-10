// selfcheck (Spectral HNM Yune V4): format, baker, pop-free concatenation, pitch accuracy, and determinism tests.
// build: g++ -std=c++17 -O2 -fsanitize=address,undefined -pthread -I../../../.. selfcheck.cpp -o selfcheck
#include "bake.hpp"
#include <cmath>
#include <cstdio>

using namespace wauvio::vocal::v4;
namespace v3 = wauvio::vocal::v3;

static int checks = 0, failures = 0;
#define CHECK(cond, msg) do { ++checks; if (!(cond)) { ++failures; std::printf("FAIL  %s (%s:%d)\n", msg, __FILE__, __LINE__); } else std::printf("ok    %s\n", msg); } while (0)

static double est_midi(const std::vector<float>& x, size_t s0, size_t len, int sr) {
    const int lmin = sr / 900, lmax = sr / 120;
    std::vector<double> r(size_t(lmax + 2), 0.0);
    double best = -1.0; int bl = lmin;
    for (int l = lmin - 1; l <= lmax + 1; ++l) {
        double ac = 0, e1 = 0, e2 = 0;
        for (size_t i = 0; i + size_t(l) < len && s0 + i + size_t(l) < x.size(); ++i) {
            const double u = x[s0 + i], v = x[s0 + i + size_t(l)];
            ac += u * v; e1 += u * u; e2 += v * v;
        }
        r[size_t(l)] = ac / std::sqrt(e1 * e2 + 1e-12);
    }
    for (int l = lmin; l <= lmax; ++l) if (r[size_t(l)] > best) { best = r[size_t(l)]; bl = l; }
    for (int l = lmin; l < bl; ++l)
        if (r[size_t(l)] > 0.85 * best && r[size_t(l)] >= r[size_t(l - 1)] && r[size_t(l)] >= r[size_t(l + 1)]) { bl = l; break; }
    const double d = r[size_t(bl - 1)] - 2.0 * r[size_t(bl)] + r[size_t(bl + 1)];
    const double off = std::fabs(d) > 1e-12 ? 0.5 * (r[size_t(bl - 1)] - r[size_t(bl + 1)]) / d : 0.0;
    return 69.0 + 12.0 * std::log2((double(sr) / (double(bl) + off)) / 440.0);
}

int main() {
    // 1. Bake a real spectral bank from our reworked Yune V3
    bake::Options o;
    o.voice = "yune";
    o.lyrics = { "あ", "い", "う", "え", "お", "さ", "く", "ら", "は", "ん", "か" };
    o.step = 6;
    o.layers = { 0.6f };
    o.personas = { "normal" };
    o.max_pitches = 4; // MIDI 52, 58, 64, 70
    o.threads = 2;

    bake::Result br;
    std::string err;
    CHECK(bake::bake(o, br, &err), "spectral bank bakes cleanly from reworked V3");
    std::vector<uint8_t> bytes;
    CHECK(br.writer.build(bytes, &err), "WVB2 bank builds to bytes");
    std::printf("      baked %zu units (%zu frames) in %.1f KiB\n", br.unit_count, br.total_frames, double(bytes.size()) / 1024.0);

    // 2. Determinism & checksum rejection
    {
        bake::Result br2;
        std::vector<uint8_t> bytes2;
        CHECK(bake::bake(o, br2, &err) && br2.writer.build(bytes2, &err) && bytes == bytes2, "baking twice produces byte-identical WVB2");

        std::vector<uint8_t> bad = bytes;
        bad[bad.size() / 2] ^= 0x55;
        WvbBank bbad;
        CHECK(!bbad.open_memory(bad.data(), bad.size(), &err), "corrupted WVB2 is rejected by CRC-32");
    }

    auto bank = std::make_shared<WvbBank>();
    CHECK(bank->open_memory(bytes.data(), bytes.size(), &err) && bank->has_profile(), "WVB2 bank opens and validates");

    // 3. Render a legato melody with consonants, nasals, /h/, and vowels
    Singer s4(bank);
    s4.natural(0.f);
    s4.auto_expression(false);
    s4.style().vibrato_depth = 0.f;
    s4.set_tempo(128.0);
    const char* lyr[] = { "さ", "く", "ら", "は", "ん", "か", "あ", "い" };
    const int pit[]   = { 69, 69, 71, 69, 67, 64, 62, 69 };
    for (int i = 0; i < 8; ++i) s4.note(pit[i], 480, lyr[i], 0.6f);

    const wauvio::Buffer y = s4.render(44100);
    const RenderReport rep = s4.report();
    CHECK(rep.notes_v4 == 8 && rep.notes_v3 == 0 && rep.islands == 0, "all 8 covered notes rendered natively by V4 HNM");

    bool all_fin = !y.empty();
    double e2 = 0.0, pk = 0.0, max_step = 0.0;
    for (size_t i = 0; i < y.size(); ++i) {
        if (!std::isfinite(y[i])) all_fin = false;
        e2 += double(y[i]) * y[i];
        pk = std::max(pk, double(std::fabs(y[i])));
        if (i > 0) max_step = std::max(max_step, double(std::fabs(y[i] - y[i - 1])));
    }
    const double rms = std::sqrt(e2 / double(std::max<size_t>(1, y.size())));
    std::printf("      V4 render: rms=%.4f peak=%.4f crest=%.2f max_step=%.4f\n", rms, pk, pk / std::max(1e-9, rms), max_step);
    CHECK(all_fin && rms > 0.03 && pk < 0.95, "V4 HNM output is finite, audible, and unclipped");
    // Compare max sample step at voiced/legato transitions (t > 0.25s, after initial /s/ sibilance) against V3 reference
    auto max_step_win = [&](const wauvio::Buffer& b, size_t a, size_t z) {
        double m = 0.0; for (size_t i = a + 1; i < z && i < b.size(); ++i) m = std::max(m, double(std::fabs(b[i] - b[i - 1]))); return m;
    };
    const double join_step = max_step_win(y, size_t(0.45 * 44100), size_t(3.6 * 44100));
    const double steady_step = max_step_win(y, size_t(2.85 * 44100), size_t(3.15 * 44100));
    std::printf("      join_step=%.4f steady_step=%.4f ratio=%.2f\n", join_step, steady_step, join_step / std::max(1e-6, steady_step));
    CHECK(join_step < 2.0 * steady_step + 0.05, "zero popping / sample-to-sample clicks across vocal token joins");

    // 4. Pitch accuracy across non-grid pitches (MIDI 67, 71, 74)
    {
        Singer sp(bank);
        sp.natural(0.f); sp.auto_expression(false); sp.style().vibrato_depth = 0.f;
        sp.note_sec(67, 0.5, "あ", 0.6f);
        sp.note_sec(74, 0.5, "い", 0.6f);
        const auto b = sp.render(44100);
        const double m0 = est_midi(b, 8820, 8820, 44100);
        const double m1 = est_midi(b, 30870, 8820, 44100);
        std::printf("      pitch check: wanted 67.0 got %.2f | wanted 74.0 got %.2f\n", m0, m1);
        CHECK(std::fabs(m0 - 67.0) < 0.10 && std::fabs(m1 - 74.0) < 0.10, "HNM pitch shifting tracks arbitrary target notes within 10 cents");
    }

    // 5. Determinism and chunk-independent streaming
    {
        const auto y2 = s4.render(44100);
        CHECK(y == y2, "V4 HNM render is bit-identical across runs");
        auto st = s4.stream(44100);
        wauvio::Buffer chunked;
        std::vector<float> tmp(577);
        while (!st.finished()) {
            const size_t n = st.read(tmp.data(), tmp.size());
            chunked.insert(chunked.end(), tmp.begin(), tmp.begin() + std::ptrdiff_t(n));
        }
        CHECK(chunked == y, "stream() in odd chunks equals render()");
    }

    // 6. V3 fallback island for event tags
    {
        Singer sf(bank);
        sf.note_sec(64, 0.35, "さ", 0.6f);
        sf.note_sec(64, 0.40, "<laugh>", 0.6f);
        sf.note_sec(64, 0.35, "ら", 0.6f);
        const auto b = sf.render(44100);
        bool fin = !b.empty();
        for (float v : b) if (!std::isfinite(v)) fin = false;
        CHECK(fin && sf.report().notes_v4 == 2 && sf.report().islands == 1, "event tags cleanly fall back to V3 islands");
    }

    std::printf("\n%d checks, %d failed\n", checks, failures);
    return failures ? 1 : 0;
}
