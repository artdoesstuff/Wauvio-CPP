#pragma once

#include "midi_music.hpp"
#include "../core/midi_parser.hpp"
#include "../core/tempo_map.hpp"

#include <algorithm>
#include <array>
#include <map>
#include <queue>
#include <string>
#include <tuple>
#include <utility>

namespace wauvio {
    namespace midi {
        namespace track {

            struct LoadOptions {
                midi::InstrumentResolver resolver;
                bool honor_sustain_pedal = true;
                bool honor_portamento = true;
                double pitch_bend_range_semitones = 2.0;
                double default_glide_time = 0.08;
                bool retain_raw_midi = true;
            };

            namespace detail {

                struct ChannelState {
                    int program = 0;
                    int bank_msb = 0;
                    int bank_lsb = 0;
                    bool sustain_on = false;
                    bool portamento_on = false;
                    double pitch_bend_semitones = 0.0;
                    double pitch_bend_range_semitones = 2.0;
                    double expression = 1.0;     ///< CC 11 times the breath level
                    double controller_11 = 1.0;
                    double breath_level = 1.0;
                    double volume = 1.0;
                    double pan = 0.0;
                    int reverb = 40;   ///< CC 91; General MIDI starts at 40
                    bool saw_program_change = false;
                    bool breath = false;
                    std::vector<std::pair<uint64_t,double>> bend_history, expression_history, volume_history;
                    int last_note_on_pitch = -1;
                    int rpn_msb = 0x7F;
                    int rpn_lsb = 0x7F;
                };

                struct HeldNote {
                    uint64_t start_tick = 0;
                    uint8_t velocity = 64;
                    double expression_at_onset = 1.0;
                    double volume_at_onset = 1.0;
                    double pan_at_onset = 0.0;
                    double bend_at_onset = 0.0;
                    int glide_from_midi = -1;
                    int program_at_onset = 0;
                    int bank_msb_at_onset = 0;
                    int bank_lsb_at_onset = 0;
                    bool pending_pedal_release = false;
                };

                /// Turns the moves of expression (CC 11) and volume (CC 7) during a note into one curve. Expression becomes its
                /// average over the note, so a swell is not played with the bright tone of its loudest moment throughout.
                inline std::vector<std::pair<double,double>> level_curve(const std::vector<std::pair<double,double>>& expression_curve, double& expression,
                                                                         const std::vector<std::pair<double,double>>& volume_curve, double& volume, double dur) {
                    std::vector<std::pair<double,double>> out;
                    if (expression_curve.empty() && volume_curve.empty()) return out;
                    if (!expression_curve.empty()) {
                        double peak = 0.0, sum = 0.0;
                        for (size_t i = 0; i < expression_curve.size(); ++i) {
                            const auto& a = expression_curve[i];
                            const auto  b = i + 1 < expression_curve.size() ? expression_curve[i + 1] : std::make_pair(std::max(dur, a.first), a.second);
                            peak = std::max(peak, a.second);
                            sum += 0.5 * (a.second + b.second) * (b.first - a.first);
                        }
                        expression = std::max(0.5 * peak, sum / dur);
                    }
                    for (const auto& p : volume_curve)     volume     = std::max(volume, p.second);
                    for (const auto* curve : { &expression_curve, &volume_curve }) for (const auto& p : *curve) out.emplace_back(p.first, 1.0);
                    std::stable_sort(out.begin(), out.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
                    out.erase(std::unique(out.begin(), out.end(), [](const auto& a, const auto& b) { return a.first == b.first; }), out.end());
                    for (auto& p : out) {
                        if (!expression_curve.empty() && expression > 0.0) p.second *= curve_at(expression_curve, p.first) / expression;
                        if (!volume_curve.empty() && volume > 0.0)         p.second *= curve_at(volume_curve, p.first) / volume;
                    }
                    return out;
                }

            }

            inline MidiMusic load_midi(const std::string& path, const LoadOptions& opts = LoadOptions()) {
                midi::ParsedMidiFile parsed = midi::parse_midi_file(path);

                midi::TempoMap tempo_map;
                std::vector<midi::TimeSignatureEvent> time_sigs;
                std::vector<midi::KeySignatureEvent> key_sigs;
                uint64_t max_tick = 0;

                for (auto& tr : parsed.tracks) {
                    for (auto& ev : tr.events) {
                        if (ev.abs_tick > max_tick) max_tick = ev.abs_tick;
                        if (ev.type != midi::MidiEventType::Meta) continue;

                        if (ev.meta_type == 0x51 && ev.meta_data.size() == 3) {
                            uint32_t mpq = (static_cast<uint32_t>(ev.meta_data[0]) << 16) |
                                           (static_cast<uint32_t>(ev.meta_data[1]) << 8) |
                                           static_cast<uint32_t>(ev.meta_data[2]);
                            if (mpq > 0) tempo_map.add_tempo_event(ev.abs_tick, mpq);
                        } else if (ev.meta_type == 0x58 && ev.meta_data.size() >= 2) {
                            midi::TimeSignatureEvent tse;
                            tse.tick = ev.abs_tick;
                            tse.numerator = ev.meta_data[0];
                            tse.denominator = (ev.meta_data[1] <= 10) ? (1 << ev.meta_data[1]) : 4;
                            time_sigs.push_back(tse);
                        } else if (ev.meta_type == 0x59 && ev.meta_data.size() >= 2) {
                            midi::KeySignatureEvent kse;
                            kse.tick = ev.abs_tick;
                            kse.sharps_or_flats = static_cast<int8_t>(ev.meta_data[0]);
                            kse.is_minor = ev.meta_data[1] != 0;
                            key_sigs.push_back(kse);
                        }
                    }
                }

                if (parsed.smpte_timing) tempo_map.finalize_smpte(parsed.smpte_fps, parsed.smpte_ticks_per_frame);
                else tempo_map.finalize(parsed.division);

                MidiMusic music;
                music.source_path = path;
                music.initial_bpm = tempo_map.bpm_at_start();
                music.duration_seconds = tempo_map.tick_to_seconds(max_tick);
                music.ticks_per_quarter = parsed.division;
                music.smpte_timing = parsed.smpte_timing;
                music.time_signatures = std::move(time_sigs);
                music.key_signatures = std::move(key_sigs);

                using PartKey = std::tuple<int,int,int,int>; // channel, bank_msb, bank_lsb, program

                // A MIDI channel is one instrument however many tracks play on it, so program, bank, volume,
                // pan, pedal and bend set in one track apply to the others. A file with more than 16 channels
                // spreads its tracks over several ports (meta event 0x21); channel 1 of port A and channel 1 of
                // port B are different instruments. In a format 2 file every track is a separate piece with its
                // own channels.
                using ChannelStates = std::array<detail::ChannelState, 16>;
                const bool independent_tracks = (parsed.format == 2);
                std::vector<size_t> track_group(parsed.tracks.size(), 0);   // tracks of one group share their channels
                size_t group_count = 1;
                if (independent_tracks) {
                    for (size_t i = 0; i < track_group.size(); ++i) track_group[i] = i;
                    group_count = std::max<size_t>(1, parsed.tracks.size());
                } else {
                    std::map<int, size_t> group_of_port{ { 0, 0 } };
                    for (size_t i = 0; i < track_group.size(); ++i) {
                        int port = 0;
                        for (const auto& ev : parsed.tracks[i].events) {
                            if (ev.type == midi::MidiEventType::Meta && ev.meta_type == 0x21 && !ev.meta_data.empty()) { port = ev.meta_data[0]; break; }
                            if (ev.type == midi::MidiEventType::NoteOn) break;
                        }
                        track_group[i] = group_of_port.emplace(port, group_of_port.size()).first->second;
                    }
                    group_count = group_of_port.size();
                }
                std::vector<ChannelStates> channel_states(group_count);
                for (auto& states : channel_states)
                    for (auto& cs : states) cs.pitch_bend_range_semitones = opts.pitch_bend_range_semitones;
                // Notation programs (MuseScore) draw crescendos and accents with breath control (CC 2), sent as the velocity the
                // note should have at that moment. When CC 2 keeps matching the velocities of a channel it is read like
                // expression there; on any other channel it is a wind controller and stays ignored.
                std::vector<std::array<bool, 16>> breath_is_level(group_count);
                {
                    std::vector<std::array<size_t, 16>> notes(group_count), same(group_count);
                    for (size_t i = 0; i < parsed.tracks.size(); ++i) {
                        std::array<int, 16> breath; breath.fill(-1);
                        for (const auto& ev : parsed.tracks[i].events) {
                            if (ev.channel >= 16) continue;
                            if (ev.type == midi::MidiEventType::ControlChange && ev.data1 == 2) breath[ev.channel] = ev.data2;
                            else if (ev.type == midi::MidiEventType::NoteOn && breath[ev.channel] >= 0) {
                                ++notes[track_group[i]][ev.channel];
                                same[track_group[i]][ev.channel] += breath[ev.channel] == ev.data2;
                            }
                        }
                    }
                    for (size_t g = 0; g < group_count; ++g)
                        for (size_t ch = 0; ch < 16; ++ch) breath_is_level[g][ch] = notes[g][ch] > 0 && same[g][ch] * 4 >= notes[g][ch];
                }

                // Exporters set up every channel an instrument could use (pizzicato, mute, slap), also ones it never plays and
                // another track does. What the track that plays the channel sets itself then wins, if it picks a program too;
                // what it leaves out still comes from the other track, which may be there just to set up the song.
                std::vector<std::array<bool, 16>> plays(parsed.tracks.size());
                std::vector<std::array<uint64_t, 16>> first_note(group_count);
                std::vector<std::array<bool, 16>> player_picks(group_count);
                std::vector<std::array<std::array<bool, 128>, 16>> player_sets(group_count);   // by controller
                std::vector<std::array<bool, 16>> has_program(parsed.tracks.size());
                for (auto& p : plays) p.fill(false);
                for (auto& f : first_note) f.fill(UINT64_MAX);
                for (auto& p : player_picks) p.fill(false);
                for (auto& p : player_sets) for (auto& c : p) c.fill(false);
                for (auto& p : has_program) p.fill(false);
                const auto setting = [](int controller) {   // the messages that set the bend range belong together
                    return controller == 38 || (controller >= 98 && controller <= 101) ? 6 : controller;
                };
                std::vector<std::vector<size_t>> repeats(parsed.tracks.size());   // program changes to skip
                for (size_t i = 0; i < parsed.tracks.size(); ++i) {
                    const auto& events = parsed.tracks[i].events;
                    std::array<uint64_t, 16> picked; picked.fill(UINT64_MAX);
                    std::array<int, 16> picked_at_port{};
                    int ports = 0;
                    for (size_t k = 0; k < events.size(); ++k) {
                        const auto& ev = events[k];
                        if (ev.type == midi::MidiEventType::Meta && ev.meta_type == 0x21) ++ports;
                        if (ev.type == midi::MidiEventType::Meta || ev.channel >= 16) continue;
                        if (ev.type == midi::MidiEventType::NoteOn) {
                            plays[i][ev.channel] = true;
                            first_note[track_group[i]][ev.channel] = std::min(first_note[track_group[i]][ev.channel], ev.abs_tick);
                        } else if (ev.type == midi::MidiEventType::ProgramChange) {
                            has_program[i][ev.channel] = true;
                            // the same channel set up again at the same moment under another port message: the instrument's spare sound
                            if (picked[ev.channel] == ev.abs_tick && picked_at_port[ev.channel] != ports) repeats[i].push_back(k);
                            else { picked[ev.channel] = ev.abs_tick; picked_at_port[ev.channel] = ports; }
                        }
                    }
                }
                for (size_t i = 0; i < parsed.tracks.size(); ++i)
                    for (const auto& ev : parsed.tracks[i].events) {
                        if (ev.channel >= 16 || !plays[i][ev.channel] || ev.abs_tick > first_note[track_group[i]][ev.channel]) continue;
                        if (ev.type == midi::MidiEventType::ProgramChange) player_picks[track_group[i]][ev.channel] = true;
                        else if (ev.type == midi::MidiEventType::ControlChange)
                            player_sets[track_group[i]][ev.channel][static_cast<size_t>(setting(ev.data1 & 0x7F))] = true;
                    }
                auto spare_setup = [&](size_t ti, size_t index, const midi::MidiEvent& ev) {
                    if (ev.type != midi::MidiEventType::ProgramChange && ev.type != midi::MidiEventType::ControlChange) return false;
                    const size_t g = track_group[ti];
                    if (!plays[ti][ev.channel] && player_picks[g][ev.channel] && ev.abs_tick <= first_note[g][ev.channel]) {
                        if (ev.type == midi::MidiEventType::ProgramChange || player_sets[g][ev.channel][static_cast<size_t>(setting(ev.data1 & 0x7F))]) return true;
                        if ((ev.data1 == 0 || ev.data1 == 32) && has_program[ti][ev.channel]) return true;   // the bank of a program that is not used
                    }
                    return std::find(repeats[ti].begin(), repeats[ti].end(), index) != repeats[ti].end();
                };
                auto channels_for = [&](size_t ti) -> ChannelStates& { return channel_states[track_group[ti]]; };
                auto shares_channels = [&](size_t a, size_t b) { return track_group[a] == track_group[b]; };

                using HeldKey = std::pair<size_t, int>; // track, note
                std::array<std::map<HeldKey, detail::HeldNote>, 16> held_notes{};
                std::vector<std::map<PartKey, std::vector<ResolvedNote>>> notes_by_track(parsed.tracks.size());

                // How a controller moved during a note: (seconds from its start, value), read with straight lines in between.
                // Empty if it stayed where it was.
                auto build_curve = [&](const std::vector<std::pair<uint64_t,double>>& hist, uint64_t start_tick, uint64_t end_tick, double at_onset) {
                    std::vector<std::pair<double,double>> curve;
                    if (hist.empty()) return curve;

                    auto it = std::lower_bound(hist.begin(), hist.end(), start_tick,
                        [](const std::pair<uint64_t,double>& e, uint64_t tick) { return e.first < tick; });

                    double t0 = tempo_map.tick_to_seconds(start_tick);
                    curve.emplace_back(0.0, at_onset);
                    bool changed = false;
                    for (; it != hist.end() && it->first <= end_tick; ++it) {
                        double rel = tempo_map.tick_to_seconds(it->first) - t0;
                        if (it->second == curve.back().second) continue;
                        changed = true;
                        if (rel <= curve.back().first) { curve.back().second = it->second; continue; }   // same moment: the last one counts
                        // a lone message holds the old value until it arrives; only a stream of them is one smooth move
                        if (rel - curve.back().first > 0.1) curve.emplace_back(rel - 0.01, curve.back().second);
                        curve.emplace_back(rel, it->second);
                    }
                    if (!changed) curve.clear();
                    return curve;
                };

                auto finalize_note = [&](size_t ti, int channel, int note, uint64_t end_tick, const detail::HeldNote& held) {
                    double t0 = tempo_map.tick_to_seconds(held.start_tick);
                    double t1 = tempo_map.tick_to_seconds(end_tick);
                    double dur = t1 - t0;
                    if (dur <= 0.0) return;
                    ResolvedNote rn;
                    rn.t = t0;
                    rn.dur = dur;
                    rn.midi_note = note;
                    rn.strength = wauvio::music::split_velocity(held.velocity / 127.0, rn.dyn);
                    const detail::ChannelState& cs = channels_for(ti)[static_cast<size_t>(channel)];
                    rn.expression = held.expression_at_onset;
                    rn.volume = held.volume_at_onset;
                    rn.level_curve = detail::level_curve(build_curve(cs.expression_history, held.start_tick, end_tick, rn.expression), rn.expression,
                                                         build_curve(cs.volume_history, held.start_tick, end_tick, rn.volume), rn.volume, dur);
                    rn.pan = held.pan_at_onset;
                    rn.pitch_bend_semitones = held.bend_at_onset;
                    rn.pitch_bend_curve = build_curve(cs.bend_history, held.start_tick, end_tick, held.bend_at_onset);
                    rn.glide_from_midi = held.glide_from_midi;
                    PartKey key{channel, held.bank_msb_at_onset, held.bank_lsb_at_onset, held.program_at_onset};
                    notes_by_track[ti][key].push_back(std::move(rn));
                };

                // Ends the notes of a channel that `ends` picks.
                auto end_held_notes = [&](size_t ti, int channel, uint64_t tick, auto ends) {
                    auto& held = held_notes[static_cast<size_t>(channel)];
                    for (auto it = held.begin(); it != held.end();) {
                        if (shares_channels(it->first.first, ti) && ends(it->second)) {
                            finalize_note(it->first.first, channel, it->first.second, tick, it->second);
                            it = held.erase(it);
                        } else {
                            ++it;
                        }
                    }
                };
                const auto released_by_pedal = [](const detail::HeldNote& n) { return n.pending_pedal_release; };

                // Walk all tracks together in time order. At the same tick, a track about to change a channel
                // goes before one about to play on it; the order inside a track never changes.
                struct NextEvent { uint64_t tick; bool is_note; size_t track; size_t index; };
                const auto later = [](const NextEvent& a, const NextEvent& b) {
                    return std::tie(a.tick, a.is_note, a.track) > std::tie(b.tick, b.is_note, b.track);
                };
                std::priority_queue<NextEvent, std::vector<NextEvent>, decltype(later)> upcoming(later);
                auto push_event = [&](size_t ti, size_t index) {
                    const auto& events = parsed.tracks[ti].events;
                    if (index >= events.size()) return;
                    const midi::MidiEventType type = events[index].type;
                    upcoming.push({events[index].abs_tick,
                                   type == midi::MidiEventType::NoteOn || type == midi::MidiEventType::NoteOff, ti, index});
                };
                for (size_t ti = 0; ti < parsed.tracks.size(); ++ti) push_event(ti, 0);

                while (!upcoming.empty()) {
                    const NextEvent current = upcoming.top();
                    upcoming.pop();
                    push_event(current.track, current.index + 1);
                    const size_t ti = current.track;
                    const midi::MidiEvent& ev = parsed.tracks[ti].events[current.index];
                    if (ev.channel >= 16 || spare_setup(ti, current.index, ev)) continue;
                    detail::ChannelState& cs = channels_for(ti)[ev.channel];
                    auto& held = held_notes[ev.channel];
                    const HeldKey note_key{ti, ev.data1};

                    switch (ev.type) {
                        case midi::MidiEventType::ProgramChange:
                            cs.program = ev.data1;
                            cs.saw_program_change = true;
                            break;

                        case midi::MidiEventType::ControlChange: {
                            if (ev.data1 == 0) {
                                cs.bank_msb = ev.data2;
                            } else if (ev.data1 == 32) {
                                cs.bank_lsb = ev.data2;
                            } else if (ev.data1 == 64) {
                                bool was_on = cs.sustain_on;
                                cs.sustain_on = ev.data2 >= 64;
                                if (opts.honor_sustain_pedal && was_on && !cs.sustain_on)
                                    end_held_notes(ti, ev.channel, ev.abs_tick, released_by_pedal);
                            } else if (ev.data1 == 65) {
                                cs.portamento_on = ev.data2 >= 64;
                            } else if (ev.data1 == 11) {
                                cs.controller_11 = static_cast<double>(ev.data2) / 127.0;
                                cs.expression = cs.controller_11 * cs.breath_level;
                                cs.expression_history.emplace_back(ev.abs_tick, cs.expression);
                            } else if (ev.data1 == 2 && breath_is_level[track_group[ti]][ev.channel]) {
                                cs.breath = true;
                                cs.breath_level = static_cast<double>(ev.data2) / 127.0;
                                cs.expression = cs.controller_11 * cs.breath_level;
                                cs.expression_history.emplace_back(ev.abs_tick, cs.expression);
                            } else if (ev.data1 == 7) {
                                cs.volume = static_cast<double>(ev.data2) / 127.0;
                                cs.volume_history.emplace_back(ev.abs_tick, cs.volume);
                            } else if (ev.data1 == 10) {
                                cs.pan = std::clamp((static_cast<int>(ev.data2) - 64) / 63.0, -1.0, 1.0);
                            } else if (ev.data1 == 91) {
                                cs.reverb = ev.data2;
                            } else if (ev.data1 == 98 || ev.data1 == 99) {
                                cs.rpn_msb = cs.rpn_lsb = 0x7F;   // the data that follows sets something else, not the bend range
                            } else if (ev.data1 == 120) {
                                end_held_notes(ti, ev.channel, ev.abs_tick, [](const detail::HeldNote&) { return true; });   // all sound off
                            } else if (ev.data1 == 121) {   // reset all controllers; volume, pan and program stay
                                if (opts.honor_sustain_pedal && cs.sustain_on) end_held_notes(ti, ev.channel, ev.abs_tick, released_by_pedal);
                                cs.sustain_on = cs.portamento_on = false;
                                cs.rpn_msb = cs.rpn_lsb = 0x7F;
                                // a note still held by breath control keeps its level, which is its velocity
                                if (cs.expression != 1.0 && !cs.breath) cs.expression_history.emplace_back(ev.abs_tick, 1.0);
                                cs.expression = cs.controller_11 = cs.breath_level = 1.0;
                                cs.breath = false;
                                if (cs.pitch_bend_semitones != 0.0) cs.bend_history.emplace_back(ev.abs_tick, cs.pitch_bend_semitones = 0.0);
                            } else if (ev.data1 >= 123) {   // all notes off, and the mode changes that imply it: the pedal still holds them
                                const bool pedal = opts.honor_sustain_pedal && cs.sustain_on;
                                end_held_notes(ti, ev.channel, ev.abs_tick, [pedal](detail::HeldNote& n) { n.pending_pedal_release = pedal; return !pedal; });
                            } else if (ev.data1 == 101) {
                                cs.rpn_msb = ev.data2;
                            } else if (ev.data1 == 100) {
                                cs.rpn_lsb = ev.data2;
                            } else if (ev.data1 == 6 && cs.rpn_msb == 0 && cs.rpn_lsb == 0) {
                                cs.pitch_bend_range_semitones = static_cast<double>(ev.data2);
                            } else if (ev.data1 == 38 && cs.rpn_msb == 0 && cs.rpn_lsb == 0) {
                                int whole = static_cast<int>(cs.pitch_bend_range_semitones);
                                cs.pitch_bend_range_semitones = whole + static_cast<double>(ev.data2) / 100.0;
                            }
                            break;
                        }

                        case midi::MidiEventType::PitchBend: {
                            int raw14 = (static_cast<int>(ev.data2) << 7) | static_cast<int>(ev.data1);
                            double normalized = (raw14 - 8192) / 8192.0;
                            cs.pitch_bend_semitones = normalized * cs.pitch_bend_range_semitones;
                            cs.bend_history.emplace_back(ev.abs_tick, cs.pitch_bend_semitones);
                            break;
                        }

                        case midi::MidiEventType::NoteOn: {
                            auto existing = held.find(note_key);
                            if (existing != held.end()) {
                                finalize_note(ti, ev.channel, ev.data1, ev.abs_tick, existing->second);
                                held.erase(existing);
                            }
                            detail::HeldNote hn;
                            hn.start_tick = ev.abs_tick;
                            hn.velocity = cs.breath ? uint8_t(127) : ev.data2;   // breath control carries the level then
                            hn.expression_at_onset = cs.expression;
                            hn.volume_at_onset = cs.volume;
                            hn.pan_at_onset = cs.pan;
                            hn.bend_at_onset = cs.pitch_bend_semitones;
                            hn.program_at_onset = cs.program;
                            hn.bank_msb_at_onset = cs.bank_msb;
                            hn.bank_lsb_at_onset = cs.bank_lsb;
                            hn.glide_from_midi = (opts.honor_portamento && cs.portamento_on &&
                                                  cs.last_note_on_pitch >= 0 && cs.last_note_on_pitch != ev.data1)
                                                     ? cs.last_note_on_pitch : -1;
                            held[note_key] = hn;
                            cs.last_note_on_pitch = ev.data1;
                            break;
                        }

                        case midi::MidiEventType::NoteOff: {
                            auto it = held.find(note_key);
                            if (it == held.end()) break;
                            if (opts.honor_sustain_pedal && cs.sustain_on) {
                                it->second.pending_pedal_release = true;
                            } else {
                                finalize_note(ti, ev.channel, ev.data1, ev.abs_tick, it->second);
                                held.erase(it);
                            }
                            break;
                        }

                        default:
                            break;
                    }
                }

                for (int ch = 0; ch < 16; ++ch) {
                    for (auto& [key, hn] : held_notes[static_cast<size_t>(ch)])
                        finalize_note(key.first, ch, key.second, max_tick, hn);
                }

                for (size_t ti = 0; ti < parsed.tracks.size(); ++ti) {
                    const midi::ParsedTrack& raw_track = parsed.tracks[ti];
                    for (auto& [key, notes] : notes_by_track[ti]) {
                        const int channel = std::get<0>(key);
                        const int bank_msb = std::get<1>(key);
                        const int bank_lsb = std::get<2>(key);
                        const int program = std::get<3>(key);
                        if (notes.empty()) continue;
                        std::stable_sort(notes.begin(), notes.end(),
                                          [](const ResolvedNote& a, const ResolvedNote& b) { return a.t < b.t; });

                        MidiPart part;
                        part.source_track_index = static_cast<int>(ti);
                        part.channel = channel;
                        part.port = static_cast<int>(track_group[ti]);
                        part.gm_program = program;
                        part.bank_msb = bank_msb;
                        part.bank_lsb = bank_lsb;
                        part.name = !raw_track.name.empty() ? raw_track.name
                                                             : ("Track" + std::to_string(ti) + "_Ch" + std::to_string(channel));
                        part.program_from_midi_file = channels_for(ti)[static_cast<size_t>(channel)].saw_program_change;

                        // Notation programs write 0 because their own room is not in the file, so nothing gets less than the default
                        part.room_send = 1.0 + 0.8 * std::max(0, channels_for(ti)[static_cast<size_t>(channel)].reverb - 40) / 87.0;

                        if (midi::InstrumentResolver::is_percussion_channel(channel)) {
                            part.is_percussion = true;
                            auto kit = std::make_shared<wauvio::music::DrumKit>(part.name);
                            for (auto& rn : notes)
                                if (!kit->has(rn.midi_note))
                                    kit->map(rn.midi_note, opts.resolver.resolve_percussion(channel, rn.midi_note, bank_msb, bank_lsb));
                            part.drum_kit = kit;
                        } else {
                            int effective_program = program;
                            if (program == 0 && !channels_for(ti)[static_cast<size_t>(channel)].saw_program_change) {
                                int guessed = -1;
                                if (midi::guess_program_from_name(raw_track.name, guessed)) {
                                    effective_program = guessed;
                                    part.gm_program = guessed;
                                }
                            }
                            part.instrument = opts.resolver.resolve_melodic(channel, effective_program, bank_msb, bank_lsb);
                        }

                        part.notes = std::move(notes);
                        music.parts.push_back(std::move(part));
                    }
                }

                music.gm_balance = opts.resolver.balance();
                if (opts.retain_raw_midi)
                    music.raw_midi = std::make_shared<midi::ParsedMidiFile>(std::move(parsed));

                return music;
            }

        }
    }
}
