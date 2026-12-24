// Sample playback (loops, releases, SoundFont envelopes), note panning, bypassed effects and presets on a fresh registry.
#include "check.hpp"
#include "wauvio/fx/ext.hpp"
#include "wauvio/score.hpp"

#include <vector>

using namespace wauvio;

namespace {
    constexpr int SR = 44100;

    double level(const Buffer& b, double from, double to) {
        double e = 0.0;
        const size_t a = static_cast<size_t>(from * SR), z = std::min(b.size(), static_cast<size_t>(to * SR));
        for (size_t i = a; i < z; ++i) e += static_cast<double>(b[i]) * b[i];
        return z > a ? std::sqrt(e / static_cast<double>(z - a)) : 0.0;
    }

    /// 0.2 s of 441 Hz, so one period is exactly 100 samples.
    music::SampleZone sine_zone() {
        music::SampleZone z;
        z.audio = StereoBuffer(8820);
        for (size_t i = 0; i < z.audio.size(); ++i)
            z.audio.L[i] = z.audio.R[i] = static_cast<float>(0.5 * std::sin(TWO_PI * static_cast<double>(i) / 100.0));
        z.sample_rate = SR;
        z.loop_mode = music::LoopMode::Forward;
        return z;
    }

    void loops_do_not_click() {
        for (size_t start : { size_t(1000), size_t(0) })
            for (size_t crossfade : { size_t(0), size_t(64) }) {
                music::SampleZone z = sine_zone();
                z.loop_start = start; z.loop_end = 6000 + (start == 0 ? crossfade == 0 ? 32 : 64 : 0);   // whole periods, once the fade is taken off
                z.loop_crossfade_samples = crossfade;
                const Buffer b = music::SamplePlayer::render(z, music::Note(60, 1.0), SR).L;
                double jump = 0.0;
                for (size_t i = 200; i + 1 < static_cast<size_t>(0.99 * SR); ++i)
                    jump = std::max(jump, std::fabs(static_cast<double>(b[i - 1]) - 2.0 * b[i] + b[i + 1]));
                CHECK(jump < 0.01);
            }
    }

    void releases_follow_the_note() {
        music::SampleZone z = sine_zone();
        z.loop_start = 1000; z.loop_end = 6000;
        z.envelope.release = 0.5;
        const Buffer linear = music::SamplePlayer::render(z, music::Note(60, 1.0), SR).L;
        CHECK(near(level(linear, 0.85, 0.95), level(linear, 0.2, 0.3), 0.003));   // held to the end
        CHECK(level(linear, 1.1, 1.2) > 0.02 && linear.size() == static_cast<size_t>(1.5 * SR));
        z.decibel_envelope = true;
        const Buffer db = music::SamplePlayer::render(z, music::Note(60, 1.0), SR).L;
        CHECK(near(20.0 * std::log10(level(db, 1.15, 1.16) / level(db, 1.05, 1.06)), -20.0, 0.5));   // 100 dB in 0.5 s
    }

    void loops_can_end_at_release() {
        music::SampleZone z = sine_zone();
        z.loop_start = 1000; z.loop_end = 6000;
        z.envelope.release = 2.0;
        z.loop_until_release = true;
        const size_t n = music::SamplePlayer::render(z, music::Note(60, 1.0), SR).size();
        CHECK(n > static_cast<size_t>(1.05 * SR) && n < static_cast<size_t>(1.25 * SR));   // plays on to the end of the sample, then stops
    }

    void notes_can_be_panned() {
        const instruments::Flute flute;
        music::Note n(60, 0.5);
        n.pan = -1.0;
        const auto left = flute.play(n, SR).audio;
        CHECK(peak(left.L) > 0.05 && peak(left.R) < 1e-6);
        const auto score = score::render(score::parse("tempo 120\ntrack a : Flute {\n C4/2 pan=1\n}\n"));
        CHECK(peak(score.R) > 0.05 && peak(score.L) < 1e-3);
    }

    void panning_an_instrument_keeps_its_level() {
        instruments::Flute flute;
        const music::Note n(60, 0.5);
        const auto power = [&](float pan) {
            flute.pan = pan;
            const auto b = flute.play(n, SR).audio, c = flute.play_chord(music::Chord({ 60 }, 0.5), SR).audio;
            CHECK(near(level(b.L, 0.1, 0.4), level(c.L, 0.1, 0.4), 1e-6));
            return std::hypot(level(b.L, 0.1, 0.4), level(b.R, 0.1, 0.4));
        };
        const double centred = power(0.0f);
        for (float pan : { 0.001f, 0.3f, -0.3f }) CHECK(std::fabs(20.0 * std::log10(power(pan) / centred)) < 0.5);
    }

    void bypassed_effects_do_nothing() {
        fx::Saturator s;
        s.drive_db = 24.0; s.bypass = true;
        StereoBuffer b(1000, 0.3f);
        Buffer mono(1000, 0.3f);
        s.process(b, SR); s.process(mono, SR);
        CHECK(b.L[500] == 0.3f && mono[500] == 0.3f);
    }

    void presets_find_built_in_parents() {   // must run before anything else fills the registry
        music::winst::WinstPreset p;
        std::string error;
        CHECK(music::winst::parse("name \"Mine\"\nextends AcousticGrandPiano\n", p, &error));
    }

    void the_mix_is_the_same_with_and_without_stems() {
        fx::Mixer m(SR);
        fx::Source a, b;
        a.audio = StereoBuffer(2000, 0.1f); a.gain = 0.5f;
        b.audio = StereoBuffer(3000, 0.2f); b.start_sec = 0.01;
        m.add_source(a); m.add_source(b);
        m.send(0, m.add_bus("room"), 0.3);
        const auto stems = m.render_stems();
        const auto mix = m.render();
        CHECK(stems.source_stems.size() == 2 && stems.master.L == mix.L && stems.master.R == mix.R);
    }
}

int main() {
    presets_find_built_in_parents();
    loops_do_not_click();
    releases_follow_the_note();
    loops_can_end_at_release();
    notes_can_be_panned();
    panning_an_instrument_keeps_its_level();
    bypassed_effects_do_nothing();
    the_mix_is_the_same_with_and_without_stems();
    return finish();
}
