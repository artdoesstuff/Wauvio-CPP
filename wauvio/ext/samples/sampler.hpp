#pragma once

#include "sampling.hpp"
#include "../../analyze/rhythm.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace wauvio {
    namespace music {

        // =====================================================================
        //  SamplerInstrument — Chromatic WAV Sampler & Onset/Equal Loop Slicer
        //
        //  Builds directly on SampledInstrument / SampleZone / load_wav (preserving
        //  wauv watermark provenance), adding:
        //    - Single-call WAV or StereoBuffer loading (with optional reversal)
        //    - Chromatic pitch-shifting with cubic/linear interpolation & loop points
        //    - Equal-division loop slicing (`slice_equal`)
        //    - Automatic transient onset slicing via wauvio::analyze::detect_onsets (`slice_by_onsets`)
        //    - Manual slice points (`slice_at_times`) mapped to consecutive MIDI keys
        //    - Slice metadata inspection for DAW/Melovio Studio waveform UIs
        // =====================================================================

        struct SliceRegion {
            int    midi_note    = 36;
            size_t start_sample = 0;
            size_t end_sample   = 0;
            double start_sec    = 0.0;
            double end_sec      = 0.0;
        };

        class SamplerInstrument : public SampledInstrument {
        public:
            SamplerInstrument() { name = "Sampler"; }

            static SamplerInstrument from_wav(const std::string& path, int root_midi = 60,
                                              const std::string& label = "") {
                SamplerInstrument s;
                s.load_wav_file(path, root_midi);
                if (!label.empty()) s.name = label;
                return s;
            }

            static SamplerInstrument from_buffer(StereoBuffer audio, int sample_rate = 0,
                                                 int root_midi = 60, const std::string& label = "Sampler") {
                SamplerInstrument s;
                s.name = label;
                s.load_buffer(std::move(audio), sample_rate, root_midi);
                return s;
            }

            static SamplerInstrument from_mono(const Buffer& mono, int sample_rate = 0,
                                               int root_midi = 60, const std::string& label = "Sampler") {
                StereoBuffer sb;
                sb.L = mono;
                sb.R = mono;
                return from_buffer(std::move(sb), sample_rate, root_midi, label);
            }

            SamplerInstrument& load_wav_file(const std::string& path, int root_midi = 60) {
                WavData w = load_wav(path);
                source_path_ = path;
                if (name == "Sampler") {
                    const size_t slash = path.find_last_of("/\\");
                    name = (slash != std::string::npos) ? path.substr(slash + 1) : path;
                }
                return load_buffer(std::move(w.audio), w.sample_rate, root_midi);
            }

            SamplerInstrument& load_buffer(StereoBuffer audio, int sample_rate = 0, int root_midi = 60) {
                if (sample_rate <= 0) sample_rate = global_config().sample_rate;
                source_sr_   = sample_rate;
                root_midi_   = std::clamp(root_midi, 0, 127);
                shared_src_  = std::make_shared<StereoBuffer>(std::move(audio));
                sliced_      = false;
                slices_.clear();
                rebuild_chromatic_zone();
                return *this;
            }

            /// Reverse the underlying sample buffer in place and refresh zones/slices.
            SamplerInstrument& reverse() {
                if (!shared_src_ || shared_src_->empty()) return *this;
                auto rev = std::make_shared<StereoBuffer>(*shared_src_);
                std::reverse(rev->L.begin(), rev->L.end());
                std::reverse(rev->R.begin(), rev->R.end());
                shared_src_ = std::move(rev);
                if (sliced_) {
                    std::vector<double> times;
                    for (const auto& sl : slices_) times.push_back(sl.start_sec);
                    const int base = slices_.empty() ? 36 : slices_.front().midi_note;
                    slice_at_times(times, base, slice_pitch_lock_);
                } else {
                    rebuild_chromatic_zone();
                }
                return *this;
            }

            /// Configure chromatic loop points (seconds).
            SamplerInstrument& set_loop(double start_sec, double end_sec,
                                        LoopMode mode = LoopMode::Forward,
                                        double crossfade_sec = 0.01) {
                loop_mode_ = mode;
                loop_start_sec_ = std::max(0.0, start_sec);
                loop_end_sec_   = std::max(loop_start_sec_, end_sec);
                loop_xfade_sec_ = std::max(0.0, crossfade_sec);
                if (!sliced_) rebuild_chromatic_zone();
                return *this;
            }

            SamplerInstrument& set_envelope(double attack_s, double decay_s, double sustain_lvl, double release_s) {
                env_ = wauvio::env::DAHDSR{0.0, std::max(0.0, attack_s), 0.0,
                                           std::max(0.0, decay_s), std::clamp(sustain_lvl, 0.0, 1.0),
                                           std::max(0.002, release_s)};
                rebuild_zones();
                return *this;
            }

            SamplerInstrument& set_filter(double cutoff_hz, double q = 0.7) {
                filter_cutoff_hz_ = std::clamp(cutoff_hz, 30.0, 20000.0);
                filter_q_         = std::clamp(q, 0.1, 16.0);
                rebuild_zones();
                return *this;
            }

            SamplerInstrument& set_tuning(double coarse_semitones, double fine_cents = 0.0) {
                coarse_tune_ = coarse_semitones;
                fine_tune_   = fine_cents;
                rebuild_zones();
                return *this;
            }

            /// Chop the loaded sample into `num_slices` equal-length regions mapped to MIDI keys
            /// `base_midi`, `base_midi + 1`, ... (`pitch_lock = true` plays each slice at original pitch).
            SamplerInstrument& slice_equal(int num_slices, int base_midi = 36, bool pitch_lock = true) {
                if (!shared_src_ || shared_src_->empty() || num_slices <= 0) return *this;
                const double dur = duration_seconds();
                std::vector<double> times;
                times.reserve(static_cast<size_t>(num_slices));
                for (int i = 0; i < num_slices; ++i) {
                    times.push_back(dur * static_cast<double>(i) / static_cast<double>(num_slices));
                }
                return slice_at_times(times, base_midi, pitch_lock);
            }

            /// Automatically detect transients via `wauvio::analyze::detect_onsets()` and map each
            /// slice to consecutive MIDI keys starting at `base_midi` (default C2 = 36).
            SamplerInstrument& slice_by_onsets(int base_midi = 36,
                                               const wauvio::analyze::OnsetConfig& cfg = {},
                                               size_t max_slices = 64,
                                               bool pitch_lock = true,
                                               double min_strength = 0.25) {
                if (!shared_src_ || shared_src_->empty()) return *this;
                const auto on = wauvio::analyze::detect_onsets(*shared_src_, source_sr_, cfg);

                // Compute global peak RMS over 30 ms windows so weak release clicks into silence are ignored
                const size_t win = std::max<size_t>(1, static_cast<size_t>(0.03 * source_sr_));
                auto window_rms = [&](size_t start) -> double {
                    const size_t end = std::min(shared_src_->size(), start + win);
                    if (end <= start) return 0.0;
                    double s = 0.0;
                    for (size_t i = start; i < end; ++i) {
                        const double m = 0.5 * (shared_src_->L[i] + shared_src_->R[i]);
                        s += m * m;
                    }
                    return std::sqrt(s / static_cast<double>(end - start));
                };
                double max_rms = 0.0;
                for (size_t i = 0; i < shared_src_->size(); i += win) {
                    max_rms = std::max(max_rms, window_rms(i));
                }
                const double rms_floor = max_rms * 0.12;

                std::vector<double> times;
                for (const auto& o : on.onsets) {
                    if (o.strength < min_strength) continue;
                    const size_t idx = static_cast<size_t>(std::llround(std::max(0.0, o.time_sec) * source_sr_));
                    if (window_rms(idx) < rms_floor) continue;
                    if (times.size() >= max_slices) break;
                    if (!times.empty() && (o.time_sec - times.back()) < std::max(0.03, cfg.min_ioi_sec)) continue;
                    times.push_back(o.time_sec);
                }
                if (times.empty() || times.front() > 0.05) {
                    times.insert(times.begin(), 0.0);
                    if (times.size() > max_slices) times.resize(max_slices);
                }
                return slice_at_times(times, base_midi, pitch_lock);
            }

            /// Chop the sample at explicit timestamps (seconds) and map each slice to consecutive MIDI keys.
            SamplerInstrument& slice_at_times(std::vector<double> times_sec, int base_midi = 36, bool pitch_lock = true) {
                if (!shared_src_ || shared_src_->empty()) return *this;
                const size_t total = shared_src_->size();
                const double dur = duration_seconds();
                std::sort(times_sec.begin(), times_sec.end());
                std::vector<size_t> pts;
                for (double t : times_sec) {
                    if (t < 0.0 || t >= dur) continue;
                    const size_t idx = std::min(total - 1, static_cast<size_t>(std::llround(t * source_sr_)));
                    if (pts.empty() || idx > pts.back() + 16) pts.push_back(idx);
                }
                if (pts.empty()) pts.push_back(0);

                slices_.clear();
                slice_pitch_lock_ = pitch_lock;
                sliced_ = true;
                samples = MultiSample{};

                for (size_t i = 0; i < pts.size(); ++i) {
                    const int midi = std::clamp(base_midi + static_cast<int>(i), 0, 127);
                    const size_t s0 = pts[i];
                    const size_t s1 = (i + 1 < pts.size()) ? pts[i + 1] : total;
                    if (s1 <= s0) continue;

                    SliceRegion sr_reg;
                    sr_reg.midi_note    = midi;
                    sr_reg.start_sample = s0;
                    sr_reg.end_sample   = s1;
                    sr_reg.start_sec    = static_cast<double>(s0) / static_cast<double>(source_sr_);
                    sr_reg.end_sec      = static_cast<double>(s1) / static_cast<double>(source_sr_);
                    slices_.push_back(sr_reg);

                    SampleZone z;
                    z.shared_audio          = shared_src_;
                    z.sample_rate           = source_sr_;
                    z.root_note             = midi;
                    z.low_note              = midi;
                    z.high_note             = midi;
                    z.start                 = s0;
                    z.end                   = s1;
                    z.scale_tuning          = pitch_lock ? 0.0 : 1.0;
                    z.coarse_tune_semitones = coarse_tune_;
                    z.fine_tune_cents       = fine_tune_;
                    z.filter_cutoff_hz      = filter_cutoff_hz_;
                    z.filter_q              = filter_q_;
                    z.envelope              = env_;
                    samples.add_zone(std::move(z));
                }
                return *this;
            }

            /// Return to chromatic single-zone mode across the whole sample.
            SamplerInstrument& clear_slices() {
                sliced_ = false;
                slices_.clear();
                rebuild_chromatic_zone();
                return *this;
            }

            // Inspection getters (useful for DAW / Melovio Studio UI & real-time VoicePool)
            bool   is_sliced() const noexcept { return sliced_; }
            size_t slice_count() const noexcept { return slices_.size(); }
            const std::vector<SliceRegion>& slices() const noexcept { return slices_; }
            int    root_midi() const noexcept { return root_midi_; }
            int    source_sample_rate() const noexcept { return source_sr_; }
            const std::string& source_path() const noexcept { return source_path_; }
            std::shared_ptr<const StereoBuffer> source_buffer() const noexcept { return shared_src_; }
            double duration_seconds() const noexcept {
                return (shared_src_ && source_sr_ > 0)
                    ? static_cast<double>(shared_src_->size()) / static_cast<double>(source_sr_)
                    : 0.0;
            }

            StereoBuffer render_note(const Note& note, int sample_rate = 0) const override {
                if (sample_rate <= 0) sample_rate = global_config().sample_rate;
                if (note.is_rest() || note.duration <= 0.0)
                    return make_stereo(std::max(0.0, note.duration), sample_rate);
                if (!samples.empty()) {
                    const double vel = dynamics_to_velocity(note.dynamics);
                    if (const SampleZone* z = samples.find_zone(note.midi_note, vel, note.articulation)) {
                        StereoBuffer out = SamplePlayer::render(*z, note, sample_rate, InterpolationQuality::Cubic);
                        SamplePlayer::apply_pan(out, note.pan);
                        return out;
                    }
                }
                return make_stereo(note.duration, sample_rate);
            }

        private:
            void rebuild_zones() {
                if (!shared_src_ || shared_src_->empty()) return;
                if (sliced_) {
                    std::vector<double> times;
                    for (const auto& sl : slices_) times.push_back(sl.start_sec);
                    const int base = slices_.empty() ? 36 : slices_.front().midi_note;
                    slice_at_times(times, base, slice_pitch_lock_);
                } else {
                    rebuild_chromatic_zone();
                }
            }

            void rebuild_chromatic_zone() {
                samples = MultiSample{};
                if (!shared_src_ || shared_src_->empty()) return;
                SampleZone z;
                z.shared_audio          = shared_src_;
                z.sample_rate           = source_sr_;
                z.root_note             = root_midi_;
                z.low_note              = 0;
                z.high_note             = 127;
                z.start                 = 0;
                z.end                   = shared_src_->size();
                z.loop_mode             = loop_mode_;
                z.looping               = (loop_mode_ != LoopMode::None);
                z.loop_start            = std::min(shared_src_->size(), static_cast<size_t>(std::llround(loop_start_sec_ * source_sr_)));
                z.loop_end              = (loop_end_sec_ > loop_start_sec_)
                                        ? std::min(shared_src_->size(), static_cast<size_t>(std::llround(loop_end_sec_ * source_sr_)))
                                        : shared_src_->size();
                z.loop_crossfade_samples = static_cast<size_t>(std::llround(loop_xfade_sec_ * source_sr_));
                z.coarse_tune_semitones = coarse_tune_;
                z.fine_tune_cents       = fine_tune_;
                z.filter_cutoff_hz      = filter_cutoff_hz_;
                z.filter_q              = filter_q_;
                z.envelope              = env_;
                samples.add_zone(std::move(z));
            }

            std::shared_ptr<StereoBuffer> shared_src_;
            std::string source_path_;
            int         source_sr_        = 44100;
            int         root_midi_        = 60;
            LoopMode    loop_mode_        = LoopMode::None;
            double      loop_start_sec_   = 0.0;
            double      loop_end_sec_     = 0.0;
            double      loop_xfade_sec_   = 0.01;
            double      coarse_tune_      = 0.0;
            double      fine_tune_        = 0.0;
            double      filter_cutoff_hz_ = 20000.0;
            double      filter_q_         = 0.7;
            wauvio::env::DAHDSR env_{0.0, 0.002, 0.0, 0.0, 1.0, 0.025};

            bool                     sliced_           = false;
            bool                     slice_pitch_lock_ = true;
            std::vector<SliceRegion> slices_;
        };

        /// Alias matching the shorter name `SampleInstrument`.
        using SampleInstrument = SamplerInstrument;

    } // namespace music
} // namespace wauvio
