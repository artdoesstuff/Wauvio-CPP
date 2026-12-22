// Core synthesis, instruments, arrangement rendering, files and watermarking.
#include "check.hpp"
#include "wauvio/ext.hpp"
#include "wauvio/fx.hpp"

#include <mutex>
#include <vector>

using namespace wauvio;

namespace {
    /// Constant level, and it records the interpolation quality that was in force while it rendered.
    struct Probe : music::Instrument {
        StereoBuffer render_note(const music::Note& n, int sr) const override {
            const std::lock_guard<std::mutex> lock(mutex());
            seen().push_back(music::default_interpolation_quality());
            return StereoBuffer(static_cast<size_t>(n.duration * sr), 0.5f);
        }
        static std::vector<music::InterpolationQuality>& seen() {
            static std::vector<music::InterpolationQuality> s;
            return s;
        }
        static std::mutex& mutex() { static std::mutex m; return m; }
    };

    void short_notes_are_audible() {
        const seq::Instrument inst;
        for (double seconds : { 0.05, 0.08, 0.2 }) CHECK(peak(inst.render_note({ 440, seconds, 0.8 }, 44100)) > 0.3);
    }

    void reverb_damping_darkens_the_tail() {
        const auto brightness = [](float damping) {
            fx::basic::Reverb r;
            r.damping = damping; r.dry = 0; r.wet = 1;
            r.init(44100);
            double high = 0, all = 0, last = 0;
            for (int i = 0; i < 60000; ++i) {
                const double y = r.tick(i == 0 ? 1.0f : 0.0f);
                if (i > 20000) { high += (y - last) * (y - last); all += y * y; }
                last = y;
            }
            return high / all;
        };
        CHECK(brightness(0.1f) > brightness(0.5f));
        CHECK(brightness(0.5f) > brightness(0.9f));
    }

    void arrangement_options_apply() {
        RenderOptions opts;
        opts.normalize = false;
        music::Arrangement loud;
        loud.add(std::make_shared<Probe>(), { { 60, 0.5 } }, 0, 4.0f);
        loud.limiter(0.9f);
        CHECK(peak(music::render_to_buffer(loud, opts).L) <= 0.9001);

        opts.interpolation = music::InterpolationQuality::Cubic;
        for (unsigned workers : { 1u, 2u }) {
            Probe::seen().clear();
            opts.worker_threads = workers;
            music::Arrangement two;
            two.add(std::make_shared<Probe>(), { { 60, 0.1 } });
            two.add(std::make_shared<Probe>(), { { 60, 0.1 } });
            music::render_to_buffer(two, opts);
            CHECK(Probe::seen().size() == 2);
            for (auto q : Probe::seen()) CHECK(q == music::InterpolationQuality::Cubic);
        }
    }

    void instrument_pan_and_tail() {
        Probe right;
        right.pan = 1.0f;
        CHECK(peak(right.play(60, 0.1).audio.L) < 1e-6);
        CHECK(peak(right.play_chord({ { 60 }, 0.1 }).audio.L) < 1e-6);

        auto wet = std::make_shared<Probe>();
        wet->reverb(0.9f, 0.9f);
        wet->fx().add<fx::basic::DelayLine>();
        music::Track track(wet);
        track.add(music::Note(60, 0.1));
        CHECK(track.render(44100).size() > 44100);   // the effect rings on after the 0.1 s note
    }

    void drum_sequences_follow_the_sample_rate() {
        seq::DrumSequencer drums;
        drums.add_pattern({ true, false, false, false }, [](int sr) { return sine(1000, 0.05, sr).L; });
        music::Arrangement a;
        a.add_drum_sequence(drums, 1);
        for (int sr : { 44100, 48000 }) {
            Buffer start = a.track_at(0).render(sr).L;
            start.resize(static_cast<size_t>(0.05 * sr));
            CHECK(tone_level(start, 1000, sr) > 3.0 * tone_level(start, 1088, sr));
        }
    }

    void sampler_layers_sound_together() {
        music::SampledInstrument inst;
        for (int k = 0; k < 2; ++k) {
            music::SampleZone z;
            z.audio = sine(k ? 880 : 220, 1.0, 44100);
            z.pan   = k ? 1.0 : -1.0;
            z.round_robin_group = k;
            inst.samples.add_zone(z);
        }
        for (int turn = 0; turn < 2; ++turn) {
            const auto b = inst.play(60, 0.5).audio;
            CHECK(tone_level(b.L, 220, 44100) > 0.05);
            CHECK(tone_level(b.R, 880, 44100) > 0.05);
            CHECK(tone_level(b.R, 220, 44100) < 0.01);
        }
    }

    void wav_files_round_trip() {
        RenderOptions opts;
        opts.normalize = false;
        const std::string path = temp_file("wav.wav");
        render(sine(440, 1.0, 44100), path, opts);
        const auto wav = music::load_wav(path);
        CHECK(wav.audio.size() == 44100);
        CHECK(near(peak(wav.audio.L), 0.4, 0.02));

        opts.channels = 1;
        render(sine(440, 1.0, 44100), path, opts);
        CHECK(fx::read_wav(path).channels.size() == 1);
        std::filesystem::remove(path);
        CHECK(files::format_from_extension(".mp3") == files::format_from_extension("mp3"));
    }

    void mixing_does_not_hide_a_missing_watermark() {
        StereoBuffer marked(1000, 0.1f), plain(1000, 0.1f), mix(1000);
        marked.watermarked = true;
        mix_into(mix, marked);
        CHECK(mix.watermarked);
        mix_into(mix, plain);
        CHECK(!mix.watermarked);
    }

    void every_builtin_instrument_plays() {
        CHECK(instruments::create_by_name("AcousticGrandPiano") != nullptr);
        for (const auto& info : instruments::ensure_builtin_instruments_registered().all_instruments()) {
            const auto audio = info.factory()->play(60, 0.2).audio;
            const bool finite = std::all_of(audio.L.begin(), audio.L.end(), [](float x) { return std::isfinite(x); });
            CHECK(finite && peak(audio.L) < 4.0);
        }
    }
}

int main() {
    short_notes_are_audible();
    reverb_damping_darkens_the_tail();
    arrangement_options_apply();
    instrument_pan_and_tail();
    drum_sequences_follow_the_sample_rate();
    sampler_layers_sound_together();
    wav_files_round_trip();
    mixing_does_not_hide_a_missing_watermark();
    every_builtin_instrument_plays();
    return finish();
}
