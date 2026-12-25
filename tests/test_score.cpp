// The .wscore parser, serializer and tempo map.
#include "check.hpp"
#include "wauvio/score.hpp"

using namespace wauvio::score;
using wauvio::StereoBuffer;

namespace {
    std::string error_of(const std::string& text) {
        try { parse(text); } catch (const ScoreError& e) { return e.what(); }
        return "";
    }
    bool has_warning(const Score& s, const std::string& part) {
        return std::any_of(s.warnings.begin(), s.warnings.end(), [&](const std::string& w) { return w.find(part) != std::string::npos; });
    }

    void bad_input_names_its_line() {
        CHECK(error_of("tempo abc").find("line 1") != std::string::npos);
        CHECK(error_of("title \"x\"\ntrack a : Piano {\n  at zz\n}").find("line 3") != std::string::npos);
        CHECK(!error_of("track a : Piano {\n  automate gain 0:x\n}").empty());
        CHECK(!error_of("pattern p {\n C4/4\n}\ntrack a : Piano {\n use p*999999999\n}").empty());
        CHECK(!error_of("drums d {\n kick E(3,2000000000)\n}").empty());
        CHECK(!error_of("section A {\n}\narrange A*99999999").empty());
        CHECK(!error_of("vocal v {\n say\n}").empty());
    }

    void meter_sets_the_bar_length() {
        CHECK(parse("meter 6/8\ntrack a : Piano {\n at 2bars\n C4/4\n}").tracks[0].events[0].start_beat == 6.0);
        CHECK(parse("meter 3/4\ntrack a : Piano {\n at 2bars\n C4/4\n}").tracks[0].events[0].start_beat == 6.0);
    }

    void repeated_sections() {
        const Score s = parse("section A bars=4 {\n track a : Piano fx=reverb(0.5) {\n  fx delay(200)\n  automate gain 0:0.5 8:1\n  C4/1\n }\n}\n"
                              "section B bars=4 {\n track a : Piano {\n  C4/1\n }\n}\narrange B A*3 B");
        const auto& t = s.tracks[0];
        CHECK(t.events.size() == 5);
        CHECK(t.fx.size() == 2);                 // not once per repeat
        CHECK(t.automation.size() == 1);
        if (t.automation.size() == 1) {
            const auto& lane = t.automation[0];
            CHECK(lane.evaluate(3.0) == 1.0);    // untouched before the first A
            for (double start : { 16.0, 32.0, 48.0 }) {
                CHECK(near(lane.evaluate(start + 0.001), 0.5, 1e-3));
                CHECK(near(lane.evaluate(start + 4.0), 0.75, 1e-6));
                CHECK(near(lane.evaluate(start + 15.9), 1.0, 1e-6));
            }
        }
        const Score loose = parse("section A bars=1 {\n track a : Piano {\n  C4/1\n }\n}\nmaster nosuch\nmaster_fx wobble(1)");
        CHECK(loose.tracks.size() == 1 && loose.tracks[0].events.size() == 1);
        CHECK(has_warning(loose, "arrange") && has_warning(loose, "nosuch") && has_warning(loose, "wobble"));
    }

    void speech_keeps_its_place() {
        const Score s = parse("tempo 120\nvocal v {\n at 4\n say \"a b\" 1.0 spoken 57\n say \"c\" 0.5\n}");
        const auto& say = s.tracks[0].say_events;
        CHECK(say.size() == 2);
        if (say.size() == 2) CHECK(near(say[0].start_beat, 4.0) && near(say[1].start_beat, 6.0) && say[0].midi_note == 57);
    }

    void tempo_map_inverts() {
        const Score s = parse("tempo 120\ntempo 60 at 4b over 8b\ntempo 150 at 20b\ntrack a : Piano {\n C4/1\n}");
        for (double beat = 0.0; beat < 40.0; beat += 0.31) CHECK(near(s.seconds_to_beat(s.beat_to_seconds(beat)), beat, 1e-9));
    }

    void rows_under_the_notes() {
        const Score s = parse("tempo 120\ngenre Lo-Fi Hip Hop strength=0.5\ntrack a : Piano genre=off {\n gate 0.5\n C4/4 D4 r E4 - | F4\n expr 0.5 0.6 0.7 0.8\n timing 10 -20 0:40 5\n G4/4\n}\n"
                              "drums d : RockKit {\n levels hat=0.4 kick=0.9\n hat x.x.\n}");
        CHECK(s.warnings.empty());
        CHECK(s.genre == "Lo-Fi Hip Hop" && s.genre_strength == 0.5 && !s.tracks[0].genre_style);
        const auto& e = s.tracks[0].events;
        CHECK(e.size() == 5);
        if (e.size() != 5) return;
        CHECK(e[0].expression == 0.5 && e[1].expression == 0.6 && e[2].expression == 0.7 && e[3].expression == 0.8 && e[4].expression == 1.0);
        const auto t = s.note_times(s.tracks[0]);
        CHECK(near(t[0].on, 0.01) && near(t[1].on, 0.48));
        CHECK(near(t[0].off, 0.01 + 0.5 * 0.47));                    // reaches for D4, which comes early, and lets go halfway
        CHECK(near(t[2].on, 1.5) && near(t[2].off, 1.5 + 0.5 * 1.005 + 0.04));
        CHECK(near(t[4].on, 3.0) && near(t[4].off, 3.25));
        CHECK(near(s.tracks[1].drum_levels.at(42), 0.4, 1e-6) && near(s.tracks[1].drum_levels.at(36), 0.9, 1e-6));

        CHECK(has_warning(parse("track a : Piano {\n C4/4 D4\n expr 0.5\n}"), "line 3"));
        CHECK(!error_of("track a : Piano {\n C4/4\n timing x\n}").empty());
        CHECK(!error_of("drums d {\n levels nosuch=1\n}").empty());
        CHECK(parse("master_fx room(size=0.4,mix=0.1) softlimit(0.9)").warnings.empty());

        StereoBuffer loud(2000);
        for (size_t i = 0; i < loud.size(); ++i) loud.L[i] = loud.R[i] = 3.0f;
        wauvio::fx::Chain chain;
        render_detail::append_fx_specs(chain, parse("master_fx softlimit(0.5)").master_fx);
        chain.process(loud, 44100);
        CHECK(peak(loud.L) <= 0.5 && peak(loud.L) > 0.45);
    }

    void text_round_trips() {
        const Score a = parse(R"(title "Round trip"
genre "Jazz" strength=0.4
tempo 100
meter 6/8
key D minor
tempo 120 at 24 over 6
meter 3/4 at 30
key A at 12
track lead : Piano gain=0.7 swing=0.6 sidechain=beat sc_th=-22 fx=reverb(decay=1.5) {
 automate gain 0:0.2 4:1:step 9:0.3:smooth 12:1
 C4/8t D4/8t E4/8t F4/16. G4/5 @ff (C4 E4)/4!stac expr=0.75 pan=-0.3 r/0.3b A4/0.7b
 gate 0.8
 C4/4 D4
 timing 12 -7:30
}
drums beat : RockKit {
 levels kick=0.8 hat=0.35
 step 16t
 kick E(3,18)
 step 16
 snare ....X.o.g...
 at 7.123
 kick x
}
vocal v : yune seed=7 {
 persona Soft 0.5
 harmony +4
 C4:ら/4 vib=0.4,5,0.2 D4:り/4 novib
 at 9
 say "hello there" 1.2 spoken 60
}
sfx hit : "whoosh" at=3 dur=1 seed=9)");
        const std::string text = to_wscore_text(a);
        const Score b = parse(text);
        CHECK(to_wscore_text(b) == text);
        CHECK(near(a.total_seconds(), b.total_seconds(), 1e-6));
        CHECK(b.tempo_events.size() == 1 && b.meter_events.size() == 1 && b.key_events.size() == 1);
        CHECK(a.tracks.size() == b.tracks.size());
        for (size_t t = 0; t < std::min(a.tracks.size(), b.tracks.size()); ++t) {
            const auto &x = a.tracks[t], &y = b.tracks[t];
            CHECK(x.fx.size() == y.fx.size() && x.automation.size() == y.automation.size() && x.swing == y.swing);
            CHECK(x.say_events.size() == y.say_events.size() && x.vocal_harmonies.size() == y.vocal_harmonies.size());
            size_t notes_x = 0, notes_y = 0;
            for (const auto& e : x.events) notes_x += e.midi_notes.size();
            for (const auto& e : y.events) notes_y += e.midi_notes.size();
            CHECK(notes_x == notes_y);
            CHECK(x.drum_levels == y.drum_levels && x.genre_style == y.genre_style);
            const auto p = a.note_times(x), q = b.note_times(y);
            if (x.kind != TrackKind::Drums) for (size_t i = 0; i < std::min(p.size(), q.size()); ++i) CHECK(near(p[i].on, q[i].on) && near(p[i].off, q[i].off));
        }
    }

    void several_effects_on_one_track_line() {
        const auto fx = [](const std::string& options) {
            const Score s = parse("track a : Flute " + options + " {\n C4/4\n}\n");
            std::string names;
            for (const auto& f : s.tracks.at(0).fx) names += f.name + " ";
            return names + std::to_string(s.warnings.size());
        };
        CHECK(fx("fx=eq(hp=90,high=2) reverb(decay=1.8,mix=0.25)") == "eq reverb 0");
        CHECK(fx("fx=tape shimmer gain=0.5 mute") == "tape shimmer 0");
        CHECK(fx("fx=eq(hp=90) gate=0.5") == "eq 0");                 // still the length of the notes
        CHECK(fx("fx=eq(hp=90) fx=delay(200) wobble(1)") == "eq delay wobble 1");
        CHECK(fx("gain=0.5") == "0");
        CHECK(near(parse("track a : Flute fx=eq(hp=90) reverb(mix=0.3) gain=0.5 {\n C4/4\n}\n").tracks.at(0).gain, 0.5));
    }
}

int main() {
    several_effects_on_one_track_line();
    bad_input_names_its_line();
    meter_sets_the_bar_length();
    repeated_sections();
    speech_keeps_its_place();
    tempo_map_inverts();
    rows_under_the_notes();
    text_round_trips();
    return finish();
}
