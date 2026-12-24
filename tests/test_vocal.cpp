// Yune: kanji shared by all versions, and the v4 style mask. The singing itself is covered by
// wauvio/vocal/yune-v3/tools/selfcheck.cpp and yune-v4/tools/selfcheck.cpp.
#include "check.hpp"
#include "wauvio/vocal/v1.hpp"
#include "wauvio/vocal/v2.hpp"
#include "wauvio/vocal/v3.hpp"
#include "wauvio/vocal/v4.hpp"

using namespace wauvio::vocal;

namespace {
    void kanji_read_the_same_in_every_version() {
        const std::string text = "夜空《よぞら》の星";
        const std::string kana = v3::kanji_to_kana(text, v3::KanjiDictionary::builtin());
        CHECK(kana.find("よぞら") == 0 && !v3::has_kanji(kana));
        CHECK(v1::kanji_to_kana(text, v1::KanjiDictionary::builtin()) == kana);
        CHECK(v2::kanji_to_kana(text, v2::KanjiDictionary::builtin()) == kana);

        v3::KanjiDictionary own = v3::KanjiDictionary::with_builtin();
        own.add("星", "ほしぼし");
        CHECK(v3::kanji_to_kana("星", own) == "ほしぼし");
        CHECK(v3::kanji_to_kana("星", v3::KanjiDictionary::builtin()) != "ほしぼし");
    }

    void repeat_mark_follows_a_compound() {
        v3::KanjiDictionary d;
        d.add("山川", "やまかわ"); d.add("川", "かわ"); d.add("世界", "せかい"); d.add("一歩", "いっぽ");
        std::vector<std::string> notes;
        CHECK(v3::kanji_to_kana("山川々", d, &notes) == "やまかわかわ" && notes.empty());
        CHECK(v3::kanji_to_kana("一歩々々", d, &notes) == "いっぽいっぽ" && notes.empty());
        CHECK(v3::kanji_to_kana("世界々", d, &notes) == "せかい" && notes.size() == 1);    // the reading of 界 alone isn't known
    }

    void bad_utf8_is_rejected() {
        for (const char* bad : { "\xC0\xAF", "\xE0\x80\x80", "\xF0\x80\x80\x80", "\xED\xA0\x80", "\xF4\x90\x80\x80", "\xF8\x88\x80\x80", "\xE3\x81" })
            CHECK(!v3::jp_detail::valid_utf8(bad));
        for (const char* good : { "a", "\xC2\x80", "あ", "\xEF\xBF\xBF", "\xF0\xA0\xAE\x9F", "\xF4\x8F\xBF\xBF" })
            CHECK(v3::jp_detail::valid_utf8(good));
    }

    void missing_voicebank_names_the_folders() {
        v3::VoiceProfile vp; std::string err;
        CHECK(!v3::make_voice("no-such-voice", vp, &err));
        CHECK(err.find("no-such-voice") != std::string::npos && err.find("voicebanks") != std::string::npos);
    }

    // Vibrato between two times: largest swing in semitones and number of cycles.
    std::pair<float, int> vibrato(const v3::PitchNote& n, double a, double b) {
        const v3::PitchTrack pt = v3::build_pitch_track({ n }, 4.0, v3::VoiceModel(), {});
        float top = 0.f; int cycles = 0;
        for (double t = a; t < b; t += 0.001) {
            top = std::max(top, std::fabs(pt.vib_at(t)));
            if (pt.vib_at(t) < 0.f && pt.vib_at(t + 0.001) >= 0.f) ++cycles;
        }
        return { top, cycles };
    }

    void vibrato_lanes_change_depth_and_rate() {
        v3::PitchNote n; n.end = 4.0; n.midi = 69; n.style.vibrato_depth = 0.4f; n.style.vibrato_rate = 5.f; n.style.vib_accel = 0.f;
        const auto plain = vibrato(n, 1.0, 3.0);
        v3::PitchNote deep = n, fast = n, none = n;
        v3::add_vibrato_lanes(deep, { { v3::Ch::VibDepth, { { 0.0, 1.0 } } } }, {}, 0.0);
        v3::add_vibrato_lanes(fast, {}, { { v3::Ch::VibRate, { { 0.0, 0.5 } } } }, 0.0);
        v3::add_vibrato_lanes(none, { { v3::Ch::VibDepth, { { 0.0, -1.0 } } } }, {}, 0.0);
        CHECK(std::fabs(vibrato(deep, 1.0, 3.0).first / plain.first - 2.f) < 0.05f);
        CHECK(std::abs(vibrato(fast, 1.0, 3.0).second - plain.second * 3 / 2) <= 1);
        CHECK(vibrato(none, 1.0, 3.0).first == 0.f);
        v3::PitchNote late = n;                                     // a Singer-wide lane uses the time of the whole song
        v3::add_vibrato_lanes(late, {}, { { v3::Ch::VibDepth, { { 12.0, 0.0 }, { 12.1, -1.0 } } } }, 10.0);
        CHECK(vibrato(late, 1.0, 1.9).first > 0.2f && vibrato(late, 2.2, 3.0).first == 0.f);
    }

    void style_mask_holds_every_style() {
        const size_t count = v3::profile_detail::style_names().size() + 1;   // and "devoicing"
        CHECK(count > 64 && count <= 96);
        for (size_t set = 0; set < count; ++set) {
            v4::HeadBlock head{};
            head.set_style_bit(set);
            for (size_t i = 0; i < count; ++i) CHECK(head.style_bit(i) == (i == set));
        }
        v4::HeadBlock old_bank{};      // written before there was room for more than 64 bits
        old_bank.style_mask = 1u << 3;
        CHECK(old_bank.style_bit(3) && old_bank.style_bit(67) && !old_bank.style_bit(4));
    }
}

int main() {
    kanji_read_the_same_in_every_version();
    repeat_mark_follows_a_compound();
    bad_utf8_is_rejected();
    missing_voicebank_names_the_folders();
    vibrato_lanes_change_depth_and_rate();
    style_mask_holds_every_style();
    return finish();
}
