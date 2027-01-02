// What a studio needs while music is made: automation, a MIDI keyboard and recorded takes.
#include "check.hpp"
#include "wauvio/analyze/take.hpp"
#include "wauvio/midi/live/live_input.hpp"
#include "wauvio/stream.hpp"

#include <atomic>
#include <cstdlib>
#include <functional>
#include <new>

static std::atomic<size_t> allocations{0};
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC diagnostic ignored "-Wmismatched-new-delete"      // both are replaced, as a pair
#endif
void* operator new(std::size_t n) { ++allocations; if (void* p = std::malloc(n ? n : 1)) return p; throw std::bad_alloc(); }
void operator delete(void* p) noexcept { std::free(p); }
void operator delete(void* p, std::size_t) noexcept { std::free(p); }

using namespace wauvio;
using stream::AutomationCurve;
using stream::CurveShape;

namespace {
    constexpr int kSr = 44100;

    /// Noise from -1 to 1.
    struct Noise {
        uint32_t state;
        float next() { state = state * 1664525u + 1013904223u; return static_cast<float>(state >> 8) / 8388608.0f - 1.0f; }
    };

    double rms(const Buffer& b, double from, double to) {
        double s = 0.0;
        const size_t a = static_cast<size_t>(from * kSr), e = static_cast<size_t>(to * kSr);
        for (size_t i = a; i < e; ++i) s += static_cast<double>(b[i]) * b[i];
        return std::sqrt(s / static_cast<double>(e - a));
    }

    void curves() {
        const AutomationCurve c({{2.0, 10.0, CurveShape::Hold}, {0.0, 0.0, CurveShape::Linear}, {3.0, 20.0, CurveShape::Smooth}, {4.0, 0.0}, {NAN, 1.0}});
        CHECK(c.points().size() == 4);
        CHECK(near(c.at(-1.0), 0.0) && near(c.at(1.0), 5.0) && near(c.at(2.9), 10.0) && near(c.at(3.0), 20.0));
        CHECK(near(c.at(3.5), 10.0) && c.at(3.1) > 19.0 && near(c.at(9.0), 0.0));
        CHECK(near(AutomationCurve().at(1.0, 7.0), 7.0));
        const AutomationCurve jump({{1.0, 0.0}, {1.0, 5.0}});
        CHECK(near(jump.at(0.999), 0.0) && near(jump.at(1.0), 5.0));
    }

    StereoBuffer play(size_t block, const std::function<void(stream::StreamEngine&, size_t)>& set_up) {
        stream::StreamEngine engine(kSr);
        const size_t t = engine.add_audio_track("tone");
        auto tone = sine(200, 2.0, kSr, 0.2f);
        const auto high = sine(6000, 2.0, kSr, 0.2f);
        for (size_t i = 0; i < tone.size(); ++i) { tone.L[i] += high.L[i]; tone.R[i] += high.R[i]; }
        engine.add_clip(t, std::move(tone));
        set_up(engine, t);
        engine.play();
        return engine.render_offline(2.0, block);
    }

    void engine_follows_curves() {
        const auto plain = play(512, [](auto&, size_t) {});
        const auto all = [](stream::StreamEngine& e, size_t t) {
            CHECK(e.automate(t, "gain", AutomationCurve({{0.5, 1.0}, {1.5, 0.0}})));
            CHECK(e.automate(t, "lowpass", AutomationCurve({{0.0, 500.0}})));
        };
        const auto a = play(512, all), b = play(333, all);
        CHECK(near(rms(a.L, 1.6, 1.9), 0.0, 1e-6));
        CHECK(near(rms(a.L, 0.95, 1.05) / rms(a.L, 0.2, 0.4), 0.5, 0.02));
        const Buffer head(a.L.begin(), a.L.begin() + kSr / 2);
        CHECK(near(tone_level(head, 200, kSr), 0.2, 0.01) && tone_level(head, 6000, kSr) < 0.005);
        double apart = 0.0;
        for (size_t i = 0; i < a.size(); ++i) apart = std::max(apart, static_cast<double>(std::fabs(a.L[i] - b.L[i])));
        CHECK(apart < 1e-6);                                   // the size of the blocks makes no difference

        const auto left = play(512, [](auto& e, size_t t) { CHECK(e.automate(t, "pan", AutomationCurve({{0.0, -1.0}, {1.0, -1.0, CurveShape::Hold}, {1.2, 1.0}}))); });
        CHECK(rms(left.R, 0.2, 0.8) < 1e-6 && rms(left.L, 1.4, 1.9) < 1e-6 && rms(left.R, 1.4, 1.9) > 0.2);

        // Taken away again, everything is as before.
        const auto back = play(512, [&](auto& e, size_t t) {
            all(e, t);
            CHECK(e.automate(t, "gain", {}) && e.automate(t, "lowpass", {}));
            CHECK(!e.automate(t, "sparkle", {}) && !e.automate(t, "fx.0.mix", {}) && !e.automate(t, "fx.", {}) && !e.automate(t, "fx.99999999999999999999.mix", {}));
        });
        CHECK(back.L == plain.L && back.R == plain.R);
    }

    void effects_follow_curves() {
        const auto out = play(512, [](auto& e, size_t t) {
            e.track(t).fx.template add<fx::Utility>();
            e.track(t).fx.prepare(kSr);
            CHECK(e.automate(t, "fx.0.gain_db", AutomationCurve({{0.0, 0.0}, {1.0, -60.0, CurveShape::Hold}})));
            CHECK(!e.automate(t, "fx.0.mix", AutomationCurve({{0.0, 0.0}})) && !e.automate(t, "fx.1.gain_db", AutomationCurve({{0.0, 0.0}})));
        });
        CHECK(rms(out.L, 1.2, 1.9) < 0.002 && rms(out.L, 0.0, 0.05) > 0.15);
    }

    template <class E>
    void sweeps() {
        E e;
        e.prepare(kSr);
        StereoBuffer in(kSr);
        Noise noise{7};
        for (size_t i = 0; i < in.size(); ++i) in.L[i] = in.R[i] = 0.25f * noise.next();
        for (const auto& p : fx::automatable_params(e)) {
            CHECK(p.value && p.min < p.max);
            const double before = *p.value;
            stream::TrackAutomation a;
            a.prepare(kSr);
            CHECK(a.set(e, p.name, AutomationCurve({{0.0, p.min - 1.0}, {0.5, p.max + 1.0}, {1.0, p.min}})));
            auto b = in;
            const auto run = [&] {
                for (size_t at = 0; at < b.size(); at += 441) a.process(b.L.data() + at, b.R.data() + at, 441, at, [&](float* l, float* r, size_t n) { e.process(l, r, n); });
            };
            run();                                             // the first time may still fill buffers
            b = in;
            const size_t count = allocations;
            run();
            if (allocations != count) std::printf("%s %s allocates\n", e.name().c_str(), p.name);
            CHECK(allocations == count);
            bool fine = true;
            for (const float x : b.L) fine = fine && std::isfinite(x) && std::fabs(x) < 30.0f;
            if (!fine) std::printf("%s %s blows up\n", e.name().c_str(), p.name);
            CHECK(fine && *p.value >= p.min && *p.value <= p.max);
            a.clear();
            CHECK(*p.value == before);
            e.reset();
        }
    }

    void no_setting_allocates_or_blows_up() {
        sweeps<fx::Utility>(); sweeps<fx::Compressor>(); sweeps<fx::Gate>(); sweeps<fx::Pump>(); sweeps<fx::MultibandCompressor>();
        sweeps<fx::Saturator>(); sweeps<fx::Bitcrusher>(); sweeps<fx::Tremolo>(); sweeps<fx::AutoPan>(); sweeps<fx::StereoChorus>();
        sweeps<fx::StereoDelay>(); sweeps<fx::TempoSyncDelay>(); sweeps<fx::StereoImager>(); sweeps<fx::FdnReverb>(); sweeps<fx::ConvolutionReverb>();
        sweeps<fx::ShimmerReverb>(); sweeps<fx::Tape>(); sweeps<fx::Vinyl>(); sweeps<fx::DeEsser>(); sweeps<fx::TransientShaper>();
        sweeps<fx::SidechainDuck>(); sweeps<fx::TempoSyncMod>();
    }

    void keyboards() {
        std::vector<midi::LiveMessage> got;
        midi::LiveParser parser;
        const auto feed = [&](std::vector<uint8_t> b) { for (const uint8_t x : b) parser.feed(&x, 1, [&](const midi::LiveMessage& m) { got.push_back(m); }); };
        using T = midi::LiveMessage::Type;
        feed({0x40, 0x91, 60, 0xF8, 100, 62, 90, 60, 0});      // a stray byte, clock inside a message, running status, velocity 0
        CHECK(got.size() == 3 && got[0].type == T::NoteOn && got[0].channel == 1 && got[0].data1 == 60 && got[0].data2 == 100);
        CHECK(got.size() == 3 && got[1].data1 == 62 && got[2].type == T::NoteOff);
        feed({0xF0, 1, 2, 3, 0xF7, 5, 6, 0xC0, 12, 0xE0, 0, 64, 0xE0, 127, 127, 0xE0, 0, 0});
        CHECK(got.size() == 7 && got[3].type == T::Program && got[3].data1 == 12);
        CHECK(got.size() == 7 && near(got[4].bend(), 0.0) && near(got[5].bend(), 1.0) && near(got[6].bend(), -1.0));
    }

    struct Tone : music::Instrument {
        mutable int made = 0;
        StereoBuffer render_note(const music::Note& n, int sr) const override { ++made; return sine(theory::midi_to_freq(n.midi_note), n.duration, sr); }
    };

    void keys_between_warm_ones() {
        auto tone = std::make_shared<Tone>();
        stream::StreamingVoicePool pool(kSr);
        pool.set_instrument(tone, 1.0);
        pool.prewarm(57, 69, 4);
        pool.set_render_missing(false);
        CHECK(tone->made == 4);
        Buffer l(kSr / 2), r(kSr / 2);
        const size_t count = allocations;
        pool.note_on(70, 1.0f);
        pool.render_block(l.data(), r.data(), l.size());
        CHECK(allocations == count && tone->made == 4);
        CHECK(tone_level(l, theory::midi_to_freq(70), kSr) > 0.3);
        pool.panic();
        pool.set_render_missing(true);
        pool.note_on(70, 1.0f);
        CHECK(tone->made == 5);
    }

    void takes_of_notes() {
        using T = midi::LiveMessage::Type;
        midi::TakeRecorder r;
        r.feed(0.0, {T::NoteOn, 0, 60, 127});
        r.feed(0.5, {T::Control, 0, 64, 127});                 // pedal down
        r.feed(0.6, {T::NoteOff, 0, 60, 0});
        r.feed(0.7, {T::NoteOn, 0, 64, 64});
        r.feed(1.0, {T::Control, 0, 64, 0});                   // pedal up: 60 ends, 64 is still held
        r.feed(1.1, {T::PitchBend, 0, 127, 127});
        r.feed(1.5, {T::NoteOn, 0, 64, 64});                   // the same key again
        CHECK(r.notes().size() == 3 && r.notes()[2].duration_sec == 0.0);
        const auto n = r.finish(2.0);
        CHECK(n.size() == 3 && near(n[0].duration_sec, 1.0) && near(n[1].duration_sec, 0.8) && near(n[2].duration_sec, 0.5));
        CHECK(n.size() == 3 && n[0].bend.empty() && n[1].bend.size() == 2 && near(n[1].bend[1].second, 2.0) && near(n[2].bend[0].second, 2.0));
        CHECK(r.notes().empty() && r.finish(3.0).empty());

        std::vector<midi::TakenNote> chord(3);
        chord[0] = {0.52, 0.4, 60, 0.8f, {}};
        chord[1] = {0.53, 0.4, 64, 0.8f, {}};
        chord[2] = {0.77, 0.1, 67, 0.8f, {}};
        auto all = chord, half = chord, swung = chord;
        midi::QuantizeOptions o;
        o.grid_sec = 0.25;
        o.ends = true;
        midi::quantize(all, o);
        CHECK(near(all[0].start_sec, 0.5) && near(all[1].start_sec, 0.5) && near(all[2].start_sec, 0.75) && near(all[2].duration_sec, 0.25) && near(all[0].duration_sec, 0.5));
        o.ends = false;
        o.strength = 0.5;
        midi::quantize(half, o);
        CHECK(near(half[0].start_sec, 0.51) && near(half[0].duration_sec, 0.4));
        o.strength = 1.0;
        o.swing = 1.0;
        midi::quantize(swung, o);
        CHECK(near(swung[0].start_sec, 0.5) && near(swung[2].start_sec, 0.75 + 0.25 / 3.0));
    }

    void takes_of_sound() {
        // 0.137 s of delay, quieter than the noise of the room around it lets one hear at once.
        const auto click = analyze::latency_click(kSr);
        Buffer heard(kSr, 0.0f);
        Noise noise{3};
        for (float& x : heard) x = 0.01f * noise.next();
        CHECK(!analyze::measure_latency(heard, click, kSr).found());
        const size_t late = static_cast<size_t>(0.137 * kSr);
        for (size_t i = 0; i < click.size(); ++i) heard[late + i] -= 0.1f * click[i];      // some microphones turn the wave over
        const auto delay = analyze::measure_latency(heard, click, kSr);
        CHECK(delay.found() && near(delay.seconds, 0.137, 0.0002));

        // Hits on every half second that were recorded 40 ms late.
        Buffer hits(kSr * 4, 0.0f);
        for (int k = 0; k < 7; ++k)
            for (size_t i = 0; i < 4000; ++i) hits[static_cast<size_t>((0.24 + 0.5 * k) * kSr) + i] = static_cast<float>(0.6 * noise.next() * std::exp(-static_cast<double>(i) / 800.0));
        const auto fit = analyze::fit_to_grid(hits, kSr, 0.3, 0.5);      // the first hit is at 0.54
        CHECK(fit.sure() && near(fit.shift_sec, -0.04, 0.006));
        CHECK(!analyze::fit_to_grid(Buffer(kSr, 0.0f), kSr, 0.0, 0.5).sure());

        Buffer raw(kSr * 2, 0.3f);                                        // only the offset of a sound card, and one sample of sound
        raw[static_cast<size_t>(1.5 * kSr)] = 0.8f;
        const auto take = analyze::place_take(raw, kSr, -0.5, 0.25, 1.25);
        CHECK(near(take.start_sec, 0.25) && near(take.audio.size(), kSr, 1.0) && take.audio.provenance == PROVENANCE_USER);
        CHECK(peak(take.audio.L) > 0.49 && near(take.audio.L[500], 0.0, 0.001));
        CHECK(near(take.audio.L[static_cast<size_t>(0.75 * kSr)], 0.5, 0.01));
        CHECK(near(analyze::place_take(raw, kSr, 3.0).start_sec, 3.0) && analyze::place_take(raw, kSr, 3.0, 0.0, 2.0).audio.empty());
        CHECK(analyze::place_take({}, kSr, 0.0).audio.empty());
    }
}

int main() {
    curves();
    engine_follows_curves();
    effects_follow_curves();
    no_setting_allocates_or_blows_up();
    keyboards();
    keys_between_warm_ones();
    takes_of_notes();
    takes_of_sound();
    return finish();
}
