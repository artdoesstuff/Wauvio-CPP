#pragma once

#include "types.hpp"
#include "parser.hpp"
#include "../midi/core/midi_parser.hpp"
#include "../midi/track/midi_writer.hpp"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <map>
#include <sstream>
#include <string>
#include <vector>

namespace wauvio {
    namespace score {

        // =====================================================================
        //  .wscore Text Serializer & Standard MIDI (.mid) Interoperability
        // =====================================================================

        namespace interop_detail {

            inline std::string midi_to_note_name(int midi) {
                static constexpr const char* kNames[12] = {
                    "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"
                };
                midi = std::clamp(midi, 0, 127);
                const int pc = midi % 12;
                const int oct = (midi / 12) - 1;
                return std::string(kNames[pc]) + std::to_string(oct);
            }

            inline std::string format_duration_beats(double beats) {
                // Match clean standard rhythmic durations first
                struct DurMatch { double b; const char* tok; };
                static constexpr DurMatch kStd[] = {
                    {4.0, "1"}, {3.0, "2."}, {2.0, "2"}, {1.5, "4."}, {1.0, "4"},
                    {0.75, "8."}, {0.5, "8"}, {0.375, "16."}, {0.25, "16"}, {0.125, "32"},
                    {4.0 / 3.0, "2t"}, {2.0 / 3.0, "4t"}, {1.0 / 3.0, "8t"}
                };
                for (const auto& m : kStd) {
                    if (std::fabs(beats - m.b) < 0.015) return m.tok;
                }
                // Fallback to exact beat fraction `4` denominator style or decimal beats
                std::ostringstream o;
                o << std::fixed << std::setprecision(3);
                // wscore duration parser accepts `4 / (denom)` -> write exact denom = 4 / beats
                const double denom = 4.0 / std::max(0.03125, beats);
                o << denom;
                std::string s = o.str();
                while (s.find('.') != std::string::npos && (s.back() == '0' || s.back() == '.')) s.pop_back();
                return s;
            }

            inline std::string dynamics_token(wauvio::music::Dynamics d) {
                using D = wauvio::music::Dynamics;
                switch (d) {
                    case D::ppp: return "@ppp";
                    case D::pp:  return "@pp";
                    case D::p:   return "@p";
                    case D::mp:  return "@mp";
                    case D::mf:  return "@mf";
                    case D::f:   return "@f";
                    case D::ff:  return "@ff";
                    case D::fff: return "@fff";
                }
                return "@mf";
            }

            inline std::string format_fx_spec(const FxSpec& fx) {
                std::ostringstream o;
                o << fx.name;
                if (!fx.positional.empty() || !fx.named.empty() || !fx.named_str.empty()) {
                    o << "(";
                    bool first = true;
                    for (double v : fx.positional) {
                        if (!first) o << ",";
                        first = false;
                        o << v;
                    }
                    for (const auto& [k, v] : fx.named) {
                        if (!first) o << ",";
                        first = false;
                        o << k << "=" << v;
                    }
                    for (const auto& [k, v] : fx.named_str) {
                        if (!first) o << ",";
                        first = false;
                        o << k << "=" << v;
                    }
                    o << ")";
                }
                return o.str();
            }

            inline int guess_gm_program(const std::string& source) {
                const std::string s = detail::lower_ascii(source);
                if (s.find("rhodes") != std::string::npos || s.find("epiano") != std::string::npos || s.find("electricpiano") != std::string::npos) return 4;
                if (s.find("harpsichord") != std::string::npos) return 6;
                if (s.find("clav") != std::string::npos) return 7;
                if (s.find("celesta") != std::string::npos) return 8;
                if (s.find("marimba") != std::string::npos) return 12;
                if (s.find("organ") != std::string::npos) return 16;
                if (s.find("piano") != std::string::npos) return 0;
                if (s.find("nylon") != std::string::npos) return 24;
                if (s.find("acousticguitar") != std::string::npos || s.find("steelguitar") != std::string::npos) return 25;
                if (s.find("guitar") != std::string::npos) return 27;
                if (s.find("synthbass") != std::string::npos || s.find("subbass") != std::string::npos) return 38;
                if (s.find("slapbass") != std::string::npos) return 36;
                if (s.find("upright") != std::string::npos || s.find("doublebass") != std::string::npos) return 32;
                if (s.find("bass") != std::string::npos) return 33;
                if (s.find("violin") != std::string::npos) return 40;
                if (s.find("cello") != std::string::npos) return 42;
                if (s.find("harp") != std::string::npos) return 46;
                if (s.find("string") != std::string::npos) return 48;
                if (s.find("choir") != std::string::npos || s.find("voice") != std::string::npos) return 52;
                if (s.find("trumpet") != std::string::npos) return 56;
                if (s.find("trombone") != std::string::npos) return 57;
                if (s.find("brass") != std::string::npos || s.find("horn") != std::string::npos) return 61;
                if (s.find("sax") != std::string::npos) return 65;
                if (s.find("oboe") != std::string::npos) return 68;
                if (s.find("clarinet") != std::string::npos) return 71;
                if (s.find("flute") != std::string::npos) return 73;
                if (s.find("lead") != std::string::npos || s.find("saw") != std::string::npos) return 81;
                if (s.find("pad") != std::string::npos) return 89;
                if (s.find("bell") != std::string::npos || s.find("kalimba") != std::string::npos) return 108;
                return 0;
            }

            inline std::string gm_program_to_wauvio_instrument(int program) {
                program = std::clamp(program, 0, 127);
                if (program <= 3)   return "AcousticGrandPiano";
                if (program <= 5)   return "RhodesMarkI";
                if (program == 6)   return "Harpsichord";
                if (program <= 7)   return "Clavinet";
                if (program <= 15)  return "Marimba";
                if (program <= 23)  return "HammondOrgan";
                if (program <= 25)  return "AcousticGuitar";
                if (program <= 31)  return "ElectricGuitar";
                if (program == 32)  return "DoubleBass";
                if (program <= 37)  return "BassGuitar";
                if (program <= 39)  return "SynthBass";
                if (program == 40)  return "Violin";
                if (program == 42)  return "Cello";
                if (program == 46)  return "ConcertHarp";
                if (program <= 51)  return "StringEnsemble";
                if (program <= 55)  return "ChoirAahs";
                if (program == 56)  return "Trumpet";
                if (program <= 63)  return "BrassSection";
                if (program <= 67)  return "AltoSaxophone";
                if (program <= 71)  return "Clarinet";
                if (program <= 79)  return "Flute";
                if (program <= 87)  return "SynthLead";
                if (program <= 95)  return "WarmPad";
                return "AcousticGrandPiano";
            }

            inline std::string sanitize_ident(const std::string& raw, const std::string& fallback) {
                std::string out;
                for (unsigned char c : raw) {
                    if (std::isalnum(c) || c == '_') out.push_back(static_cast<char>(c));
                    else if (c == ' ' || c == '-') out.push_back('_');
                }
                if (out.empty() || std::isdigit(static_cast<unsigned char>(out[0]))) out = fallback + (out.empty() ? "" : ("_" + out));
                return out;
            }

        } // namespace interop_detail

        // =====================================================================
        //  Serialize Score AST -> Human-Readable .wscore Text
        // =====================================================================

        inline std::string to_wscore_text(const Score& sc) {
            using namespace interop_detail;
            std::ostringstream o;
            o << "# Generated by Wauvio Score Serializer\n";
            if (!sc.title.empty())  o << "title \"" << sc.title << "\"\n";
            if (!sc.author.empty()) o << "author \"" << sc.author << "\"\n";
            o << "tempo " << sc.tempo << "\n";
            o << "meter " << sc.meter_num << "/" << sc.meter_den << "\n";
            if (!sc.key_name.empty()) o << "key " << sc.key_name << "\n";
            if (sc.swing > 1e-4)      o << "swing " << sc.swing << "\n";
            if (!sc.genre.empty())    o << "genre \"" << sc.genre << "\"\n";
            if (std::fabs(sc.master_gain - 1.0f) > 1e-3f) o << "master_gain " << sc.master_gain << "\n";
            if (!sc.master_preset.empty()) {
                o << "master " << sc.master_preset;
                if (sc.has_master_lufs) o << " lufs=" << sc.master_lufs;
                o << "\n";
            }
            if (!sc.master_fx.empty()) {
                o << "master_fx";
                for (const auto& fx : sc.master_fx) o << " " << format_fx_spec(fx);
                o << "\n";
            }
            for (const auto& lane : sc.master_automation) {
                o << "automate " << lane.target;
                for (const auto& pt : lane.points) o << " " << pt.beat << "b:" << pt.value;
                o << "\n";
            }
            o << "\n";

            for (size_t ti = 0; ti < sc.tracks.size(); ++ti) {
                const auto& tr = sc.tracks[ti];
                const char* kw = (tr.kind == TrackKind::Drums) ? "drums"
                               : (tr.kind == TrackKind::Vocal) ? "vocal" : "track";
                const std::string tname = sanitize_ident(tr.name, "track" + std::to_string(ti + 1));

                std::string src = tr.source;
                if (!tr.sf2_path.empty()) src = "sf2:" + tr.sf2_path;
                else if (!tr.sampler_path.empty()) src = "sampler:" + tr.sampler_path;
                if (src.empty()) src = (tr.kind == TrackKind::Drums) ? "Kit808" : (tr.kind == TrackKind::Vocal ? "yune" : "AcousticGrandPiano");

                const bool quote_src = (src.find(' ') != std::string::npos || src.find('/') != std::string::npos || src.find('\\') != std::string::npos || src.find(':') != std::string::npos);
                o << kw << " " << tname << " : " << (quote_src ? ("\"" + src + "\"") : src);
                o << " gain=" << tr.gain;
                if (std::fabs(tr.pan) > 1e-3f) o << " pan=" << tr.pan;
                if (tr.mute) o << " mute";
                if (tr.solo) o << " solo";
                if (!tr.sf2_path.empty()) {
                    o << " bank=" << tr.sf2_bank << " program=" << tr.sf2_program;
                }
                if (!tr.sampler_path.empty()) {
                    o << " root=" << tr.sampler_root_midi;
                    if (tr.sampler_slice_mode == "onsets") o << " slice=onsets slice_base=" << tr.sampler_slice_base_midi;
                    else if (tr.sampler_slice_mode == "equal" && tr.sampler_slices > 0) o << " slice=" << tr.sampler_slices << " slice_base=" << tr.sampler_slice_base_midi;
                    if (tr.sampler_reverse) o << " reverse";
                }
                if (!tr.sidechain_source.empty()) {
                    o << " sidechain=" << tr.sidechain_source;
                }
                if (tr.kind == TrackKind::Vocal) {
                    if (tr.vocal_natural >= 0.0f) o << " natural=" << tr.vocal_natural;
                    if (!tr.vocal_chain.empty()) o << " chain=" << tr.vocal_chain;
                    if (!tr.vocal_persona.empty() && tr.vocal_persona != "Normal") o << " persona=" << tr.vocal_persona;
                    if (!tr.vocal_phrasing.empty()) o << " phrasing=" << tr.vocal_phrasing;
                    if (tr.vocal_doubles > 0) o << " double=" << tr.vocal_doubles;
                }
                o << " {\n";

                if (!tr.fx.empty()) {
                    o << "    fx";
                    for (const auto& fx : tr.fx) o << " " << format_fx_spec(fx);
                    o << "\n";
                }
                for (const auto& h : tr.vocal_harmonies) {
                    o << "    harmony " << h.semitones << " " << h.pan << " " << h.gain << "\n";
                }
                for (const auto& lane : tr.automation) {
                    o << "    automate " << lane.target;
                    for (const auto& pt : lane.points) o << " " << pt.beat << "b:" << pt.value;
                    o << "\n";
                }

                // Emit sorted note events
                auto evs = tr.events;
                std::stable_sort(evs.begin(), evs.end(),
                                 [](const NoteEvent& a, const NoteEvent& b) { return a.start_beat < b.start_beat; });

                if (tr.kind == TrackKind::Drums) {
                    auto drum_name = [](int m) -> std::string {
                        switch (m) {
                            case 35: return "kick2"; case 36: return "kick"; case 37: return "rim";
                            case 38: return "snare"; case 39: return "clap"; case 40: return "snare2";
                            case 41: return "ftom";  case 42: return "hat";  case 43: return "ftom2";
                            case 44: return "pedal"; case 45: return "ltom"; case 46: return "ohat";
                            case 47: return "mtom";  case 48: return "mtom2";case 49: return "crash";
                            case 50: return "htom";  case 51: return "ride"; case 52: return "china";
                            case 53: return "bell";  case 54: return "tamb"; case 55: return "splash";
                            case 56: return "cowbell"; case 57: return "crash2"; case 59: return "ride2";
                            default: return "n" + std::to_string(std::clamp(m, 0, 127));
                        }
                    };
                    auto dyn_char = [](wauvio::music::Dynamics d) -> char {
                        using D = wauvio::music::Dynamics;
                        if (d == D::fff || d == D::ff || d == D::f) return 'X';
                        if (d == D::mf || d == D::mp) return 'x';
                        if (d == D::p) return 'o';
                        return 'g';
                    };

                    const double bar_beats = static_cast<double>(std::max(1, sc.meter_num));
                    const int steps_per_bar = std::max(4, sc.meter_num * 4); // 16th-note grid
                    // Group drum hits by bar -> piece -> step grid
                    std::map<int, std::map<int, std::string>> bars;
                    for (const auto& ev : evs) {
                        if (ev.is_rest()) continue;
                        const int bar_idx = std::max(0, static_cast<int>(std::floor((ev.start_beat + 1e-4) / bar_beats)));
                        const double in_bar = ev.start_beat - bar_idx * bar_beats;
                        const int step = std::clamp(static_cast<int>(std::llround(in_bar * 4.0)), 0, steps_per_bar - 1);
                        for (int m : ev.midi_notes) {
                            auto& grid = bars[bar_idx][m];
                            if (grid.empty()) grid.assign(static_cast<size_t>(steps_per_bar), '.');
                            grid[static_cast<size_t>(step)] = dyn_char(ev.dynamics);
                        }
                    }
                    o << "    step 16\n";
                    for (const auto& [bar_idx, pieces] : bars) {
                        o << "    at " << (bar_idx * bar_beats) << "\n";
                        for (const auto& [midi_p, grid] : pieces) {
                            o << "    " << std::left << std::setw(8) << drum_name(midi_p) << " ";
                            for (size_t s = 0; s < grid.size(); ++s) {
                                if (s > 0 && (s % 4) == 0) o << " ";
                                o << grid[s];
                            }
                            o << "\n";
                        }
                    }
                } else {
                    double cursor = 0.0;
                    wauvio::music::Dynamics last_dyn = wauvio::music::Dynamics::mf;
                    std::ostringstream line_buf;
                    int items_on_line = 0;

                    auto flush_line = [&]() {
                        if (items_on_line > 0) {
                            o << "    " << line_buf.str() << "\n";
                            line_buf.str("");
                            line_buf.clear();
                            items_on_line = 0;
                        }
                    };

                    for (const auto& ev : evs) {
                        if (ev.is_rest() || ev.duration_beats <= 1e-4) continue;

                        const double gap = ev.start_beat - cursor;
                        if (std::fabs(gap) > 0.02) {
                            if (gap > 0.02 && gap <= 4.0) {
                                if (items_on_line > 0) line_buf << " ";
                                line_buf << "r/" << format_duration_beats(gap);
                                ++items_on_line;
                            } else {
                                flush_line();
                                o << "    at " << ev.start_beat << "\n";
                            }
                            cursor = ev.start_beat;
                        }

                        if (ev.dynamics != last_dyn) {
                            if (items_on_line > 0) line_buf << " ";
                            line_buf << dynamics_token(ev.dynamics);
                            last_dyn = ev.dynamics;
                            ++items_on_line;
                        }

                        if (items_on_line > 0) line_buf << " ";
                        if (tr.kind == TrackKind::Vocal) {
                            if (ev.glide_from_midi >= 0) {
                                line_buf << midi_to_note_name(ev.glide_from_midi) << "~" << midi_to_note_name(ev.midi_notes[0]);
                            } else {
                                line_buf << midi_to_note_name(ev.midi_notes[0]);
                            }
                            line_buf << ":" << (ev.lyric.empty() ? "あ" : ev.lyric)
                                     << "/" << format_duration_beats(ev.duration_beats);
                        } else if (ev.midi_notes.size() > 1) {
                            line_buf << "(";
                            for (size_t k = 0; k < ev.midi_notes.size(); ++k) {
                                if (k) line_buf << " ";
                                line_buf << midi_to_note_name(ev.midi_notes[k]);
                            }
                            line_buf << ")/" << format_duration_beats(ev.duration_beats);
                        } else {
                            if (ev.glide_from_midi >= 0) {
                                line_buf << midi_to_note_name(ev.glide_from_midi) << "~" << midi_to_note_name(ev.midi_notes[0]);
                            } else {
                                line_buf << midi_to_note_name(ev.midi_notes[0]);
                            }
                            line_buf << "/" << format_duration_beats(ev.duration_beats);
                        }
                        ++items_on_line;
                        cursor = ev.start_beat + ev.duration_beats;
                        if (items_on_line >= 8) flush_line();
                    }
                    flush_line();
                }

                for (const auto& se : tr.say_events) {
                    o << "    at " << se.start_beat << "\n";
                    o << "    say \"" << se.text << "\" dur=" << se.duration_sec
                      << " kind=" << se.kind << " note=" << midi_to_note_name(se.midi_note) << "\n";
                }
                o << "}\n\n";
            }

            for (const auto& sfx : sc.sfx_events) {
                o << "sfx " << sanitize_ident(sfx.name, "fx") << " : \"" << sfx.preset << "\"";
                if (sfx.start_in_seconds) o << " at_sec=" << sfx.start_sec;
                else o << " at=" << sfx.start_beat;
                if (sfx.duration > 0.0) o << " dur=" << sfx.duration;
                o << " gain=" << sfx.gain;
                if (std::fabs(sfx.pan) > 1e-3f) o << " pan=" << sfx.pan;
                o << "\n";
            }

            return o.str();
        }

        inline void save_wscore(const Score& sc, const std::string& path) {
            std::ofstream f(path);
            if (!f) throw ScoreError("save_wscore: cannot write '" + path + "'");
            f << to_wscore_text(sc);
        }

        // =====================================================================
        //  Export Score -> Standard MIDI Type 1 (.mid)
        // =====================================================================

        inline void to_midi_file(const Score& sc, const std::string& midi_path, int tpq = 480) {
            using namespace wauvio::midi::track::writer_detail;
            using namespace interop_detail;
            tpq = std::clamp(tpq, 96, 1920);
            auto beat_to_tick = [tpq](double b) -> uint64_t {
                return static_cast<uint64_t>(std::llround(std::max(0.0, b) * tpq));
            };

            std::vector<std::vector<uint8_t>> chunks;

            // Track 0: Tempo Map, Meter & Song Title
            {
                MidiTrackBuilder meta;
                if (!sc.title.empty()) meta.add_track_name(0, sc.title);
                const uint32_t us0 = static_cast<uint32_t>(std::llround(60000000.0 / std::max(10.0, sc.tempo)));
                meta.add_tempo(0, us0);

                // Time signature meta event FF 58 04 nn dd cc bb
                auto add_meter = [&](uint64_t tick, int num, int den) {
                    uint8_t dd = 2;
                    if (den == 1) dd = 0; else if (den == 2) dd = 1; else if (den == 4) dd = 2;
                    else if (den == 8) dd = 3; else if (den == 16) dd = 4;
                    meta.add(tick, {0xFF, 0x58, 0x04, static_cast<uint8_t>(num), dd, 24, 8});
                };
                add_meter(0, sc.meter_num, sc.meter_den);
                for (const auto& me : sc.meter_events) {
                    add_meter(beat_to_tick(me.beat), me.num, me.den);
                }

                // Emit tempo changes (and 0.25-beat stepped points along smooth tempo ramps)
                for (const auto& te : sc.tempo_events) {
                    if (te.ramp_beats > 0.05) {
                        const int steps = std::max(2, static_cast<int>(std::ceil(te.ramp_beats * 4.0)));
                        for (int s = 0; s <= steps; ++s) {
                            const double b = te.beat + te.ramp_beats * static_cast<double>(s) / static_cast<double>(steps);
                            const double cur_bpm = sc.bpm_at(b);
                            meta.add_tempo(beat_to_tick(b), static_cast<uint32_t>(std::llround(60000000.0 / std::max(10.0, cur_bpm))));
                        }
                    } else {
                        meta.add_tempo(beat_to_tick(te.beat), static_cast<uint32_t>(std::llround(60000000.0 / std::max(10.0, te.bpm))));
                    }
                }
                chunks.push_back(meta.serialize());
            }

            // Note tracks
            int next_ch = 0;
            for (const auto& tr : sc.tracks) {
                int ch = 0;
                if (tr.kind == TrackKind::Drums) {
                    ch = 9; // GM percussion channel 10
                } else {
                    if (next_ch == 9) ++next_ch;
                    ch = next_ch % 16;
                    ++next_ch;
                }

                MidiTrackBuilder tb;
                tb.add_track_name(0, tr.name.empty() ? tr.source : tr.name);
                if (tr.kind != TrackKind::Drums) {
                    if (!tr.sf2_path.empty() && tr.sf2_bank > 0) {
                        tb.add_control_change(0, ch, 0, tr.sf2_bank & 0x7F);
                    }
                    const int prog = !tr.sf2_path.empty() ? tr.sf2_program
                                   : (tr.kind == TrackKind::Vocal ? 53 : guess_gm_program(tr.source));
                    tb.add_program_change(0, ch, prog);
                }
                tb.add_control_change(0, ch, 7, std::clamp(static_cast<int>(std::llround(tr.gain * 100.0f)), 0, 127));
                tb.add_control_change(0, ch, 10, std::clamp(static_cast<int>(std::llround((tr.pan + 1.0f) * 63.5f)), 0, 127));

                for (const auto& ev : tr.events) {
                    if (ev.is_rest() || ev.duration_beats <= 0.0) continue;
                    const uint64_t t0 = beat_to_tick(ev.start_beat);
                    const uint64_t t1 = std::max(t0 + 1, beat_to_tick(ev.start_beat + ev.duration_beats));
                    const int vel = std::clamp(
                        static_cast<int>(std::llround(wauvio::music::dynamics_to_velocity(ev.dynamics) * ev.expression * 127.0)),
                        1, 127);

                    if (tr.kind == TrackKind::Vocal && !ev.lyric.empty()) {
                        std::vector<uint8_t> lyr{0xFF, 0x05};
                        write_vlq(lyr, static_cast<uint32_t>(ev.lyric.size()));
                        lyr.insert(lyr.end(), ev.lyric.begin(), ev.lyric.end());
                        tb.add(t0, std::move(lyr));
                    }
                    for (int m : ev.midi_notes) {
                        tb.add_note_on(t0, ch, m, vel);
                        tb.add_note_off(t1, ch, m);
                    }
                }
                chunks.push_back(tb.serialize());
            }

            write_file(midi_path, 1, static_cast<uint16_t>(chunks.size()), static_cast<uint16_t>(tpq), chunks);
        }

        // =====================================================================
        //  Import Standard MIDI (.mid) -> Score AST
        // =====================================================================

        inline Score from_midi_file(const std::string& midi_path, double quantize_beats = 0.0) {
            using namespace wauvio::midi;
            using namespace interop_detail;
            const ParsedMidiFile mf = parse_midi_file(midi_path);
            Score sc;
            const double tpq = static_cast<double>(std::max<uint16_t>(1, mf.division));

            auto quant = [quantize_beats](double b) -> double {
                if (quantize_beats <= 1e-6) return b;
                return std::round(b / quantize_beats) * quantize_beats;
            };

            bool first_tempo = true;
            bool first_meter = true;

            for (size_t ti = 0; ti < mf.tracks.size(); ++ti) {
                const auto& pt = mf.tracks[ti];
                int program = 0;
                bool is_drum = false;
                bool has_lyrics = false;
                float vol = 0.85f;
                float pan = 0.0f;

                struct PendingNote { uint64_t start_tick; int vel; std::string lyric; };
                std::map<std::pair<int, int>, PendingNote> open_notes; // (ch, note)
                std::map<uint64_t, std::string> lyric_at_tick;

                struct RawNote { double start_b; double dur_b; int midi; int vel; std::string lyric; };
                std::vector<RawNote> raw_notes;

                for (const auto& ev : pt.events) {
                    if (ev.type == MidiEventType::Meta) {
                        if (ev.meta_type == 0x51 && ev.meta_data.size() == 3) {
                            const uint32_t us = (static_cast<uint32_t>(ev.meta_data[0]) << 16) |
                                                (static_cast<uint32_t>(ev.meta_data[1]) << 8)  |
                                                static_cast<uint32_t>(ev.meta_data[2]);
                            if (us > 0) {
                                const double bpm = 60000000.0 / static_cast<double>(us);
                                if (first_tempo && ev.abs_tick == 0) { sc.tempo = bpm; first_tempo = false; }
                                else sc.tempo_events.push_back({static_cast<double>(ev.abs_tick) / tpq, bpm, 0.0});
                            }
                        } else if (ev.meta_type == 0x58 && ev.meta_data.size() >= 2) {
                            const int num = ev.meta_data[0];
                            const int den = 1 << std::min<int>(ev.meta_data[1], 5);
                            if (first_meter && ev.abs_tick == 0) { sc.meter_num = num; sc.meter_den = den; first_meter = false; }
                            else sc.meter_events.push_back({static_cast<double>(ev.abs_tick) / tpq, num, den});
                        } else if (ev.meta_type == 0x05 && !ev.meta_data.empty()) {
                            lyric_at_tick[ev.abs_tick] = std::string(ev.meta_data.begin(), ev.meta_data.end());
                            has_lyrics = true;
                        } else if (ev.meta_type == 0x03 && sc.title.empty() && ti == 0 && !ev.meta_data.empty()) {
                            sc.title.assign(ev.meta_data.begin(), ev.meta_data.end());
                        }
                    } else if (ev.type == MidiEventType::ProgramChange) {
                        program = ev.data1;
                    } else if (ev.type == MidiEventType::ControlChange) {
                        if (ev.data1 == 7)  vol = std::clamp(static_cast<float>(ev.data2) / 100.0f, 0.05f, 1.25f);
                        if (ev.data1 == 10) pan = std::clamp((static_cast<float>(ev.data2) - 64.0f) / 63.0f, -1.0f, 1.0f);
                    } else if (ev.type == MidiEventType::NoteOn && ev.data2 > 0) {
                        if (ev.channel == 9) is_drum = true;
                        std::string lyr;
                        auto lit = lyric_at_tick.find(ev.abs_tick);
                        if (lit != lyric_at_tick.end()) lyr = lit->second;
                        open_notes[{ev.channel, ev.data1}] = {ev.abs_tick, ev.data2, lyr};
                    } else if (ev.type == MidiEventType::NoteOff || (ev.type == MidiEventType::NoteOn && ev.data2 == 0)) {
                        auto it = open_notes.find({ev.channel, ev.data1});
                        if (it != open_notes.end()) {
                            const double b0 = quant(static_cast<double>(it->second.start_tick) / tpq);
                            const double b1 = quant(static_cast<double>(ev.abs_tick) / tpq);
                            const double dur = std::max(quantize_beats > 0.0 ? quantize_beats : 0.0625, b1 - b0);
                            raw_notes.push_back({b0, dur, ev.data1, it->second.vel, it->second.lyric});
                            open_notes.erase(it);
                        }
                    }
                }

                if (raw_notes.empty()) continue;

                TrackDef tr;
                tr.name = pt.name.empty() ? ("track_" + std::to_string(sc.tracks.size() + 1)) : pt.name;
                tr.gain = vol;
                tr.pan  = pan;
                if (is_drum) {
                    tr.kind   = TrackKind::Drums;
                    tr.source = "Kit808";
                } else if (has_lyrics) {
                    tr.kind   = TrackKind::Vocal;
                    tr.source = "yune";
                } else {
                    tr.kind   = TrackKind::Instrument;
                    tr.source = gm_program_to_wauvio_instrument(program);
                }

                std::stable_sort(raw_notes.begin(), raw_notes.end(),
                                 [](const RawNote& a, const RawNote& b) {
                                     if (std::fabs(a.start_b - b.start_b) > 1e-4) return a.start_b < b.start_b;
                                     return a.midi < b.midi;
                                 });

                // Group simultaneous notes with similar durations into chords on instrument tracks
                for (size_t i = 0; i < raw_notes.size();) {
                    NoteEvent ev;
                    ev.start_beat     = raw_notes[i].start_b;
                    ev.duration_beats = raw_notes[i].dur_b;
                    ev.dynamics       = wauvio::music::velocity_to_dynamics(raw_notes[i].vel / 127.0);
                    ev.lyric          = raw_notes[i].lyric;
                    ev.midi_notes.push_back(raw_notes[i].midi);
                    size_t j = i + 1;
                    if (tr.kind == TrackKind::Instrument) {
                        while (j < raw_notes.size() &&
                               std::fabs(raw_notes[j].start_b - raw_notes[i].start_b) < 0.02 &&
                               std::fabs(raw_notes[j].dur_b - raw_notes[i].dur_b) < 0.1) {
                            ev.midi_notes.push_back(raw_notes[j].midi);
                            ++j;
                        }
                    }
                    tr.events.push_back(std::move(ev));
                    i = j;
                }
                sc.tracks.push_back(std::move(tr));
            }

            if (sc.title.empty()) {
                try { sc.title = std::filesystem::path(midi_path).stem().string(); } catch (...) {}
            }
            return sc;
        }

    } // namespace score
} // namespace wauvio
