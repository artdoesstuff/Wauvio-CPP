// The .wscore parser, serializer and tempo map.
#include "check.hpp"
#include "wauvio/score.hpp"

using namespace wauvio::score;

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

    void text_round_trips() {
        const Score a = parse(R"(title "Round trip"
tempo 100
meter 6/8
key D minor
tempo 120 at 24 over 6
meter 3/4 at 30
key A at 12
track lead : Piano gain=0.7 swing=0.6 sidechain=beat sc_th=-22 fx=reverb(decay=1.5) {
 automate gain 0:0.2 4:1:step 9:0.3:smooth 12:1
 C4/8t D4/8t E4/8t F4/16. G4/5 @ff (C4 E4)/4!stac expr=0.75 pan=-0.3 r/0.3b A4/0.7b
}
drums beat : RockKit {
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
        }
    }
}

int main() {
    bad_input_names_its_line();
    meter_sets_the_bar_length();
    repeated_sections();
    speech_keeps_its_place();
    tempo_map_inverts();
    text_round_trips();
    return finish();
}
