// A hummed tune as a song: beats, bars and key (compose/tune/tune.hpp), chords that fit, and the Composer around it.
#include "check.hpp"
#include "wauvio/compose.hpp"

using namespace wauvio;
using namespace wauvio::compose;

namespace {
    template <class F> bool refuses(F f) {
        try { f(); } catch (const ComposeError&) { return true; }
        return false;
    }

    struct Sung { double beat, beats; int midi; bool breath; };

    /// The notes as someone would hum them: a little off the beat and off the pitch, speeding up slightly.
    analyze::HumTake hum(const std::vector<Sung>& notes, double bpm, double tuning = 0.2) {
        static const double off[] = { 0.012, -0.015, 0.02, -0.006, 0.0, -0.018, 0.009 };
        analyze::HumTake take;
        take.tuning = tuning;
        for (size_t i = 0; i < notes.size(); ++i) {
            const double at = notes[i].beat - notes[0].beat, sec = at * 60.0 / bpm * (1.0 - 0.0005 * at);
            analyze::HumNote n;
            n.start_sec = 0.5 + sec + off[i % 7];
            n.duration_sec = notes[i].beats * 60.0 / bpm * 0.93;
            n.midi = notes[i].midi;
            n.center = notes[i].midi + tuning + 5.0 * off[(i * 3) % 7];
            n.phrase_start = notes[i].breath;
            take.notes.push_back(n);
        }
        take.seconds = take.notes.back().end_sec();
        const size_t frames = static_cast<size_t>(take.seconds / take.hop_sec) + 2;
        take.level_db.assign(frames, 0.0);
        size_t k = 0;
        for (size_t f = 0; f < frames; ++f) {
            while (k + 1 < take.notes.size() && static_cast<double>(f) * take.hop_sec >= take.notes[k + 1].start_sec) ++k;
            take.pitch.push_back(take.notes[k].center);
        }
        return take;
    }

    std::vector<Sung> line(double first, const std::vector<std::vector<std::pair<int, double>>>& phrases) {
        std::vector<Sung> out;
        for (const auto& p : phrases)
            for (size_t i = 0; i < p.size(); ++i) {
                if (p[i].first > 0) out.push_back({ first, p[i].second, p[i].first, i == 0 });
                first += p[i].second;
            }
        return out;
    }

    // Twinkle, twinkle (C major, 4/4)
    std::vector<Sung> twinkle() {
        const std::vector<std::pair<int, double>> a = { { 48, 1 }, { 48, 1 }, { 55, 1 }, { 55, 1 }, { 57, 1 }, { 57, 1 }, { 55, 2 } },
            b = { { 53, 1 }, { 53, 1 }, { 52, 1 }, { 52, 1 }, { 50, 1 }, { 50, 1 }, { 48, 2 } },
            c = { { 55, 1 }, { 55, 1 }, { 53, 1 }, { 53, 1 }, { 52, 1 }, { 52, 1 }, { 50, 2 } };
        return line(0.0, { a, b, c, c, a, b });
    }
    // Greensleeves, first half (A minor, 3/4, a pickup of one beat)
    std::vector<Sung> greensleeves() {
        return line(-1.0, { { { 57, 1 }, { 60, 2 }, { 62, 1 }, { 64, 1.5 }, { 65, .5 }, { 64, 1 }, { 62, 2 }, { 59, 1 }, { 55, 1.5 }, { 57, .5 }, { 59, 1 },
                              { 60, 2 }, { 57, 1 }, { 57, 1.5 }, { 55, .5 }, { 57, 1 }, { 59, 2 }, { 55, 1 }, { 52, 2 } },
                            { { 57, 1 }, { 60, 2 }, { 62, 1 }, { 64, 1.5 }, { 65, .5 }, { 64, 1 }, { 62, 2 }, { 59, 1 }, { 55, 1.5 }, { 57, .5 }, { 59, 1 },
                              { 60, 1.5 }, { 59, .5 }, { 57, 1 }, { 55, 1.5 }, { 53, .5 }, { 55, 1 }, { 57, 3 } } });
    }

    void same_rhythm(const HumTune& tune, const std::vector<Sung>& want) {
        CHECK(tune.notes.size() == want.size());
        if (tune.notes.size() != want.size()) return;
        for (size_t i = 0; i < want.size(); ++i) {
            CHECK(near(tune.notes[i].beat, want[i].beat, 1e-9));
            CHECK(tune.notes[i].midi == want[i].midi + tune.transpose);
        }
    }

    void beats_bars_and_key() {
        for (double bpm : { 80.0, 100.0, 120.0 }) {
            const HumTune t = read_tune(hum(twinkle(), bpm));
            same_rhythm(t, twinkle());
            CHECK(near(t.bpm, bpm, 0.06 * bpm));
            CHECK(t.meter.beats_per_bar == 4 && t.bars == 12);
            CHECK(t.key.name() == "C major");
            CHECK(t.transpose == 12);

            const HumTune g = read_tune(hum(greensleeves(), bpm));
            same_rhythm(g, greensleeves());
            CHECK(g.meter.beats_per_bar == 3 && g.bars == 16);
            CHECK(g.key.name() == "A minor");
            CHECK(near(g.pickup_beats(), 1.0, 1e-9));
        }
        CHECK(read_tune({}).empty());
        TuneOptions opt;
        opt.beats_per_bar = 3; opt.bpm = 100.0; opt.pickup = 1.0; opt.key = Key(PitchClass::F);
        const HumTune forced = read_tune(hum(twinkle(), 100.0), opt);
        CHECK(forced.meter.beats_per_bar == 3 && forced.bpm == 100.0 && forced.key.name() == "F major");
        CHECK(near(forced.pickup_beats(), 1.0, 1e-9));
        opt.beats_per_bar = 5;
        CHECK(refuses([&] { read_tune(hum(twinkle(), 100.0), opt); }));
        CHECK(read_tune(hum({ { 0, 1, 60, true } }, 100.0)).bars == 1);
    }

    void chords_fit() {
        const HumTune t = read_tune(hum(twinkle(), 100.0));
        const ChordProgression p = harmonize(t);
        CHECK(near(p.total_beats(), t.total_beats(), 1e-9));
        const std::vector<ChordSymbol> chords = p.resolve(t.key);
        CHECK(chords.front().name() == "C" && chords.back().name() == "C");
        // nearly every beat of the tune is in its chord
        double in = 0.0, all = 0.0;
        for (const TuneNote& n : t.notes) {
            const ChordSymbol& c = chords[p.chord_index_at_beat(n.beat)];
            const std::vector<int> pcs = c.pitch_classes();
            all += n.beats;
            if (std::find(pcs.begin(), pcs.end(), wrap_pc(n.midi)) != pcs.end()) in += n.beats;
        }
        CHECK(in > 0.85 * all);
        double at = 0.0;
        for (const RomanChord& c : p.chords) {                       // no chord crosses a bar line
            CHECK(std::floor(at / 4.0 + 1e-9) == std::floor((at + c.duration_beats) / 4.0 - 1e-9));
            at += c.duration_beats;
        }
    }

    void chord_text() {
        for (const Key& key : { Key(PitchClass::C), Key(PitchClass::Bb), Key(PitchClass::E, ScaleType::NaturalMinor), Key(PitchClass::Fs, ScaleType::Dorian) })
            for (int root = 0; root < 12; ++root)
                for (const char* end : { "", "m", "7", "maj7", "m7", "m7b5", "sus4", "add9", "9", "dim" }) {
                    const std::string text = std::string(pitch_class_name(root)) + end + ":2 " + pitch_class_name(root, true) + "/" + pitch_class_name(root, true) + ":2";
                    const ChordProgression p = chords_from_text(text, key);
                    CHECK(p.chords.size() == 2);
                    const std::vector<ChordSymbol> c = p.resolve(key);
                    CHECK(c[0].name() == std::string(pitch_class_name(root)) + end);
                    CHECK(chords_to_text(chords_from_text(chords_to_text(p, key), key), key) == chords_to_text(p, key));
                }
        const Key c(PitchClass::C);
        CHECK(chords_to_text(chords_from_text("C | Am | F:2 G7/B:2 | V7 I:2", c), c) == "C | Am | F:2 G7/B:2 | G7 | C:2");
        for (const char* bad : { "", "H", "Cfoo", "C:x", "C:", "C:-1", "C/D", "C/x", "| |" }) CHECK(refuses([&] { chords_from_text(bad, c); }));
    }

    /// Onsets (seconds) and pitches of a track
    std::vector<std::pair<double, int>> played(const music::Track& t, double from, double to) {
        std::vector<std::pair<double, int>> out;
        const std::vector<double> on = t.entry_onsets();
        for (size_t i = 0; i < t.entry_count(); ++i)
            if (!t.entry_is_chord(i) && !t.entry_note(i).is_rest() && on[i] > from - 1e-6 && on[i] < to - 1e-6) out.push_back({ on[i], t.entry_note(i).midi_note });
        return out;
    }

    void song_keeps_the_tune() {
        const HumTune t = read_tune(hum(greensleeves(), 110.0));
        const ComposedSong song = Composer().tune(t).mood(Mood::Melancholic).compose();
        const double beat = 60.0 / t.bpm;
        int times = 0;
        for (const ComposedSection& s : song.sections) {
            if (!s.spec.enable_melody || !s.spec.use_tune) continue;
            ++times;
            const auto heard = played(song.arrangement.track_at(0), s.start_sec - t.pickup_beats() * beat, s.start_sec + s.duration_sec - t.pickup_beats() * beat);
            CHECK(heard.size() == t.notes.size());
            for (size_t i = 0; i < std::min(heard.size(), t.notes.size()); ++i) {
                CHECK(near(heard[i].first, s.start_sec + t.notes[i].beat * beat, 1e-6));
                CHECK(heard[i].second == t.notes[i].midi);
            }
        }
        CHECK(times == 2);
        for (size_t i = 0; i < 8; ++i) CHECK(near(song.arrangement.track_at(i).total_duration(), song.total_duration_seconds(), 1e-6));

        // The chords it chose can be changed and used again
        std::string text = chords_to_text(song.config.progression, song.config.key, song.config.meter);
        CHECK(near(chords_from_text(text, t.key, t.meter).total_beats(), t.total_beats(), 1e-9));
        const ComposedSong mine = Composer().tune(t).chords("Am | Dm | E7 | Am").compose();
        CHECK(mine.sections[1].chords[2].name() == "E7");

        // Another key moves tune and chords together; a song may also begin with the tune
        SectionSpec only; only.bars = t.bars;
        const ComposedSong moved = Composer().tune(t).key(PitchClass::B, ScaleType::NaturalMinor).tempo(90).add_section(only).compose();
        CHECK(near(moved.sections[0].start_sec, 60.0 / 90, 1e-9));
        const auto first = played(moved.arrangement.track_at(0), 0.0, 1e9);
        CHECK(!first.empty() && near(first[0].first, 0.0, 1e-9) && first[0].second == t.notes[0].midi + 2);
        CHECK(moved.sections[0].chords.back().name() == "Bm");

        // A genre may swing the tune, but not change or drop its notes
        const ComposedSong jazz = Composer().tune(t).genre("jazz", 1.0).add_section(only).compose();
        const auto swung = played(jazz.arrangement.track_at(0), 0.0, 1e9);
        CHECK(swung.size() == t.notes.size());
        for (size_t i = 0; i < std::min(swung.size(), t.notes.size()); ++i) CHECK(swung[i].second == t.notes[i].midi);

        const ComposedSong sung = Composer().tune(t).lead_plays_tune(false).compose();
        CHECK(played(sung.arrangement.track_at(0), sung.sections[1].start_sec, sung.sections[1].start_sec + sung.sections[1].duration_sec).empty());
        CHECK(refuses([&] { Composer().tune(HumTune{}); }));
        CHECK(refuses([&] { Composer().tune(t).meter(4, 4).compose(); }));

        const StereoBuffer out = Composer().tune(t).quick_draft(4).compose().render(16000);
        float loudest = 0.0f;
        bool finite = true;
        for (float x : out.L) { finite = finite && std::isfinite(x); loudest = std::max(loudest, std::fabs(x)); }
        CHECK(finite && loudest > 0.1f && loudest <= 1.0f);
    }

    void singer_follows_the_band() {
        const analyze::HumTake take = hum(greensleeves(), 100.0);
        const HumTune t = read_tune(take);
        const analyze::HumTake even = on_beat(take, t, 2.0, 60.0);
        CHECK(even.notes.size() == t.notes.size());
        for (size_t i = 0; i < t.notes.size(); ++i) {
            CHECK(near(even.notes[i].start_sec, 2.0 + t.notes[i].beat, 1e-9));
            CHECK(even.notes[i].midi == t.notes[i].midi);
            CHECK(near(even.pitch_at(even.notes[i].start_sec + 0.5 * even.notes[i].duration_sec), even.notes[i].center, 0.05));
        }
        CHECK(refuses([&] { on_beat(take, t, 0.0); }));                         // no room for the pickup
    }
}

int main() {
    beats_bars_and_key();
    chords_fit();
    chord_text();
    song_keeps_the_tune();
    singer_follows_the_band();
    return finish();
}
