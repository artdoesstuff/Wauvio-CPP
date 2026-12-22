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
                    double expression = 1.0;
                    double volume = 1.0;
                    double pan = 0.0;
                    bool saw_program_change = false;
                    std::vector<std::pair<uint64_t,double>> bend_history;
                    int last_note_on_pitch = -1;
                    int rpn_msb = 0x7F;
                    int rpn_lsb = 0x7F;
                };

                struct HeldNote {
                    uint64_t start_tick = 0;
                    uint8_t velocity = 64;
                    double expression_at_onset = 1.0;
                    double pan_at_onset = 0.0;
                    double bend_at_onset = 0.0;
                    int glide_from_midi = -1;
                    int program_at_onset = 0;
                    int bank_msb_at_onset = 0;
                    int bank_lsb_at_onset = 0;
                    bool pending_pedal_release = false;
                };

                inline wauvio::music::Dynamics velocity_to_dynamics_u8(uint8_t v) {
                    return wauvio::music::velocity_to_dynamics(static_cast<double>(v) / 127.0);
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
                // pan, pedal and bend set in one track apply to the others. In a format 2 file every track
                // is a separate piece with its own channels.
                using ChannelStates = std::array<detail::ChannelState, 16>;
                const bool independent_tracks = (parsed.format == 2);
                std::vector<ChannelStates> channel_states(independent_tracks ? std::max<size_t>(1, parsed.tracks.size()) : 1);
                for (auto& states : channel_states)
                    for (auto& cs : states) cs.pitch_bend_range_semitones = opts.pitch_bend_range_semitones;
                auto channels_for = [&](size_t ti) -> ChannelStates& { return channel_states[independent_tracks ? ti : 0]; };
                auto shares_channels = [&](size_t a, size_t b) { return !independent_tracks || a == b; };

                using HeldKey = std::pair<size_t, int>; // track, note
                std::array<std::map<HeldKey, detail::HeldNote>, 16> held_notes{};
                std::vector<std::map<PartKey, std::vector<ResolvedNote>>> notes_by_track(parsed.tracks.size());

                auto build_bend_curve = [&](const detail::ChannelState& cs, uint64_t start_tick, uint64_t end_tick, double onset_bend) {
                    std::vector<std::pair<double,double>> curve;
                    const auto& hist = cs.bend_history;
                    if (hist.empty()) return curve;

                    auto it = std::lower_bound(hist.begin(), hist.end(), start_tick,
                        [](const std::pair<uint64_t,double>& e, uint64_t tick) { return e.first < tick; });

                    double t0 = tempo_map.tick_to_seconds(start_tick);
                    curve.emplace_back(0.0, onset_bend);
                    bool changed = false;
                    for (; it != hist.end() && it->first <= end_tick; ++it) {
                        double rel = tempo_map.tick_to_seconds(it->first) - t0;
                        if (rel < 0.0) rel = 0.0;
                        curve.emplace_back(rel, it->second);
                        changed = true;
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
                    rn.dyn = detail::velocity_to_dynamics_u8(held.velocity);
                    rn.expression = held.expression_at_onset;
                    rn.pan = held.pan_at_onset;
                    rn.pitch_bend_semitones = held.bend_at_onset;
                    rn.pitch_bend_curve = build_bend_curve(channels_for(ti)[static_cast<size_t>(channel)], held.start_tick, end_tick, held.bend_at_onset);
                    rn.glide_from_midi = held.glide_from_midi;
                    PartKey key{channel, held.bank_msb_at_onset, held.bank_lsb_at_onset, held.program_at_onset};
                    notes_by_track[ti][key].push_back(std::move(rn));
                };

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
                    if (ev.channel >= 16) continue;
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
                                if (opts.honor_sustain_pedal && was_on && !cs.sustain_on) {
                                    for (auto it = held.begin(); it != held.end();) {
                                        const size_t note_track = it->first.first;
                                        if (it->second.pending_pedal_release && shares_channels(note_track, ti)) {
                                            finalize_note(note_track, ev.channel, it->first.second, ev.abs_tick, it->second);
                                            it = held.erase(it);
                                        } else {
                                            ++it;
                                        }
                                    }
                                }
                            } else if (ev.data1 == 65) {
                                cs.portamento_on = ev.data2 >= 64;
                            } else if (ev.data1 == 11) {
                                cs.expression = static_cast<double>(ev.data2) / 127.0;
                            } else if (ev.data1 == 7) {
                                cs.volume = static_cast<double>(ev.data2) / 127.0;
                            } else if (ev.data1 == 10) {
                                cs.pan = std::clamp((static_cast<int>(ev.data2) - 64) / 63.0, -1.0, 1.0);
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
                            hn.velocity = ev.data2;
                            hn.expression_at_onset = cs.expression * cs.volume;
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
                        part.gm_program = program;
                        part.bank_msb = bank_msb;
                        part.bank_lsb = bank_lsb;
                        part.name = !raw_track.name.empty() ? raw_track.name
                                                             : ("Track" + std::to_string(ti) + "_Ch" + std::to_string(channel));
                        part.program_from_midi_file = channels_for(ti)[static_cast<size_t>(channel)].saw_program_change;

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

                if (opts.retain_raw_midi)
                    music.raw_midi = std::make_shared<midi::ParsedMidiFile>(std::move(parsed));

                return music;
            }

        }
    }
}
