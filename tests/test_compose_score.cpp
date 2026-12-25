// A composed song as .wscore text (compose/score.hpp): the score has to play what the song plays.
#include "check.hpp"
#include "wauvio/compose/score.hpp"

using namespace wauvio;
using namespace wauvio::compose;

namespace {
    struct Heard { double on, off, level; int midi, dynamics, articulation; };

    std::vector<Heard> notes_of(const ComposedSong& song) {
        std::vector<Heard> out;
        const auto& arr = song.arrangement;
        for (size_t t = 0; t < arr.track_count(); ++t) {
            const auto& tr = arr.track_at(t);
            const auto on = tr.entry_onsets();
            for (size_t i = 0; i < tr.entry_count(); ++i) {
                if (tr.entry_is_chord(i)) {
                    const auto& c = tr.entry_chord(i);
                    for (int m : c.midi_notes) out.push_back({ on[i], on[i] + c.duration, arr.gain_at(t), m, static_cast<int>(c.dynamics), static_cast<int>(c.articulation) });
                } else if (const auto& n = tr.entry_note(i); !n.is_rest())
                    out.push_back({ on[i], on[i] + n.duration, arr.gain_at(t) * n.expression, n.midi_note, static_cast<int>(n.dynamics), static_cast<int>(n.articulation) });
            }
        }
        return out;
    }

    std::vector<Heard> notes_of(const score::Score& s) {
        std::vector<Heard> out;
        for (const auto& tr : s.tracks) {
            const auto times = s.note_times(tr);
            for (size_t i = 0; i < tr.events.size(); ++i)
                for (int m : tr.events[i].midi_notes) {
                    const auto& e = tr.events[i];
                    const auto level = tr.drum_levels.find(m);
                    out.push_back({ times[i].on, times[i].off, tr.gain * e.expression * (level == tr.drum_levels.end() ? 1.0f : level->second),
                                    m, static_cast<int>(e.dynamics), static_cast<int>(e.articulation) });
                }
        }
        return out;
    }

    /// Every note of the song is in the score once: at most a millisecond off, released within 6 ms, level within 2 %.
    bool same_notes(const std::vector<Heard>& song, const std::vector<Heard>& sc) {
        std::vector<char> used(sc.size(), 0);
        for (const Heard& a : song) {
            bool found = false;
            for (size_t j = 0; j < sc.size() && !found; ++j) {
                const Heard& b = sc[j];
                if (used[j] || a.midi != b.midi || a.dynamics != b.dynamics || a.articulation != b.articulation) continue;
                if (std::fabs(a.on - b.on) > 0.001 || std::fabs(a.off - b.off) > 0.006 || std::fabs(a.level / b.level - 1.0) > 0.02) continue;
                used[j] = 1;
                found = true;
            }
            if (!found) return false;
        }
        return song.size() == sc.size() && !song.empty();
    }

    void every_mood_and_feel() {
        for (int m = 0; m < 8; ++m)
            for (const char* genre : { "", "Jazz", "Reggae", "Lo-Fi Hip Hop" }) {
                Composer c;
                c.mood(static_cast<Mood>(m)).tempo(97.3).seed(static_cast<uint64_t>(7 * m + 3)).key(PitchClass::Eb, m % 2 ? ScaleType::HarmonicMinor : ScaleType::Major);
                if (m == 2) c.meter(3);
                if (m == 4) c.meter(6, 8);
                if (m == 6) c.meter(7, 8);
                if (*genre) c.genre(genre);
                const ComposedSong song = c.compose();
                const ScoreExport e = to_wscore(song);
                CHECK(e.left_out.empty());
                const score::Score s = score::parse(e.text);
                CHECK(s.warnings.empty());
                CHECK(same_notes(notes_of(song), notes_of(s)));
                CHECK(same_notes(notes_of(song), notes_of(score::parse(score::to_wscore_text(s)))));
            }
    }

    void sounds_the_same() {
        const ComposedSong song = Composer().mood(Mood::Retro).quick_draft(4).seed(5).compose();
        score::ScoreRenderOptions as_is;
        as_is.normalize = false;
        const StereoBuffer a = song.render(22050), b = score::render(score::parse(to_wscore(song).text), [&] { auto o = as_is; o.sample_rate = 22050; return o; }());
        double ea = 0.0, eb = 0.0, cross = 0.0;
        for (size_t i = 0; i < std::min(a.size(), b.size()); ++i) { ea += a.L[i] * a.L[i]; eb += b.L[i] * b.L[i]; cross += a.L[i] * b.L[i]; }
        CHECK(near(10.0 * std::log10(eb / ea), 0.0, 0.2));
        CHECK(cross / std::sqrt(ea * eb) > 0.97);                    // the rest is the variation from note to note
    }

    HumTune little_tune() {
        HumTune t;
        t.key = Key(PitchClass::F, ScaleType::Major);
        t.bpm = 100.0;
        t.bars = 4;
        const std::vector<std::pair<int, double>> line = { { 65, 1 }, { 69, 1.5 }, { 72, .5 }, { 70, 2.5 }, { 69, 2.5 }, { 67, 1 }, { 65, 6 } };
        double at = -1.0;
        for (const auto& [midi, beats] : line) {
            TuneNote n;
            n.midi = midi; n.beat = at; n.beats = beats; n.level = 0.8 + 0.01 * midi - 0.65;
            t.notes.push_back(n);
            at += beats;
        }
        return t;
    }

    void a_tune_with_a_pickup() {
        for (const char* genre : { "", "Jazz" }) {
            Composer c;
            c.tune(little_tune()).mood(Mood::Epic);
            if (*genre) c.genre(genre);
            const ComposedSong song = c.compose();
            const score::Score s = score::parse(to_wscore(song).text);
            CHECK(same_notes(notes_of(song), notes_of(s)));
        }
        // the tune first: the pickup needs a short section of its own
        SectionSpec only;
        only.bars = 4;
        const ComposedSong song = Composer().tune(little_tune()).add_section(only).compose();
        const ScoreExport e = to_wscore(song);
        CHECK(e.text.find("arrange pickup verse") != std::string::npos);
        CHECK(same_notes(notes_of(song), notes_of(score::parse(e.text))));
        CHECK(e.text.find("Bb4") != std::string::npos && e.text.find("A#4") == std::string::npos);   // F major has flats
        CHECK(e.text.find("expr") != std::string::npos);
    }

    void a_section_that_comes_back_is_written_once() {
        SectionSpec a, b;
        a.name = "Verse"; a.bars = 2; a.enable_melody = false;
        b = a; b.name = "Hook"; b.energy = 0.9;
        const ScoreExport e = to_wscore(Composer().mood(Mood::Chill).add_section(a).add_section(b).add_section(a).add_section(a).compose());
        CHECK(e.text.find("arrange verse hook verse*2") != std::string::npos);
        CHECK(e.text.find("use beat*2") != std::string::npos);
    }

    void a_voice_next_to_the_band() {
        ScoreVoice v;
        for (int i = 0; i < 3; ++i) {
            score::NoteEvent n;
            n.start_beat = 3.0 + i; n.duration_beats = 1.0; n.midi_notes = { 64 + i }; n.lyric = i == 1 ? "-" : "ら"; n.expression = 0.9;
            v.notes.push_back(n);
        }
        ScoreExportOptions opt;
        opt.title = "With \"Yune\"";
        opt.voices = { v };
        const score::Score s = score::parse(to_wscore(Composer().quick_draft(2).compose(), opt).text);
        const auto& tr = s.tracks.back();
        CHECK(tr.kind == score::TrackKind::Vocal && tr.source == "yune" && tr.vocal_chain == "pop" && tr.events.size() == 3);
        if (tr.events.size() == 3) CHECK(tr.events[1].lyric == "-" && tr.events[2].start_beat == 5.0 && tr.events[0].expression == 0.9);
    }

    class Whistle : public music::Instrument {
    public:
        Whistle() { name = "Whistle"; }
        StereoBuffer render_note(const music::Note& n, int sr) const override { return make_stereo(n.duration, sr); }
    };

    void says_what_is_missing() {
        const auto mentions = [](const ScoreExport& e, const std::string& word) {
            return std::any_of(e.left_out.begin(), e.left_out.end(), [&](const std::string& w) { return w.find(word) != std::string::npos; }) &&
                   e.text.find("# Not in this score: ") != std::string::npos;
        };
        CHECK(mentions(to_wscore(Composer().quick_draft(2).lead_instrument(std::make_shared<Whistle>()).compose()), "Whistle"));

        auto piano = std::make_shared<instruments::AcousticGrandPiano>();
        piano->gain = 0.5f;                                          // a level is no reason to complain
        CHECK(to_wscore(Composer().quick_draft(2).lead_instrument(piano).compose()).left_out.empty());
        piano->recipe.filter_cutoff *= 0.3;
        CHECK(mentions(to_wscore(Composer().quick_draft(2).lead_instrument(piano).compose()), "AcousticGrandPiano"));

        ComposedSong song = Composer().quick_draft(2).compose();
        song.arrangement.add(std::make_shared<music::StaticAudioInstrument>(sine(440.0, 1.0, 44100), "Tape"), music::Melody{ music::Note(60, 1.0) });
        song.arrangement.add(std::make_shared<instruments::Flute>(), music::Melody{ music::Note(72, 1.0), music::Note(74, 1.0) }, 20.0);   // long after the end
        const ScoreExport e = to_wscore(song);
        CHECK(mentions(e, "Tape"));
        const score::Score s = score::parse(e.text);
        const auto flute = std::find_if(s.tracks.begin(), s.tracks.end(), [](const auto& t) { return t.source == "Flute"; });
        CHECK(flute != s.tracks.end() && flute->events.size() == 2);
        if (flute != s.tracks.end()) CHECK(near(s.note_times(*flute)[0].on, 20.0, 1e-3));
    }
}

int main() {
    every_mood_and_feel();
    sounds_the_same();
    a_tune_with_a_pickup();
    a_section_that_comes_back_is_written_once();
    a_voice_next_to_the_band();
    says_what_is_missing();
    return finish();
}
