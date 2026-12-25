#pragma once

#include "../ext/core/core.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <vector>

// How written notes are played: strums, arpeggios, guitar chord shapes and grooves for .wscore.

namespace wauvio {
    namespace score {

        /// How chords are played: `strum D.DU.UDU`, `strum 40ms up`, `arp updown 16 oct=2`.
        struct ChordStyle {
            enum class Kind { Strum, Arp };
            enum class Direction { Down, Up, Alternate };

            Kind        kind       = Kind::Strum;
            double      step_beats = 0.5;                  ///< length of one stroke or arpeggio note

            // strum
            double      spread_ms  = 30.0;                 ///< from the first string to the last
            Direction   direction  = Direction::Down;
            std::string pattern;                           ///< strokes, one per step: D U loud, d u soft, x muted, `.` none; empty = one stroke per chord
            double      from_beat  = 0.0;                  ///< beat the pattern is counted from

            // arp
            std::string order      = "up";                 ///< up, down, updown, downup, random, written, or steps such as `1323` and `(14)232`
            int         octaves    = 1;
            double      gate       = 1.0;
            bool        ring       = false;                ///< notes sound on until the chord ends
            uint64_t    seed       = 1;

            /// Beats after which a strum starts over.
            double cycle_beats() const noexcept { return step_beats * static_cast<double>(pattern.empty() ? 2 : pattern.size()); }

            /// Same playing, counted from the same place.
            bool same_as(const ChordStyle& o) const {
                if (kind != o.kind || step_beats != o.step_beats) return false;
                if (kind == Kind::Arp) return order == o.order && octaves == o.octaves && gate == o.gate && ring == o.ring && seed == o.seed;
                if (spread_ms != o.spread_ms || direction != o.direction || pattern != o.pattern) return false;
                if (pattern.empty() && direction != Direction::Alternate) return true;
                return std::fabs(std::remainder(from_beat - o.from_beat, cycle_beats())) < 1e-6;
            }
        };

        /// How a player places notes around the beat: `groove laidback`, `groove swing=58 snare=12 loose=4`.
        struct Groove {
            std::string           name;                    ///< built-in name, or empty
            double                amount     = 1.0;        ///< 0 = straight, 1 = as described, up to 2
            double                swing      = 50.0;       ///< percent of an eighth note the first of two 16ths takes: 50 = straight, 66 = triplet
            double                swing8     = 50.0;       ///< the same for eighths; takes the place of the score's `swing`
            double                step_beats = 0.25;       ///< length of a step of `timing` and `level`, counted from the start of the bar
            std::vector<double>   timing_ms;               ///< by step, >0 = late
            std::vector<double>   level;                   ///< by step, 1 = as written
            double                late_ms    = 0.0;        ///< everything this much later (<0 = earlier)
            std::map<int, double> drum_ms;                 ///< later by drum note, on top of the rest
            double                loose_ms   = 0.0;        ///< every note up to this much early or late
            double                loose_level = 0.0;       ///< every note up to this much louder or softer

            /// Where a beat falls with the swing. Triplets and other notes between the 32nds stay where they are.
            double swung(double beat) const noexcept {
                if (std::fabs(beat * 8.0 - std::round(beat * 8.0)) > 1e-3) return beat;
                return bend(bend(beat, 0.5, swing), 1.0, swing8);
            }
            bool has_swing8() const noexcept { return swing8 != 50.0; }

        private:
            double bend(double beat, double pair, double percent) const noexcept {
                const double p = 0.5 + (std::clamp(percent, 25.0, 85.0) / 100.0 - 0.5) * std::clamp(amount, 0.0, 1.0);
                if (p == 0.5) return beat;
                const double start = std::floor(beat / pair + 1e-6) * pair;
                const double x = std::max(0.0, (beat - start) / pair);
                return start + pair * (x < 0.5 ? x * 2.0 * p : p + (x - 0.5) * 2.0 * (1.0 - p));
            }
        };

        namespace feel_detail {

            /// -1..1, always the same for the same note of the same track.
            inline double steady_random(const std::string& track, double beat, int salt) noexcept {
                uint64_t h = 1469598103934665603ull;
                const auto add = [&](uint64_t v) { h = (h ^ v) * 1099511628211ull; };
                for (unsigned char c : track) add(c);
                add(static_cast<uint64_t>(std::llround(beat * 960.0)));
                add(static_cast<uint64_t>(static_cast<int64_t>(salt)) + 0x9E37u);
                h ^= h >> 33; h *= 0xff51afd7ed558ccdull; h ^= h >> 33; h *= 0xc4ceb9fe1a85ec53ull; h ^= h >> 33;
                const double a = static_cast<double>(h & 0xffffffffu) / 4294967295.0, b = static_cast<double>(h >> 32) / 4294967295.0;
                return a + b - 1.0;   // small deviations more often than large ones
            }

            /// Notes of each arpeggio step of a cycle, as positions in `chord` with octaves added.
            inline std::vector<std::vector<int>> arp_steps(const ChordStyle& style, std::vector<int> chord) {
                std::vector<std::vector<int>> out;
                if (style.order != "written") {
                    std::sort(chord.begin(), chord.end());
                    chord.erase(std::unique(chord.begin(), chord.end()), chord.end());
                }
                if (chord.empty()) return out;
                if (style.order.find_first_not_of("123456789.()") == std::string::npos) {   // `1323`: positions from the lowest note
                    bool together = false;
                    for (char c : style.order) {
                        if (c == '(') { together = true; out.push_back({}); continue; }
                        if (c == ')') { together = false; continue; }
                        if (!together) out.push_back({});
                        if (c == '.') continue;
                        const size_t k = static_cast<size_t>(c - '1');
                        out.back().push_back(chord[k % chord.size()] + 12 * static_cast<int>(k / chord.size()));
                    }
                    return out;
                }
                std::vector<int> up;
                for (int o = 0; o < style.octaves; ++o)
                    for (int m : chord) up.push_back(m + 12 * o);
                std::vector<int> line = up;
                if (style.order == "down" || style.order == "downup") std::reverse(line.begin(), line.end());
                if (style.order == "updown" || style.order == "downup")
                    for (size_t k = up.size() - 1; k-- > 1;) line.push_back(line[k]);
                for (int m : line) out.push_back({ m });
                return out;
            }

        } // namespace feel_detail

        /// Built-in grooves by name; `mpc50` to `mpc75` are 16th-note swing of that many percent.
        inline const std::vector<std::string>& groove_names() {
            static const std::vector<std::string> names = { "human", "laidback", "push", "shuffle", "funk", "lofi", "mpc50..mpc75" };
            return names;
        }

        inline bool find_groove(const std::string& name, Groove& out) {
            Groove g;
            g.name = name;
            const auto drums = [&](std::initializer_list<int> notes, double ms) { for (int n : notes) g.drum_ms[n] = ms; };
            const std::initializer_list<int> kick = { 35, 36 }, backbeat = { 37, 38, 39, 40 }, hats = { 42, 44, 46, 51, 53, 54, 59, 69, 70 };
            if (name == "human") {
                g.loose_ms = 7.0;  g.loose_level = 0.08;
            } else if (name == "laidback") {          // the snare drags, the kick holds the time
                g.late_ms = 12.0;  g.loose_ms = 4.0;  g.loose_level = 0.05;
                drums(kick, -12.0); drums(backbeat, 6.0); drums(hats, -6.0);
            } else if (name == "push") {
                g.late_ms = -9.0;  g.loose_ms = 3.0;  g.loose_level = 0.05;
                drums(kick, 9.0);  drums(backbeat, 2.0);
            } else if (name == "shuffle") {
                g.swing8 = 65.0;   g.loose_ms = 3.0;  g.loose_level = 0.05;
                g.step_beats = 0.5; g.level = { 1.0, 0.78 };
            } else if (name == "funk") {
                g.swing = 54.0;    g.loose_ms = 3.0;  g.loose_level = 0.05;
                g.level = { 1.0, 0.72, 0.88, 0.76 };
                drums(backbeat, 5.0);
            } else if (name == "lofi") {              // late snare, swung hats, nothing quite on the grid
                g.swing = 59.0;    g.late_ms = 8.0;   g.loose_ms = 7.0;  g.loose_level = 0.1;
                g.level = { 1.0, 0.8, 0.92, 0.8 };
                drums(kick, -6.0); drums(backbeat, 12.0);
            } else if (name.size() == 5 && name.compare(0, 3, "mpc") == 0 && name >= "mpc50" && name <= "mpc75" && name[4] >= '0' && name[4] <= '9') {
                g.swing = (name[3] - '0') * 10.0 + (name[4] - '0');
            } else {
                return false;
            }
            out = std::move(g);
            return true;
        }

        /// Frets of a chord on a guitar in standard tuning, low E first; -1 = not played.
        using GuitarShape = std::array<int, 6>;
        inline constexpr std::array<int, 6> kGuitarStrings = { 40, 45, 50, 55, 59, 64 };

        /// The shape a guitarist would most likely pick for these notes. The first one is the bass.
        /// Returns false when the hand can't reach it.
        inline bool guitar_shape(const std::vector<int>& chord, GuitarShape& out) {
            if (chord.empty()) return false;
            const auto pc = [](int m) { return ((m % 12) + 12) % 12; };
            const int bass = pc(chord[0]);
            std::set<int> tones;
            for (int m : chord) tones.insert(pc(m));

            if (tones.size() == 2) {                     // power chord: root, fifth and octave, nothing else rings
                int lowest = 99;
                for (size_t s = 0; s < 3; ++s) {
                    const int fret = pc(bass - kGuitarStrings[s]);
                    if (fret >= lowest) continue;
                    const int root = kGuitarStrings[s] + fret;
                    GuitarShape shape;
                    shape.fill(-1);
                    shape[s]     = fret;
                    shape[s + 1] = root + (tones.count(pc(bass + 7)) ? 7 : 5) - kGuitarStrings[s + 1];
                    shape[s + 2] = root + 12 - kGuitarStrings[s + 2];
                    if (std::min(shape[s + 1], shape[s + 2]) < 0) continue;
                    lowest = fret;
                    out = shape;
                }
                return lowest < 99;
            }

            // Shapes everybody knows: open ones first, then those that move up the neck.
            const auto fits = [&](const GuitarShape& shape) {
                std::set<int> heard;
                int lowest = -1;
                for (size_t s = 0; s < 6; ++s) {
                    if (shape[s] < 0) continue;
                    const int m = pc(kGuitarStrings[s] + shape[s]);
                    if (lowest < 0) lowest = m;
                    heard.insert(m);
                }
                if (tones.size() >= 4 && tones.count(pc(bass + 7))) heard.insert(pc(bass + 7));   // often left out
                return lowest == bass && heard == tones;
            };
            const auto read = [](const char* frets, int up) {
                GuitarShape shape;
                for (size_t s = 0; s < 6; ++s) shape[s] = frets[s] == 'x' ? -1 : frets[s] - '0' + up;
                return shape;
            };
            static constexpr const char* kOpen[] = {
                "x32010", "xx0232", "022100", "320003", "x02220", "x02210", "022000", "xx0231",
                "xx0212", "320001", "x32310", "020100", "x02020", "x21202", "x02010", "020000", "xx0211",
                "x32000", "xx0222", "xx3210", "320002", "x02120", "021100",
                "xx0233", "x02230", "022200", "xx0230", "x02200", "x32030", "024100", "024000",
                "x32210", "xx0202", "022120", "320000", "x02222", "x02212", "xx0201", "022020",
                "020102", "020002", "x05500", "020131", "320203", "200232", "x20003", "332010", "x02232", "302210", "x32110"
            };
            for (const char* frets : kOpen)
                if (const GuitarShape shape = read(frets, 0); fits(shape)) { out = shape; return true; }
            static constexpr const char* kMovable[] = {
                "133211", "133111", "131211", "131111", "132211", "133311", "x13331", "x13321", "x13131", "x13121", "x13231",
                "x13341", "x13311", "x13333", "x1232x", "x1212x", "1x110x", "x2313x", "x2122x", "x2022x", "x2132x", "x2123x", "x2121x", "x21223"
            };
            for (int up = 0; up < 9; ++up)
                for (const char* frets : kMovable)
                    if (const GuitarShape shape = read(frets, up); fits(shape)) { out = shape; return true; }

            // Anything else is worked out. The fifth can be left out of four-note chords and larger ones.
            int root = bass;
            if (chord.size() > 1 && chord[1] - chord[0] > 0 && !tones.count(pc(bass + 3)) && !tones.count(pc(bass + 4)) && !tones.count(pc(bass + 2)) && !tones.count(pc(bass + 5))) root = pc(chord[1]);
            const int spare = tones.size() >= 4 && pc(root + 7) != bass ? pc(root + 7) : -1;

            double best = 1e9;
            GuitarShape shape;
            for (int low = 1; low <= 10; ++low) {        // the index finger's fret
                for (int first = 0; first < 4; ++first) {
                    shape.fill(-1);
                    const auto rate = [&]() {
                        std::set<int> heard;
                        int fretted = 0, above = 0, open = 0, highest = 0, at_low = -1, muted_inside = 0;
                        for (int s = first; s < 6; ++s) {
                            const int f = shape[static_cast<size_t>(s)];
                            if (f < 0) { ++muted_inside; continue; }
                            heard.insert(pc(kGuitarStrings[static_cast<size_t>(s)] + f));
                            highest = std::max(highest, f);
                            if (f == 0) { ++open; continue; }
                            ++fretted;
                            if (f > low) ++above;
                            else if (at_low < 0) at_low = s;
                        }
                        if (fretted > 0 && at_low < 0) return;       // the same shape is found further up
                        double cost = 0.0;
                        for (int t : tones)
                            if (!heard.count(t)) { if (t != spare) return; cost += 2.5; }
                        int fingers = fretted;
                        bool barre = false;
                        if (fretted > 4) {                           // the index finger lies across the strings
                            for (int s = at_low; s < 6; ++s) if (shape[static_cast<size_t>(s)] == 0) return;
                            fingers = above + 1;
                            barre = true;
                        }
                        if (fingers > 4) return;
                        if (open > 0 && highest > 3) cost += 3.0;    // open strings far below the hand sound out of place
                        cost += 0.9 * (low - 1) + 0.35 * fingers + (barre ? 1.6 : 0.0) + 0.25 * std::max(0, highest - low - 1);
                        cost += 2.2 * muted_inside + 0.9 * first;
                        if (cost < best - 1e-9) { best = cost; out = shape; }
                    };
                    const auto place = [&](const auto& self, int s) -> void {
                        if (s == 6) { rate(); return; }
                        const size_t k = static_cast<size_t>(s);
                        for (int f = (s == first ? 0 : -1); f <= low + 3; ++f) {
                            if (f > 0 && f < low) continue;
                            if (f >= 0 && !tones.count(pc(kGuitarStrings[k] + f))) continue;
                            if (s == first && pc(kGuitarStrings[k] + f) != bass) continue;
                            shape[k] = f;
                            self(self, s + 1);
                        }
                        shape[k] = -1;
                    };
                    place(place, first);
                }
            }
            return best < 1e9;
        }

        /// The notes of a chord as a guitar plays them, low to high; unchanged when no shape fits.
        inline std::vector<int> guitar_voicing(const std::vector<int>& chord) {
            GuitarShape shape;
            if (!guitar_shape(chord, shape)) return chord;
            std::vector<int> notes;
            for (size_t s = 0; s < 6; ++s) if (shape[s] >= 0) notes.push_back(kGuitarStrings[s] + shape[s]);
            return notes;
        }

    } // namespace score
} // namespace wauvio
