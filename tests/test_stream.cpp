// Real-time engine: timing, looping, live instruments and voices.
#include "check.hpp"
#include "wauvio/stream.hpp"

using namespace wauvio;

namespace {
    struct Tone : music::Instrument {
        StereoBuffer render_note(const music::Note& n, int sr) const override { return sine(1000, n.duration, sr); }
    };

    void notes_start_on_their_sample() {
        for (size_t block : { 64u, 512u, 2048u }) {
            stream::StreamEngine engine(44100);
            const size_t t = engine.add_instrument_track("synth");
            engine.add_note(t, { 0.030, 0.2, 60, 0.9f, 0.0f });
            engine.play();
            const auto out = engine.render_offline(0.3, block);
            const auto first = std::find_if(out.L.begin(), out.L.end(), [](float x) { return x != 0.0f; });
            CHECK(std::abs((first - out.L.begin()) - 1323) <= 2);
        }
    }

    void short_loops_wrap_within_a_block() {
        stream::StreamEngine engine(44100);
        engine.add_clip(engine.add_audio_track("clip"), StereoBuffer(44100, 0.5f));
        engine.set_loop(true, 0, 100 / 44100.0);
        engine.play();
        engine.render_offline(2048 / 44100.0, 2048);
        CHECK(near(engine.playhead_seconds() * 44100, 2048 % 100, 0.5));
    }

    void live_arrangements_use_their_instruments() {
        const Tone by_reference;
        music::Arrangement arr;
        arr.add(std::make_shared<Tone>(), { { 60, 0.5 } });
        arr.add(by_reference, { { 60, 0.5 } });
        stream::StreamEngine engine(44100);
        engine.load_arrangement(arr, false);
        for (size_t i = 0; i < 2; ++i)
            CHECK(engine.track(i).voices.backend() == stream::StreamingVoicePool::Backend::CachedInstrument);
        engine.play();
        CHECK(tone_level(engine.render_offline(0.5).L, 1000, 44100) > 0.3);
    }

    void sampler_voices() {
        auto layered = std::make_shared<music::SampledInstrument>();
        for (int k = 0; k < 2; ++k) {
            music::SampleZone z;
            z.audio = sine(k ? 880 : 220, 1.0, 44100);
            z.pan   = k ? 1.0 : -1.0;
            z.round_robin_group = k;
            layered->samples.add_zone(z);
        }
        stream::StreamingVoicePool pool(44100);
        pool.set_sampler(layered);
        pool.note_on(60, 1.0f);
        layered.reset();
        pool.set_sampler(nullptr);   // the sounding note must keep its sample
        StereoBuffer out(22050);
        pool.render_block(out.L.data(), out.R.data(), out.size());
        CHECK(tone_level(out.L, 220, 44100) > 0.3 && tone_level(out.R, 880, 44100) > 0.3);

        auto ramp = std::make_shared<music::SampledInstrument>();
        music::SampleZone z;
        z.audio = StereoBuffer(100);
        for (size_t i = 0; i < 100; ++i) z.audio.L[i] = z.audio.R[i] = static_cast<float>(i) / 100.0f;
        z.loop_mode = music::LoopMode::PingPong;
        z.loop_end  = 100;
        ramp->samples.add_zone(z);
        pool.set_sampler(ramp);
        pool.panic();
        pool.note_on(60, 1.0f);
        StereoBuffer pp(1000);
        pool.render_block(pp.L.data(), pp.R.data(), pp.size());
        CHECK(near(pp.L[450], 0.5, 0.02) && near(pp.L[550], 0.5, 0.02));   // up, then down again
        CHECK(pp.L[520] > pp.L[570] && pp.L[620] < pp.L[670]);
    }

    void unmarked_sources_clear_the_watermark_flag() {
        stream::StreamEngine engine(44100);
        StereoBuffer marked(44100, 0.1f);
        marked.watermarked = true;
        engine.add_clip(engine.add_audio_track("clip"), marked);
        CHECK(engine.render_offline(0.2).watermarked);
        engine.add_note(engine.add_instrument_track("synth"), { 0.0, 0.2, 60, 0.8f, 0.0f });
        CHECK(!engine.render_offline(0.2).watermarked);
    }
}

int main() {
    notes_start_on_their_sample();
    short_loops_wrap_within_a_block();
    live_arrangements_use_their_instruments();
    sampler_voices();
    unmarked_sources_clear_the_watermark_flag();
    return finish();
}
