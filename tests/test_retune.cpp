// Retune: seeded voicebank generation, trait physics, log-frequency morphing,
// audio-guided fitting, closed-loop acoustic calibration, performance retuning,
// and Melovio (.mvc) voicebank interop.
#include "check.hpp"
#include "wauvio/retune/melovio.hpp"

#include <cmath>
#include <filesystem>
#include <limits>
#include <string>

using namespace wauvio;
using namespace wauvio::vocal::v3;
using namespace wauvio::retune;

namespace {

    void seeded_archetypes_are_deterministic_and_valid() {
        for (const auto& info : archetype_catalog()) {
            SeedOptions opt;
            opt.id = std::string("test_") + info.name;
            opt.display = info.name;
            opt.archetype = info.id;
            opt.variation = 0.35f;

            const VoiceProfile a = seed_voice(12345ULL, opt);
            const VoiceProfile b = seed_voice(12345ULL, opt);
            const VoiceProfile c = seed_voice(99999ULL, opt);

            CHECK(profile_to_text(a) == profile_to_text(b));
            CHECK(profile_to_text(a) != profile_to_text(c));

            const ProfileAudit aud = audit_profile(a);
            CHECK(aud.ok());
            CHECK(aud.persona_count >= 8);
            CHECK(a.personas.find("normal") != nullptr);
            CHECK(a.personas.find("soft")   != nullptr);
            CHECK(a.personas.find("power")  != nullptr);

            // Round-trip through .wvc text parser cleanly
            VoiceProfile parsed = default_profile();
            std::string err;
            CHECK(profile_from_text(profile_to_text(a), parsed, &err));
            CHECK(near(parsed.model.vowel[0].f1, a.model.vowel[0].f1, 1e-3));
            CHECK(parsed.model.range_low  == a.model.range_low);
            CHECK(parsed.model.range_high == a.model.range_high);
        }

        // String seed determinism
        const VoiceProfile s1 = seed_voice("sakura-alto");
        const VoiceProfile s2 = seed_voice("sakura-alto");
        const VoiceProfile s3 = seed_voice("midnight-baritone");
        CHECK(profile_to_text(s1) == profile_to_text(s2));
        CHECK(profile_to_text(s1) != profile_to_text(s3));
    }

    void trait_physics_and_inverse_estimation() {
        const VoiceProfile baritone = build_voice_from_traits(archetype_traits(Archetype::DeepBaritone), "bar", "Baritone");
        const VoiceProfile soprano  = build_voice_from_traits(archetype_traits(Archetype::BrightSoprano), "sop", "Soprano");
        const VoiceProfile airy     = build_voice_from_traits(archetype_traits(Archetype::AiryWhisper), "air", "Airy");

        // Acoustic ordering: soprano has shorter tract (higher tract_scale), higher range, brighter tilt
        CHECK(soprano.model.tract_scale() > baritone.model.tract_scale() + 0.15f);
        CHECK(soprano.model.range_low  > baritone.model.range_low + 8);
        CHECK(soprano.model.range_high > baritone.model.range_high + 8);
        CHECK(soprano.model.tilt_hz_max > baritone.model.tilt_hz_max + 1500.0f);
        CHECK(airy.model.aspiration > baritone.model.aspiration * 1.5f);
        CHECK(airy.style.breathiness > baritone.style.breathiness + 0.15f);

        // Inverse trait estimation tracks character axes faithfully
        const VoiceTraits est_bar  = estimate_traits(baritone);
        const VoiceTraits est_sop  = estimate_traits(soprano);
        const VoiceTraits est_airy = estimate_traits(airy);
        CHECK(est_sop.pitch_register > est_bar.pitch_register + 0.8f);
        CHECK(est_sop.tract_length   < est_bar.tract_length - 0.6f);
        CHECK(est_sop.brightness     > est_bar.brightness + 0.25f);
        CHECK(est_airy.breathiness   > est_bar.breathiness + 0.35f);

        // Relative apply_traits shifts brightness without corrupting profile
        VoiceTraits warmer = est_sop;
        warmer.brightness = 0.25f;
        warmer.breathiness = 0.65f;
        const VoiceProfile warmed = apply_traits(soprano, warmer, 1.0f);
        CHECK(audit_profile(warmed).ok());
        CHECK(warmed.style.brightness < soprano.style.brightness - 0.15f);
        CHECK(warmed.style.breathiness > soprano.style.breathiness + 0.10f);

        // Mutate respects preserve_range
        const VoiceProfile mut = mutate_voice(baritone, 777ULL, 0.35f, /*preserve_range=*/true);
        CHECK(audit_profile(mut).ok());
        CHECK(mut.model.range_low  == baritone.model.range_low);
        CHECK(mut.model.range_high == baritone.model.range_high);
        CHECK(!near(mut.model.vowel[0].f2, baritone.model.vowel[0].f2, 1e-3));
    }

    void sanitizer_repairs_broken_profiles() {
        VoiceProfile bad = default_profile();
        bad.model.vowel[0].f1 = 1800.0f; // inverted above f2
        bad.model.vowel[0].f2 = 900.0f;
        bad.model.vowel[0].f3 = std::numeric_limits<float>::quiet_NaN();
        bad.model.f4 = 6000.0f;
        bad.model.f5 = 4000.0f; // out of order
        bad.model.tilt_hz_min = 9000.0f;
        bad.model.tilt_hz_max = 2000.0f;
        bad.model.range_low   = 70;
        bad.model.range_high  = 60;
        bad.personas = PersonaLibrary{}; // missing normal

        CHECK(!audit_profile(bad).ok());
        sanitize_profile(bad);
        derive_personas(bad);
        CHECK(audit_profile(bad).ok());
        CHECK(bad.model.vowel[0].f1 < bad.model.vowel[0].f2);
        CHECK(bad.model.vowel[0].f2 < bad.model.vowel[0].f3);
        CHECK(bad.model.f4 < bad.model.f5 && bad.model.f5 < bad.model.f6);
        CHECK(bad.model.tilt_hz_min < bad.model.tilt_hz_max);
        CHECK(bad.model.range_low + 12 <= bad.model.range_high);
    }

    void morph_and_transplant_behave_acoustically() {
        const VoiceProfile a = build_voice_from_traits(archetype_traits(Archetype::DeepBaritone), "a", "A");
        const VoiceProfile b = build_voice_from_traits(archetype_traits(Archetype::BrightSoprano), "b", "B");

        // Midpoint log-frequency morph matches geometric mean on formants
        const VoiceProfile mid = blend_voices(a, b, 0.5f);
        CHECK(audit_profile(mid).ok());
        const float expected_a_f2 = std::sqrt(a.model.vowel[0].f2 * b.model.vowel[0].f2);
        CHECK(near(mid.model.vowel[0].f2, expected_a_f2, 1.5));
        CHECK(mid.model.range_low > a.model.range_low && mid.model.range_low < b.model.range_low);

        // Style transplant preserves timbre formants while adopting target style
        const VoiceProfile st = transplant_style(a, b, 1.0f);
        CHECK(audit_profile(st).ok());
        CHECK(near(st.model.vowel[0].f2, a.model.vowel[0].f2, 1e-2));
        CHECK(near(st.style.brightness,  b.style.brightness,  1e-2));

        // Timbre transplant preserves style & range while adopting target formants
        const VoiceProfile tm = transplant_timbre(a, b, 1.0f);
        CHECK(audit_profile(tm).ok());
        CHECK(near(tm.model.vowel[0].f2, b.model.vowel[0].f2, 1e-2));
        CHECK(near(tm.style.brightness,  a.style.brightness,  1e-2));
        CHECK(tm.model.range_low == a.model.range_low);
    }

    void closed_loop_calibration_balances_vowels_and_headroom() {
        VoiceProfile p = build_voice_from_traits(archetype_traits(Archetype::WarmMezzo), "cal", "Cal");
        // Deliberately skew vowel gains & make out_scale hot
        p.model.vowel[0].gain = 1.40f;
        p.model.vowel[1].gain = 0.68f;
        p.model.tune.out_scale = 1.10f;

        CalibrationOptions opt;
        opt.target_peak_db = -9.0f;
        opt.max_iterations = 2;
        const CalibrationReport rep = calibrate_voice(p, opt);

        CHECK(rep.iterations_run == 2);
        CHECK(rep.vowel_spread_db_before > 3.5f);
        CHECK(rep.vowel_spread_db_after < rep.vowel_spread_db_before * 0.45f);
        CHECK(std::fabs(rep.peak_db_after - (-9.0f)) < 2.2f);
        CHECK(audit_profile(p).ok());
    }

    void audio_guided_fit_distinguishes_voices() {
        auto render_clip = [](Archetype arch, int base_midi) {
            SeedOptions so; so.archetype = arch; so.variation = 0.0f;
            const VoiceProfile vp = seed_voice(1ULL, so);
            Singer s(vp);
            s.natural(0.15f, 1);
            const char* ly[] = { "あ", "い", "う", "え", "お", "さ", "く", "ら" };
            const int   iv[] = { 0, 2, 4, 2, 0, 4, 5, 7 };
            for (int i = 0; i < 8; ++i) s.note_sec(base_midi + iv[i], (i == 7 ? 0.9 : 0.35), ly[i], 0.78f);
            return s.render(22050);
        };

        const Buffer bar_wav  = render_clip(Archetype::DeepBaritone, 48);
        const Buffer sop_wav  = render_clip(Archetype::BrightSoprano, 69);
        const Buffer airy_wav = render_clip(Archetype::AiryWhisper, 64);

        const AudioVoiceAnalysis an_bar  = analyze_voice_audio(bar_wav,  22050);
        const AudioVoiceAnalysis an_sop  = analyze_voice_audio(sop_wav,  22050);
        const AudioVoiceAnalysis an_airy = analyze_voice_audio(airy_wav, 22050);

        CHECK(an_bar.valid && an_sop.valid && an_airy.valid);
        CHECK(an_sop.median_f0_hz > an_bar.median_f0_hz * 2.5);
        CHECK(an_sop.estimated_tract_scale > an_bar.estimated_tract_scale + 0.08f);
        CHECK(an_sop.estimated_brightness  > an_bar.estimated_brightness  + 0.20f);
        CHECK(an_airy.estimated_breathiness > an_bar.estimated_breathiness + 0.25f);

        FitOptions fopt;
        fopt.id = "fitted_sop";
        fopt.run_calibration = true;
        const VoiceProfile fitted = seed_from_audio(sop_wav, 22050, fopt);
        CHECK(audit_profile(fitted).ok());
        CHECK(fitted.model.range_low <= 69 && fitted.model.range_high >= 76);
    }

    void performance_retuner_adapts_to_speed_tessitura_and_range() {
        const VoiceProfile vp = build_voice_from_traits(archetype_traits(Archetype::WarmMezzo), "mez", "Mezzo");

        // Fast anisong phrase
        Singer fast_s(vp);
        const char* fast_ly[] = { "き", "み", "の", "こ", "え", "が", "き", "こ", "え", "る" };
        for (int i = 0; i < 10; ++i) fast_s.note_sec(66 + (i % 5) * 2, 0.14, fast_ly[i], 0.82f);

        PerformanceOptions fast_opt;
        fast_opt.style = PerformanceStyle::Anisong;
        fast_opt.intensity = 0.9f;
        const PerformanceReport fast_rep = retune_singer(fast_s, fast_opt);

        // Slow ballad phrase with a long climax
        Singer slow_s(vp);
        slow_s.note_sec(64, 0.80, "あ", 0.72f);
        slow_s.note_sec(74, 1.20, "い", 0.80f);
        slow_s.rest_sec(0.45);
        slow_s.note_sec(69, 1.10, "お", 0.68f);

        PerformanceOptions slow_opt;
        slow_opt.style = PerformanceStyle::Ballad;
        slow_opt.intensity = 0.9f;
        const PerformanceReport slow_rep = retune_singer(slow_s, slow_opt);

        CHECK(fast_rep.analysis.speed_factor > slow_rep.analysis.speed_factor + 0.5f);
        CHECK(fast_rep.tuned_style.fast_clarity > slow_rep.tuned_style.fast_clarity);
        CHECK(fast_rep.tuned_style.portamento   < slow_rep.tuned_style.portamento);
        CHECK(fast_rep.tuned_realism.inhale     < slow_rep.tuned_realism.inhale);
        CHECK(slow_rep.lanes_added >= 2);

        // Rendering the retuned singer produces finite non-silent audio
        const Buffer out = slow_s.render(22050);
        CHECK(!out.empty() && peak(out) > 0.02);
        bool all_finite = true;
        for (float x : out) if (!std::isfinite(x)) { all_finite = false; break; }
        CHECK(all_finite);

        // Out-of-range melody auto-transposes cleanly into comfortable range
        Singer low_s(vp);
        for (int i = 0; i < 4; ++i) low_s.note_sec(38 + i * 2, 0.35, "ら", 0.75f);
        PerformanceOptions tr_opt;
        tr_opt.auto_transpose = true;
        const PerformanceReport tr_rep = retune_singer(low_s, tr_opt);
        CHECK(tr_rep.applied_transpose > 0 && (tr_rep.applied_transpose % 12 == 0));
        CHECK(tr_rep.analysis.out_of_comfort_count == 0);
    }

    void melovio_mvc_roundtrip_and_unified_io() {
        SeedOptions so;
        so.id = "melovio_test";
        so.display = "Melovio Test Voice";
        so.archetype = Archetype::BrightSoprano;
        const VoiceProfile orig = seed_voice(4242ULL, so);

        const std::string wvc_path = temp_file("retune_roundtrip.wvc");
        const std::string mvc_path = temp_file("retune_roundtrip.mvc");
        std::string err;

        CHECK(save_voice_any(orig, wvc_path, nullptr, &err));
        CHECK(save_voice_any(orig, mvc_path, nullptr, &err));

        VoiceProfile from_wvc, from_mvc_file;
        CHECK(load_voice_any(wvc_path, from_wvc, &err));
        CHECK(load_voice_any(mvc_path, from_mvc_file, &err));

        CHECK(from_mvc_file.id == orig.id);
        CHECK(from_mvc_file.display == orig.display);
        CHECK(near(from_mvc_file.model.vowel[0].f1, orig.model.vowel[0].f1, 0.5));
        CHECK(near(from_mvc_file.model.vowel[1].f2, orig.model.vowel[1].f2, 0.5));
        CHECK(from_mvc_file.personas.find("soft")  != nullptr);
        CHECK(from_mvc_file.personas.find("power") != nullptr);

        // Also check MvcVoice metadata & post defaults directly
        const melovio::format::MvcVoice mvc = seed_mvc(4242ULL, so);
        CHECK(!mvc.embedded_base_wvc.empty());
        CHECK(!mvc.post.vocal_fx_preset.empty());
        CHECK(audit_profile(from_mvc(mvc)).ok());

        std::error_code ec;
        std::filesystem::remove(wvc_path, ec);
        std::filesystem::remove(mvc_path, ec);
    }


    void retuning_keeps_what_is_there() {
        VoiceProfile yune;
        CHECK(make_voice("yune", yune));

        // the same traits change nothing, a tiny mutation changes little
        const VoiceProfile same = apply_traits(yune, estimate_traits(yune), 1.0f, false);
        CHECK(same.model.range_low == yune.model.range_low && same.model.range_high == yune.model.range_high);
        CHECK(std::fabs(same.model.rd_base - yune.model.rd_base) < 1e-4f && std::fabs(same.style.power - yune.style.power) < 1e-4f);
        const VoiceProfile sibling = mutate_voice(yune, 7ULL, 0.001f);
        CHECK(std::fabs(sibling.model.tune.out_scale / yune.model.tune.out_scale - 1.0f) < 0.01f);
        CHECK(std::fabs(sibling.model.tune.asp_gain / yune.model.tune.asp_gain - 1.0f) < 0.01f);
        CHECK(std::fabs(sibling.personas.find("soft")->look.breathiness - yune.personas.find("soft")->look.breathiness) < 0.01f);

        const auto sing = [&](float intensity) {
            Singer s(yune);
            s.realism();
            s.style().power = 0.9f;
            for (int i = 0; i < 12; ++i) s.note_sec(64 + i % 5, 0.12, "ら", 0.8f);
            s.style().power = 0.5f;
            PerformanceOptions opt;
            opt.intensity = intensity;
            return std::make_pair(retune_singer(s, opt), s);
        };
        const auto [none, untouched] = sing(0.0f);
        CHECK(untouched.style().power == 0.5f && untouched.notes()[0].style.power == 0.9f);
        CHECK(untouched.voice().realism.inhale == Realism::tuned().inhale);
        const auto [some, tuned] = sing(0.75f);
        CHECK(tuned.notes()[0].style.power > 0.8f);                              // the note's own look is still there
        CHECK(some.analysis.longest_note_dur < 0.13);
        CHECK(some.tuned_style.vibrato_depth < 0.8f * yune.style.vibrato_depth);  // short notes get less vibrato
    }
} // namespace

int main() {
    seeded_archetypes_are_deterministic_and_valid();
    trait_physics_and_inverse_estimation();
    sanitizer_repairs_broken_profiles();
    morph_and_transplant_behave_acoustically();
    closed_loop_calibration_balances_vowels_and_headroom();
    audio_guided_fit_distinguishes_voices();
    performance_retuner_adapts_to_speed_tessitura_and_range();
    melovio_mvc_roundtrip_and_unified_io();
    retuning_keeps_what_is_there();
    return finish();
}
