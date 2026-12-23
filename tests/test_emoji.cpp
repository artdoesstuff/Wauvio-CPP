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

    // The layer lines and recipe lines behind the natural sounds.
    sfx::Rendered cook(const std::string& body) {
        sfx::wsfx::WsfxPreset wp;
        std::string err;
        CHECK(sfx::wsfx::parse("name x\n" + body, wp, &err) && wp.warnings.empty());
        if (!err.empty()) std::printf("%s\n", err.c_str());
        sfx::RenderSettings rs;
        rs.sample_rate = 22050;
        return sfx::Effect(sfx::wsfx::to_preset(wp, &sfx::builtin_registry())).render(rs);
    }
    double energy(const Buffer& b, double from = 0.0, double to = 100.0) {
        double e = 0;
        for (size_t i = static_cast<size_t>(from * 22050); i < std::min(b.size(), static_cast<size_t>(to * 22050)); ++i) e += static_cast<double>(b[i]) * b[i];
        return e;
    }
    double crossings(const Buffer& b, double from, double to) {      // per second, upwards
        size_t n = 0;
        for (size_t i = static_cast<size_t>(from * 22050) + 1; i < static_cast<size_t>(to * 22050); ++i) n += b[i - 1] < 0 && b[i] >= 0;
        return static_cast<double>(n) / (to - from);
    }

    void natural_sources() {
        for (const std::string source : { "source crackle density=200 lo=800 hi=5000\n events min=2 max=9 contrast=2 clump=0.5\n event_q 3", "source bubbles density=60 lo=400 hi=3000\n rise 0.5",
                                          "source pings density=40 lo=2000 hi=9000\n events 30 200", "source motor rate=exp(40,160) cylinders=6 uneven=0.4 air=0.3\n wander 0.5 6",
                                          "source voice pitch=keys(0:60, 0.5:70:smooth, 1:58) tract=\"800:100:1, 1500:150:0.7\"\n mouth closed=\"400:100:1, 1200:200:0.3\" open=lin(0,1)\n folds rough=0.4 growl=0.3 breath=0.3 bright=5000",
                                          "source voice pitch=60\n say 0 \"400:100:1\"\n say 1 \"900:120:1, 1600:150:0.8\"\n pulse 0.5\n harsh 0.4",
                                          "source hit body=\"200:-6:60, 1000:0:40, 6000:-12:10\" dense=10 noise=0.4 hits=0,0.3,0.6\n hit_levels 1 0.5\n vary 1",
                                          "source noise\n body \"300:0:60, 3000:-6:30\"" }) {
            const std::string text = "duration 0.6\nlayer a {\n " + source + "\n flutter 8 6\n place 0 1\n}\n";
            const auto a = cook(text), b = cook(text), other = cook("seed 2\n" + text);
            CHECK(!a.stats().silent && a.stats().peak < 1.0 && std::fabs(a.stats().dc) < 0.01);
            CHECK(a.left == b.left && a.right == b.right && a.left != other.left && a.left != a.right);
        }
        const auto sparse = cook("duration 1\nlayer a {\n source crackle density=keys(0:0, 0.5:0, 0.51:400, 1:400)\n}");
        CHECK(energy(sparse.left, 0.0, 0.45) < 1e-6 && energy(sparse.left, 0.55, 1.0) > 0.1);             // follows its density
        const auto high = cook("duration 0.5\nlayer a {\n source pings density=200 lo=5000 hi=6000\n}"), low = cook("duration 0.5\nlayer a {\n source pings density=200 lo=300 hi=400\n}");
        CHECK(crossings(high.left, 0.1, 0.5) > 4.0 * crossings(low.left, 0.1, 0.5));
        const auto voice = cook("duration 0.5\nlayer a {\n source voice pitch=69 tract=\"440:60:1\"\n folds rough=0 breath=0\n}");
        CHECK(near(crossings(voice.left, 0.1, 0.4), 440.0, 15.0));
        sfx::wsfx::WsfxPreset wp;
        CHECK(sfx::wsfx::parse("name x\nlayer a {\n source voice pitch=60\n}", wp));                     // a voice needs a throat, or `say` lines
        bool refused = false; try { sfx::render(wp.recipe); } catch (const sfx::Error&) { refused = true; }
        CHECK(refused);

        // The mouth opens: the low resonance fades out and the high one takes over.
        const auto opening = cook("duration 1\nlayer a {\n source voice pitch=45\n folds rough=0 breath=0\n say 0 \"300:60:1\"\n say 1 \"3000:200:1\"\n}");
        CHECK(crossings(opening.left, 0.8, 0.95) > 3.0 * crossings(opening.left, 0.05, 0.2));

        // An object rings as long as its body says, and the second blow is as strong as asked.
        const std::string blow = "duration 1\nlayer a {\n source hit body=\"500:0:MS, 2000:0:MS\" hits=0,0.5 noise=NOISE\n hit_levels 1 0.25\n jitter 0 0\n vary 0\n}";
        for (const std::string noise : { "0", "1" }) {
            auto body = [&](const std::string& ms) { std::string t = blow; for (size_t at; (at = t.find("MS")) != std::string::npos;) t.replace(at, 2, ms); t.replace(t.find("NOISE"), 5, noise); return cook(t); };
            const auto dull = body("20"), ringing = body("200");
            CHECK(energy(dull.left, 0.2, 0.45) < 0.01 * energy(ringing.left, 0.2, 0.45));
            const double ratio = energy(dull.left, 0.5, 0.7) / energy(dull.left, 0.0, 0.2);
            CHECK(ratio > 0.03 && ratio < 0.12);                                                      // a quarter of the level
        }
        for (const std::string bad : { "", "500:0", "500:0:20, 400:0:20", "500:0:0" })
            CHECK(!sfx::wsfx::parse("name x\nlayer a {\n source hit body=\"" + bad + "\"\n}", wp));
    }

    void rooms_and_movement() {
        const std::string tone = "duration 1\nlayer a {\n source osc wave=sine pitch=81\n len 0.2\n}\n";
        const auto dry = cook(tone), room = cook("room size=10 t60=1 mix=0.4 damp=0.3\n" + tone);
        CHECK(energy(dry.left, 0.25) < 1e-6 && energy(room.left, 0.25) > 1e-3 && room.left != room.right);
        CHECK(room.seconds() > dry.seconds() + 0.9 && energy(room.left, 1.7) < 0.01 * energy(room.left, 0.25));
        const auto far = cook("room size=10 t60=1 mix=0.4 damp=0.3\nduration 1\nlayer a {\n source osc wave=sine pitch=81\n len 0.2\n send 0\n}\n");
        CHECK(energy(far.left, 0.25) < 1e-6);

        const std::string hum = "duration 2\nlayer a {\n source osc wave=sine pitch=81\n}\n";
        const auto pass = cook("pass speed=30 distance=5 at=1\n" + hum);
        CHECK(energy(pass.left, 0.2, 0.7) > 3.0 * energy(pass.right, 0.2, 0.7) && energy(pass.right, 1.3, 1.8) > 3.0 * energy(pass.left, 1.3, 1.8));
        CHECK(energy(pass.left, 0.9, 1.1) > 3.0 * energy(pass.left, 0.2, 0.4));
        CHECK(near(crossings(pass.left, 0.2, 0.6), 880.0 * 343.0 / 313.0, 15.0) && near(crossings(pass.right, 1.4, 1.8), 880.0 * 343.0 / 373.0, 15.0));

        const std::string knock = "duration 0.5\nlayer a {\n source modal modes=wood pitch=60\n}\n";
        CHECK(cook("punch 3\n" + knock).stats().rms > 1.2 * cook(knock).stats().rms);
        const auto plain = cook("extends coin\n"), placed = cook("extends coin\nroom size=8 t60=0.6 mix=0.2\n");
        CHECK(placed.seconds() > plain.seconds() + 0.5);

        sfx::wsfx::WsfxPreset wp;
        CHECK(sfx::wsfx::parse("name x\nextends coin\nroom size=8 t60=0.6 mix=0.2\npass speed=9 distance=3 at=0.5\npunch 2", wp));
        const std::string saved = sfx::wsfx::to_text(wp);
        CHECK(sfx::wsfx::parse(saved, wp) && wp.recipe.room.size == 8.0 && wp.recipe.pass.distance == 3.0 && wp.recipe.punch == 2.0 && sfx::wsfx::to_text(wp) == saved);
        CHECK(sfx::wsfx::parse("name x\nroom sise=4\npass 20\nlayer a {\n source noise\n}", wp) && wp.warnings.size() == 2);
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
    natural_sources();
    rooms_and_movement();
    ends_up_in_the_mix();
    return finish();
}
