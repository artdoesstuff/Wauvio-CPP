#pragma once

#include "midi_music.hpp"
#include "../core/tempo_map.hpp"

#include <algorithm>
#include <cmath>
#include <fstream>

namespace wauvio {
    namespace midi {
        namespace track {

            namespace writer_detail {

                inline void write_vlq(std::vector<uint8_t>& out, uint32_t value) {
                    if (value > 0x0FFFFFFFu) value = 0x0FFFFFFFu;
                    uint32_t buffer = value & 0x7F;
                    while ((value >>= 7)) {
                        buffer <<= 8;
                        buffer |= ((value & 0x7F) | 0x80);
                    }
                    while (true) {
                        out.push_back(static_cast<uint8_t>(buffer & 0xFF));
                        if (buffer & 0x80) buffer >>= 8;
                        else break;
                    }
                }

                inline void write_u32be(std::vector<uint8_t>& out, uint32_t v) {
                    out.push_back(static_cast<uint8_t>((v >> 24) & 0xFF));
                    out.push_back(static_cast<uint8_t>((v >> 16) & 0xFF));
                    out.push_back(static_cast<uint8_t>((v >> 8) & 0xFF));
                    out.push_back(static_cast<uint8_t>(v & 0xFF));
                }
                inline void write_u16be(std::vector<uint8_t>& out, uint16_t v) {
                    out.push_back(static_cast<uint8_t>((v >> 8) & 0xFF));
                    out.push_back(static_cast<uint8_t>(v & 0xFF));
                }

                struct RawEvent {
                    uint64_t tick;
                    std::vector<uint8_t> bytes;
                };

                class MidiTrackBuilder {
                public:
                    void add(uint64_t tick, std::vector<uint8_t> bytes) { events_.push_back({tick, std::move(bytes)}); }

                    void add_track_name(uint64_t tick, const std::string& name) {
                        std::vector<uint8_t> b{0xFF, 0x03};
                        write_vlq(b, static_cast<uint32_t>(name.size()));
                        b.insert(b.end(), name.begin(), name.end());
                        add(tick, std::move(b));
                    }

                    void add_tempo(uint64_t tick, uint32_t micros_per_quarter) {
                        std::vector<uint8_t> b{0xFF, 0x51, 0x03,
                            static_cast<uint8_t>((micros_per_quarter >> 16) & 0xFF),
                            static_cast<uint8_t>((micros_per_quarter >> 8) & 0xFF),
                            static_cast<uint8_t>(micros_per_quarter & 0xFF)};
                        add(tick, std::move(b));
                    }

                    void add_program_change(uint64_t tick, int channel, int program) {
                        add(tick, {static_cast<uint8_t>(0xC0 | (channel & 0x0F)), static_cast<uint8_t>(program & 0x7F)});
                    }

                    void add_control_change(uint64_t tick, int channel, int controller, int value) {
                        add(tick, {static_cast<uint8_t>(0xB0 | (channel & 0x0F)),
                                   static_cast<uint8_t>(controller & 0x7F), static_cast<uint8_t>(value & 0x7F)});
                    }

                    void add_note_on(uint64_t tick, int channel, int note, int velocity) {
                        add(tick, {static_cast<uint8_t>(0x90 | (channel & 0x0F)),
                                   static_cast<uint8_t>(std::clamp(note, 0, 127)), static_cast<uint8_t>(std::clamp(velocity, 1, 127))});
                    }

                    void add_note_off(uint64_t tick, int channel, int note) {
                        add(tick, {static_cast<uint8_t>(0x80 | (channel & 0x0F)), static_cast<uint8_t>(note & 0x7F), 0});
                    }

                    void add_pitch_bend(uint64_t tick, int channel, int value14) {
                        value14 = std::clamp(value14, 0, 16383);
                        add(tick, {static_cast<uint8_t>(0xE0 | (channel & 0x0F)),
                                   static_cast<uint8_t>(value14 & 0x7F), static_cast<uint8_t>((value14 >> 7) & 0x7F)});
                    }

                    std::vector<uint8_t> serialize() const {
                        std::vector<RawEvent> sorted = events_;
                        std::stable_sort(sorted.begin(), sorted.end(),
                                          [](const RawEvent& a, const RawEvent& b) { return a.tick < b.tick; });

                        std::vector<uint8_t> body;
                        uint64_t last_tick = 0;
                        for (auto& e : sorted) {
                            uint32_t delta = static_cast<uint32_t>(e.tick - last_tick);
                            last_tick = e.tick;
                            write_vlq(body, delta);
                            body.insert(body.end(), e.bytes.begin(), e.bytes.end());
                        }
                        write_vlq(body, 0);
                        body.insert(body.end(), {0xFF, 0x2F, 0x00});

                        std::vector<uint8_t> chunk;
                        chunk.insert(chunk.end(), {'M','T','r','k'});
                        write_u32be(chunk, static_cast<uint32_t>(body.size()));
                        chunk.insert(chunk.end(), body.begin(), body.end());
                        return chunk;
                    }

                private:
                    std::vector<RawEvent> events_;
                };

                /// Writes the volume, pan and pitch bend of notes as channel events. MIDI has no per-note
                /// form of these, so each is sent just before the note, and only when it changed.
                class NoteExpressionWriter {
                public:
                    NoteExpressionWriter(MidiTrackBuilder& tb, int channel) : tb_(tb), channel_(channel) {}

                    /// Call once, before any note, with the largest bend of the part in semitones.
                    void set_bend_range(double max_abs_semitones) {
                        range_ = std::clamp(static_cast<int>(std::ceil(max_abs_semitones - 1e-9)), 2, 96);
                        if (range_ == 2) return;
                        tb_.add_control_change(0, channel_, 101, 0);
                        tb_.add_control_change(0, channel_, 100, 0);
                        tb_.add_control_change(0, channel_, 6, range_);
                        tb_.add_control_change(0, channel_, 38, 0);
                    }

                    void before_note(uint64_t tick, double level, double pan, double bend_semitones, double volume = 1.0) {
                        const int vol = std::clamp(static_cast<int>(std::lround(volume * 127.0)), 0, 127);
                        if (vol != volume_) { tb_.add_control_change(tick, channel_, 7, vol); volume_ = vol; }
                        expression(tick, level);
                        const int p = std::clamp(64 + static_cast<int>(std::lround(pan * 63.0)), 0, 127);
                        if (p != pan_) { tb_.add_control_change(tick, channel_, 10, p); pan_ = p; }
                        bend(tick, bend_semitones);
                    }

                    void bend(uint64_t tick, double semitones) {
                        const int value = std::clamp(8192 + static_cast<int>(std::lround(semitones / range_ * 8192.0)), 0, 16383);
                        if (value != bend_) { tb_.add_pitch_bend(tick, channel_, value); bend_ = value; }
                    }

                    void expression(uint64_t tick, double value) {
                        const int expr = std::clamp(static_cast<int>(std::lround(value * 127.0)), 0, 127);
                        if (expr != expression_) { tb_.add_control_change(tick, channel_, 11, expr); expression_ = expr; }
                    }

                    /// A bend curve (seconds from the note start, semitones), in steps of at most 20 ms.
                    /// `tick_at` turns seconds from the note start into a tick.
                    template <class TickAt>
                    void bend_curve(const std::vector<std::pair<double, double>>& curve, double duration, TickAt tick_at) {
                        steps(curve, duration, [&](double t, double value) { bend(tick_at(t), value); });
                    }

                    /// A ResolvedNote::level_curve, written as moves of `peak` expression.
                    template <class TickAt>
                    void level_curve(const std::vector<std::pair<double, double>>& curve, double peak, double duration, TickAt tick_at) {
                        steps(curve, duration, [&](double t, double value) { expression(tick_at(t), peak * value); });
                    }

                private:
                    template <class Send>
                    static void steps(const std::vector<std::pair<double, double>>& curve, double duration, Send send) {
                        for (size_t i = 0; i < curve.size() && curve[i].first <= duration; ++i) {
                            send(curve[i].first, curve[i].second);
                            if (i + 1 >= curve.size()) break;
                            const double span  = curve[i + 1].first - curve[i].first;
                            const int    steps = std::clamp(static_cast<int>(std::ceil(span / 0.02)), 1, 5000);
                            for (int k = 1; k < steps; ++k) {
                                const double f = static_cast<double>(k) / steps;
                                const double t = curve[i].first + f * span;
                                if (t > duration) break;
                                send(t, curve[i].second + f * (curve[i + 1].second - curve[i].second));
                            }
                        }
                    }

                    MidiTrackBuilder& tb_;
                    int channel_;
                    int range_      = 2;
                    int expression_ = 127;
                    int volume_     = 127;
                    int pan_        = 64;
                    int bend_       = 8192;
                };

                /// Works for music::Note and ResolvedNote.
                template <class NoteT>
                inline double max_abs_bend(const NoteT& n) {
                    double m = n.pitch_bend_curve.empty() ? std::abs(n.pitch_bend_semitones) : 0.0;
                    for (auto& p : n.pitch_bend_curve) m = std::max(m, std::abs(p.second));
                    return m;
                }

                inline void write_file(const std::string& path, uint16_t format, uint16_t ntrks, uint16_t division,
                                        const std::vector<std::vector<uint8_t>>& track_chunks)
                {
                    std::vector<uint8_t> out;
                    out.insert(out.end(), {'M','T','h','d'});
                    write_u32be(out, 6);
                    write_u16be(out, format);
                    write_u16be(out, ntrks);
                    write_u16be(out, division);
                    for (auto& tc : track_chunks) out.insert(out.end(), tc.begin(), tc.end());

                    std::ofstream f(path, std::ios::binary);
                    if (!f) throw std::runtime_error("save_midi: cannot open for writing: " + path);
                    f.write(reinterpret_cast<const char*>(out.data()), static_cast<std::streamsize>(out.size()));
                    if (!f) throw std::runtime_error("save_midi: write failed: " + path);
                }

            }

            inline void save_midi(const wauvio::music::Arrangement& arr, const std::string& path, int ppq = 480) {
                using namespace writer_detail;
                ppq = std::clamp(ppq, 1, 0x7FFF);
                double bpm = arr.tempo.bpm > 0.0 ? arr.tempo.bpm : 120.0;
                double ticks_per_sec = ppq * bpm / 60.0;
                uint32_t mpq = static_cast<uint32_t>(std::llround(60000000.0 / bpm));

                std::vector<std::vector<uint8_t>> chunks;

                MidiTrackBuilder tempo_track;
                tempo_track.add_tempo(0, mpq);
                chunks.push_back(tempo_track.serialize());

                for (size_t ti = 0; ti < arr.track_count(); ++ti) {
                    const wauvio::music::Track& t = arr.track_at(ti);
                    int slot = static_cast<int>(ti % 15); int channel = slot < 9 ? slot : slot + 1;

                    MidiTrackBuilder tb;
                    if (!t.name.empty()) tb.add_track_name(0, t.name);
                    const wauvio::music::Instrument* instr = t.instrument();
                    tb.add_program_change(0, channel, instr ? midi::gm_program_for_instrument(instr->name) : 0);
                    const double instrument_pan = instr ? instr->pan : 0.0;

                    NoteExpressionWriter expression(tb, channel);
                    double max_bend = 0.0;
                    for (size_t ei = 0; ei < t.entry_count(); ++ei)
                        if (!t.entry_is_chord(ei)) max_bend = std::max(max_bend, max_abs_bend(t.entry_note(ei)));
                    expression.set_bend_range(max_bend);

                    auto onsets = t.entry_onsets();
                    double base_offset = arr.start_time_at(ti);
                    for (size_t ei = 0; ei < t.entry_count(); ++ei) {
                        double onset_sec = base_offset + onsets[ei];
                        uint64_t onset_tick = static_cast<uint64_t>(std::max(0LL, std::llround(onset_sec * ticks_per_sec)));

                        if (t.entry_is_chord(ei)) {
                            const wauvio::music::Chord& c = t.entry_chord(ei);
                            uint64_t end_tick = static_cast<uint64_t>(std::max(0LL, std::llround((onset_sec + std::max(0.0, c.duration)) * ticks_per_sec)));
                            int vel = static_cast<int>(std::lround(wauvio::music::dynamics_to_velocity(c.dynamics) * 127.0));
                            expression.before_note(onset_tick, 1.0, instrument_pan, 0.0);
                            for (int note : c.midi_notes) tb.add_note_on(onset_tick, channel, note, vel);
                            for (int note : c.midi_notes) tb.add_note_off(end_tick, channel, note);
                        } else {
                            const wauvio::music::Note& n = t.entry_note(ei);
                            if (n.is_rest()) continue;
                            uint64_t end_tick = static_cast<uint64_t>(std::max(0LL, std::llround((onset_sec + std::max(0.0, n.duration)) * ticks_per_sec)));
                            int vel = static_cast<int>(std::lround(wauvio::music::dynamics_to_velocity(n.dynamics) * 127.0));
                            expression.before_note(onset_tick, n.expression, std::clamp(n.pan + instrument_pan, -1.0, 1.0), n.bend_at(0.0));
                            tb.add_note_on(onset_tick, channel, n.midi_note, vel);
                            expression.bend_curve(n.pitch_bend_curve, n.duration, [&](double sec) {
                                return static_cast<uint64_t>(std::max(0LL, std::llround((onset_sec + sec) * ticks_per_sec)));
                            });
                            tb.add_note_off(end_tick, channel, n.midi_note);
                        }
                    }
                    chunks.push_back(tb.serialize());
                }

                write_file(path, 1, static_cast<uint16_t>(chunks.size()), static_cast<uint16_t>(ppq), chunks);
            }

            inline void save_midi(const MidiMusic& music, const std::string& path) {
                using namespace writer_detail;
                int ppq = music.ticks_per_quarter > 0 ? music.ticks_per_quarter : 480;

                midi::TempoMap tempo_map;
                if (music.raw_midi) {
                    for (auto& tr : music.raw_midi->tracks)
                        for (auto& ev : tr.events)
                            if (ev.type == midi::MidiEventType::Meta && ev.meta_type == 0x51 && ev.meta_data.size() == 3) {
                                uint32_t mpq = (static_cast<uint32_t>(ev.meta_data[0]) << 16) |
                                               (static_cast<uint32_t>(ev.meta_data[1]) << 8) |
                                               static_cast<uint32_t>(ev.meta_data[2]);
                                if (mpq > 0) tempo_map.add_tempo_event(ev.abs_tick, mpq);
                            }
                    tempo_map.finalize(static_cast<uint16_t>(ppq));
                } else {
                    tempo_map.add_tempo_event(0, static_cast<uint32_t>(std::llround(60000000.0 / std::max(1.0, music.initial_bpm))));
                    tempo_map.finalize(static_cast<uint16_t>(ppq));
                }

                std::vector<std::vector<uint8_t>> chunks;

                MidiTrackBuilder tempo_track;
                for (auto& te : tempo_map.tempo_events()) tempo_track.add_tempo(te.first, te.second);
                chunks.push_back(tempo_track.serialize());

                for (size_t pi = 0; pi < music.part_count(); ++pi) {
                    const MidiPart& p = music.part(pi);
                    MidiTrackBuilder tb;
                    const int channel = p.is_percussion ? 9 : p.channel;
                    if (!p.name.empty()) tb.add_track_name(0, p.name);
                    if (p.bank_msb != 0) tb.add_control_change(0, channel, 0, p.bank_msb);
                    if (p.bank_lsb != 0) tb.add_control_change(0, channel, 32, p.bank_lsb);
                    if (!p.is_percussion) {
                        const bool banked = p.bank_msb != 0 || p.bank_lsb != 0;
                        tb.add_program_change(0, channel, (banked || !p.instrument)
                            ? p.gm_program : midi::gm_program_for_instrument(p.instrument->name, p.gm_program));
                    }

                    NoteExpressionWriter expression(tb, channel);
                    double max_bend = 0.0;
                    for (auto& n : p.notes) max_bend = std::max(max_bend, max_abs_bend(n));
                    expression.set_bend_range(max_bend);

                    for (auto& n : p.notes) {
                        uint64_t onset_tick = tempo_map.seconds_to_ticks(n.t);
                        uint64_t end_tick = tempo_map.seconds_to_ticks(n.t + n.dur);
                        int vel = static_cast<int>(std::lround(wauvio::music::dynamics_to_velocity(n.dyn) * n.strength * 127.0));
                        const auto tick_at = [&](double sec) { return static_cast<uint64_t>(tempo_map.seconds_to_ticks(n.t + sec)); };
                        expression.before_note(onset_tick, n.expression * (n.level_curve.empty() ? 1.0 : n.level_curve.front().second), n.pan,
                                               n.pitch_bend_curve.empty() ? n.pitch_bend_semitones : n.pitch_bend_curve.front().second, n.volume);
                        tb.add_note_on(onset_tick, channel, n.midi_note, vel);
                        expression.bend_curve(n.pitch_bend_curve, n.dur, tick_at);
                        expression.level_curve(n.level_curve, n.expression, n.dur, tick_at);
                        tb.add_note_off(end_tick, channel, n.midi_note);
                    }
                    chunks.push_back(tb.serialize());
                }

                write_file(path, 1, static_cast<uint16_t>(chunks.size()), static_cast<uint16_t>(ppq), chunks);
            }

        }
    }
}