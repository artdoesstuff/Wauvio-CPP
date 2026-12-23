// Living backgrounds: words become parts, scores place them, and the audio neither repeats nor depends on anything but its seed.
#define WAUVIO_SCORE_NO_VOCAL
#define WAUVIO_SCORE_NO_SF2
#include "wauvio/score.hpp"

#include "check.hpp"

using namespace wauvio;
using namespace wauvio::score;
namespace scenes = wauvio::sfx::scenes;

static bool has(const scenes::Scene& s, const std::string& name) {
    return std::any_of(s.elements.begin(), s.elements.end(), [&](const scenes::Element& e) { return e.name == name; });
}
static std::string plays(const scenes::Scene& s, const std::string& name) {
    for (const auto& e : s.elements) if (e.name == name) return e.sounds[0];
    return "";
}
static std::string error_of(const std::string& text) {
    try { parse(text); } catch (const ScoreError& e) { return e.what(); }
    return "";
}
static double rms(const Buffer& b, double from, double to, int sr) {
    double s = 0.0; const size_t a = static_cast<size_t>(from * sr), z = std::min(b.size(), static_cast<size_t>(to * sr));
    for (size_t i = a; i < z; ++i) s += static_cast<double>(b[i]) * b[i];
    return z > a ? std::sqrt(s / static_cast<double>(z - a)) : 0.0;
}

int main() {
    constexpr int sr = 22050;
    {   // the parts know about each other
        const auto wet = scenes::read("A rainy street, at NIGHT"), dry = scenes::read("street");
        CHECK(wet.unknown.empty() && (wet.tags == std::set<std::string>{ "rain", "street", "night" }));
        CHECK(plays(wet, "car") == "car_wet" && plays(wet, "walker") == "step_wet" && has(wet, "drips"));
        CHECK(plays(dry, "car") == "car_dry" && plays(dry, "walker") == "step" && !has(dry, "drips") && dry.tags.count("day"));
        CHECK(has(scenes::read("forest at night"), "owl") && !has(scenes::read("forest"), "owl") && has(scenes::read("forest"), "cuckoo"));
        const auto cabin = scenes::read("cabin with a fireplace in a storm");
        CHECK(cabin.tags.count("rain") && cabin.tags.count("wind") && cabin.tags.count("indoors"));
        for (const auto& e : cabin.elements) CHECK(e.outside == (e.name == "thunder" || e.name == "howl" || e.name == "shower" || e.name == "downpour" || e.name == "air"));
        CHECK(scenes::read("busy street").rate > scenes::read("quiet street").rate);
        CHECK((scenes::read("rain on mars").unknown == std::vector<std::string>{ "mars" }));
    }
    {   // versions: the same place and moments, set up differently
        const auto level = [](const scenes::Scene& s, const std::string& name) { for (const auto& e : s.elements) if (e.name == name) return e.level; return 0.0; };
        const auto one = scenes::read("cabin with a fireplace in a storm"), two = scenes::read("cabin with a fireplace in a storm", "", 2);
        CHECK(one.elements.size() == two.elements.size() && level(two, "flames") < level(one, "flames") && level(two, "roof") > level(one, "roof"));
        CHECK(one.versions == (std::set<int>{ 1, 2 }) && scenes::read("beach").versions == (std::set<int>{ 1 }));
        CHECK(level(scenes::read("beach storm", "", 2), "howl") == level(scenes::read("beach storm"), "howl"));
        for (const char* text : { "scene \"rainy street at night\":2", "scene \"rainy street at night\" : 2 gain=0.5", "scene rainy street at night:2 gain=0.5" }) {
            const Score s = parse(text);
            CHECK(s.scene_events.size() == 1 && s.scene_events[0].version == 2 && s.scene_events[0].text == "rainy street at night" && s.warnings.empty());
            CHECK(to_wscore_text(s).find("scene \"rainy street at night\":2") != std::string::npos && parse(to_wscore_text(s)).scene_events[0].version == 2);
        }
        CHECK(parse("scene \"street\":1").scene_events[0].version == 1 && parse("scene \"street\"").scene_events[0].version == 1);
        CHECK(parse("scene \"beach\":2").warnings.size() == 1 && parse("scene \"rainy street\":7").warnings.size() == 1);
        CHECK(!error_of("scene \"street\":0").empty() && !error_of("scene \"street\":loud").empty() && !error_of("scene \"street\":").empty());
        const auto a = scenes::render("rainy street", 4.0, sr), b = scenes::render("rainy street", 4.0, sr, 1, 2), c = scenes::render("rainy street", 4.0, sr, 1, 1);
        CHECK(a.L == c.L && a.L != b.L);
    }
    {   // every sound a part names exists, and every sound renders
        scenes::detail::Sounds sounds;
        for (const auto& p : scenes::parts()) {
            CHECK(!p.words.empty());
            for (const auto& e : p.elements) for (const auto& s : e.sounds) {
                bool ok = true;
                try { sounds.get(s); } catch (const std::exception& ex) { ok = false; std::printf("%s\n", ex.what()); }
                CHECK(ok);
            }
            for (const auto& other : p.implies) CHECK(std::any_of(scenes::parts().begin(), scenes::parts().end(), [&](const scenes::Part& q) { return q.id == other; }));
        }
        for (const auto& s : scenes::kSounds) {
            sfx::wsfx::WsfxPreset wp; std::string err;
            CHECK(sfx::wsfx::parse(s.text, wp, &err) && wp.warnings.empty() && wp.id == s.id);
            for (const auto& w : wp.warnings) std::printf("%s: %s\n", s.id, w.c_str());
            CHECK(peak(scenes::detail::take(sounds.get(s.id), 3, 0.0, sr).L) > 0.05);
        }
    }
    {   // same seed, same audio; another seed, other audio; and no stretch of a scene comes back
        const auto a = scenes::render("rainy street at night", 40.0, sr), b = scenes::render("rainy street at night", 40.0, sr), c = scenes::render("rainy street at night", 40.0, sr, 2);
        CHECK(a.size() == static_cast<size_t>(40 * sr) && a.L == b.L && a.R == b.R && a.L != c.L);
        CHECK(peak(a.L) < 1.0 && rms(a.L, 0, 40, sr) > 1e-3);
        // One second against everything after it, at every lag.
        const size_t n = static_cast<size_t>(sr), from = 5 * n;
        double best = 0.0;
        const double e0 = rms(a.L, 5.0, 6.0, sr);
        for (size_t lag = n; from + lag + n < a.size(); lag += 1) {
            double s = 0.0, e = 0.0;
            for (size_t i = 0; i < n; i += 16) { s += static_cast<double>(a.L[from + i]) * a.L[from + lag + i]; e += static_cast<double>(a.L[from + lag + i]) * a.L[from + lag + i]; }
            best = std::max(best, s / (std::sqrt(e * static_cast<double>(n) / 16.0) * e0 + 1e-12));
        }
        CHECK(best < 0.5);
        double low = 1e9;   // fading from stretch to stretch leaves no hole
        for (double t = 0.0; t < 40.0; t += 0.5) low = std::min(low, rms(a.L, t, t + 0.5, sr));
        CHECK(low > 0.25 * rms(a.L, 0, 40, sr));
    }
    {   // in a score
        const std::string text = "tempo 120\nscene \"rainy street at night\" gain=0.5 seed=4\nscene beach at=16 fade=1\nscene off at=24\n";
        const Score s = parse(text);
        CHECK(s.scene_events.size() == 3 && s.scene_events[1].text == "beach" && s.scene_events[2].text.empty() && s.warnings.empty());
        CHECK(near(s.scene_events[0].gain, 0.5) && s.scene_events[0].seed == 4 && near(s.scene_events[1].fade, 1.0));
        CHECK(to_wscore_text(parse(to_wscore_text(s))) == to_wscore_text(s) && parse(to_wscore_text(s)).scene_events.size() == 3);
        const StereoBuffer b = score::render_detail::render_scenes(s, 60.0, sr);
        CHECK(near(static_cast<double>(b.size()) / sr, 13.0, 0.01));                  // off at 12 s, faded over the beach's 1 s
        CHECK(rms(b.L, 0.0, 0.1, sr) < 0.3 * rms(b.L, 3.0, 5.0, sr));
        CHECK(near(parse("scene rain at=2.5s dur=4").scene_events[0].start_sec, 2.5) && near(parse("tempo 60\nscene rain at=2 dur=4").total_beats(), 6.0));
        const Score again = parse("section a bars=2 {\n scene \"beach\"\n}\narrange a a");
        CHECK(again.scene_events.size() == 2 && near(again.scene_events[1].start_beat, 8.0));
        CHECK(near(static_cast<double>(score::render_detail::render_scenes(again, 8.0, sr).size()) / sr, 11.0, 0.01));   // one stay, not two
        CHECK(parse("scene \"rain on mars\"").warnings.size() == 1);
        CHECK(error_of("scene \"mars\"").find("line 1") != std::string::npos && error_of("scene \"mars\"").find("rain") != std::string::npos);
        CHECK(!error_of("scene").empty() && !error_of("scene rain loud=3").empty() && !error_of("scene rain gain=x").empty());
    }
    {   // a scene outlives the last note a little and gets its own stem
        const Score s = parse("tempo 120\nscene \"forest\"\ntrack p : AcousticGrandPiano {\n C4/1\n}");
        ScoreRenderOptions o; o.sample_rate = sr;
        const auto pack = render_stems(s, o);
        CHECK(std::any_of(pack.stems.begin(), pack.stems.end(), [](const auto& st) { return st.name == "scene"; }));
        const auto doc = to_mvp(s, sr);
        CHECK(std::any_of(doc.tracks.begin(), doc.tracks.end(), [](const auto& t) { return t.name == "Scene" && t.clips.size() == 1; }));
    }
    {   // a part of your own, next to the score
        const std::string file = temp_file("place.wscene"), dir = std::filesystem::path(file).parent_path().string(), name = std::filesystem::path(file).filename().string();
        std::ofstream(file) << "kind place\nbed hush : house_hush level=-30\nevent bell : church_bell rate=30 if=night\n";
        const auto s = scenes::read(name + " at night", dir);
        CHECK(s.elements.size() == 2 && s.unknown.empty());
        CHECK(parse("scene \"" + name + "\"", dir).scene_events.size() == 1);
        std::ofstream(file) << "bed x : y volume=3\n";
        std::string err; try { scenes::read(name, dir); } catch (const std::exception& e) { err = e.what(); }
        CHECK(err.find("line 1") != std::string::npos);
        std::filesystem::remove(file);
    }
    return finish();
}
