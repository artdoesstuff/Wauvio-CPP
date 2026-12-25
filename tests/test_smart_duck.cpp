// Smart ducking: the band dips only where and while it covers the voice, and not at all unless it is turned on.
#include "check.hpp"
#include "wauvio/fx/ext.hpp"
#include "wauvio/score.hpp"

#include <vector>

using namespace wauvio;

namespace {
    constexpr int kRate = 44100;

    StereoBuffer mixed(const std::vector<double>& hz, double seconds, float level) {
        StereoBuffer b(static_cast<size_t>(seconds * kRate));
        for (double f : hz) {
            const StereoBuffer s = sine(f, seconds, kRate, level);
            for (size_t i = 0; i < b.size(); ++i) { b.L[i] += s.L[i]; b.R[i] += s.R[i]; }
        }
        return b;
    }
    Buffer part(const Buffer& b, double from, double to) {
        return Buffer(b.begin() + static_cast<long>(from * kRate), b.begin() + static_cast<long>(to * kRate));
    }
    /// How many dB quieter the tone at `hz` is in `after`.
    double dip(const StereoBuffer& before, const StereoBuffer& after, double hz, double from, double to) {
        return fx::lin_to_db(tone_level(part(before.L, from, to), hz, kRate) / tone_level(part(after.L, from, to), hz, kRate));
    }
    bool same(const StereoBuffer& a, const StereoBuffer& b) { return a.L == b.L && a.R == b.R; }

    const std::vector<double> kBandTones{ 80.0, 500.0, 1000.0, 2000.0, 6350.0 };

    void only_the_covered_frequencies_dip() {
        const StereoBuffer band = mixed(kBandTones, 2.0, 0.1f), voice = sine(1000.0, 2.0, kRate, 0.05f);
        double last = 0.0;
        for (double amount : { 0.25, 0.5, 1.0 }) {
            StereoBuffer out = band;
            fx::SmartDuck duck; duck.amount = amount;
            const auto dips = duck.listen(voice, band, kRate);
            CHECK(dips.deepest() > 9.0 * amount && dips.deepest() <= 12.0 * amount + 1e-3);
            duck.process(out, voice, kRate);
            const double at_voice = dip(band, out, 1000.0, 0.5, 1.5);
            CHECK(at_voice > last + 0.5);                         // more strength, deeper dip
            last = at_voice;
            for (double hz : { 80.0, 500.0, 2000.0, 6350.0 }) CHECK(std::fabs(dip(band, out, hz, 0.5, 1.5)) < 0.7);
            CHECK(out.sub_flags & SUB_FX);
        }
        CHECK(last > 5.0);
    }

    void a_clear_voice_needs_no_room() {
        const StereoBuffer band = mixed(kBandTones, 1.0, 0.02f), voice = sine(1000.0, 1.0, kRate, 0.4f);
        StereoBuffer out = band;
        CHECK(fx::SmartDuck().listen(voice, band, kRate).deepest() < 0.5);
        fx::SmartDuck().process(out, voice, kRate);
        CHECK(part(out.L, 0.7, 0.95) == part(band.L, 0.7, 0.95));  // untouched once the voice is standing
        out = band;
        fx::SmartDuck off; off.amount = 0.0;
        off.process(out, mixed({ 1000.0 }, 1.0, 0.01f), kRate);
        CHECK(same(out, band));
    }

    void the_band_comes_back_between_phrases() {
        const StereoBuffer band = mixed({ 1000.0 }, 5.0, 0.1f);
        StereoBuffer voice(band.size());
        const StereoBuffer word = sine(1000.0, 1.0, kRate, 0.1f);
        for (size_t i = 0; i < word.size(); ++i) voice.L[2 * kRate + i] = voice.R[2 * kRate + i] = word.L[i];
        StereoBuffer out = band;
        fx::SmartDuck().process(out, voice, kRate);
        for (size_t i = 0; i < static_cast<size_t>(1.9 * kRate); i += 101) CHECK(out.L[i] == band.L[i]);
        CHECK(dip(band, out, 1000.0, 2.02, 2.1) > 1.0);          // already down when the word starts
        CHECK(dip(band, out, 1000.0, 2.3, 2.9) > 1.5);
        CHECK(std::fabs(dip(band, out, 1000.0, 4.0, 4.9)) < 0.1);
    }

    void short_and_odd_input() {
        const fx::SmartDuck duck;
        StereoBuffer empty, tiny = sine(1000.0, 0.0005, kRate);
        duck.process(empty, tiny, kRate);
        CHECK(empty.empty());
        duck.process(tiny, sine(1000.0, 1.0, kRate), kRate);
        StereoBuffer keep = tiny;
        duck.process(tiny, empty, kRate);
        CHECK(same(tiny, keep));
        for (int sr : { 8000, 96000 }) {
            StereoBuffer b = mixed({ 1000.0, 3000.0 }, 0.5, 0.3f);
            duck.process(b, sine(1000.0, 0.5, kRate, 0.2f), sr);
            CHECK(std::isfinite(peak(b.L)) && peak(b.L) < 1.0);
        }
    }

    void the_mixer_uses_the_mix() {
        const auto build = [](float voice_gain) {
            fx::Mixer mix(kRate);
            mix.add_source({ "pad", mixed(kBandTones, 2.0, 0.1f), 0.0, 1.0f });
            mix.add_source({ "keys", mixed({ 1000.0 }, 1.0, 0.05f), 0.7, 0.8f });
            StereoBuffer v = sine(1000.0, 1.0, kRate, 0.05f);
            v.sub_flags = SUB_VOCAL;
            mix.add_source({ "voice", v, 0.5, voice_gain });
            mix.add_source({ "harmony", sine(1200.0, 1.0, kRate, 0.05f), 0.5, voice_gain });
            return mix;
        };
        fx::Mixer plain = build(1.0f), ducked = build(1.0f);
        ducked.smart_duck(2); ducked.smart_duck(3, 1.0);
        const auto a = plain.render_stems(), b = ducked.render_stems();
        CHECK(same(a.source_stems[2].audio, b.source_stems[2].audio));      // voices are left alone
        CHECK(same(a.source_stems[3].audio, b.source_stems[3].audio));
        for (size_t i : { 0, 1 }) CHECK(dip(a.source_stems[i].audio, b.source_stems[i].audio, 1000.0, 0.9, 1.4) > 4.0);
        CHECK(same(ducked.render(), b.master));
        bool adds_up = true;
        for (size_t i = 0; i < b.master.size(); ++i) {
            float s = 0.0f;
            for (const auto& stem : b.source_stems) s += stem.audio.L[i];
            adds_up = adds_up && near(s, b.master.L[i], 1e-5);
        }
        CHECK(adds_up);
        ducked.smart_duck(2, 0.0);
        CHECK(same(ducked.render(), a.master));                             // off again
        fx::Mixer silent = build(0.0f), silent_plain = build(0.0f);
        silent.smart_duck(2); silent.smart_duck(3);
        CHECK(same(silent.render(), silent_plain.render()));                // a voice nobody hears needs no room
        bool threw = false;
        try { plain.smart_duck(4); } catch (const std::out_of_range&) { threw = true; }
        CHECK(threw);
    }

    void one_line_in_a_score() {
        const std::string song =
            "tempo 120\n"
            "track pad : SupersawLead gain=0.6 {\n C4/1 (C4 E4 G4)/1\n}\n"
            "vocal lead : yune gain=0.6 {\n C4:あ/1 r/1\n}\n";
        const auto strength = [&](const std::string& line) { return score::parse(line + song).smart_duck; };
        CHECK(strength("") == 0.0 && strength("smart_duck off\n") == 0.0);
        CHECK(strength("smart_duck on\n") == 0.5 && strength("smart_duck 0.8\n") == 0.8 && strength("smart_duck 3\n") == 1.0);
        bool threw = false;
        try { strength("smart_duck maybe\n"); } catch (const score::ScoreError&) { threw = true; }
        CHECK(threw);
        CHECK(score::parse(score::to_wscore_text(score::parse("smart_duck 0.8\n" + song))).smart_duck == 0.8);
        CHECK(score::parse("smart_duck on\ntrack a : Flute {\n C4/4\n}\n").warnings.size() == 1);

        const auto off = score::render_stems(score::parse(song)), on = score::render_stems(score::parse("smart_duck on\n" + song));
        CHECK(off.stems.size() == 2 && on.stems.size() == 2);
        CHECK(!same(off.stems[0].audio, on.stems[0].audio));
        CHECK(same(off.stems[1].audio, on.stems[1].audio));
        CHECK((on.master.sub_flags & SUB_VOCAL) && !on.master.singers.empty());
    }
}

int main() {
    only_the_covered_frequencies_dip();
    a_clear_voice_needs_no_room();
    the_band_comes_back_between_phrases();
    short_and_odd_input();
    the_mixer_uses_the_mix();
    one_line_in_a_score();
    return finish();
}
