// Emojis in .wscore: finding them in text, where they play, and the sounds behind them.
#include "check.hpp"
#include "wauvio/score.hpp"

#include <fstream>

using namespace wauvio;
using namespace wauvio::score;

namespace {
    std::vector<double> beats(const Score& s) {
        std::vector<double> b;
        for (const auto& e : s.sfx_events) b.push_back(e.start_beat);
        return b;
    }
    bool same(const std::vector<double>& a, const std::vector<double>& b) {
        if (a.size() != b.size()) return false;
        for (size_t i = 0; i < a.size(); ++i) if (!near(a[i], b[i], 1e-6)) return false;
        return true;
    }
    Score vocal(const std::string& body, const std::string& header = "") {
        return parse(header + "\ntempo 120\nvocal v : yune {\n" + body + "\n}\n");
    }

    void finds_emojis_in_text() {
        std::string t = "撮っといたよ〜📸";
        auto e = emoji::extract(t);
        CHECK(t == "撮っといたよ〜" && e.size() == 1);
        if (e.size() == 1) CHECK(e[0].key == "📸" && near(e[0].where, 1.0, 1e-9));

        t = "❤️あ👏🏽い🏃‍♂️";                                      // style mark, skin tone, joined emoji
        e = emoji::extract(t);
        CHECK(t == "あい" && e.size() == 3);
        if (e.size() == 3) {
            CHECK(e[0].key == "❤" && near(e[0].where, 0.0, 1e-9));
            CHECK(e[1].key == "👏" && near(e[1].where, 0.5, 1e-9));
            CHECK(emoji::base_of(e[2].key) == "🏃" && near(e[2].where, 1.0, 1e-9));
        }
        for (const char* plain : { "らら♪", "すき♡", "★ほし☆", "え〜！？", "k a", "" }) {   // decoration, not emojis
            t = plain;
            CHECK(emoji::extract(t).empty() && t == plain);
        }
        t = "あ\xF0\x9F";                                         // cut off in the middle of a character
        CHECK(emoji::extract(t).empty() && t == "あ\xF0\x9F");
    }

    void plays_where_it_is_written() {
        // At the end of its note, ties included; the lyric itself is sung without it.
        Score s = vocal("C4:た📸/4 -/4 D4:よ/4");
        CHECK(same(beats(s), { 2.0 }));
        CHECK(s.tracks[0].events.size() == 2 && s.tracks[0].events[0].lyric == "た");
        CHECK(same(beats(vocal("r/4 C4:📸た/4")), { 1.0 }));
        CHECK(same(beats(vocal("C4:た📸よ/2")), { 1.0 }));

        // On its own it takes no time, unless it has a length.
        s = vocal("C4:た/4 📸 D4:よ/4 🌧️/2 E4:ね/4");
        CHECK(same(beats(s), { 1.0, 2.0 }));
        CHECK(s.tracks[0].events.size() == 3 && near(s.tracks[0].events[2].start_beat, 4.0, 1e-9));
        CHECK(s.sfx_events[0].duration < 0.0 && near(s.sfx_events[1].duration, 1.0, 1e-9));

        // A note with nothing but an emoji to sing is a rest.
        s = vocal("C4:📸/4 D4:よ/4");
        CHECK(s.tracks[0].events.size() == 1 && near(s.tracks[0].events[0].start_beat, 1.0, 1e-9) && same(beats(s), { 0.0 }));

        // Speech, repeats, sections, drums and instruments.
        s = vocal("at 2\nsay \"とったよ📸\" 1.0");
        CHECK(same(beats(s), { 4.0 }) && s.tracks[0].say_events[0].text == "とったよ");
        CHECK(same(beats(parse("track p : Piano {\n [C4/4 👏]*2\n}")), { 1.0, 2.0 }));
        CHECK(same(beats(parse("section a bars=1 {\n track p : Piano {\n  👏 C4/1\n }\n}\narrange a a")), { 0.0, 4.0 }));
        s = parse("drums d : Kit808 {\n kick x...x...\n 👏 ..X...o.\n}");
        CHECK(same(beats(s), { 0.5, 1.5 }) && s.sfx_events[0].gain > 1.0f && s.sfx_events[1].gain < 1.0f);
        CHECK(s.tracks[0].events.size() == 2);

        // With the swing of its track.
        s = parse("swing 0.6\ntrack p : Piano {\n C4/8 👏 C4/8\n}");
        CHECK(s.sfx_events.size() == 1 && near(s.sfx_events[0].start_beat, 0.6, 1e-9));
    }

    void can_be_changed_or_switched_off() {
        CHECK(vocal("C4:た📸/4", "emoji off").sfx_events.empty());
        CHECK(vocal("C4:た📸/4", "emoji off").tracks[0].events[0].lyric == "た");
        CHECK(vocal("C4:た📸/4 D4:よ👏/4", "emoji 📸 off").sfx_events.size() == 1);

        Score s = vocal("C4:た🥑/4");
        CHECK(s.sfx_events.empty() && s.warnings.size() == 1 && s.warnings[0].find("🥑") != std::string::npos);
        s = vocal("C4:た🥑/4", "emoji 🥑🍌 : \"splat\" gain=0.5 pan=-1");
        CHECK(s.sfx_events.size() == 1 && s.warnings.empty() && s.emoji_rules.size() == 2);
        if (s.sfx_events.size() == 1) {
            const StereoBuffer b = score::render_detail::render_sfx_event(s.sfx_events[0], s, 22050);
            double left = 0, right = 0;
            for (size_t i = 0; i < b.size(); ++i) { left += std::fabs(b.L[i]); right += std::fabs(b.R[i]); }
            CHECK(left > 1.0 && right < 0.01 * left);
        }
        std::string error;
        try { parse("emoji splat"); } catch (const ScoreError& e) { error = e.what(); }
        CHECK(error.find("line 1") != std::string::npos);
        error.clear();
        try { parse("track p : Piano {\n 📸C4/4\n}"); } catch (const ScoreError& e) { error = e.what(); }
        CHECK(error.find("space") != std::string::npos);

        s = parse("track a : Piano mute {\n C4/4 📸\n}\ntrack b : Piano {\n C4/4 👏\n}");   // muted with its track
        CHECK(s.sfx_events.size() == 2 && !s.is_audible(s.sfx_events[0]) && s.is_audible(s.sfx_events[1]));
    }

    void survives_saving() {
        const Score a = vocal("C4:た📸/4 🌧️/2 D4:よ🥑/4", "emoji 🥑 : \"splat\" gain=0.5\nemoji 👏 off\nswing 0.3");
        const std::string text = to_wscore_text(a);
        const Score b = parse(text);
        CHECK(to_wscore_text(b) == text);
        CHECK(same(beats(a), beats(b)) && a.sfx_events.size() == 3 && b.emoji_rules.size() == 2);
        if (b.sfx_events.size() == 3) CHECK(b.sfx_events[0].preset == "📸" && b.sfx_events[0].track == "v");
    }

    void every_sound_works() {
        for (const auto& e : sfx::emoji_sounds::kPack) {
            sfx::wsfx::WsfxPreset wp;
            std::string err;
            const bool ok = sfx::wsfx::parse(e.text, wp, &err) && wp.warnings.empty() && !wp.emojis.empty();
            if (!ok) std::printf("%s: %s %s\n", e.id, err.c_str(), wp.warnings.empty() ? "" : wp.warnings[0].c_str());
            CHECK(ok);
            if (!wp.extends_id.empty()) {
                const sfx::Preset* parent = sfx::builtin_registry().find(wp.extends_id);
                CHECK(parent != nullptr);
                for (const auto& [k, v] : wp.param_overrides) CHECK(parent && parent->find_param(k) && v >= parent->find_param(k)->min && v <= parent->find_param(k)->max);
            }
            for (const auto& key : wp.emojis) CHECK(sfx::emoji_sounds::builtin().at(key) == &e);
            SfxEvent ev;
            ev.preset = wp.emojis[0];
            const StereoBuffer b = score::render_detail::render_sfx_event(ev, Score{}, 22050);
            float peak = 0.0f;
            for (size_t i = 0; i < b.size(); ++i) peak = std::max({ peak, std::fabs(b.L[i]), std::fabs(b.R[i]) });
            CHECK(peak > 0.02f && peak < 0.46f);
            CHECK(b.size() < 22050 * 5);
        }
        Score sc;
        SfxEvent rain, click;
        rain.preset = "🌧"; click.preset = "📸";
        rain.duration = click.duration = 6.0;
        CHECK(score::render_detail::render_sfx_event(rain, sc, 22050).size() > 22050 * 5);    // rain fills its length
        CHECK(score::render_detail::render_sfx_event(click, sc, 22050).size() < 22050);       // a click does not
    }

    void your_own_wsfx() {
        const auto dir = std::filesystem::temp_directory_path() / "wauvio_test_emoji";
        std::filesystem::create_directories(dir);
        const std::string path = (dir / "test_avocado.wsfx").string();
        std::ofstream(path) << "name \"Test Avocado\"\nemoji 🥑\nduration 0.3\nlayer a {\n source noise color=pink\n gate steps=\"1, 0\" beats=0.125\n}\n"
                               "layer b : a {\n at 0.1\n len 0.2\n}\n";
        Score s = vocal("C4:た🥑/4", "emoji 🥑 : \"" + path + "\" dur=0.9");
        CHECK(s.sfx_events.size() == 1);
        CHECK(near(static_cast<double>(score::render_detail::render_sfx_event(s.sfx_events[0], s, 22050).size()) / 22050.0, 0.9, 0.01));

        std::string err;
        CHECK(sfx::wsfx::register_file(path, &sfx::builtin_registry(), &err));
        s = vocal("C4:た🥑/4");                                    // now it works without an emoji line
        CHECK(s.sfx_events.size() == 1 && s.warnings.empty());
        std::filesystem::remove_all(dir);

        sfx::wsfx::WsfxPreset wp;
        CHECK(sfx::wsfx::parse("name x\ncategory nosuch\nlayer a {\n source noise color=purple\n revreb 1\n}", wp));
        CHECK(wp.warnings.size() == 3 && wp.warnings[2].find("line 5") != std::string::npos);
        CHECK(!sfx::wsfx::parse("name x\nlayer a : nosuch {\n}", wp, &err) && err.find("nosuch") != std::string::npos);
    }

    void ends_up_in_the_mix() {
        const Score s = parse("tempo 120\ntrack p : Piano gain=0.5 {\n C4/4 📸 r/2 📸\n}");
        const auto pack = render_stems(s, { 22050 });
        CHECK(pack.stems.size() == 2 && pack.stems.back().name == "emoji");
        CHECK((pack.master.sub_flags & SUB_SFX) != 0);
        const auto& b = pack.stems.back().audio;
        const auto level = [&](double from, double to) {
            double e = 0;
            for (size_t i = static_cast<size_t>(from * 22050); i < std::min(b.size(), static_cast<size_t>(to * 22050)); ++i) e += std::fabs(b.L[i]);
            return e;
        };
        CHECK(level(0.0, 0.49) < 1e-3 && level(0.5, 0.7) > 1.0 && level(1.5, 1.7) > 1.0);
    }
}

int main() {
    finds_emojis_in_text();
    plays_where_it_is_written();
    can_be_changed_or_switched_off();
    survives_saving();
    every_sound_works();
    your_own_wsfx();
    ends_up_in_the_mix();
    return finish();
}
