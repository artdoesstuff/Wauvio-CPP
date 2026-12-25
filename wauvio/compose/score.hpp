#pragma once
// A composed or hummed song as a .wscore: text to read, edit and play again.
//
//   auto song = Composer().tune(hum).mood(Mood::Chill).compose();
//   for (auto& w : save_wscore(song, "song.wscore")) puts(w.c_str());      // what the score could not take along
//   wauvio::score::render_to_wav("song.wscore", "song.wav");
//
// Played back unedited, the score has the same notes, timing, levels, instruments and effects as the song. What
// differs is the small variation that modeled instruments give every note they play, the reverb that rings out at the end,
// and with those the peak that sets the volume of the file (about 1 dB at most).

#include "../compose.hpp"
#include "../score/render.hpp"
#include "../score/serializer.hpp"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <map>
#include <memory>
#include <set>
#include <sstream>
#include <string>
#include <typeinfo>
#include <vector>

namespace wauvio {
    namespace compose {

        /// A Yune line to write next to the band.
        struct ScoreVoice {
            std::string name  = "yune";
            std::string voice = "yune";                  ///< voice id or .wvc file
            std::string chain = "pop";
            float       gain  = 1.0f;
            std::vector<score::NoteEvent> notes;         ///< beats from the start of the song; `lyric` holds the words
        };

        struct ScoreExportOptions {
            std::string title;
            std::string author;
            std::vector<ScoreVoice> voices;
            std::vector<std::string> left_out;           ///< anything else the reader should know is missing
        };

        struct ScoreExport {
            std::string text;
            std::vector<std::string> left_out;           ///< what .wscore cannot hold; also written at the top of the score
        };

        namespace score_detail {
            using namespace wauvio::score::interop_detail;
            using score::NoteEvent;
            using wauvio::music::Articulation;
            using wauvio::music::Dynamics;

            /// Takes the rounding of seconds and back out of a beat.
            inline double snap(double beat) {
                const double on = std::round(beat * 48.0) / 48.0;
                return std::fabs(on - beat) < 1e-5 ? on : std::round(beat * 1e6) / 1e6;
            }

            inline std::string rounded(double v, int decimals) {
                const double p = std::pow(10.0, decimals), r = std::round(v * p) / p;
                return number(r == 0.0 ? 0.0 : r);
            }

            /// F, Bb, Eb, Ab and Db major and their relatives are written with flats.
            inline bool uses_flats(const Key& key) {
                const int major = is_minor_scale(key.scale) ? wrap_pc(key.root_pc() + 3) : key.root_pc();
                return major == 5 || major == 10 || major == 3 || major == 8 || major == 1;
            }

            inline std::string pitch(int midi, bool flats) { return pitch_class_name(midi, flats) + std::to_string(midi / 12 - 1); }

            /// A length as note values: 2.5 beats = "2", "8".
            inline std::vector<double> note_values(double beats) {
                static constexpr double kValues[] = { 4.0, 3.0, 2.0, 1.5, 1.0, 0.75, 0.5, 0.375, 0.25, 0.125 };
                if (format_duration_beats(beats).back() != 'b') return { beats };
                std::vector<double> out;
                double left = beats;
                for (double v : kValues)
                    if (left >= v - 1e-9) { out.push_back(v); left -= v; }
                if (std::fabs(left) > 1e-6 || out.size() > 3) return { beats };
                return out;
            }

            /// What a line sets once for all its notes: what the first note has, unless something else is clearly more common.
            template <class T, class Get>
            T most_common(const std::vector<const NoteEvent*>& notes, Get get, T otherwise) {
                if (notes.empty()) return otherwise;
                std::map<T, int> count;
                for (const NoteEvent* n : notes) ++count[get(*n)];
                T best = get(*notes.front());
                int top = 2 * count[best];
                for (const auto& [value, c] : count) if (c > top) { top = c; best = value; }
                return best;
            }

            inline std::string articulation_word(Articulation a) { return a == Articulation::Sustain ? "!sustain" : articulation_token(a); }

            /// One note, tie or rest inside one bar.
            struct Piece { const NoteEvent* note = nullptr; bool tie = false; double beats = 0.0; };
            using Bar = std::vector<Piece>;

            /// The notes that begin in [from, to), cut at the bar lines. `from` is where bar 1 begins.
            inline std::vector<Bar> lay_out(const std::vector<NoteEvent>& notes, double from, double to, double bar) {
                std::vector<Bar> bars;
                double at = 0.0;                                         // beats from `from`
                const auto put = [&](const NoteEvent* note, double beats, double limit) {
                    bool tie = false;
                    while (beats > 1e-6) {
                        const size_t b = static_cast<size_t>(std::floor(at / bar + 1e-6));
                        const double room = static_cast<double>(b + 1) * bar - at;
                        const double here = at + room > limit - 1e-6 ? beats : std::min(beats, room);   // a last note that is still held is not tied into nothing
                        if (bars.size() <= b) bars.resize(b + 1);
                        for (double v : note_values(snap(here))) { bars[b].push_back({ note, tie, v }); tie = note != nullptr; }
                        at = snap(at + here);
                        beats = snap(beats - here);
                    }
                };
                const double length = to - from;
                for (const NoteEvent& n : notes) {
                    if (n.start_beat < from - 1e-6 || n.start_beat >= to - 1e-6) continue;
                    const double start = snap(n.start_beat - from);
                    put(nullptr, snap(start - at), length + bar);
                    put(&n, n.duration_beats, length);
                }
                if (at < length - 1e-6 && !bars.empty()) put(nullptr, snap(std::ceil(at / bar - 1e-6) * bar - at), length + bar);
                return bars;
            }

            inline size_t width(const std::string& s) {                  // kana take two columns
                size_t w = 0;
                for (unsigned char c : s) w += c < 0x80 ? 1 : c >= 0xE0 ? 2 : 0;
                return w;
            }

            /// Bars as lines of notes, with `expr` and `timing` lines under the notes they belong to.
            inline std::string write_bars(const std::vector<Bar>& bars, size_t per_line, bool flats, size_t& widest) {
                struct Cell { std::string note, expr, timing; };
                std::string out;
                bool rows = false;
                for (const Bar& b : bars) for (const Piece& p : b)
                    if (p.note && !p.tie) rows = rows || rounded(p.note->expression, 2) != "1" || p.note->start_shift_ms != 0.0 || p.note->end_shift_ms != 0.0;
                const std::string indent = "        ", margin = rows ? "        " : "";
                Dynamics dyn = Dynamics::mf;
                Articulation art = Articulation::Sustain;
                double gate = 1.0;
                bool first = true, skipped = false;
                widest = 0;
                for (size_t from = 0; from < bars.size(); from += per_line) {
                    const size_t to = std::min(bars.size(), from + per_line);
                    std::vector<const NoteEvent*> begun;
                    bool silent = true;
                    for (size_t b = from; b < to; ++b) for (const Piece& p : bars[b]) {
                        silent = silent && !p.note;
                        if (p.note && !p.tie) begun.push_back(p.note);
                    }
                    if (silent) { skipped = true; continue; }
                    if (skipped) { out += indent + "bar " + std::to_string(from + 1) + "\n"; skipped = false; }
                    if (!begun.empty() && begun.front()->gate != gate) {
                        gate = begun.front()->gate;
                        out += indent + "gate " + rounded(gate, 3) + "\n";
                    }

                    std::vector<Cell> cells;
                    const Dynamics d = most_common<Dynamics>(begun, [](const NoteEvent& n) { return n.dynamics; }, dyn);
                    const Articulation a = most_common<Articulation>(begun, [](const NoteEvent& n) { return n.articulation; }, art);
                    if (d != dyn || first) cells.push_back({ dynamics_token(d), "", "" });
                    if (a != art) cells.push_back({ articulation_word(a), "", "" });
                    dyn = d; art = a; first = false;
                    double length = 0.0;
                    bool any_expr = false, any_timing = false;
                    for (size_t b = from; b < to; ++b) {
                        if (b > from) cells.push_back({ "|", "", "" });
                        for (const Piece& p : bars[b]) {
                            Cell c;
                            if (!p.note) c.note = "r";
                            else if (p.tie) c.note = "-";
                            else {
                                const NoteEvent& n = *p.note;
                                if (n.is_chord()) {
                                    for (int m : n.midi_notes) c.note += (c.note.empty() ? "(" : " ") + pitch(m, flats);
                                    c.note += ")";
                                } else c.note = (n.glide_from_midi >= 0 ? pitch(n.glide_from_midi, flats) + "~" : "") + pitch(n.midi_notes[0], flats);
                                if (!n.lyric.empty()) c.note += ":" + n.lyric;
                            }
                            if (std::fabs(p.beats - length) > 1e-9) { c.note += "/" + format_duration_beats(p.beats); length = p.beats; }
                            if (p.note && !p.tie) {
                                const NoteEvent& n = *p.note;
                                if (n.dynamics != dyn)     c.note += dynamics_token(n.dynamics);
                                if (n.articulation != art) c.note += articulation_word(n.articulation);
                                if (n.pan != 0.0)          c.note += " pan=" + rounded(n.pan, 3);
                                c.expr = rounded(n.expression, 2);
                                c.timing = rounded(n.start_shift_ms, 0);
                                if (n.end_shift_ms != 0.0) c.timing += ":" + rounded(n.end_shift_ms, 0);
                                any_expr = any_expr || c.expr != "1";
                                any_timing = any_timing || c.timing != "0";
                            }
                            cells.push_back(std::move(c));
                        }
                    }

                    std::string notes = margin, expr = "expr    ", timing = "timing  ";
                    for (const Cell& c : cells) {
                        size_t w = width(c.note);
                        if (any_expr)   w = std::max(w, c.expr.size());
                        if (any_timing) w = std::max(w, c.timing.size());
                        if (!any_expr && !any_timing) w = 0;             // nothing to line up
                        const auto add = [&](std::string& line, const std::string& s) { line += s + std::string(w > width(s) ? w - width(s) : 0, ' ') + " "; };
                        add(notes, c.note); add(expr, c.expr); add(timing, c.timing);
                    }
                    for (std::string* line : { &notes, &expr, &timing }) {
                        while (!line->empty() && line->back() == ' ') line->pop_back();
                        if ((line == &expr && !any_expr) || (line == &timing && !any_timing)) continue;
                        out += indent + *line + "\n";
                        widest = std::max(widest, width(*line));
                    }
                }
                return out;
            }

            inline std::string write_notes(const std::vector<NoteEvent>& notes, double from, double to, double bar, bool flats) {
                const std::vector<Bar> bars = lay_out(notes, from, to, bar);
                std::string text;
                for (size_t per_line : { 4, 2, 1 }) {
                    size_t widest = 0;
                    text = write_bars(bars, per_line, flats, widest);
                    if (widest <= 100) break;
                }
                return text;
            }

            /// One bar of drums as grid lines, or one hit at a time if they are on no grid.
            inline std::string write_drum_bar(const std::vector<NoteEvent>& hits, double bar_start, double bar, bool name_step) {
                std::vector<double> onsets;
                for (const NoteEvent& h : hits) onsets.push_back(h.start_beat - bar_start);
                const DrumStep step = find_drum_step(onsets, bar);
                const auto letter = [](Dynamics d) { return d == Dynamics::ff ? 'X' : d == Dynamics::p ? 'o' : d == Dynamics::pp ? 'g' : 'x'; };
                const auto own_dyn = [&](Dynamics d) { return letter(d) == 'x' && d != Dynamics::mf ? dynamics_token(d) : std::string(); };
                std::ostringstream o;
                if (step.beats <= 0.0) return {};
                if (name_step) o << "step " << step.token << "\n";
                const size_t steps = static_cast<size_t>(std::llround(bar / step.beats)), per_beat = static_cast<size_t>(std::max(1LL, std::llround(1.0 / step.beats)));
                std::map<int, std::map<std::string, std::string>> lanes;   // piece -> @dyn -> grid
                for (size_t h = 0; h < hits.size(); ++h) {
                    auto& own = lanes[hits[h].midi_notes[0]];
                    const Dynamics d = hits[h].dynamics;
                    // letters with a level of their own go along with any lane
                    std::string& grid = letter(d) == 'x' || own.empty() ? own[own_dyn(d)] : own.begin()->second;
                    if (grid.empty()) grid.assign(steps, '.');
                    grid[std::min(steps - 1, static_cast<size_t>(std::llround(std::max(0.0, onsets[h]) / step.beats)))] = letter(d);
                }
                size_t dyn_width = 0;
                for (const auto& [piece, own] : lanes) for (const auto& [dyn, grid] : own) dyn_width = std::max(dyn_width, dyn.size());
                for (const auto& [piece, own] : lanes)
                    for (const auto& [dyn, grid] : own) {
                        o << std::left << std::setw(6) << drum_name(piece);
                        if (dyn_width) o << std::setw(static_cast<int>(dyn_width) + 1) << dyn;
                        for (size_t k = 0; k < grid.size(); ++k) o << (k && k % per_beat == 0 ? " " : "") << grid[k];
                        o << "\n";
                    }
                return o.str();
            }

            inline std::string indented(const std::string& text, const std::string& by) {
                std::string out;
                std::istringstream in(text);
                for (std::string line; std::getline(in, line);) out += by + line + "\n";
                return out;
            }

            inline bool same_text(const wauvio::music::Instrument& a, const wauvio::music::Instrument& b) {
                using wauvio::music::ModeledInstrument;
                const auto* x = dynamic_cast<const ModeledInstrument*>(&a);
                const auto* y = dynamic_cast<const ModeledInstrument*>(&b);
                if (!x || !y) return !x && !y;
                auto p = wauvio::music::winst::from_instrument(*x), q = wauvio::music::winst::from_instrument(*y);
                p.gain = q.gain = 1.0f;
                p.pan = q.pan = 0.0f;
                return wauvio::music::winst::to_text(p) == wauvio::music::winst::to_text(q);
            }

            /// Same sound apart from gain and pan, as far as an instrument lets itself be compared.
            inline bool same_sound(const wauvio::music::Instrument& a, const wauvio::music::Instrument& b) {
                return typeid(a) == typeid(b) && a.has_fx_chain() == b.has_fx_chain() &&
                       a.reverb_on == b.reverb_on && a.reverb_fx.room_size == b.reverb_fx.room_size && a.reverb_fx.wet == b.reverb_fx.wet && a.reverb_fx.damping == b.reverb_fx.damping &&
                       a.chorus_on == b.chorus_on && a.chorus_fx.rate_hz == b.chorus_fx.rate_hz && a.chorus_fx.depth_ms == b.chorus_fx.depth_ms && a.chorus_fx.wet == b.chorus_fx.wet &&
                       a.delay_on == b.delay_on && a.delay_fx.time_ms == b.delay_fx.time_ms && a.delay_fx.feedback == b.delay_fx.feedback && a.delay_fx.wet == b.delay_fx.wet &&
                       a.eq_on == b.eq_on && a.distortion_on == b.distortion_on && a.distortion_drive == b.distortion_drive && same_text(a, b);
            }

            /// The name a score finds this instrument or kit by, or "" if it is not one of the registered ones.
            template <class Thing, class Entries, class Find>
            std::string registered_name(const Thing& thing, const Entries& entries, Find find) {
                const auto fits = [&](const auto& e) {
                    if (!e.factory) return false;
                    const auto made = e.factory();
                    return made && typeid(*made) == typeid(thing) && made->name == thing.name;
                };
                const auto name_of = [](const auto& e) { return e.class_name.empty() ? e.id : e.class_name; };
                if (const auto* e = find(thing.name); e && fits(*e)) return name_of(*e);
                for (const auto& e : entries) if (fits(e)) return name_of(e);
                return "";
            }

            struct Part {
                score::TrackDef def;                                     // name, kind, source, gain, pan, notes
                std::shared_ptr<wauvio::music::DrumKit> kit;
                std::string options;                                     // written after the gain
            };

            struct Stretch { std::string name, title, chords; double from = 0.0, to = 0.0; };   // a section, in beats

            inline std::string chord_line(const std::vector<ChordSymbol>& chords, double bar, bool flats) {
                std::string out;
                double at = 0.0;
                for (const ChordSymbol& c : chords) {
                    if (at > 0.0) out += std::fmod(at + 1e-6, bar) < 1e-3 ? " | " : " ";
                    out += std::string(pitch_class_name(c.root_pc, flats)) + quality_suffix(c.quality);
                    if (wrap_pc(c.bass_pc) != wrap_pc(c.root_pc)) out += std::string("/") + pitch_class_name(c.bass_pc, flats);
                    at += c.duration_beats;
                }
                return out;
            }

        } // namespace score_detail

        /// Writes the song as .wscore text, section by section.
        inline ScoreExport to_wscore(const ComposedSong& song, const ScoreExportOptions& opt = {}) {
            using namespace score_detail;
            ScoreExport out;
            out.left_out = opt.left_out;
            const ComposeConfig& cfg = song.config;
            const auto& arr = song.arrangement;
            const double bpm = std::max(20.0, cfg.bpm), spb = 60.0 / bpm, bar = cfg.meter.bar_beats();
            if (bpm > 400.0) throw ComposeError("save_wscore: a score goes up to 400 bpm; halve the tempo and the note lengths");
            const bool flats = uses_flats(cfg.key);
            auto& reg = wauvio::instruments::ensure_builtin_instruments_registered();

            wauvio::music::genre::GenrePresetPtr genre = cfg.genre.empty() ? nullptr : wauvio::music::genre::find(cfg.genre);
            const std::string genre_name = genre ? genre->name : "";
            if (genre) genre = wauvio::music::genre::scaled(genre, cfg.genre_strength);

            // ---- the band
            std::vector<Part> parts;
            const auto unique_name = [&](const std::string& wanted, const std::string& fallback) {
                const std::string base = score::detail::lower_ascii(sanitize_ident(wanted, fallback));
                std::string name = base;
                for (int k = 2; std::any_of(parts.begin(), parts.end(), [&](const Part& p) { return p.def.name == name; }); ++k) name = base + "_" + std::to_string(k);
                return name;
            };
            for (size_t ti = 0; ti < arr.track_count(); ++ti) {
                const wauvio::music::Track& t = arr.track_at(ti);
                const wauvio::music::Instrument* in = t.instrument();
                const std::string label = t.name.empty() ? (in ? in->name : "track") : t.name;
                if (!in) continue;
                if (dynamic_cast<const wauvio::music::StaticAudioInstrument*>(in)) {
                    out.left_out.push_back("the audio clip \"" + label + "\": a score holds notes, not recordings");
                    continue;
                }

                std::vector<NoteEvent> notes;
                std::vector<double> on, off;                             // seconds
                const std::vector<double> onsets = t.entry_onsets();
                bool bends = false, wheel = false;
                for (size_t i = 0; i < t.entry_count(); ++i) {
                    NoteEvent ev;
                    double length = 0.0;
                    if (t.entry_is_chord(i)) {
                        const auto& c = t.entry_chord(i);
                        if (c.midi_notes.empty()) continue;
                        ev.midi_notes = c.midi_notes; ev.dynamics = c.dynamics; ev.articulation = c.articulation;
                        length = c.duration;
                    } else {
                        const auto& n = t.entry_note(i);
                        if (n.is_rest()) continue;
                        ev.midi_notes = { n.midi_note }; ev.dynamics = n.dynamics; ev.articulation = n.articulation;
                        ev.expression = n.expression; ev.pan = n.pan; ev.glide_from_midi = n.glide_from_midi;
                        length = n.duration;
                        bends = bends || n.pitch_bend_semitones != 0.0 || !n.pitch_bend_curve.empty() || (n.glide_from_midi >= 0 && n.glide_time != 0.08);
                        wheel = wheel || n.mod_wheel != 0.0 || n.aftertouch != 0.0;
                    }
                    on.push_back(std::max(0.0, arr.start_time_at(ti)) + onsets[i]);
                    off.push_back(on.back() + length);
                    notes.push_back(std::move(ev));
                }
                if (notes.empty()) continue;
                if (bends) out.left_out.push_back(label + ": pitch bends and glide times, the notes are kept");
                if (wheel) out.left_out.push_back(label + ": mod wheel and aftertouch");

                // On paper every note stands where it was written; what the genre's feel does to it goes into `timing` and `gate`.
                const bool felt = genre && ti < song.written.size() && song.written[ti].size() == notes.size();
                const auto role = ti == 2 ? wauvio::music::genre::Role::Bass : wauvio::music::genre::Role::Melodic;
                for (size_t i = 0; i < notes.size(); ++i) {
                    const double start = felt ? song.written[ti][i].start : on[i], length = felt ? song.written[ti][i].duration : off[i] - on[i];
                    notes[i].start_beat = snap(start / spb);
                    notes[i].duration_beats = std::max(1e-3, snap(length / spb));
                    if (!felt) continue;
                    notes[i].start_shift_ms = std::round((on[i] - start) * 1000.0);
                    if (!notes[i].is_chord()) notes[i].gate = std::clamp(std::round(genre->profile_for(role).gate_ratio * 1000.0) / 1000.0, 0.01, 1.0);
                }

                Part part;
                if (const auto* drums = dynamic_cast<const DrumKitInstrument*>(in); drums && drums->kit) {
                    // Kick, snare, hats and crash are tracks of their own in the song and one drummer in the score.
                    const float gain = arr.gain_at(ti);
                    Part* same = nullptr;
                    for (Part& p : parts) {
                        if (p.kit != drums->kit) continue;
                        const bool free = std::all_of(notes.begin(), notes.end(), [&](const NoteEvent& n) {
                            const auto l = p.def.drum_levels.find(n.midi_notes[0]);
                            return l == p.def.drum_levels.end() || l->second == gain;
                        });
                        if (free) { same = &p; break; }
                    }
                    if (!same) {
                        part.kit = drums->kit;
                        part.def.kind = score::TrackKind::Drums;
                        part.def.name = unique_name("kit", "kit");
                        part.def.source = registered_name(*drums->kit, reg.all_kits(), [&](const std::string& n) { return reg.find_drum_kit(n); });
                        if (part.def.source.empty()) {
                            part.def.source = "StudioKit";
                            out.left_out.push_back("the drum kit \"" + drums->kit->name + "\", which is not a built-in one; StudioKit plays instead");
                        }
                        parts.push_back(std::move(part));
                        same = &parts.back();
                    }
                    bool loud = false;
                    for (NoteEvent& n : notes) {
                        loud = loud || n.expression != 1.0;
                        same->def.drum_levels[n.midi_notes[0]] = gain;
                        same->def.events.push_back(std::move(n));
                    }
                    if (loud) out.left_out.push_back(label + ": the expression of single drum hits");
                    continue;
                }

                part.def.name = unique_name(label, "track");
                part.def.gain = arr.gain_at(ti);
                part.def.source = registered_name(*in, reg.all_instruments(), [&](const std::string& n) { return reg.find_instrument(n); });
                const bool styled = genre && ti < 3;                     // the Composer leaves the counter-melody alone
                if (part.def.source.empty()) {
                    part.def.source = "AcousticGrandPiano";
                    out.left_out.push_back(label + ": the instrument \"" + in->name + "\", which is not a built-in one; a piano plays instead");
                } else {
                    const auto plain = reg.create_instrument(part.def.source);
                    if (styled) wauvio::music::genre::style_instrument(*plain, *genre, role);
                    if (plain->gain > 0.0f) part.def.gain *= in->gain / plain->gain;
                    if (in->pan != plain->pan) part.def.pan = in->pan;
                    if (!same_sound(*in, *plain))
                        out.left_out.push_back(label + ": the changes made to " + part.def.source + " in C++ (its sound or its own effects); the standard one plays");
                }
                if (genre && !styled) part.options += " genre=off";

                part.def.events = std::move(notes);
                if (felt) {                                              // releases that the notes around them do not explain
                    score::Score feel;
                    feel.tempo = bpm;
                    const auto times = feel.note_times(part.def);
                    for (size_t i = 0; i < times.size(); ++i)
                        if (const double ms = std::round((off[i] - times[i].off) * 1000.0); std::fabs(ms) >= 5.0) part.def.events[i].end_shift_ms = ms;
                }
                parts.push_back(std::move(part));
            }
            for (Part& p : parts) {
                if (p.def.kind != score::TrackKind::Drums) continue;
                std::stable_sort(p.def.events.begin(), p.def.events.end(), [](const NoteEvent& a, const NoteEvent& b) { return a.start_beat < b.start_beat; });
                p.def.gain = 0.0f;
                for (const auto& [piece, level] : p.def.drum_levels) p.def.gain = std::max(p.def.gain, level);
                if (p.def.gain > 0.0f) for (auto& [piece, level] : p.def.drum_levels) level /= p.def.gain;
            }
            for (const ScoreVoice& v : opt.voices) {
                Part p;
                p.def.kind = score::TrackKind::Vocal;
                p.def.name = unique_name(v.name, "voice");
                p.def.source = v.voice;
                p.def.gain = v.gain;
                p.def.events = v.notes;
                for (NoteEvent& n : p.def.events) { n.start_beat = snap(n.start_beat); n.duration_beats = std::max(1e-3, snap(n.duration_beats)); }
                if (!v.chain.empty()) p.options = " chain=" + word(v.chain);
                parts.push_back(std::move(p));
            }
            if (arr.has_master_fx()) out.left_out.push_back("the effects added with add_master_fx()");

            // ---- the sections
            std::vector<Stretch> stretches;
            const auto add_stretch = [&](const std::string& title, double from, double to, const std::string& chords) {
                stretches.push_back({ score::detail::lower_ascii(sanitize_ident(title, "section")), title, chords, from, to });
            };
            if (!song.sections.empty() && song.sections.front().start_sec > 1e-6) add_stretch("Pickup", 0.0, snap(song.sections.front().start_sec / spb), "");
            for (const ComposedSection& s : song.sections) {
                const double from = snap(s.start_sec / spb);
                add_stretch(s.spec.name.empty() ? section_role_name(s.spec.role) : s.spec.name, from, snap(from + s.duration_sec / spb), chord_line(s.chords, bar, flats));
            }
            double last = 0.0;
            for (const Part& p : parts) for (const NoteEvent& n : p.def.events) last = std::max(last, n.start_beat);
            if (stretches.empty() || last >= stretches.back().to - 1e-6) {   // tracks added by hand that go on for longer
                const double from = stretches.empty() ? 0.0 : stretches.back().to;
                add_stretch(stretches.empty() ? "Song" : "End", from, from + (std::floor((last - from) / bar + 1e-6) + 1.0) * bar, "");
            }

            // ---- drum bars; the ones that come back become patterns. The crash is kept apart, or the first bar would never match.
            struct DrumBar { std::string beat, crash; std::vector<NoteEvent> loose; };
            const auto drum_bar = [&](const Part& p, double from, double to, bool name_step) {
                DrumBar b;
                std::vector<NoteEvent> beat, crash;
                for (const NoteEvent& n : p.def.events)
                    if (n.start_beat >= from - 1e-6 && n.start_beat < to - 1e-6) (n.midi_notes[0] == 49 ? crash : beat).push_back(n);
                if (!beat.empty())  b.beat = write_drum_bar(beat, from, bar, name_step);
                if (!crash.empty()) b.crash = write_drum_bar(crash, from, bar, name_step);
                if (!beat.empty() && b.beat.empty())   b.loose = beat;
                if (!crash.empty() && b.crash.empty()) b.loose.insert(b.loose.end(), crash.begin(), crash.end());
                return b;
            };
            bool name_step = false;                                      // sixteenths need no `step` line
            for (const Part& p : parts) if (p.kit) for (const NoteEvent& n : p.def.events)
                for (const Stretch& s : stretches)
                    if (n.start_beat >= s.from - 1e-6 && n.start_beat < s.to - 1e-6)
                        name_step = name_step || std::fabs((n.start_beat - s.from) * 4.0 - std::round((n.start_beat - s.from) * 4.0)) > 1e-4;
            name_step = name_step || std::fabs(bar * 4.0 - std::round(bar * 4.0)) > 1e-9;
            std::map<std::string, int> seen;
            std::vector<std::string> in_order;
            for (const Part& p : parts) if (p.kit)
                for (const Stretch& s : stretches) for (double at = s.from; at < s.to - 1e-6; at += bar)
                    if (const std::string beat = drum_bar(p, at, std::min(at + bar, s.to), name_step).beat; !beat.empty() && ++seen[beat] == 2) in_order.push_back(beat);
            std::map<std::string, std::string> patterns;                 // grid -> name
            for (size_t i = 0; i < in_order.size(); ++i) patterns[in_order[i]] = i ? "beat_" + std::to_string(i + 1) : "beat";

            const auto write_drums = [&](const Part& p, const Stretch& s) {
                std::string text, crashes, loose, run;
                const std::string in = "        ";
                int times = 0;
                bool expect_bar = false, grid_above = false;
                const auto end_run = [&] {
                    if (times) text += in + "use " + run + (times > 1 ? "*" + std::to_string(times) : "") + "\n";
                    times = 0;
                };
                int number_of_bar = 1;
                for (double at = s.from; at < s.to - 1e-6; at += bar, ++number_of_bar) {
                    const DrumBar b = drum_bar(p, at, std::min(at + bar, s.to), name_step);
                    if (!b.crash.empty()) crashes += in + "bar " + std::to_string(number_of_bar) + "\n" + indented(b.crash, in);
                    for (const NoteEvent& n : b.loose) {                 // on no grid: one hit at a time
                        const std::string d = dynamics_token(n.dynamics);
                        loose += in + "at " + number(snap(n.start_beat - s.from)) + "\n" + in + drum_name(n.midi_notes[0]) + " " + d + " x\n";
                    }
                    if (b.beat.empty()) { end_run(); expect_bar = true; continue; }
                    const auto known = patterns.find(b.beat);
                    if (known != patterns.end() && known->second == run && times && !expect_bar) { ++times; continue; }
                    end_run();
                    if (expect_bar) { text += in + "bar " + std::to_string(number_of_bar) + "\n"; grid_above = false; }
                    expect_bar = false;
                    if (known != patterns.end()) { run = known->second; times = 1; grid_above = false; continue; }
                    if (grid_above) text += in + "---\n";
                    text += indented(b.beat, in);
                    grid_above = true;
                }
                end_run();
                return text + crashes + loose;
            };

            // ---- the text
            std::map<std::string, std::string> written;                  // body -> section name
            std::set<std::string> names;
            std::vector<std::string> order;
            std::ostringstream body;
            for (Stretch& s : stretches) {
                std::string text;
                for (const Part& p : parts) {
                    const std::string notes = p.kit ? write_drums(p, s) : write_notes(p.def.events, s.from, s.to, bar, flats);
                    if (notes.empty()) continue;
                    text += std::string("    ") + (p.kit ? "drums " : p.def.kind == score::TrackKind::Vocal ? "vocal " : "track ") + p.def.name + " {\n" + notes + "    }\n";
                }
                text = "bars=" + number(snap((s.to - s.from) / bar)) + " {\n" + (s.chords.empty() ? "" : "    # " + s.chords + "\n") + text + "}\n";
                const auto same = written.find(text);
                if (same != written.end()) { order.push_back(same->second); continue; }
                std::string name = s.name;
                for (int k = 2; names.count(name); ++k) name = s.name + "_" + std::to_string(k);
                names.insert(name);
                written[text] = name;
                order.push_back(name);
                body << "section " << name << " " << text << "\n";
            }

            std::ostringstream o;
            o << "# Written by Wauvio Compose. Change what you like and play it with: wauvio_score song.wscore song.wav\n";
            for (const std::string& w : out.left_out) o << "# Not in this score: " << w << "\n";
            o << "\n";
            if (!opt.title.empty())  o << "title " << quoted(opt.title) << "\n";
            if (!opt.author.empty()) o << "author " << quoted(opt.author) << "\n";
            o << "tempo " << rounded(bpm, 3) << "\n";
            o << "meter " << cfg.meter.beats_per_bar << "/" << cfg.meter.beat_unit << "\n";
            const bool plain_key = cfg.key.scale == ScaleType::Major || cfg.key.scale == ScaleType::NaturalMinor;
            o << "key " << pitch_class_name(cfg.key.root_pc(), flats) << (is_minor_scale(cfg.key.scale) ? " minor" : " major");
            if (!plain_key) o << "   # " << scale_type_name(cfg.key.scale);
            o << "\n";
            if (genre) o << "genre \"" << genre_name << "\"" << (cfg.genre_strength < 1.0 ? " strength=" + rounded(std::max(0.0, cfg.genre_strength), 3) : "") << "\n";
            if (arr.has_master_reverb() || arr.has_limiter()) {
                o << "master_fx";
                if (arr.has_master_reverb()) {
                    const auto& r = arr.master_reverb_settings();
                    o << " room(size=" << rounded(r.room_size, 3) << ",mix=" << rounded(r.wet, 3);
                    if (r.damping != 0.5f) o << ",damp=" << rounded(r.damping, 3);
                    o << ")";
                }
                if (arr.has_limiter()) o << " softlimit(" << rounded(arr.limiter_threshold(), 3) << ")";
                o << "\n";
            }

            o << "\n# The band. Their notes are in the sections below.\n";
            size_t name_width = 0;
            for (const Part& p : parts) name_width = std::max(name_width, p.def.name.size());
            for (const Part& p : parts) {
                o << (p.kit ? "drums " : p.def.kind == score::TrackKind::Vocal ? "vocal " : "track ") << std::left << std::setw(static_cast<int>(name_width)) << p.def.name
                  << " : " << word(p.def.source) << " gain=" << rounded(p.def.gain, 3);
                if (p.def.pan != 0.0f) o << " pan=" << rounded(p.def.pan, 3);
                o << p.options << " {\n";
                if (p.kit) {
                    std::string levels;
                    for (const auto& [piece, level] : p.def.drum_levels) if (rounded(level, 3) != "1") levels += " " + drum_name(piece) + "=" + rounded(level, 3);
                    if (!levels.empty()) o << "    levels" << levels << "\n";
                }
                o << "}\n";
            }
            o << "\n";
            for (const std::string& beat : in_order) o << "pattern " << patterns[beat] << " {\n" << indented(beat, "    ") << "}\n\n";
            o << body.str();
            o << "arrange";
            for (size_t i = 0; i < order.size();) {
                size_t n = 1;
                while (i + n < order.size() && order[i + n] == order[i]) ++n;
                o << " " << order[i] << (n > 1 ? "*" + std::to_string(n) : "");
                i += n;
            }
            o << "\n";
            out.text = o.str();
            return out;
        }

        /// Writes the song to a .wscore file. Returns what the score could not take along (usually nothing).
        inline std::vector<std::string> save_wscore(const ComposedSong& song, const std::string& path, const ScoreExportOptions& opt = {}) {
            const ScoreExport e = to_wscore(song, opt);
            std::ofstream f(path, std::ios::binary);
            f << e.text;
            f.close();
            if (!f) throw ComposeError("save_wscore: cannot write '" + path + "'");
            return e.left_out;
        }

    }
}
