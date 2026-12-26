#pragma once

#include "../resolution/instrument_resolver.hpp"
#include "../core/midi_types.hpp"
#include "../../fx/effects/reverb.hpp"

#include <algorithm>
#include <cmath>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace wauvio {
    namespace midi { namespace genre {
        class MidiGenrePreset;
        struct GenreApplyOptions;
    } }

    namespace midi {
        namespace track {

            struct ResolvedNote {
                double t = 0.0;
                double dur = 0.0;
                int midi_note = 60;
                wauvio::music::Dynamics dyn = wauvio::music::Dynamics::mf;
                wauvio::music::Articulation articulation = wauvio::music::Articulation::Sustain;
                double strength = 1.0;     ///< the exact velocity is that of `dyn` times this (0..1)
                double expression = 1.0;   ///< CC 11: how hard the note is played, on top of its velocity
                double volume = 1.0;       ///< CC 7: turns the finished sound up or down, never how hard it is played
                /// CC 11 and CC 7 moves while the note sounds: (seconds from its start, factor on `expression` and `volume`). Empty = none.
                std::vector<std::pair<double,double>> level_curve;
                double pitch_bend_semitones = 0.0;
                std::vector<std::pair<double,double>> pitch_bend_curve;
                int glide_from_midi = -1;
                double pan = 0.0;   ///< channel pan (CC 10) when the note started, -1..1
            };

            namespace detail {
                /// A curve of (seconds, value) points at `t`, with straight lines between the points.
                inline double curve_at(const std::vector<std::pair<double,double>>& curve, double t) {
                    if (t <= curve.front().first) return curve.front().second;
                    const auto next = std::upper_bound(curve.begin(), curve.end(), t, [](double x, const auto& p) { return x < p.first; });
                    if (next == curve.end()) return curve.back().second;
                    const auto& a = *(next - 1);
                    return a.second + (next->second - a.second) * (t - a.first) / (next->first - a.first);
                }

                inline void apply_curve(StereoBuffer& b, const std::vector<std::pair<double,double>>& curve, int sample_rate) {
                    const auto at = [&](size_t i) { return curve_at(curve, static_cast<double>(i) / sample_rate); };
                    const size_t step = 32;
                    double g = at(0);
                    for (size_t i = 0; i < b.size(); i += step) {
                        const double next = at(i + step);
                        for (size_t k = 0; k < step && i + k < b.size(); ++k) {
                            const float now = static_cast<float>(g + (next - g) * static_cast<double>(k) / step);
                            b.L[i + k] *= now; b.R[i + k] *= now;
                        }
                        g = next;
                    }
                }

                /// How far an instrument's own loudness follows velocity: 1 = in step with it, 0 = not at all (an organ).
                inline double velocity_response(const wauvio::music::Instrument& instrument) {
                    static const std::pair<const char*, double> flat[] = {
                        { "Hammond Organ", 0.0 }, { "Church Organ", 0.0 }, { "Reed Organ", 0.3 }, { "Accordion", 0.3 }, { "Bandoneon", 0.4 },
                        { "Harpsichord", 0.0 }, { "Palm-Muted Electric Guitar", 0.2 }, { "Overdriven Electric Guitar", 0.15 },
                        { "Distorted Electric Guitar", 0.05 }, { "Electric Guitar Harmonics", 0.25 },
                    };
                    for (const auto& f : flat) if (instrument.name == f.first) return f.second;
                    return 1.0;
                }

                /// The gain that takes a note to the General MIDI level curve, 40 log10(velocity * expression): twice the
                /// decibels an instrument gives by itself, which would leave quiet notes and quiet parts too loud in a mix.
                inline float gm_velocity_gain(double velocity, double response) {
                    return static_cast<float>(std::pow(std::clamp(velocity, 1e-4, 1.0), 2.0 - response));
                }

                /// Cuts `b` at `from` with a short fade.
                inline void fade_out_at(StereoBuffer& b, size_t from, size_t fade) {
                    if (from + fade >= b.size()) return;
                    b.resize(from + fade);
                    for (size_t i = 0; i < fade; ++i) {
                        const float g = static_cast<float>(0.5 + 0.5 * std::cos(wauvio::PI * static_cast<double>(i) / static_cast<double>(fade)));
                        b.L[from + i] *= g; b.R[from + i] *= g;
                    }
                }
            }

            class MidiPart {
            public:
                std::string name;
                int source_track_index = -1;
                int channel = 0;
                int port = 0;   ///< parts on different ports never share a channel: 0, 1, ... in the order the file uses them
                int gm_program = 0;
                int bank_msb = 0;
                int bank_lsb = 0;
                bool is_percussion = false;
                bool program_from_midi_file = false;
                bool instrument_pinned = false;

                midi::InstrumentPtr instrument;
                std::shared_ptr<wauvio::music::DrumKit> drum_kit;

                /// How much of the part goes to the room, 1 = the usual amount. Set from reverb depth (CC 91).
                double room_send = 1.0;

                std::vector<ResolvedNote> notes;
            };

            class MidiMusic {
            public:
                std::vector<MidiPart> parts;
                double duration_seconds = 0.0;
                double initial_bpm = 120.0;
                uint16_t ticks_per_quarter = 480;
                bool smpte_timing = false;
                std::string source_path;

                /// Velocity, expression and volume follow the General MIDI curve (40 log10). false = as before 2.21.1, half of it in dB.
                bool gm_levels = true;

                /// Drums that a kit of your own lacks are filled in at their General MIDI level. Set from InstrumentResolver::set_balance.
                bool gm_balance = true;

                /// The room all parts stand in, as a share of the dry sound; 0 = dry (default), 0.14 = a small hall. Stems and the Mixer stay dry.
                double room = 0.0;
                double room_seconds = 1.5;

                std::vector<midi::TimeSignatureEvent> time_signatures;
                std::vector<midi::KeySignatureEvent> key_signatures;

                std::shared_ptr<midi::ParsedMidiFile> raw_midi;

                size_t part_count() const noexcept { return parts.size(); }
                const MidiPart& part(size_t index) const { return parts.at(index); }
                MidiPart& part(size_t index) { return parts.at(index); }

                template <typename T>
                void set_instrument(size_t part_index) {
                    if (part_index >= parts.size()) return;
                    parts[part_index].instrument = std::make_shared<T>();
                    parts[part_index].drum_kit.reset();
                    parts[part_index].is_percussion = false;
                }

                void set_instrument(size_t part_index, midi::InstrumentPtr instr) {
                    if (part_index >= parts.size()) return;
                    parts[part_index].instrument = std::move(instr);
                    parts[part_index].drum_kit.reset();
                    parts[part_index].is_percussion = false;
                }

                void set_drum_kit(size_t part_index, std::shared_ptr<wauvio::music::DrumKit> kit) {
                    if (part_index >= parts.size()) return;
                    parts[part_index].drum_kit = std::move(kit);
                    parts[part_index].instrument.reset();
                    parts[part_index].is_percussion = true;
                }

                void pin_instrument(size_t part_index) {
                    if (part_index < parts.size()) parts[part_index].instrument_pinned = true;
                }
                void unpin_instrument(size_t part_index) {
                    if (part_index < parts.size()) parts[part_index].instrument_pinned = false;
                }

                void setGenre(std::shared_ptr<const midi::genre::MidiGenrePreset> preset);
                void setGenre(std::shared_ptr<const midi::genre::MidiGenrePreset> preset,
                              const midi::genre::GenreApplyOptions& options);
                void clearGenre();
                bool has_genre() const noexcept { return genre_preset_ != nullptr; }
                std::shared_ptr<const midi::genre::MidiGenrePreset> current_genre() const noexcept { return genre_preset_; }

                size_t total_samples(int sample_rate) const {
                    if (sample_rate <= 0) sample_rate = global_config().sample_rate;
                    const double d = std::isfinite(duration_seconds) ? std::max(0.0, duration_seconds) : 0.0;
                    return static_cast<size_t>((d + 2.0) * sample_rate) + 1;
                }

                /// One rendered part, without the silence before its first and after its last note.
                struct PartAudio {
                    size_t       offset = 0;
                    StereoBuffer audio;

                    void add_to(StereoBuffer& mix, float gain = 1.0f) const {
                        for (size_t i = 0, n = audio.size(); i < n && offset + i < mix.size(); ++i) {
                            mix.L[offset + i] += gain * audio.L[i];
                            mix.R[offset + i] += gain * audio.R[i];
                        }
                        mix.sub_flags = static_cast<uint8_t>(mix.sub_flags | audio.sub_flags);
                        merge_singers(mix.singers, audio.singers);
                    }
                };

                /// Adds the reverb of `send`, the parts by their room_send, to `mix`.
                void add_room(StereoBuffer& mix, StereoBuffer& send, int sample_rate) const {
                    if (room <= 0.0 || send.size() == 0) return;
                    wauvio::fx::FdnReverb reverb;
                    reverb.decay_s = room_seconds; reverb.predelay_ms = 18.0; reverb.size = 0.8;
                    reverb.lowcut_hz = 200.0; reverb.damping_hz = 5000.0; reverb.mix = 1.0;
                    reverb.prepare(sample_rate);
                    reverb.process(send.L.data(), send.R.data(), send.size());
                    const float wet = static_cast<float>(room);
                    for (size_t i = 0, n = std::min(mix.size(), send.size()); i < n; ++i) { mix.L[i] += wet * send.L[i]; mix.R[i] += wet * send.R[i]; }
                }

                StereoBuffer render_part(size_t part_index, int sample_rate, size_t total_len) const {
                    StereoBuffer out(total_len, 0.0f);
                    out.sub_flags = SUB_MIDI;
                    render_part_span(part_index, sample_rate, total_len).add_to(out);
                    return out;
                }

                PartAudio render_part_span(size_t part_index, int sample_rate, size_t total_len) const {
                    if (sample_rate <= 0) sample_rate = global_config().sample_rate;
                    PartAudio span;
                    StereoBuffer& out = span.audio;
                    out.sub_flags = SUB_MIDI;
                    const MidiPart& p = parts.at(part_index);
                    double first_onset = -1.0;
                    for (const auto& n : p.notes)
                        if (std::isfinite(n.t) && n.t >= 0.0 && (first_onset < 0.0 || n.t < first_onset)) first_onset = n.t;
                    if (first_onset < 0.0 || first_onset * sample_rate >= static_cast<double>(total_len)) return span;
                    span.offset = static_cast<size_t>(first_onset * sample_rate);
                    // Hi-hats share one pair of cymbals: the next closed, pedal or open hit stops an open one that still rings,
                    // also when the file keeps every drum on a track of its own
                    const auto is_hat = [](int note) { return note == 42 || note == 44 || note == 46; };
                    std::vector<double> hat_times;
                    if (p.is_percussion)
                        for (const auto& other : parts) {
                            if (!other.is_percussion || other.channel != p.channel || other.port != p.port) continue;
                            for (const auto& n : other.notes) if (is_hat(n.midi_note) && std::isfinite(n.t) && std::isfinite(n.dur) && n.dur > 0.0) hat_times.push_back(n.t);
                        }
                    std::sort(hat_times.begin(), hat_times.end());
                    // A drum the kit does not have is played by its closest relative in the kit, or else by the General MIDI
                    // sound. Map a note to nullptr to keep it silent.
                    std::shared_ptr<wauvio::music::DrumKit> kit = p.drum_kit;
                    if (p.is_percussion && kit)
                        for (const auto& n : p.notes) {
                            if (n.midi_note < 35 || n.midi_note > 81 || kit->has(n.midi_note)) continue;
                            if (kit == p.drum_kit) kit = std::make_shared<wauvio::music::DrumKit>(*kit);
                            static constexpr int relatives[][2] = { { 35, 36 }, { 38, 40 }, { 42, 44 }, { 49, 57 }, { 51, 59 } };
                            int relative = -1;
                            for (const auto& r : relatives) if (n.midi_note == r[0] || n.midi_note == r[1]) relative = r[0] + r[1] - n.midi_note;
                            kit->map(n.midi_note, relative >= 0 && p.drum_kit->has(relative) ? p.drum_kit->get(relative)
                                                      : midi::at_level(midi::make_gm_percussion_instrument(n.midi_note), gm_balance ? midi::gm_percussion_level_db(n.midi_note) : 0.0f));
                        }
                    uint32_t take = 0;
                    for (const auto& n : p.notes) {
                        if (!std::isfinite(n.dur) || n.dur <= 0.0 || !std::isfinite(n.t) || n.t < 0.0) continue;
                        const double off_d = n.t * sample_rate;
                        if (off_d >= static_cast<double>(total_len)) continue;
                        ++take;

                        StereoBuffer note_audio;
                        if (p.is_percussion) {
                            if (!kit) continue;
                            wauvio::music::PlayedNote pn = kit->play(n.midi_note, n.dyn,
                                                                     std::min(0.5, std::max(0.08, n.dur)),
                                                                     sample_rate, take, n.strength);
                            note_audio = std::move(pn.audio);
                            const auto next_hat = n.midi_note == 46 ? std::upper_bound(hat_times.begin(), hat_times.end(), n.t + 1e-6) : hat_times.end();
                            if (next_hat != hat_times.end())
                                detail::fade_out_at(note_audio, static_cast<size_t>((*next_hat - n.t) * sample_rate), std::max<size_t>(1, static_cast<size_t>(0.012 * sample_rate)));
                            if (n.expression != 1.0) apply_gain(note_audio, static_cast<float>(std::clamp(n.expression, 0.0, 1.0)));
                        } else {
                            if (!p.instrument) continue;
                            wauvio::music::Note note(n.midi_note, n.dur, n.dyn, n.articulation);
                            note.expression = n.expression * n.strength;
                            note.take = take;
                            note.pitch_bend_semitones = n.pitch_bend_semitones;
                            note.pitch_bend_curve = n.pitch_bend_curve;
                            note.glide_from_midi = n.glide_from_midi;
                            wauvio::music::PlayedNote pn = p.instrument->play(note, sample_rate);
                            note_audio = std::move(pn.audio);
                        }

                        for (int k = gm_levels ? 2 : 1; k > 0; --k) {
                            if (!n.level_curve.empty()) detail::apply_curve(note_audio, n.level_curve, sample_rate);
                            if (n.volume != 1.0) apply_gain(note_audio, static_cast<float>(std::clamp(n.volume, 0.0, 1.0)));
                        }
                        if (gm_levels)
                            apply_gain(note_audio, detail::gm_velocity_gain(wauvio::music::dynamics_to_velocity(n.dyn) * n.strength * n.expression,
                                                                            p.is_percussion ? 1.0 : detail::velocity_response(*p.instrument)));
                        if (n.pan != 0.0) {
                            pan_stereo(note_audio, static_cast<float>(n.pan));
                            apply_gain(note_audio, 1.41421356f);   // a centred note is not turned down, so match it
                        }

                        const size_t onset  = static_cast<size_t>(off_d);
                        const size_t end_fade = std::min(total_len - onset, static_cast<size_t>(0.05 * sample_rate));
                        detail::fade_out_at(note_audio, total_len - onset - end_fade, end_fade);   // still ringing when the song ends
                        const size_t n_copy = std::min(note_audio.size(), total_len - onset);
                        const size_t off    = onset - span.offset;
                        if (off + n_copy > out.size()) out.resize(off + n_copy);
                        for (size_t i = 0; i < n_copy; ++i) {
                            out.L[off + i] += note_audio.L[i];
                            out.R[off + i] += note_audio.R[i];
                        }
                    }
                    return span;
                }

                StereoBuffer render(int sample_rate = 0) const {
                    if (sample_rate <= 0) sample_rate = global_config().sample_rate;
                    size_t total = total_samples(sample_rate);
                    StereoBuffer mix(total, 0.0f);
                    mix.sub_flags = SUB_MIDI;

                    StereoBuffer send(room > 0.0 ? total : 0, 0.0f);
                    for (size_t pi = 0; pi < parts.size(); ++pi) {
                        const PartAudio part = render_part_span(pi, sample_rate, total);
                        part.add_to(mix);
                        part.add_to(send, static_cast<float>(parts[pi].room_send));
                    }
                    add_room(mix, send, sample_rate);

                    normalize(mix, 0.92f);
                    clamp_buffer(mix);
                    return mix;
                }

            private:
                std::shared_ptr<const midi::genre::MidiGenrePreset> genre_preset_;
                std::vector<MidiPart> pristine_parts_;
                double pristine_duration_seconds_ = 0.0;
                bool has_pristine_ = false;

                std::vector<bool> pristine_has_instrument_style_;
                std::vector<wauvio::music::genre::InstrumentStyleBaseline> pristine_instrument_style_;
                std::vector<std::vector<std::pair<int, wauvio::music::genre::InstrumentStyleBaseline>>> pristine_percussion_style_;
            };

        }
    }
}