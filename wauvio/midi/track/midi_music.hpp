#pragma once

#include "../resolution/instrument_resolver.hpp"
#include "../core/midi_types.hpp"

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
                double expression = 1.0;
                double pitch_bend_semitones = 0.0;
                std::vector<std::pair<double,double>> pitch_bend_curve;
                int glide_from_midi = -1;
            };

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

                StereoBuffer render_part(size_t part_index, int sample_rate, size_t total_len) const {
                    if (sample_rate <= 0) sample_rate = global_config().sample_rate;
                    StereoBuffer out(total_len, 0.0f);
                    out.sub_flags = SUB_MIDI;
                    const MidiPart& p = parts.at(part_index);
                    for (const auto& n : p.notes) {
                        if (!std::isfinite(n.dur) || n.dur <= 0.0 || !std::isfinite(n.t) || n.t < 0.0) continue;
                        const double off_d = n.t * sample_rate;
                        if (off_d >= static_cast<double>(out.size())) continue;

                        StereoBuffer note_audio;
                        if (p.is_percussion) {
                            if (!p.drum_kit) continue;
                            wauvio::music::PlayedNote pn = p.drum_kit->play(n.midi_note, n.dyn,
                                                                     std::min(0.5, std::max(0.08, n.dur)),
                                                                     sample_rate);
                            note_audio = std::move(pn.audio);
                        } else {
                            if (!p.instrument) continue;
                            wauvio::music::Note note(n.midi_note, n.dur, n.dyn, n.articulation);
                            note.expression = n.expression;
                            note.pitch_bend_semitones = n.pitch_bend_semitones;
                            note.pitch_bend_curve = n.pitch_bend_curve;
                            note.glide_from_midi = n.glide_from_midi;
                            wauvio::music::PlayedNote pn = p.instrument->play(note, sample_rate);
                            note_audio = std::move(pn.audio);
                        }

                        const size_t off = static_cast<size_t>(off_d);
                        const size_t n_copy = std::min(note_audio.size(), out.size() - off);
                        for (size_t i = 0; i < n_copy; ++i) {
                            out.L[off + i] += note_audio.L[i];
                            out.R[off + i] += note_audio.R[i];
                        }
                    }
                    return out;
                }

                StereoBuffer render(int sample_rate = 0) const {
                    if (sample_rate <= 0) sample_rate = global_config().sample_rate;
                    size_t total = total_samples(sample_rate);
                    StereoBuffer mix(total, 0.0f);
                    mix.sub_flags = SUB_MIDI;

                    for (size_t pi = 0; pi < parts.size(); ++pi) {
                        StereoBuffer part_audio = render_part(pi, sample_rate, total);
                        for (size_t i = 0; i < part_audio.size(); ++i) {
                            mix.L[i] += part_audio.L[i];
                            mix.R[i] += part_audio.R[i];
                        }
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