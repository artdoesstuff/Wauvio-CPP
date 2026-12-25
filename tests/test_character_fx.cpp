// Tape, vinyl, shimmer reverb, de-esser and transient shaper: each does what it says, and only that.
#include "check.hpp"
#include "wauvio/fx.hpp"
#include "wauvio/score.hpp"

#include <memory>
#include <vector>

using namespace wauvio;

namespace {
    constexpr int kRate = 44100;

    double level(const Buffer& b, double from, double to) {
        const size_t a = static_cast<size_t>(from * kRate), e = std::min(b.size(), static_cast<size_t>(to * kRate));
        double s = 0.0;
        for (size_t i = a; i < e; ++i) s += static_cast<double>(b[i]) * b[i];
        return e > a ? std::sqrt(s / static_cast<double>(e - a)) : 0.0;
    }
    double db(double ratio) { return 20.0 * std::log10(std::max(ratio, 1e-12)); }
    bool same(const StereoBuffer& a, const StereoBuffer& b) { return a.L == b.L && a.R == b.R; }

    /// Loudness around `hz`, about an octave wide.
    double band(Buffer b, double hz, double from, double to) {
        fx::Biquad f[3];
        for (auto& q : f) q.set(fx::design_biquad(fx::FilterType::BandPass, kRate, hz, 2.5));
        for (float& x : b) for (auto& q : f) x = q.tick(x);
        return level(b, from, to);
    }
    /// How far the pitch of a 1 kHz sine strays, in cents.
    double wobble(const StereoBuffer& b) {
        double most = 0.0, last = -1.0;
        int crossings = 0;
        for (size_t i = kRate / 4; i + kRate / 4 < b.size(); ++i) {
            if (!(b.L[i - 1] < 0.0f && b.L[i] >= 0.0f)) continue;
            if (crossings++ % 25 != 0) continue;
            const double at = static_cast<double>(i) - b.L[i] / (b.L[i] - b.L[i - 1]);
            if (last > 0.0) most = std::max(most, std::fabs(1200.0 * std::log2(25.0 * kRate / (at - last) / 1000.0)));
            last = at;
        }
        return most;
    }
    template <class E, class F>
    StereoBuffer run(StereoBuffer b, F set, bool tail = false) {
        fx::Chain c;
        set(c.add<E>());
        c.process(b, kRate, tail);
        return b;
    }
    void silent(fx::Tape& t)  { t.hiss_db = -120.0; }
    void silent(fx::Vinyl& v) { v.crackle = v.pops = 0.0; v.noise_db = v.rumble_db = -120.0; }

    void tape_drifts_as_far_as_it_says() {
        const StereoBuffer tone = sine(1000.0, 6.0, kRate);
        CHECK(wobble(run<fx::Tape>(tone, [](fx::Tape& t) { silent(t); t.wow_cents = t.flutter_cents = 0.0; })) < 0.1);
        const double w = wobble(run<fx::Tape>(tone, [](fx::Tape& t) { silent(t); t.wow_cents = 20.0; t.flutter_cents = 0.0; }));
        CHECK(w > 10.0 && w < 21.0);
        const double v = wobble(run<fx::Vinyl>(tone, [](fx::Vinyl& x) { silent(x); x.warp_cents = 20.0; }));
        CHECK(v > 14.0 && v < 21.0);
    }

    void tape_keeps_the_level_and_loses_the_highs() {
        const auto gain = [](double hz, float loud, double drive) {
            const StereoBuffer in = sine(hz, 1.0, kRate, loud);
            const StereoBuffer out = run<fx::Tape>(in, [&](fx::Tape& t) { silent(t); t.drive_db = drive; });
            return db(level(out.L, 0.3, 0.9) / level(in.L, 0.3, 0.9));
        };
        for (double drive : { 0.0, 8.0, 20.0 }) CHECK(std::fabs(gain(1000.0, 0.25f, drive)) < 2.0);
        CHECK(gain(80.0, 0.1f, 8.0) > gain(1000.0, 0.1f, 8.0) + 1.0);
        CHECK(gain(16000.0, 0.1f, 8.0) < -6.0);
        CHECK(gain(8000.0, 0.8f, 8.0) < gain(8000.0, 0.05f, 8.0) - 5.0);      // loud highs are squashed the most
    }

    void the_noises_have_the_level_they_say() {
        const StereoBuffer nothing(10 * kRate);
        CHECK(near(db(level(run<fx::Tape>(nothing, [](fx::Tape& t) { t.hiss_db = -50.0; }).L, 1.0, 10.0)), -50.0, 2.0));
        CHECK(near(db(level(run<fx::Vinyl>(nothing, [](fx::Vinyl& v) { silent(v); v.noise_db = -50.0; }).L, 1.0, 10.0)), -50.0, 3.0));
        CHECK(near(db(level(run<fx::Vinyl>(nothing, [](fx::Vinyl& v) { silent(v); v.rumble_db = -50.0; }).L, 1.0, 10.0)), -50.0, 3.0));
        CHECK(peak(run<fx::Tape>(nothing, [](fx::Tape& t) { silent(t); }).L) < 1e-6);
        CHECK(peak(run<fx::Vinyl>(nothing, [](fx::Vinyl& v) { silent(v); }).L) < 1e-6);
        const double few = level(run<fx::Vinyl>(nothing, [](fx::Vinyl& v) { silent(v); v.crackle = 0.2; }).L, 0.0, 10.0);
        const double many = level(run<fx::Vinyl>(nothing, [](fx::Vinyl& v) { silent(v); v.crackle = 0.9; }).L, 0.0, 10.0);
        CHECK(few > 1e-5 && many > 3.0 * few);

        // A scratch comes back once per turn: 45 rpm is every 1.333 s.
        const StereoBuffer s = run<fx::Vinyl>(nothing, [](fx::Vinyl& v) { silent(v); v.scratch = 1.0; v.rpm = 45.0; });
        std::vector<double> at;
        for (size_t i = 0; i < s.size(); ++i)
            if (std::fabs(s.L[i]) > 0.03f && (at.empty() || static_cast<double>(i) / kRate - at.back() > 0.2)) at.push_back(static_cast<double>(i) / kRate);
        CHECK(at.size() == 7);
        for (size_t i = 1; i < at.size(); ++i) CHECK(near(at[i] - at[i - 1], 60.0 / 45.0, 0.002));
    }

    void dropouts_dip_and_come_back() {
        const StereoBuffer out = run<fx::Tape>(sine(1000.0, 10.0, kRate), [](fx::Tape& t) { silent(t); t.dropouts = 1.0; });
        double low = 1.0, high = 0.0;
        for (double t = 0.2; t < 9.8; t += 0.02) { const double l = level(out.L, t, t + 0.02); low = std::min(low, l); high = std::max(high, l); }
        CHECK(low < 0.7 * high && low > 0.05 * high);
    }

    void the_shimmer_climbs_in_octaves() {
        const StereoBuffer in = sine(440.0, 4.0, kRate, 0.2f);
        const auto wet = [&](double amount, int octaves) {
            return run<fx::ShimmerReverb>(in, [&](fx::ShimmerReverb& s) { s.mix = 1.0; s.shimmer = amount; s.octaves = octaves; });
        };
        const StereoBuffer plain = wet(0.0, 1), up = wet(0.7, 1), down = wet(0.7, -1);
        CHECK(band(plain.L, 880.0, 2.0, 4.0) < 0.05 * band(plain.L, 440.0, 2.0, 4.0));
        const double first = band(up.L, 440.0, 2.0, 4.0), second = band(up.L, 880.0, 2.0, 4.0), third = band(up.L, 1760.0, 2.0, 4.0);
        CHECK(second > 0.2 * first && second < first);
        CHECK(third > 0.05 * first && third < second);
        CHECK(band(down.L, 220.0, 2.0, 4.0) > 5.0 * band(plain.L, 220.0, 2.0, 4.0));
    }

    void the_shimmer_never_runs_away() {
        StereoBuffer burst(kRate / 2);
        fx::Rng rng(5);
        for (size_t i = 0; i < burst.size(); ++i) burst.L[i] = burst.R[i] = 0.1f * static_cast<float>(rng.gaussian());
        for (int octaves : { 1, 2, -1, -2, 9 })
            for (double decay : { 1.0, 6.0 }) {
                const StereoBuffer b = run<fx::ShimmerReverb>(burst, [&](fx::ShimmerReverb& s) { s.mix = s.shimmer = 1.0; s.octaves = octaves; s.decay_s = decay; }, true);
                const double length = static_cast<double>(b.size()) / kRate;
                CHECK(peak(b.L) < 1.0);
                CHECK(level(b.L, length - 0.2, length) < 0.03 * level(b.L, 0.0, 1.0));      // the tail is long enough, and dies away
            }
    }

    void only_sharp_sounds_are_cut() {
        // A vowel at 200 Hz, then a hiss, then the vowel again.
        StereoBuffer voice(3 * kRate);
        fx::Rng rng(3);
        fx::Biquad hp[2];
        for (auto& q : hp) q.set(fx::design_biquad(fx::FilterType::HighPass, kRate, 6000.0, 0.7));
        for (size_t i = 0; i < voice.size(); ++i) {
            const double t = static_cast<double>(i) / kRate;
            float x = 0.0f;
            const float hiss = hp[1].tick(hp[0].tick(0.12f * static_cast<float>(rng.gaussian())));
            if (t < 1.0 || t >= 1.3) for (int h = 1; h < 12; ++h) x += 0.12f / h * static_cast<float>(std::sin(TWO_PI * 200.0 * h * t));
            else x = hiss;
            voice.L[i] = voice.R[i] = x;
        }
        for (float loud : { 1.0f, 0.05f }) {
            StereoBuffer in = voice, removed = voice;
            for (size_t i = 0; i < in.size(); ++i) { in.L[i] *= loud; in.R[i] *= loud; }
            removed = in;
            StereoBuffer out = in;
            fx::DeEsser d;
            d.process(out, kRate);
            CHECK(std::equal(out.L.begin() + kRate / 2, out.L.begin() + kRate, in.L.begin() + kRate / 2));      // the vowel is untouched
            const double cut = db(level(out.L, 1.05, 1.3) / level(in.L, 1.05, 1.3));
            CHECK(cut < -4.0 && cut > -8.5);
            CHECK(near(db(level(out.L, 1.8, 3.0) / level(in.L, 1.8, 3.0)), 0.0, 0.01));
            CHECK(d.gain_reduction_db() > 6.0 && d.gain_reduction_db() <= 8.0);
            d.reset(); d.listen = true;
            d.process(removed, kRate);
            CHECK(peak(Buffer(removed.L.begin(), removed.L.begin() + kRate)) < 0.01 * loud);
            CHECK(level(removed.L, 1.05, 1.3) > 0.2 * level(in.L, 1.05, 1.3));
        }
    }

    void hits_get_harder_or_longer_at_any_level() {
        for (float loud : { 0.8f, 0.04f }) {
            StereoBuffer hits(2 * kRate);
            for (size_t i = 0; i < hits.size(); ++i) {
                const double t = std::fmod(static_cast<double>(i) / kRate, 0.5);
                hits.L[i] = hits.R[i] = loud * static_cast<float>(std::exp(-9.0 * t) * std::sin(TWO_PI * 180.0 * t));
            }
            const auto change = [&](double attack, double sustain, double from, double to) {
                const StereoBuffer out = run<fx::TransientShaper>(hits, [&](fx::TransientShaper& s) { s.attack_db = attack; s.sustain_db = sustain; });
                return db(level(out.L, 1.0 + from, 1.0 + to) / level(hits.L, 1.0 + from, 1.0 + to));
            };
            CHECK(change(9.0, 0.0, 0.0, 0.015) > 5.0);
            CHECK(std::fabs(change(9.0, 0.0, 0.2, 0.45)) < 1.0);
            CHECK(change(-9.0, 0.0, 0.0, 0.015) < -5.0);
            CHECK(change(0.0, 9.0, 0.25, 0.45) > 4.0);
            CHECK(std::fabs(change(0.0, 9.0, 0.0, 0.015)) < 1.0);
            CHECK(change(0.0, -9.0, 0.25, 0.45) < -4.0);
            CHECK(std::fabs(change(0.0, 0.0, 0.0, 0.5)) < 1e-6);
        }
        // A held low note isn't a row of hits: it must not be bent into distortion.
        StereoBuffer bass = sine(45.0, 2.0, kRate);
        fx::TransientShaper s; s.attack_db = 12.0; s.sustain_db = 12.0;
        s.process(bass, kRate);
        const Buffer later(bass.L.begin() + kRate, bass.L.end());
        CHECK(tone_level(later, 135.0, kRate) < 0.002 * tone_level(later, 45.0, kRate));
    }

    std::vector<std::unique_ptr<fx::Effect>> all_five() {
        std::vector<std::unique_ptr<fx::Effect>> v;
        v.push_back(std::make_unique<fx::Tape>());      v.push_back(std::make_unique<fx::Vinyl>());
        v.push_back(std::make_unique<fx::ShimmerReverb>()); v.push_back(std::make_unique<fx::DeEsser>());
        v.push_back(std::make_unique<fx::TransientShaper>());
        return v;
    }
    StereoBuffer music(double seconds) {
        StereoBuffer b(static_cast<size_t>(seconds * kRate));
        fx::Rng rng(9);
        for (size_t i = 0; i < b.size(); ++i) {
            const double t = static_cast<double>(i) / kRate, e = std::exp(-6.0 * std::fmod(t, 0.25));
            b.L[i] = static_cast<float>(e * (0.3 * std::sin(TWO_PI * 330.0 * t) + 0.1 * rng.bipolar()));
            b.R[i] = static_cast<float>(e * 0.3 * std::sin(TWO_PI * 220.0 * t));
        }
        return b;
    }

    void blocks_and_repeats_match() {
        const StereoBuffer dry = music(1.0);
        for (auto& e : all_five()) {
            StereoBuffer whole = dry, again = dry, blocks = dry;
            e->prepare(kRate); e->process(whole.L.data(), whole.R.data(), whole.size());
            e->reset();        e->process(again.L.data(), again.R.data(), again.size());
            CHECK(same(whole, again));
            e->reset();
            for (size_t i = 0; i < blocks.size(); i += 333) e->process(&blocks.L[i], &blocks.R[i], std::min<size_t>(333, blocks.size() - i));
            double apart = 0.0;
            for (size_t i = 0; i < whole.size(); ++i) apart = std::max({ apart, std::fabs(static_cast<double>(whole.L[i]) - blocks.L[i]), std::fabs(static_cast<double>(whole.R[i]) - blocks.R[i]) });
            CHECK(apart < 1e-4);
        }
    }

    void dry_and_wet_line_up() {
        const StereoBuffer dry = music(0.5);
        const auto alike = [&](const StereoBuffer& b) {
            for (size_t i = 0; i < dry.size(); ++i) if (std::fabs(b.L[i] - dry.L[i]) > 1e-6f || std::fabs(b.R[i] - dry.R[i]) > 1e-6f) return false;
            return b.size() == dry.size();
        };
        CHECK(alike(run<fx::Tape>(dry, [](fx::Tape& t) { t.mix = 0.0; })));
        CHECK(alike(run<fx::Vinyl>(dry, [](fx::Vinyl& v) { v.mix = 0.0; })));
        CHECK(alike(run<fx::ShimmerReverb>(dry, [](fx::ShimmerReverb& s) { s.mix = 0.0; })));
        CHECK(alike(run<fx::TransientShaper>(dry, [](fx::TransientShaper& s) { s.mix = 0.0; })));
        // With no wobble, drive or filters in the way, tape is the dry sound: its delay is made up for exactly.
        const StereoBuffer tone = sine(700.0, 0.5, kRate);
        const StereoBuffer flat = run<fx::Tape>(tone, [](fx::Tape& t) { silent(t); t.wow_cents = t.flutter_cents = t.bump_db = 0.0; t.drive_db = -60.0; t.tone_hz = 19000.0; });
        double apart = 0.0;
        for (size_t i = 2000; i + 2000 < tone.size(); ++i) apart = std::max(apart, std::fabs(static_cast<double>(flat.L[i]) - tone.L[i]));
        CHECK(apart < 0.03);
    }

    void extreme_settings_stay_finite() {
        for (int rate : { 8000, 44100, 96000 })
            for (double x : { -1000.0, 0.0, 1e6 }) {
                fx::Tape t; t.wow_cents = t.flutter_cents = t.tone_hz = t.dropouts = x; t.drive_db = std::min(x, 60.0);
                fx::Vinyl v; v.crackle = v.pops = v.scratch = v.warp_cents = v.tone_hz = v.lowcut_hz = v.rpm = x;
                fx::ShimmerReverb s; s.octaves = static_cast<int>(x); s.shimmer = s.decay_s = s.size = s.tone_hz = s.damping_hz = x;
                fx::DeEsser d; d.amount_db = d.freq_hz = d.threshold_db = x;
                fx::TransientShaper h; h.attack_db = h.sustain_db = h.speed_ms = x;
                for (fx::Effect* e : std::vector<fx::Effect*>{ &t, &v, &s, &d, &h }) {
                    StereoBuffer b = music(0.2);
                    e->process(b, rate);
                    bool ok = true;
                    for (float y : b.L) ok = ok && std::isfinite(y) && std::fabs(y) < 20.0f;
                    CHECK(ok);
                    StereoBuffer empty;
                    e->process(empty, rate);
                    CHECK(empty.empty());
                }
            }
    }

    void yune_stays_marked() {
        StereoBuffer voice = music(6.0);
        voice.sub_flags = SUB_VOCAL;
        voice.watermarked = true;
        merge_singers(voice.singers, { make_singer_tag("yune", VOCAL_GEN_V3) });
        fx::Chain c;
        c.add<fx::DeEsser>(); c.add<fx::TransientShaper>();
        c.process(voice, kRate);
        CHECK(voice.watermarked);
        c.clear();
        c.add<fx::Tape>().wow_cents = 25.0; c.add<fx::Vinyl>(); c.add<fx::ShimmerReverb>().mix = 0.5;
        c.process(voice, kRate);
        CHECK(!voice.watermarked);      // so that the export writes a new mark
        const std::string path = temp_file("character_fx.wav");
        save_wav_stereo(voice, path, kRate);
        watermark::VerifyConfig cfg; cfg.always_run_dsp = true;
        const auto r = watermark::verify_wav_file(path, cfg);
        CHECK(r.dsp_detected && r.singers.size() == 1 && r.singers[0].id == "yune");
        std::filesystem::remove(path);
    }

    void scores_know_them() {
        const auto song = [](const std::string& fx) { return score::parse("tempo 120\ntrack a : Piano" + fx + " {\n C4/4 E4/4 G4/2\n}\n"); };
        const StereoBuffer plain = score::render(song(""));
        for (const char* fx : { "tape(wow=20)", "vinyl(crackle=0.8)", "shimmer(0.6,mix=0.5)", "deess(amount=6,th=-40)", "transient(attack=9,sustain=-6)" }) {
            const score::Score sc = song(std::string(" fx=") + fx);
            CHECK(sc.warnings.empty());
            CHECK(!same(score::render(sc), plain));
        }
    }
}

int main() {
    tape_drifts_as_far_as_it_says();
    tape_keeps_the_level_and_loses_the_highs();
    the_noises_have_the_level_they_say();
    dropouts_dip_and_come_back();
    the_shimmer_climbs_in_octaves();
    the_shimmer_never_runs_away();
    only_sharp_sounds_are_cut();
    hits_get_harder_or_longer_at_any_level();
    blocks_and_repeats_match();
    dry_and_wet_line_up();
    extreme_settings_stay_finite();
    yune_stays_marked();
    scores_know_them();
    return finish();
}
