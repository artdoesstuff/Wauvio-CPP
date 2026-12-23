#pragma once
// A hummed tune for the Composer: which notes on which beats, in what key, and which chords fit under them.
//
//   HumTake take = analyze::transcribe_hum(recording, sample_rate);
//   HumTune tune = read_tune(take);                              // beats, bars, key
//   ChordProgression chords = harmonize(tune);                // chords that fit
//   std::cout << chords_to_text(chords, tune.key, tune.meter);   // "C | Am | F:2 G:2 | C", to edit and read back
//   Composer().tune(tune).progression(chords).mood(Mood::Chill).compose().save("song.wav");

#include "../../analyze/humming.hpp"
#include "../motif/motifs.hpp"
#include "../progression/progressions.hpp"

#include <array>
#include <limits>
#include <sstream>
#include <optional>

namespace wauvio {
    namespace compose {

        struct TuneNote {
            double beat   = 0.0;       ///< From the first downbeat; the notes of a pickup are below 0
            double beats  = 1.0;
            int    midi   = 60;
            double level  = 1.0;       ///< Loudness relative to the other notes
            bool   phrase_start = false;
            size_t source = 0;         ///< Which note of the HumTake it came from,
            size_t source_end = 0;     ///< and the last one, where a slip in the middle was taken for two notes
        };

        struct HumTune {
            Key    key;
            double bpm       = 120.0;
            Meter  meter;
            int    bars      = 0;      ///< Whole bars from the first downbeat, always even unless it is a single bar
            int    transpose = 0;      ///< Octaves (in semitones) between the hum and `notes`
            std::vector<TuneNote> notes;

            bool   empty() const noexcept { return notes.empty(); }
            double total_beats() const noexcept { return bars * meter.bar_beats(); }
            double pickup_beats() const noexcept { return notes.empty() ? 0.0 : std::max(0.0, -notes.front().beat); }
        };

        struct TuneOptions {
            double             bpm           = 0.0;   ///< 0 = found from the hum
            int                beats_per_bar = 0;     ///< 3 or 4; 0 = found from the hum
            std::optional<double> pickup;             ///< Beats before the first downbeat (0 = it starts on one). Found if not given
            std::optional<Key> key;                   ///< Found from the hum if not given
            bool               snap_to_key   = true;  ///< A note hummed between two pitches goes to the one in the key
            bool               auto_octave   = true;  ///< Move the tune by octaves to where a lead instrument plays
        };

        namespace tune_detail {

            struct Grid {
                double bpm = 0.0, cost = std::numeric_limits<double>::infinity();
                std::vector<int> pos;                  // sixteenths, 0 = on some beat
            };

            /// Puts every onset on a sixteenth, starting from the tempo `bpm`. Nobody hums like a metronome, so the
            /// beat follows the hummer, and simple rhythms are preferred to accurate ones.
            inline Grid follow_beat(const std::vector<analyze::HumNote>& notes, double bpm) {
                struct State { double cost, time, beat; int pos; int from; };
                const size_t width = 48;
                const auto off_beat = [](int pos) { return pos % 4 == 0 ? 0.0 : pos % 4 == 2 ? 0.15 : 1.1; };
                std::vector<std::vector<State>> beam(notes.size());
                for (int p = 0; p < 4; ++p) beam[0].push_back({ off_beat(p), notes[0].start_sec, 60.0 / bpm, p, -1 });
                for (size_t i = 1; i < notes.size(); ++i) {
                    std::vector<State>& next = beam[i];
                    for (size_t s = 0; s < beam[i - 1].size(); ++s) {
                        const State& a = beam[i - 1][s];
                        const double step = a.beat / 4.0, wait = notes[i].start_sec - a.time;
                        const int nearest = static_cast<int>(std::lround(wait / step));
                        for (int k = std::max(1, nearest - 2); k <= std::max(1, nearest + 2); ++k) {
                            const double due = k * step, late = wait - due;
                            const double sigma = 0.025 + 0.05 * due + (notes[i].phrase_start ? 0.25 : 0.0);   // a breath takes its time
                            State b;
                            b.cost = a.cost + 0.5 * (late / sigma) * (late / sigma) + off_beat(a.pos + k);
                            b.time = a.time + due + (notes[i].phrase_start ? 1.0 : 0.6) * late;
                            b.beat = std::clamp(a.beat * (1.0 + (notes[i].phrase_start ? 0.0 : 0.1) * late / due), 48.0 / bpm, 75.0 / bpm);
                            b.pos  = a.pos + k;
                            b.from = static_cast<int>(s);
                            next.push_back(b);
                        }
                    }
                    const size_t keep = std::min(width, next.size());
                    std::partial_sort(next.begin(), next.begin() + static_cast<std::ptrdiff_t>(keep), next.end(),
                                      [](const State& x, const State& y) { return x.cost < y.cost; });
                    next.resize(keep);
                }
                Grid g;
                g.pos.resize(notes.size());
                int s = 0;
                if (notes.size() == 1) g.cost = beam[0][0].cost;
                else g.cost = beam.back()[0].cost;
                for (size_t i = notes.size(); i-- > 0;) {
                    const State& a = beam[i][static_cast<size_t>(s)];
                    g.pos[i] = a.pos;
                    s = a.from;
                }
                // The tempo the notes were really hummed in, breaths left out
                double sec = 0.0, beats = 0.0;
                for (size_t i = 1; i < notes.size(); ++i) {
                    if (notes[i].phrase_start) continue;
                    sec += notes[i].start_sec - notes[i - 1].start_sec;
                    beats += (g.pos[i] - g.pos[i - 1]) / 4.0;
                }
                g.bpm = sec > 0.0 && beats > 0.0 ? 60.0 * beats / sec : bpm;
                return g;
            }

            inline Grid find_beat(const std::vector<analyze::HumNote>& notes, double given_bpm) {
                if (given_bpm > 0.0) return follow_beat(notes, given_bpm);
                Grid best;
                for (double bpm = 60.0; bpm <= 168.0; bpm *= 1.02) {
                    Grid g = follow_beat(notes, bpm);
                    const double octaves = std::log2(bpm / 100.0) / 0.5;
                    g.cost += 0.08 * static_cast<double>(notes.size()) * octaves * octaves;
                    if (g.cost < best.cost) best = std::move(g);
                }
                return best;
            }

            /// How much a note sounds like it belongs at `beat` of the bar: 0 on average over all beats.
            inline double accent(double beat, int beats_per_bar) {
                const int whole = static_cast<int>(beat + 1e-6);
                const double part = beat - whole;
                double a;
                if (part > 1e-6) a = std::fabs(part - 0.5) < 1e-6 ? 0.0 : -0.3;
                else if (beats_per_bar == 4) a = whole == 0 ? 1.0 : whole == 2 ? 0.6 : 0.2;
                else a = whole == 0 ? 1.0 : 0.15;
                const double mean = beats_per_bar == 4 ? 0.5 : 0.433, spread = beats_per_bar == 4 ? 0.33 : 0.4;
                return (a - mean) / spread;
            }

            /// Phrases begin on the downbeat, or shortly before it.
            inline double opening(double beat, int beats_per_bar) {
                const double before = beats_per_bar - beat;
                if (beat < 1e-6) return 1.0;
                if (before <= 1.0 + 1e-6) return 0.6;
                if (beat <= 0.5 + 1e-6) return 0.2;
                if (std::fabs(beat - 1.0) < 1e-6) return 0.0;             // three beats of pickup in 4/4
                return -0.3;
            }

            struct Bars { double score = -std::numeric_limits<double>::infinity(); std::vector<double> beat; };

            /// Lays the notes on bars with the first phrase `first` half beats later than in `pos`: long notes fall on strong beats,
            /// and phrases tend to begin at the same place in the bar. A breath may be stretched or shortened
            /// to get there.
            inline Bars lay_bars(const std::vector<analyze::HumNote>& notes, const std::vector<int>& pos, int beats_per_bar, size_t first) {
                std::vector<size_t> phrase;
                for (size_t i = 0; i < notes.size(); ++i) if (i == 0 || notes[i].phrase_start) phrase.push_back(i);
                phrase.push_back(notes.size());
                const size_t P = phrase.size() - 1, Q = 2 * static_cast<size_t>(beats_per_bar);
                std::vector<double> weight(notes.size());
                double total = 0.0;
                for (size_t i = 0; i < notes.size(); ++i) {
                    const double held = i + 1 < notes.size() ? (pos[i + 1] - pos[i]) / 4.0 : 3.0;
                    total += weight[i] = std::sqrt(std::min(held, 3.0));
                }
                // state q: half beats added to `pos` so that the phrase sits in the bar
                const double none = -std::numeric_limits<double>::infinity();
                const auto place = [&](size_t i, size_t q) { return std::fmod(pos[i] / 4.0 + static_cast<double>(q) / 2.0, beats_per_bar); };
                std::vector<std::vector<double>> best(P, std::vector<double>(Q, none));
                std::vector<std::vector<int>> from(P, std::vector<int>(Q, 0));
                for (size_t p = 0; p < P; ++p)
                    for (size_t q = 0; q < Q; ++q) {
                        if (p == 0 && q != first) continue;
                        double s = 0.0;
                        for (size_t i = phrase[p]; i < phrase[p + 1]; ++i) s += weight[i] * accent(place(i, q), beats_per_bar);
                        s = s / total + 0.5 * opening(place(phrase[p], q), beats_per_bar) / static_cast<double>(P);
                        if (p == 0) { best[p][q] = s; continue; }
                        double top = none;
                        for (size_t r = 0; r < Q; ++r) {
                            const int turn = static_cast<int>((q + Q - r) % Q), move = std::min(turn, static_cast<int>(Q) - turn);
                            const bool alike = std::fabs(place(phrase[p], q) - place(phrase[p - 1], r)) < 0.6;
                            const double v = best[p - 1][r] + ((alike ? 0.4 : 0.0) - 0.45 * move) / static_cast<double>(P);
                            if (v > top) { top = v; from[p][q] = static_cast<int>(r); }
                        }
                        best[p][q] = s + top;
                    }
                Bars out;
                size_t q = static_cast<size_t>(std::max_element(best.back().begin(), best.back().end()) - best.back().begin());
                out.score = best.back()[q];
                std::vector<size_t> added(P);
                for (size_t p = P; p-- > 0;) { added[p] = q; q = static_cast<size_t>(from[p][q]); }
                out.beat.resize(notes.size());
                double shift = static_cast<double>(added[0]) / 2.0;
                for (size_t p = 0; p < P; ++p) {
                    if (p > 0) {
                        double move = (static_cast<double>(added[p]) - static_cast<double>(added[p - 1])) / 2.0;
                        if (move > beats_per_bar / 2.0) move -= beats_per_bar;
                        if (move <= -beats_per_bar / 2.0) move += beats_per_bar;
                        shift += move;
                        const size_t i = phrase[p];
                        while (pos[i] / 4.0 + shift < out.beat[i - 1] + 1.0) shift += beats_per_bar;   // the breath needs room
                    }
                    for (size_t i = phrase[p]; i < phrase[p + 1]; ++i) out.beat[i] = pos[i] / 4.0 + shift;
                }
                // Bar 1: a phrase that begins late in a bar is a pickup
                const double start = out.beat[0], bar = std::floor(start / beats_per_bar + 1e-9) * beats_per_bar;
                const double lead = start - bar >= beats_per_bar / 2.0 ? bar + beats_per_bar : bar;
                for (double& b : out.beat) b -= lead;

                // Tunes repeat their rhythm after two bars
                double same = 0.0, tried = 0.0;
                for (size_t i = 0; i + 1 < notes.size(); ++i) {
                    const double later = out.beat[i] + 2.0 * beats_per_bar;
                    if (later > out.beat.back() - 1e-6) break;
                    tried += 1.0;
                    const auto at = std::lower_bound(out.beat.begin(), out.beat.end(), later - 1e-6);
                    if (std::fabs(*at - later) > 1e-6) continue;
                    const size_t j = static_cast<size_t>(at - out.beat.begin());
                    same += 0.5;
                    if (j + 1 < notes.size() && std::fabs((out.beat[j + 1] - out.beat[j]) - (out.beat[i + 1] - out.beat[i])) < 1e-6) same += 0.5;
                }
                if (tried > 0.0) out.score += (same / tried - 0.5) * std::min(1.0, tried / 8.0);
                return out;
            }

            inline Key find_key(const std::vector<analyze::HumNote>& notes, double tuning) {
                static constexpr std::array<double, 12> major = { 5.0, 2.0, 3.5, 2.0, 4.5, 4.0, 2.0, 4.5, 2.0, 3.5, 1.7, 3.6 };
                static constexpr std::array<double, 12> minor = { 5.0, 2.0, 3.5, 4.5, 2.0, 4.0, 2.0, 4.5, 3.5, 2.0, 3.3, 2.4 };
                std::array<double, 12> heard{};
                for (const auto& n : notes) {                    // a pitch between two semitones counts for both
                    const double x = n.center - tuning, low = std::floor(x), up = x - low, w = std::min(n.duration_sec, 1.5);
                    heard[static_cast<size_t>(wrap_pc(static_cast<int>(low)))]     += w * (1.0 - up);
                    heard[static_cast<size_t>(wrap_pc(static_cast<int>(low) + 1))] += w * up;
                }
                const auto match = [&](const std::array<double, 12>& profile, int root) {
                    double mh = 0.0, mp = 0.0, hh = 0.0, pp = 0.0, hp = 0.0;
                    for (size_t i = 0; i < 12; ++i) { mh += heard[i] / 12.0; mp += profile[i] / 12.0; }
                    for (size_t i = 0; i < 12; ++i) {
                        const double h = heard[(i + static_cast<size_t>(root)) % 12] - mh, p = profile[i] - mp;
                        hh += h * h; pp += p * p; hp += h * p;
                    }
                    return hh > 0.0 ? hp / std::sqrt(hh * pp) : 0.0;
                };
                Key best;
                double top = -10.0;
                for (int root = 0; root < 12; ++root)
                    for (ScaleType scale : { ScaleType::Major, ScaleType::NaturalMinor }) {
                        double s = match(scale == ScaleType::Major ? major : minor, root);
                        const int last = wrap_pc(notes.back().midi - root), first = wrap_pc(notes.front().midi - root);
                        const int third = scale == ScaleType::Major ? 4 : 3;
                        s += last == 0 ? 0.20 : last == third || last == 7 ? 0.07 : 0.0;       // tunes come home
                        s += first == 0 || first == 7 ? 0.05 : first == third ? 0.03 : 0.0;
                        if (s > top) { top = s; best = Key(static_cast<PitchClass>(root), scale); }
                    }
                return best;
            }

        } // namespace tune_detail

        struct HarmonizeOptions {
            double richness        = 0.35;   ///< 0 = plain triads, 0.5 = some sevenths, 1 = sevenths and ninths
            double beats_per_chord = 0.0;    ///< Shortest chord; 0 = half a bar in 4/4, a whole bar in 3/4
        };

        namespace tune_detail {

            struct Candidate { RomanChord roman; ChordSymbol chord; double prior; int needs = -1; };   // needs: root that must follow

            inline std::vector<Candidate> candidates(const Key& key) {
                using Q = ChordQuality;
                std::vector<Candidate> out;
                const auto add = [&](int degree, Q quality, double prior, int accidental = 0, int secondary = -1) {
                    Candidate c;
                    c.roman.degree = degree; c.roman.quality = quality; c.roman.accidental = accidental; c.roman.secondary_of = secondary;
                    c.chord = resolve_chord(c.roman, key);
                    c.prior = prior;
                    if (secondary >= 0) c.needs = wrap_pc(c.chord.root_pc + 5);
                    out.push_back(c);
                };
                Rng rng(1);
                const bool minor = is_minor_scale(key.scale);
                static const double in_major[7] = { 0.35, 0.10, -0.15, 0.20, 0.20, 0.15, -1.20 };
                static const double in_minor[7] = { 0.35, -1.20, 0.10, 0.15, -0.10, 0.15, 0.15 };
                for (int d = 0; d < 7; ++d) {
                    const Q q = diatonic_quality(key, d, 0.0, rng);
                    add(d, q, (q == Q::Diminished || q == Q::Augmented) ? -1.2 : (minor ? in_minor : in_major)[d]);
                }
                if (minor) add(4, Q::Major, 0.05);
                else {
                    add(6, Q::Major, -0.6, -1);                          // bVII
                    add(3, Q::Minor, -0.7);                              // iv
                    add(4, Q::Dominant7, -0.35, 0, 5);                   // V7 of vi
                    add(4, Q::Dominant7, -0.45, 0, 4);                   // V7 of V
                }
                return out;
            }

            /// How well the chord sits under the notes sounding in [from, to).
            inline double fit(const ChordSymbol& chord, const HumTune& tune, double from, double to) {
                double score = 0.0;
                const std::vector<int>& tones = chord_intervals(chord.quality);
                for (size_t i = 0; i < tune.notes.size(); ++i) {
                    const TuneNote& n = tune.notes[i];
                    const double both = std::min(to, n.beat + n.beats) - std::max(from, n.beat);
                    if (both <= 0.0) continue;
                    const auto stepwise = [&](size_t k) { return std::abs(tune.notes[k].midi - n.midi) <= 2; };
                    const bool passing = n.beats <= 0.5 && i > 0 && i + 1 < tune.notes.size() && stepwise(i - 1) && stepwise(i + 1);
                    const bool on_beat = n.beat >= from - 1e-6 && std::fabs(n.beat - std::round(n.beat)) < 1e-6;
                    const double w = both * (passing ? 0.4 : 1.0) * (on_beat ? 1.25 : 1.0);
                    const int above = wrap_pc(n.midi - chord.root_pc);
                    double s = -0.5;
                    for (size_t k = 0; k < tones.size(); ++k) {
                        const int t = wrap_pc(tones[k]);
                        if (above == t) { s = k == 0 ? 1.0 : k == 1 ? 1.1 : k == 2 ? 0.9 : 0.6; break; }
                        if (above == wrap_pc(t + 1)) s = -1.1;            // a semitone above a chord tone rubs
                    }
                    score += w * s;
                }
                return score;
            }

            inline double move(const Candidate& a, const Candidate& b, bool at_bar) {
                const bool same = a.chord.root_pc == b.chord.root_pc && a.chord.quality == b.chord.quality;
                if (same) return at_bar ? -0.25 : 0.5;
                double s = at_bar ? 0.0 : -0.35;
                const int up = wrap_pc(b.chord.root_pc - a.chord.root_pc);
                switch (up) {
                    case 5:                   s += 0.35; break;           // falls a fifth
                    case 7: case 8: case 9:   s += 0.10; break;
                    case 1: case 2:           s += 0.15; break;
                    case 10: case 11:         s += 0.05; break;
                    case 0: case 6:           s -= 0.30; break;
                    default: break;
                }
                if (a.needs >= 0) s += b.chord.root_pc == a.needs ? 0.5 : -2.0;
                const bool dominant = a.roman.degree == 4 && a.roman.secondary_of < 0;
                if (dominant && b.roman.degree == 0) s += 0.25;
                if (dominant && (b.roman.degree == 3 || b.roman.degree == 1)) s -= 0.25;
                return s;
            }

            /// Adds the seventh or ninth where the tune leaves room for it.
            inline void enrich(RomanChord& rc, const Key& key, const HumTune& tune, double from, double richness) {
                using Q = ChordQuality;
                if (richness < 0.4 || rc.secondary_of >= 0) return;
                const bool dominant = rc.degree == 4 && rc.quality == Q::Major;
                if (richness < 0.6 && !dominant && rc.degree != 1) return;
                const ChordSymbol plain = resolve_chord(rc, key);
                std::vector<Q> ways;
                if (rc.quality == Q::Minor) { if (richness >= 0.85) ways.push_back(Q::Min9); ways.push_back(Q::Minor7); }
                else if (rc.quality == Q::Major && dominant) { if (richness >= 0.85) ways.push_back(Q::Dom9); ways.push_back(Q::Dominant7); }
                else if (rc.quality == Q::Major && key.is_in_scale(plain.root_pc + 11)) { if (richness >= 0.85) ways.push_back(Q::Maj9); ways.push_back(Q::Major7); }
                else if (rc.quality == Q::Diminished) ways.push_back(Q::HalfDim7);
                for (Q q : ways) {
                    bool clear = true;
                    const std::vector<int>& tones = chord_intervals(q);
                    for (size_t k = 3; k < tones.size(); ++k) {
                        const int pc = wrap_pc(plain.root_pc + tones[k]);
                        if (k > 3 && !key.is_in_scale(pc)) clear = false;
                        for (const TuneNote& n : tune.notes) {
                            const double both = std::min(from + rc.duration_beats, n.beat + n.beats) - std::max(from, n.beat);
                            const int gap = wrap_pc(n.midi - pc);
                            if (both >= 0.75 && (gap == 1 || gap == 11)) clear = false;
                        }
                    }
                    if (clear) { rc.quality = q; return; }
                }
            }

            struct Path { double score = 0.0, step = 0.0; size_t per_bar = 1; std::vector<size_t> chord; };

            /// The best chord for every slot of the tune.
            inline Path best_path(const HumTune& tune, const std::vector<Candidate>& all, double shortest = 0.0) {
                const double bar = tune.meter.bar_beats();
                double step = shortest > 0.0 ? std::min(shortest, bar) : (tune.meter.beats_per_bar == 4 ? bar / 2.0 : bar);
                const size_t per_bar = std::max<size_t>(1, static_cast<size_t>(std::lround(bar / step)));
                step = bar / static_cast<double>(per_bar);
                const size_t N = per_bar * static_cast<size_t>(tune.bars);
                const size_t C = all.size();

                std::vector<std::vector<double>> best(N, std::vector<double>(C, 0.0));
                std::vector<std::vector<size_t>> from(N, std::vector<size_t>(C, 0));
                for (size_t s = 0; s < N; ++s) {
                    const double t = static_cast<double>(s) * step;
                    for (size_t c = 0; c < C; ++c) {
                        const bool home = all[c].roman.degree == 0 && all[c].roman.accidental == 0;
                        double v = all[c].prior + fit(all[c].chord, tune, t, t + step);
                        if (s == 0 && home) v += 0.4;
                        if (s + 1 == N) v += home ? 1.2 : all[c].needs >= 0 ? -3.0 : 0.0;
                        if (s + 1 == N / 2 && N >= 4 * per_bar && (home || all[c].roman.degree == 4) && all[c].needs < 0) v += 0.3;   // half way
                        if (s > 0) {
                            double top = -std::numeric_limits<double>::infinity();
                            for (size_t p = 0; p < C; ++p) {
                                const double m = best[s - 1][p] + move(all[p], all[c], s % per_bar == 0);
                                if (m > top) { top = m; from[s][c] = p; }
                            }
                            v += top;
                        }
                        best[s][c] = v;
                    }
                }
                Path out;
                out.step = step;
                out.per_bar = per_bar;
                std::vector<size_t>& path = out.chord;
                path.resize(N);
                path[N - 1] = static_cast<size_t>(std::max_element(best[N - 1].begin(), best[N - 1].end()) - best[N - 1].begin());
                out.score = best[N - 1][path[N - 1]];
                for (size_t s = N - 1; s > 0; --s) path[s - 1] = from[s][path[s]];
                return out;
            }

        } // namespace tune_detail

        /// Chords for the whole tune, `tune.total_beats()` long: they contain the notes that matter, lead into each other and
        /// come home at the end. One chord never crosses a bar line, so every bar can be changed on its own.
        inline ChordProgression harmonize(const HumTune& tune, const HarmonizeOptions& opt = {}) {
            using namespace tune_detail;
            ChordProgression out;
            out.name = "Hummed tune";
            out.minor_bias = is_minor_scale(tune.key.scale);
            if (tune.empty() || tune.bars <= 0) return out;
            const std::vector<Candidate> all = candidates(tune.key);
            const Path best = best_path(tune, all, opt.beats_per_chord);
            const std::vector<size_t>& path = best.chord;
            for (size_t s = 0; s < path.size(); ++s) {
                if (s % best.per_bar != 0 && path[s] == path[s - 1]) { out.chords.back().duration_beats += best.step; continue; }
                RomanChord rc = all[path[s]].roman;
                rc.duration_beats = best.step;
                out.chords.push_back(rc);
            }
            double at = 0.0;
            for (RomanChord& rc : out.chords) { enrich(rc, tune.key, tune, at, opt.richness); at += rc.duration_beats; }
            return out;
        }

        /// Puts a hummed tune on beats and bars and finds its key. Notes keep their order; their times move to the nearest
        /// fitting sixteenth. An empty take gives an empty tune.
        inline HumTune read_tune(const analyze::HumTake& take, const TuneOptions& opt = {}) {
            using namespace tune_detail;
            if (opt.bpm != 0.0 && !(opt.bpm >= 20.0 && opt.bpm <= 400.0)) throw ComposeError("read_tune: bpm must be 20..400, or 0 to find it");
            if (opt.pickup && !(*opt.pickup >= 0.0 && *opt.pickup < 4.0)) throw ComposeError("read_tune: pickup must be 0 or more beats, and less than a bar");
            if (opt.beats_per_bar != 0 && opt.beats_per_bar != 3 && opt.beats_per_bar != 4) throw ComposeError("read_tune: beats_per_bar must be 3 or 4, or 0 to find it");
            HumTune tune;
            if (take.notes.empty()) return tune;

            tune.key = opt.key ? *opt.key : find_key(take.notes, take.tuning);
            // Someone whose notes sit clearly on their pitches means the odd one outside the key; for a rough hum it is a slip
            double rough = 0.0;
            for (const auto& n : take.notes) rough += std::fabs(n.center - take.tuning - n.midi) / static_cast<double>(take.notes.size());
            const double outside = std::clamp(0.35 + 5.0 * (rough - 0.13), 0.35, 1.05);
            std::vector<analyze::HumNote> notes;
            for (size_t i = 0; i < take.notes.size(); ++i) {
                const analyze::HumNote& heard = take.notes[i];
                TuneNote n;
                n.source = n.source_end = i;
                n.phrase_start = heard.phrase_start;
                n.midi = heard.midi;
                if (opt.snap_to_key) {
                    const double x = heard.center - take.tuning;
                    double least = 1e9;
                    for (int m = heard.midi - 1; m <= heard.midi + 1; ++m) {
                        const double off = std::fabs(x - m) + (tune.key.is_in_scale(m) ? 0.0 : outside);
                        if (off < least) { least = off; n.midi = m; }
                    }
                }
                if (!notes.empty() && !n.phrase_start && heard.attack < 0.25 && n.midi == tune.notes.back().midi && heard.midi != take.notes[i - 1].midi) {
                    tune.notes.back().source_end = i;                    // slid to the same note
                    notes.back().duration_sec = heard.end_sec() - notes.back().start_sec;
                    continue;
                }
                tune.notes.push_back(n);
                notes.push_back(heard);
            }
            std::vector<double> levels;
            for (const auto& n : notes) levels.push_back(n.level_db);
            const Grid grid = find_beat(notes, opt.bpm);
            tune.bpm = opt.bpm > 0.0 ? opt.bpm : std::round(std::clamp(grid.bpm, 40.0, 220.0));

            // Bar lines: try every place, and see where the rhythm and the chords agree
            const auto lay = [&](HumTune t, const std::vector<double>& beat, int beats_per_bar) {
                t.meter = Meter{ beats_per_bar, 4 };
                for (size_t i = 0; i < notes.size(); ++i) {
                    TuneNote& n = t.notes[i];
                    n.beat = beat[i];
                    n.beats = std::max(0.25, std::round(notes[i].duration_sec * grid.bpm / 60.0 * 4.0) / 4.0);
                    if (i + 1 == notes.size()) continue;
                    const double room = beat[i + 1] - n.beat;
                    if (n.beats > room || (room - n.beats < 0.5 && !notes[i + 1].phrase_start)) n.beats = room;
                }
                // A last note that only just rings into another bar does not need that bar
                const TuneNote& last = t.notes.back();
                const double end = std::max(last.beat + 0.25, last.beat + last.beats - 1.0);
                t.bars = std::max(1, static_cast<int>(std::ceil(end / beats_per_bar - 1e-6)));
                if (t.bars > 1) t.bars += t.bars % 2;
                return t;
            };
            const HumTune plain = tune;
            const std::vector<Candidate> chords = candidates(tune.key);
            double top = -std::numeric_limits<double>::infinity();
            for (int bpb : { 4, 3 }) {
                if (opt.beats_per_bar != 0 && opt.beats_per_bar != bpb) continue;
                for (int first = 0; first < 2 * bpb; ++first) {
                    if (opt.pickup) {                                // only the place nearest to the one asked for
                        const double off = std::remainder(grid.pos[0] / 4.0 + first / 2.0 + *opt.pickup, bpb);
                        if (off < -0.25 || off >= 0.25) continue;
                    }
                    const Bars bars = lay_bars(notes, grid.pos, bpb, static_cast<size_t>(first));
                    HumTune t = lay(plain, bars.beat, bpb);
                    const double score = bars.score + 0.7 * best_path(t, chords).score / t.total_beats() + (bpb == 4 ? 0.13 : 0.0);
                    if (score > top) { top = score; tune = std::move(t); }
                }
            }
            double sum = 0.0, weight = 0.0;
            for (const TuneNote& n : tune.notes) { sum += n.midi * n.beats; weight += n.beats; }
            std::nth_element(levels.begin(), levels.begin() + static_cast<std::ptrdiff_t>(levels.size() / 2), levels.end());
            const double usual = levels[levels.size() / 2];
            for (size_t i = 0; i < notes.size(); ++i) tune.notes[i].level = std::clamp(std::pow(10.0, 0.5 * (notes[i].level_db - usual) / 20.0), 0.7, 1.25);
            if (opt.auto_octave) {
                tune.transpose = 12 * static_cast<int>(std::lround((69.0 - sum / weight) / 12.0));
                for (TuneNote& n : tune.notes) n.midi += tune.transpose;
            }
            return tune;
        }

        /// The recording with its timing moved to the beats of `tune`, for sing_hum(): slides, vibrato and dynamics stay.
        /// The first downbeat lands at `downbeat_sec`; `bpm` 0 = the tune's own tempo.
        inline analyze::HumTake on_beat(const analyze::HumTake& take, const HumTune& tune, double downbeat_sec, double bpm = 0.0) {
            analyze::HumTake out = take;
            out.notes.clear();
            if (tune.notes.empty()) return out;
            const double beat = 60.0 / (bpm > 0.0 ? bpm : tune.bpm);
            std::vector<std::pair<double, double>> knots;                // new time, time in the recording
            for (const TuneNote& t : tune.notes) {
                analyze::HumNote n = take.notes.at(t.source);
                const double from = n.start_sec, to = take.notes.at(t.source_end).end_sec();
                n.start_sec = downbeat_sec + t.beat * beat;
                if (n.start_sec < 0.0) throw ComposeError("on_beat: the pickup would begin before 0; use a later downbeat_sec");
                n.duration_sec = t.beats * beat;
                n.midi = t.midi;
                n.center += tune.transpose;
                knots.push_back({ n.start_sec, from });
                knots.push_back({ n.end_sec() - 1e-4, to });
                out.notes.push_back(n);
            }
            out.seconds = out.notes.back().end_sec();
            const size_t frames = static_cast<size_t>(std::ceil(out.seconds / take.hop_sec)) + 1;
            out.pitch.resize(frames);
            out.level_db.resize(frames);
            size_t k = 0;
            for (size_t f = 0; f < frames; ++f) {
                const double t = static_cast<double>(f) * take.hop_sec;
                while (k + 2 < knots.size() && t >= knots[k + 1].first) ++k;
                const auto [a, x] = knots[k];
                const auto [b, y] = knots[k + 1];
                const double s = x + (y - x) * std::clamp((t - a) / std::max(1e-6, b - a), 0.0, 1.0);
                out.pitch[f] = take.pitch_at(s) + tune.transpose;
                out.level_db[f] = take.level_at(s);
            }
            return out;
        }

        /// Chords as plain names, one bar between two "|": "C | Am | F:2 G:2 | C". A number after ":" is a length in beats;
        /// chords without one last a whole bar.
        inline std::string chords_to_text(const ChordProgression& prog, const Key& key, const Meter& meter = {}) {
            const double bar = meter.bar_beats();
            const int root = key.root_pc();
            // F, Bb, Eb, Ab and Db major and their relatives are written with flats
            const int major_root = is_minor_scale(key.scale) ? wrap_pc(root + 3) : root;
            const bool flats = major_root == 5 || major_root == 10 || major_root == 3 || major_root == 8 || major_root == 1;
            std::ostringstream o;
            double at = 0.0;
            for (const RomanChord& rc : prog.chords) {
                const ChordSymbol c = resolve_chord(rc, key);
                if (at > 0.0) { const double in_bar = std::fmod(at + 1e-6, bar); o << (in_bar < 1e-3 ? " | " : " "); }
                o << pitch_class_name(c.root_pc, flats) << quality_suffix(c.quality);
                if (wrap_pc(c.bass_pc) != wrap_pc(c.root_pc)) o << "/" << pitch_class_name(c.bass_pc, flats);
                if (std::fabs(rc.duration_beats - bar) > 1e-6) o << ":" << rc.duration_beats;
                at += rc.duration_beats;
            }
            return o.str();
        }

        /// Reads what chords_to_text() writes. Roman numerals ("IV", "V7:2") work too, and "|" is only for the eye.
        inline ChordProgression chords_from_text(const std::string& text, const Key& key, const Meter& meter = {}) {
            ChordProgression out;
            out.name = "Chords";
            out.minor_bias = is_minor_scale(key.scale);
            std::string spaced;
            for (char c : text) { if (c == '|' || c == ',') spaced += ' '; else spaced += c; }
            std::istringstream in(spaced);
            std::string token;
            while (in >> token) {
                const auto bad = [&](const std::string& why) { return ComposeError("chords: '" + token + "' " + why); };
                RomanChord rc;
                if (token[0] < 'A' || token[0] > 'G') {
                    if (!parse_roman_chord(token, rc, meter.bar_beats())) throw bad("is not a chord");
                    out.chords.push_back(rc);
                    continue;
                }
                std::string name = token, bass;
                rc.duration_beats = meter.bar_beats();
                if (const size_t c = name.find(':'); c != std::string::npos) {
                    const std::string length = name.substr(c + 1);
                    char* end = nullptr;
                    rc.duration_beats = std::strtod(length.c_str(), &end);
                    if (length.empty() || *end != '\0' || !std::isfinite(rc.duration_beats) || rc.duration_beats <= 0.0) throw bad("has a length that is not a number of beats");
                    name.resize(c);
                }
                if (const size_t c = name.find('/'); c != std::string::npos) { bass = name.substr(c + 1); name.resize(c); }
                size_t head = 1;
                while (head < name.size() && (name[head] == '#' || name[head] == 'b')) ++head;
                PitchClass pc;
                if (!parse_pitch_class(name.substr(0, head), pc)) throw bad("is not a chord");

                static const std::pair<const char*, ChordQuality> endings[] = {
                    { "", ChordQuality::Major }, { "maj", ChordQuality::Major }, { "m", ChordQuality::Minor }, { "min", ChordQuality::Minor },
                    { "dim", ChordQuality::Diminished }, { "aug", ChordQuality::Augmented }, { "+", ChordQuality::Augmented },
                    { "sus2", ChordQuality::Sus2 }, { "sus4", ChordQuality::Sus4 }, { "sus", ChordQuality::Sus4 },
                    { "maj7", ChordQuality::Major7 }, { "M7", ChordQuality::Major7 }, { "m7", ChordQuality::Minor7 }, { "min7", ChordQuality::Minor7 },
                    { "7", ChordQuality::Dominant7 }, { "m7b5", ChordQuality::HalfDim7 }, { "dim7", ChordQuality::Dim7 }, { "mMaj7", ChordQuality::MinMaj7 },
                    { "add9", ChordQuality::Add9 }, { "maj9", ChordQuality::Maj9 }, { "m9", ChordQuality::Min9 }, { "9", ChordQuality::Dom9 }, { "5", ChordQuality::Power5 },
                };
                const auto* found = std::find_if(std::begin(endings), std::end(endings), [&](const auto& e) { return name.compare(head, std::string::npos, e.first) == 0; });
                if (found == std::end(endings)) throw bad("has an ending Wauvio does not know");
                rc.quality = found->second;

                // The root as a step of the key, with a flat or sharp where the key does not have it
                const int target = static_cast<int>(pc);
                bool placed = false;
                for (int off : { 0, -1, 1, -2 }) {
                    for (int d = 0; d < 7 && !placed; ++d) {
                        rc.degree = d; rc.accidental = off;
                        placed = resolve_chord(rc, key).root_pc == target;
                    }
                    if (placed) break;
                }
                if (!bass.empty()) {
                    PitchClass low;
                    if (!parse_pitch_class(bass, low)) throw bad("has a bass that is not a note");
                    const std::vector<int>& tones = chord_intervals(rc.quality);
                    size_t k = 0;
                    while (k < tones.size() && k < 4 && wrap_pc(target + tones[k]) != static_cast<int>(low)) ++k;
                    if (k == tones.size() || k == 4) throw bad("needs a bass note that belongs to the chord");
                    rc.inversion = static_cast<int>(k);
                }
                out.chords.push_back(rc);
            }
            if (out.chords.empty()) throw ComposeError("chords: nothing to read");
            return out;
        }

        /// The opening of the tune as a motif, for sections that develop it instead of repeating it.
        inline Motif motif_from_tune(const HumTune& tune, double beats = 0.0) {
            Motif m;
            m.name = "Hummed motif";
            if (tune.empty()) return m;
            if (beats <= 0.0) beats = tune.meter.bar_beats();
            const double from = std::floor(tune.notes.front().beat + 1e-6);
            double at = from;
            std::vector<int> steps;
            for (const TuneNote& n : tune.notes) {
                if (n.beat >= from + beats - 1e-6) break;
                if (n.beat > at + 1e-6) { MotifNote r; r.is_rest = true; r.duration_beats = n.beat - at; m.notes.push_back(r); }
                MotifNote x;
                x.step = tune.key.midi_to_step(n.midi, 4);
                x.duration_beats = std::min(n.beats, from + beats - n.beat);
                steps.push_back(x.step);
                m.notes.push_back(x);
                at = n.beat + x.duration_beats;
            }
            if (at < from + beats - 1e-6) { MotifNote r; r.is_rest = true; r.duration_beats = from + beats - at; m.notes.push_back(r); }
            std::sort(steps.begin(), steps.end());
            const int octave = 7 * static_cast<int>(std::floor(steps[steps.size() / 2] / 7.0));   // near the tonic, in any octave
            for (MotifNote& n : m.notes) if (!n.is_rest) n.step -= octave;
            return m;
        }

    }
}
