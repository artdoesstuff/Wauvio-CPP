// Strums, arpeggios, guitar shapes, tuplets and grooves in .wscore.
#include "check.hpp"
#include "wauvio/score.hpp"

using namespace wauvio::score;
using Played = Score::Played;

namespace {
    std::string error_of(const std::string& text) {
        try { parse(text); } catch (const ScoreError& e) { return e.what(); }
        return "";
    }
    /// A track of quarter notes at 60 bpm, so that beats are seconds.
    Score guitar(const std::string& body, const std::string& header = "") {
        return parse("tempo 60\n" + header + "\ntrack g : AcousticGuitar {\n" + body + "\n}");
    }
    std::vector<Played> played(const Score& s, size_t track = 0) { return s.performance(s.tracks[track]); }
    std::vector<int> notes_of(const std::vector<Played>& all) {
        std::vector<int> out;
        for (const auto& p : all) out.insert(out.end(), p.midi_notes.begin(), p.midi_notes.end());
        return out;
    }
    std::vector<double> starts(const std::vector<Played>& all) {
        std::vector<double> out;
        for (const auto& p : all) out.push_back(p.on);
        return out;
    }
    bool all_near(const std::vector<double>& a, const std::vector<double>& b, double tol = 1e-6) {
        if (a.size() != b.size()) return false;
        for (size_t i = 0; i < a.size(); ++i) if (std::fabs(a[i] - b[i]) > tol) return false;
        return true;
    }
    std::string shape_of(const std::string& chord) {
        std::vector<int> notes;
        GuitarShape shape;
        if (!detail::parse_chord_symbol(chord, 4, notes) || !guitar_shape(notes, shape)) return "none";
        std::string out;
        for (int f : shape) out += f < 0 ? "x" : std::to_string(f);
        return out;
    }

    void chords_take_guitar_shapes() {
        const std::pair<const char*, const char*> known[] = {
            {"C", "x32010"}, {"D", "xx0232"}, {"E", "022100"}, {"F", "133211"}, {"G", "320003"}, {"Am", "x02210"}, {"Bm", "x24432"},
            {"Bb", "x13331"}, {"C#m", "x46654"}, {"Ab", "466544"}, {"Gdom7", "320001"}, {"Cmaj7", "x32000"}, {"D/F#", "200232"},
            {"Cdom9", "x3233x"}, {"F#m7b5", "2x221x"}, {"Epow", "022xxx"}, {"Gpow", "355xxx"}, {"E7#9", "x7678x"}, {"A7sus4", "x02030"}
        };
        for (const auto& [chord, frets] : known) if (shape_of(chord) != frets) { CHECK(!"shape"); std::printf("%s is %s\n", chord, shape_of(chord).c_str()); }

        // Every chord name in every key can be played by one hand and keeps its bass
        for (const char* root : { "C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B" })
            for (const char* quality : { "", "m", "pow", "dim", "aug", "sus2", "sus4", "m6", "dom7", "maj7", "m7", "mMaj7", "dim7", "m7b5", "add9", "madd9", "dom9", "maj9", "m9", "7sus4", "7b9", "7#9" }) {
                std::vector<int> notes;
                GuitarShape shape;
                CHECK(detail::parse_chord_symbol(std::string(root) + quality, 4, notes));
                CHECK(guitar_shape(notes, shape));
                CHECK(guitar_voicing(notes)[0] % 12 == notes[0] % 12);
                int low = 99, high = 0;
                for (int f : shape) if (f > 0) { low = std::min(low, f); high = std::max(high, f); }
                CHECK(high - low <= 3);
            }
        CHECK(guitar("voicing guitar\nG7/1").tracks[0].events[0].midi_notes == std::vector<int>({ 43, 47, 50, 55, 59, 65 }));
        CHECK(guitar("G7/1").tracks[0].events[0].midi_notes == std::vector<int>({ 103 }));                       // still a note elsewhere
        CHECK(guitar("Abmaj7/2 G7/2").warnings.size() == 1 && guitar("Abmaj7/2 G7/2").warnings[0].find("Gdom7") != std::string::npos);
        CHECK(guitar("Abmaj7/2 Gdom7/2").warnings.empty() && guitar("C6/4 E7/4 G7/4").warnings.empty());
        CHECK(guitar("voicing guitar\n(C4 E4)/1").tracks[0].events[0].midi_notes == std::vector<int>({ 60, 64 }));
    }

    void strums_roll_the_chord() {
        const auto down = played(guitar("strum 40ms\n(C4 E4 G4)/1"));
        CHECK(down.size() == 1 && down[0].strikes.size() == 3);
        CHECK(down[0].strikes[0].delay == 0.0 && near(down[0].strikes[2].delay, 0.04, 1e-9));
        CHECK(near(down[0].time_of(2).off, 4.0, 1e-9));                 // everything stops with the chord
        const auto up = played(guitar("strum up 40ms\n(C4 E4 G4)/1"));
        CHECK(up[0].strikes[2].delay == 0.0 && near(up[0].strikes[0].delay, 0.04, 1e-9));
        CHECK(played(guitar("strum 40ms\nC4/1"))[0].strikes.empty());   // single notes stay as they are
        CHECK(played(guitar("strum 40ms\nstrum off\nC/1"))[0].strikes.empty());
        CHECK(!played(guitar("C/1 strum=up,60ms C/1"))[0].strikes.empty());
        CHECK(played(guitar("C/1 strum=up,60ms C/1"))[1].strikes.empty());
    }

    void strum_patterns() {
        const auto p = played(guitar("voicing guitar\nstrum D.DU.UDU\nG/1"));
        CHECK(all_near(starts(p), { 0.0, 1.0, 1.5, 2.5, 3.0, 3.5 }));
        CHECK(p[0].midi_notes.size() == 6 && p[2].midi_notes.size() == 4);
        CHECK(p[2].midi_notes.back() == 67 && p[2].strikes.back().delay == 0.0);         // upstrokes start on the high string
        CHECK(near(p[1].time_of(0).off, 3.0, 1e-6));                                     // the low E rings on under the upstrokes
        CHECK(near(p[1].time_of(5).off, 1.5, 1e-6));

        const auto muted = played(guitar("strum D.x.\n(C4 E4 G4)/1"));
        CHECK(muted[1].articulation == wauvio::music::Articulation::Muted && muted[1].off - muted[1].on < 0.1);

        // A pattern goes on over chord changes, ties make one long chord, and a change is never swallowed
        CHECK(all_near(starts(played(guitar("strum D..UD..U\nC/2 F/2"))), { 0.0, 1.5, 2.0, 3.5 }));
        CHECK(all_near(starts(played(guitar("strum D.DU.UDU\nC/2 F/2"))), { 0.0, 1.0, 1.5, 2.0, 2.5, 3.0, 3.5 }));
        CHECK(all_near(starts(played(guitar("strum .U.U\nC/2 F/2"))), { 0.5, 1.5, 2.5, 3.5 }));
        CHECK(played(guitar("strum D.\nC/4 -/4 -/2")).size() == 4);
        // Counted from the line, also when a pattern block repeats
        CHECK(all_near(starts(played(parse("tempo 60\npattern p {\nstrum D..\nC/4.\n}\ntrack g : AcousticGuitar {\nr/4\nuse p*2\n}"))), { 1.0, 2.5 }));

        const auto s = guitar("strum DU 8\nC/1\nexpr 0.5\ntiming 20\ngate 0.5\nC/1");
        const auto q = played(s);
        CHECK(near(q[1].on, 0.52, 1e-9));
        CHECK(q[0].expression == 0.5 && q[1].expression < 0.5);
        CHECK(q[8].time_of(0).off - q[8].on < 0.3);
        CHECK(played(guitar("strum 500ms DDDD 16\nC/4"))[0].strikes.back().delay < 0.25);   // never longer than the stroke itself
    }

    void arpeggios() {
        const std::string chord = "\n(C4 E4 G4)/2";
        CHECK(notes_of(played(guitar("arp up 8" + chord))) == std::vector<int>({ 60, 64, 67, 60 }));
        CHECK(notes_of(played(guitar("arp down 8" + chord))) == std::vector<int>({ 67, 64, 60, 67 }));
        CHECK(notes_of(played(guitar("arp updown 16" + chord))) == std::vector<int>({ 60, 64, 67, 64, 60, 64, 67, 64 }));
        CHECK(notes_of(played(guitar("arp up 16 oct=2" + chord))) == std::vector<int>({ 60, 64, 67, 72, 76, 79, 60, 64 }));
        CHECK(notes_of(played(guitar("arp 1.43 8" + chord))) == std::vector<int>({ 60, 72, 67 }));
        CHECK(notes_of(played(guitar("arp (13)2 4" + chord))) == std::vector<int>({ 60, 67, 64 }));
        CHECK(notes_of(played(guitar("arp written 4\n(G4 C4)/2"))) == std::vector<int>({ 67, 60 }));
        const auto random = notes_of(played(guitar("arp random 16\n(C4 E4 G4)/1")));
        for (size_t i = 1; i < random.size(); ++i) CHECK(random[i] != random[i - 1]);
        CHECK(random == notes_of(played(guitar("arp random 16\n(C4 E4 G4)/1"))));
        CHECK(random != notes_of(played(guitar("arp random 16 seed=2\n(C4 E4 G4)/1"))));

        const auto ring = played(guitar("arp up 8 ring" + chord));
        CHECK(near(ring[0].off, 1.5, 1e-9) && near(ring[1].off, 2.0, 1e-9));
        CHECK(near(played(guitar("arp up 8 gate=0.5" + chord))[1].off, 0.75, 1e-9));
        CHECK(near(played(guitar("arp up 8" + chord, "swing 1"))[1].on, 0.5 + 1.0 / 6.0, 1e-9));   // swings like written notes
    }

    void tuplets() {
        const Score s = guitar("[C4/8 D4 E4]3:2 F4 [G4/16 A4 B4 C5 D5]5:4*2 r/8 C4");
        const auto& ev = s.tracks[0].events;
        CHECK(ev.size() == 15);
        CHECK(near(ev[1].start_beat, 1.0 / 3.0, 1e-9) && near(ev[3].start_beat, 1.0, 1e-9));
        CHECK(near(ev[3].duration_beats, 0.5, 1e-12));                  // lengths outside are as written
        CHECK(near(ev[5].start_beat, 1.7, 1e-9) && near(ev.back().start_beat, 4.0, 1e-9));
        CHECK(near(guitar("[C4/8 [D4/16 E4 F4]3:2 G4/8]3:2 A4").tracks[0].events.back().start_beat, 1.0, 1e-9));
        CHECK(near(guitar("[C4/4 r D4]3:2 -/4").tracks[0].events[1].duration_beats, 2.0 / 3.0 + 1.0, 1e-9));

        // Swing leaves them alone, but not the notes next to them
        const Score sw = guitar("[C4/16 D4 E4 F4 G4 A4]6:4 C4/8 D4", "swing 1");
        const auto t = sw.note_times(sw.tracks[0]);
        CHECK(near(t[3].on, 0.5, 1e-9) && near(t[7].on, 1.5 + 1.0 / 6.0, 1e-9));

        const auto drums = parse("tempo 60\ndrums d : RockKit {\nkick x...\nsnare [xxx]3:2 xx\n}").tracks[0].events;
        CHECK(drums.size() == 6 && near(drums[2].start_beat, 1.0 / 6.0, 1e-9) && near(drums[4].start_beat, 0.5, 1e-9));

        CHECK(error_of("track a : Piano {\n [C4/8 D4]3\n}").find("line 2") != std::string::npos);
        CHECK(!error_of("track a : Piano {\n [C4/8 D4]3:0\n}").empty());
    }

    void grooves() {
        const Score mpc = guitar("C4/16 D4 E4 F4 [G4/8 A4 B4]3:2", "groove mpc66");
        CHECK(all_near(starts(played(mpc)), { 0.0, 0.33, 0.5, 0.83, 1.0, 4.0 / 3.0, 5.0 / 3.0 }));
        CHECK(near(played(mpc)[0].off, 0.33, 1e-9));                    // still reaches the next note
        CHECK(near(played(guitar("C4/8 D4", "groove swing8=60"))[1].on, 0.6, 1e-9));
        CHECK(near(played(guitar("C4/8 D4", "swing 1\ngroove swing8=60"))[1].on, 0.6, 1e-9));   // one swing, not two
        CHECK(near(played(guitar("C4/8 D4", "groove swing8=60 amount=0.5"))[1].on, 0.55, 1e-9));

        const Score own = guitar("C4/16 D4 E4 F4\ngroove off\nC4/4", "groove pocket : step=16 timing=0,10 level=1,0.5 late=20\ngroove pocket");
        CHECK(all_near(starts(played(own)), { 0.02, 0.28, 0.52, 0.78, 1.0 }));
        CHECK(played(own)[1].expression == 0.5 && played(own)[4].expression == 1.0);

        const Score kit = parse("tempo 60\ngroove snare=15 kick=-5\ndrums d : RockKit {\nkick .x..\nsnare .x..\nhat .x..\n}");
        CHECK(all_near(starts(played(kit)), { 0.245, 0.265, 0.25 }));

        // The bar decides where `level` starts, also after a change of meter
        const Score meter = parse("tempo 60\nmeter 3/4\ngroove step=4 level=2,1,1\nmeter 4/4 at 3\ntrack g : AcousticGuitar {\nC4/4 C4 C4 C4 C4\n}");
        const auto m = played(meter);
        CHECK(m[0].expression == 2.0 && m[2].expression == 1.0 && m[3].expression == 2.0);

        const Score human = guitar("[C4/8 D4]*8", "groove human");
        const auto a = starts(played(human));
        CHECK(a == starts(played(human)));
        double most = 0.0;
        for (size_t i = 0; i < a.size(); ++i) most = std::max(most, std::fabs(a[i] - 0.5 * static_cast<double>(i)));
        CHECK(most > 0.001 && most <= 0.007);
        for (const char* name : { "human", "laidback", "push", "shuffle", "funk", "lofi", "mpc50", "mpc75" }) { Groove g; CHECK(find_groove(name, g)); }

        const Score voice = parse("tempo 60\ngroove lofi\nvocal v : yune {\nC4:あ/16 D4\n}");   // sung in time with the band, without the jitter
        CHECK(near(voice.note_times(voice.tracks[0])[1].on, 0.295 + 0.008, 1e-9));
        CHECK(played(voice)[1].expression == 1.0);
        CHECK(!error_of("groove nope\ntrack a : Piano {\nC4\n}").empty());
        CHECK(!error_of("groove mpc99\ntrack a : Piano {\nC4\n}").empty());
        CHECK(!error_of("groove swing=\ntrack a : Piano {\nC4\n}").empty());
    }

    void bad_lines_are_named() {
        CHECK(error_of("track a : Piano {\nstrum sideways\nC/1\n}").find("line 2") != std::string::npos);
        CHECK(!error_of("track a : Piano {\nstrum ....\nC/1\n}").empty());
        CHECK(!error_of("track a : Piano {\narp (1(2)) 8\nC/1\n}").empty());
        CHECK(!error_of("track a : Piano {\narp up 100000\nC/1\n}").empty());
        CHECK(!error_of("track a : Piano strum=what {\nC/1\n}").empty());
        CHECK(!error_of("vocal v : yune {\nstrum 30ms\nC4:あ\n}").empty());
        CHECK(!error_of("drums d : RockKit {\narp up\nkick x\n}").empty());
        CHECK(!error_of("track a : Piano {\nvoicing banjo\n}").empty());
    }

    void saved_scores_play_the_same() {
        const Score s = parse(
            "tempo 97\nswing 0.4\ngroove funk 0.8\n"
            "track g : FunkGuitar voicing=guitar strum=D.xU.UxU,16,20ms {\nr/4 Am7/2. | D9/1\n}\n"
            "track h : AcousticGuitar {\nr/8\nstrum D.DU 8\nC/4. F/2\narp 13(24)3 16 ring\nG/2 C4/8\nstrum alt 16 12ms\nC/16 C C C\nstrum off\nC/4\n"
            "groove late=9 step=8 timing=0,4,-3 level=1,0.7 loose=3\nC4/8 D4 [E4/16 F4 G4 A4 B4]5:4 [C4/8 D4]1:1\ngroove off\nC4/8 D4\n}\n"
            "drums d : RockKit {\nkick x...x...\nsnare ..x. [xxxxxx]6:4\n\ngroove laidback\nhat xxxxxxxx\n}\n");
        const std::string text = to_wscore_text(s);
        const Score back = parse(text);
        CHECK(to_wscore_text(back) == text);
        CHECK(back.tracks.size() == s.tracks.size());
        for (size_t t = 0; t < std::min(back.tracks.size(), s.tracks.size()); ++t) {
            const auto key = [](std::vector<Played> v) {
                std::stable_sort(v.begin(), v.end(), [](const Played& a, const Played& b) { return std::make_pair(std::llround(a.on * 1e5), a.midi_notes) < std::make_pair(std::llround(b.on * 1e5), b.midi_notes); });
                return v;
            };
            const auto a = key(played(s, t)), b = key(played(back, t));
            CHECK(a.size() == b.size());
            for (size_t i = 0; i < std::min(a.size(), b.size()); ++i) {
                const bool same = a[i].midi_notes == b[i].midi_notes && near(a[i].on, b[i].on, 1e-6) &&
                                  (s.tracks[t].kind == TrackKind::Drums || near(a[i].off, b[i].off, 1e-6)) &&
                                  near(a[i].expression, b[i].expression, 1e-9) && a[i].strikes.size() == b[i].strikes.size();
                CHECK(same);
                if (!same) { std::printf("track %zu, note %zu: %f %f / %f %f\n%s\n", t, i, a[i].on, a[i].off, b[i].on, b[i].off, text.c_str()); return; }
            }
        }
    }

    void midi_has_every_string() {
        const Score s = guitar("voicing guitar\nstrum DU 4 30ms\nG/2");
        const std::string path = temp_file("feel.mid");
        to_midi_file(s, path);
        const Score back = from_midi_file(path);
        std::remove(path.c_str());
        size_t notes = 0;
        for (const auto& ev : back.tracks[0].events) notes += ev.midi_notes.size();
        CHECK(notes == 10);
        CHECK(back.tracks[0].events.back().start_beat > 1.02);
    }

    void imported_midi_names_real_instruments() {
        auto& reg = wauvio::instruments::ensure_builtin_instruments_registered();
        for (int program = 0; program < 128; ++program) CHECK(reg.create_instrument(interop_detail::gm_program_to_wauvio_instrument(program)) != nullptr);
    }

    void struck_chords_sound_like_their_notes() {
        const auto inst = wauvio::instruments::ensure_builtin_instruments_registered().create_instrument("AcousticGuitar");
        wauvio::music::Chord together({ 52, 59, 64 }, 0.6), struck = together;
        struck.strikes.resize(3);
        const auto a = inst->play_chord(together, 22050).audio, b = inst->play_chord(struck, 22050).audio;
        CHECK(a.L == b.L && a.R == b.R);
        const auto rolled = inst->play_chord(struck.strum(0.1), 22050).audio;
        const auto one = inst->play_chord(wauvio::music::Chord({ 52 }, 0.6), 22050).audio;
        CHECK(near(rolled.L[1000] * (0.4 + 0.6 * 3), one.L[1000], 1e-4));            // only the first string so far
    }
}

int main() {
    chords_take_guitar_shapes();
    strums_roll_the_chord();
    strum_patterns();
    arpeggios();
    tuplets();
    grooves();
    bad_lines_are_named();
    saved_scores_play_the_same();
    midi_has_every_string();
    imported_midi_names_real_instruments();
    struck_chords_sound_like_their_notes();
    return finish();
}
