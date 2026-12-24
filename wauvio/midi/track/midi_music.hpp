#pragma once

#include "../resolution/instrument_resolver.hpp"
#include "../core/midi_types.hpp"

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
                int gm_program = 0;
                int bank_msb = 0;
                int bank_lsb = 0;
                bool is_percussion = false;
                bool program_from_midi_file = false;
                bool instrument_pinned = false;

                midi::InstrumentPtr instrument;
                std::shared_ptr<wauvio::music::DrumKit> drum_kit;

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

                    void add_to(StereoBuffer& mix) const {
                        for (size_t i = 0, n = audio.size(); i < n && offset + i < mix.size(); ++i) {
                            mix.L[offset + i] += audio.L[i];
                            mix.R[offset + i] += audio.R[i];
                        }
                        mix.sub_flags = static_cast<uint8_t>(mix.sub_flags | audio.sub_flags);
                        merge_singers(mix.singers, audio.singers);
                    }
                };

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
                            if (!other.is_percussion || other.channel != p.channel) continue;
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
                            kit->map(n.midi_note, relative >= 0 && p.drum_kit->has(relative) ? p.drum_kit->get(relative) : midi::make_gm_percussion_instrument(n.midi_note));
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

                        if (!n.level_curve.empty()) detail::apply_curve(note_audio, n.level_curve, sample_rate);
                        if (n.volume != 1.0) apply_gain(note_audio, static_cast<float>(std::clamp(n.volume, 0.0, 1.0)));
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

                    for (size_t pi = 0; pi < parts.size(); ++pi) {
                        render_part_span(pi, sample_rate, total).add_to(mix);
                    }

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