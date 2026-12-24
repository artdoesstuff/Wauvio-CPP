// Vocoder: the instrument takes over the voice's spectrum and timing, and keeps the voice's singers and watermark.
#include "check.hpp"
#include "wauvio/fx/ext.hpp"

#include <vector>

using namespace wauvio;

namespace {
    constexpr int kRate = 44100;

    /// A buzz at `hz` with one strong resonance, like a held vowel.
    StereoBuffer vowel(double hz, double formant, double seconds) {
        StereoBuffer b(static_cast<size_t>(seconds * kRate));
        for (int h = 1; h * hz < 9000.0; ++h) {
            const double d = std::log2(h * hz / formant), level = 0.02 + 0.3 * std::exp(-d * d / 0.05);
            for (size_t i = 0; i < b.size(); ++i)
                b.L[i] += static_cast<float>(0.3 * level * std::sin(TWO_PI * hz * h * static_cast<double>(i) / kRate + h * h));
        }
        b.R = b.L;
        return b;
    }
    StereoBuffer saw(double hz, double seconds, float level = 0.3f) {
        StereoBuffer b(static_cast<size_t>(seconds * kRate));
        for (size_t i = 0; i < b.size(); ++i) b.L[i] = b.R[i] = level * static_cast<float>(2.0 * std::fmod(hz * static_cast<double>(i) / kRate, 1.0) - 1.0);
        return b;
    }
    double level(const Buffer& b, double from, double to) {
        const size_t a = static_cast<size_t>(from * kRate), e = std::min(b.size(), static_cast<size_t>(to * kRate));
        double s = 0.0;
        for (size_t i = a; i < e; ++i) s += static_cast<double>(b[i]) * b[i];
        return std::sqrt(s / static_cast<double>(e - a));
    }
    bool same(const StereoBuffer& a, const StereoBuffer& b) { return a.L == b.L && a.R == b.R; }

    void the_instrument_speaks_the_vowel() {
        // The same notes with two different vowels: each result is loudest at its own vowel's resonance.
        StereoBuffer low = saw(100.0, 1.0), high = low;
        fx::Vocoder v;
        const StereoBuffer voice = vowel(150.0, 700.0, 1.0);
        v.process(low, voice, kRate);
        v.process(high, vowel(150.0, 2400.0, 1.0), kRate);
        CHECK(tone_level(low.L, 700.0, kRate)   > 4.0 * tone_level(high.L, 700.0, kRate));
        CHECK(tone_level(high.L, 2400.0, kRate) > 4.0 * tone_level(low.L, 2400.0, kRate));
        CHECK(tone_level(low.L, 750.0, kRate) < 0.1 * tone_level(low.L, 700.0, kRate));   // the voice's own pitch is gone
        const double ratio = level(low.L, 0.3, 1.0) / level(voice.L, 0.3, 1.0);
        CHECK(ratio > 0.5 && ratio < 2.0);                                                // about as loud as the voice
    }

    void quiet_and_loud_instruments_speak_equally() {
        const StereoBuffer voice = vowel(150.0, 700.0, 1.0);
        StereoBuffer loud = saw(100.0, 1.0), soft = saw(100.0, 1.0, 0.03f);
        fx::Vocoder v;
        v.process(loud, voice, kRate); v.process(soft, voice, kRate);
        CHECK(near(level(soft.L, 0.3, 1.0) / level(loud.L, 0.3, 1.0), 1.0, 0.05));
    }

    void silence_stays_silent() {
        fx::Vocoder v;
        StereoBuffer inst = saw(100.0, 2.0);
        v.process(inst, vowel(150.0, 700.0, 1.0), kRate);      // the voice stops halfway
        CHECK(inst.size() == static_cast<size_t>(2 * kRate));
        CHECK(level(inst.L, 1.2, 2.0) < 1e-4);
        StereoBuffer nothing(kRate);
        v.process(nothing, vowel(150.0, 700.0, 1.0), kRate);
        CHECK(level(nothing.L, 0.2, 1.0) < 1e-6);               // no instrument, no vowel
        v.breath = 0.0;
        v.process(nothing = StereoBuffer(kRate), vowel(150.0, 700.0, 1.0), kRate);
        CHECK(peak(nothing.L) < 1e-6);
        StereoBuffer empty;
        v.process(empty, StereoBuffer(), kRate);
        CHECK(empty.empty());
    }

    void s_and_sh_become_noise() {
        StereoBuffer hiss(kRate);
        fx::Rng rng(3); fx::Biquad hp; hp.set(fx::design_biquad(fx::FilterType::HighPass, kRate, 5000.0, 0.7));
        for (size_t i = 0; i < hiss.size(); ++i) hiss.L[i] = hiss.R[i] = hp.tick(0.1f * static_cast<float>(rng.gaussian()));
        fx::Vocoder v;
        StereoBuffer with = sine(220.0, 1.0, kRate), without = with;      // a sine has nothing up there to shape
        v.process(with, hiss, kRate);
        v.breath = 0.0;
        v.process(without, hiss, kRate);
        CHECK(level(with.L, 0.3, 1.0) > 0.02);
        CHECK(level(with.L, 0.3, 1.0) > 5.0 * level(without.L, 0.3, 1.0));
    }

    void blocks_and_repeats_match() {
        const StereoBuffer voice = vowel(150.0, 700.0, 0.5), dry = saw(100.0, 0.5);
        fx::Vocoder v;
        StereoBuffer whole = dry, again = dry, blocks = dry, plain = dry;
        v.process(whole, voice, kRate); v.process(again, voice, kRate);
        CHECK(same(whole, again));
        v.prepare(kRate);
        for (size_t i = 0; i < blocks.size(); i += 333) {
            const size_t n = std::min<size_t>(333, blocks.size() - i);
            v.process(&blocks.L[i], &blocks.R[i], &voice.L[i], &voice.R[i], n);
        }
        CHECK(same(whole, blocks));
        v.mix = 0.0;
        v.process(plain, voice, kRate);
        CHECK(same(plain, dry));
    }

    void extreme_settings_stay_finite() {
        for (int sr : { 8000, 44100, 96000 })
            for (int bands : { -1, 8, 64, 1000 }) {
                fx::Vocoder v; v.bands = bands; v.low_hz = 1.0; v.high_hz = 90000.0; v.follow_hz = 0.0; v.even = 5.0;
                StereoBuffer b = saw(100.0, 0.2);
                v.process(b, vowel(150.0, 700.0, 0.2), sr);
                bool ok = true;
                for (float x : b.L) ok = ok && std::isfinite(x) && std::fabs(x) < 10.0f;
                CHECK(ok);
            }
    }

    void the_singer_stays_marked() {
        StereoBuffer voice = vowel(150.0, 700.0, 6.0), inst = saw(100.0, 6.0);
        voice.sub_flags = SUB_VOCAL;
        voice.watermarked = inst.watermarked = true;
        merge_singers(voice.singers, { make_singer_tag("yune", VOCAL_GEN_V3) });

        fx::Mixer mix(kRate);
        const size_t i = mix.add_source({ "strings", inst, 0.0, 1.0f }), s = mix.add_source({ "yune", voice, 0.0, 0.0f });
        mix.vocode(i, s);
        const auto stems = mix.render_stems();
        fx::Vocoder().process(inst, voice, kRate);
        for (const StereoBuffer* b : std::vector<const StereoBuffer*>{ &inst, &stems.source_stems[0].audio, &stems.master }) {
            CHECK((b->sub_flags & SUB_VOCAL) && (b->sub_flags & SUB_FX));
            CHECK(b->singers.size() == 1 && b->singers[0].id == "yune");
        }
        CHECK(!inst.watermarked);       // so that the export writes a new mark

        const std::string path = temp_file("vocoder.wav");
        save_wav_stereo(inst, path, kRate);
        watermark::VerifyConfig cfg; cfg.always_run_dsp = true;
        const auto r = watermark::verify_wav_file(path, cfg);
        CHECK(r.dsp_detected && r.singers.size() == 1 && r.singers[0].id == "yune");
        std::filesystem::remove(path);
    }

    void the_mixer_lines_up_the_start_times() {
        const StereoBuffer voice = vowel(150.0, 700.0, 0.5);
        fx::Mixer mix(kRate);
        const size_t i = mix.add_source({ "saw", saw(100.0, 1.5), 0.25, 1.0f }), s = mix.add_source({ "voice", voice, 0.75, 0.0f });
        mix.vocode(i, s);
        const StereoBuffer out = mix.render();
        CHECK(level(out.L, 0.25, 0.74) < 1e-6);
        CHECK(level(out.L, 0.85, 1.2) > 0.01);
        CHECK(level(out.L, 1.45, 1.75) < 1e-4);
        bool threw = false;
        try { mix.vocode(i, i); } catch (const std::out_of_range&) { threw = true; }
        CHECK(threw);
    }
}

int main() {
    the_instrument_speaks_the_vowel();
    quiet_and_loud_instruments_speak_equally();
    silence_stays_silent();
    s_and_sh_become_noise();
    blocks_and_repeats_match();
    extreme_settings_stay_finite();
    the_singer_stays_marked();
    the_mixer_lines_up_the_start_times();
    return finish();
}
