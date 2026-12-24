#pragma once

#include "../core/core.hpp"
#include "../../core/wav_reader.hpp"

#include <unordered_map>
#include <algorithm>

namespace wauvio {
    namespace music {
        struct WavData {
            StereoBuffer audio;
            bool         was_mono = true;
            int          sample_rate = 44100;
        };

        /// Load a WAV file as stereo. Mono is copied to both sides; channels past the second are dropped.
        inline WavData load_wav(const std::string& path) {
            wauvio::detail::WavContents w = wauvio::detail::read_wav_contents(path, "load_wav");
            WavData out;
            out.sample_rate       = w.sample_rate;
            out.was_mono          = (w.channels.size() == 1);
            out.audio.provenance  = w.provenance;
            out.audio.watermarked = w.watermarked;
            out.audio.sub_flags   = w.sub_flags;
            out.audio.singers     = std::move(w.singers);
            out.audio.L           = std::move(w.channels[0]);
            out.audio.R           = out.was_mono ? out.audio.L : std::move(w.channels[1]);
            return out;
        }

        enum class InterpolationQuality { Nearest, Linear, Cubic };

        inline InterpolationQuality& default_interpolation_quality() {
            static thread_local InterpolationQuality q = InterpolationQuality::Linear;
            return q;
        }

        enum class LoopMode { None, Forward, PingPong };

        struct SampleZone {
            StereoBuffer audio;
            std::shared_ptr<const StereoBuffer> shared_audio;
            int          sample_rate = 44100;

            int  root_note = 60;
            int  low_note  = 0,   high_note = 127;
            int  low_vel   = 0,   high_vel  = 127;

            size_t start = 0, end = 0;
            bool   looping    = false;
            LoopMode loop_mode = LoopMode::None;
            size_t loop_start = 0, loop_end = 0;
            size_t loop_crossfade_samples = 0;
            bool   loop_until_release = false;   ///< after note-off, leave the loop and play on to the end of the sample

            double coarse_tune_semitones = 0.0;
            double fine_tune_cents       = 0.0;
            double pan                   = 0.0;
            double attenuation_db        = 0.0;
            double filter_cutoff_hz      = 20000.0;
            double filter_q              = 0.7;
            double scale_tuning          = 1.0;
            wauvio::env::DAHDSR envelope { 0.0, 0.0, 0.0, 0.0, 1.0, 0.005 };   ///< the release starts at note-off and rings on after it
            bool         decibel_envelope = false;   ///< decay and release fall evenly in dB, 100 dB in their full time (as SoundFonts define them)

            /// Zones that match the same note and share a group take turns; zones in different groups
            /// sound together (layers, or the left and right half of a stereo sample).
            int          round_robin_group = 0;
            int          exclusive_class   = 0;   ///< read from SoundFonts for reference; playback does not cut other notes
            Articulation articulation      = Articulation::Sustain;
            bool         is_release_sample = false;

            const StereoBuffer& buffer() const { return shared_audio ? *shared_audio : audio; }

            LoopMode effective_loop_mode() const {
                if (loop_mode != LoopMode::None) return loop_mode;
                return looping ? LoopMode::Forward : LoopMode::None;
            }

            size_t effective_end() const { return end > 0 ? end : buffer().size(); }

            bool matches(int midi_note, int velocity127, Articulation art) const {
                if (midi_note < low_note || midi_note > high_note) return false;
                if (velocity127 < low_vel || velocity127 > high_vel) return false;
                if (art != articulation) return false;
                return true;
            }
        };

        class MultiSample {
        public:
            void add_zone(SampleZone z) { zones_.push_back(std::move(z)); }
            bool empty() const { return zones_.empty(); }
            size_t zone_count() const { return zones_.size(); }

            /// Every zone to sound for a note: one per round_robin_group.
            std::vector<const SampleZone*> find_zones(int midi_note, double velocity01, Articulation art) const {
                std::vector<const SampleZone*> candidates;
                if (zones_.empty()) return candidates;
                const int vel127 = static_cast<int>(std::round(std::max(0.0, std::min(1.0, velocity01)) * 127.0));

                const auto collect = [&](Articulation a) {
                    for (auto& z : zones_)
                        if (!z.is_release_sample && z.matches(midi_note, vel127, a)) candidates.push_back(&z);
                };
                collect(art);
                if (candidates.empty() && art != Articulation::Sustain) collect(Articulation::Sustain);

                if (candidates.empty()) return nearest_zones(midi_note, vel127);
                if (candidates.size() == 1) return candidates;

                const size_t bucket = static_cast<size_t>(
                    (static_cast<uint32_t>(midi_note) * 31u + static_cast<uint32_t>(art)) & 63u);
                return one_per_group(candidates, rr_counters_.fetch_add(bucket));
            }

            /// The first zone of find_zones(), or nullptr.
            const SampleZone* find_zone(int midi_note, double velocity01, Articulation art) const {
                const auto zones = find_zones(midi_note, velocity01, art);
                return zones.empty() ? nullptr : zones.front();
            }

        private:
            /// Picks the `turn`-th zone (wrapping) of each group, keeping the groups in zone order.
            static std::vector<const SampleZone*> one_per_group(const std::vector<const SampleZone*>& zones, size_t turn) {
                std::vector<const SampleZone*> out;
                for (size_t i = 0; i < zones.size(); ++i) {
                    const int group = zones[i]->round_robin_group;
                    const auto in_group = [group](const SampleZone* z) { return z->round_robin_group == group; };
                    if (std::any_of(zones.begin(), zones.begin() + static_cast<std::ptrdiff_t>(i), in_group)) continue;
                    size_t k = turn % static_cast<size_t>(std::count_if(zones.begin(), zones.end(), in_group));
                    for (const SampleZone* z : zones)
                        if (in_group(z) && k-- == 0) { out.push_back(z); break; }
                }
                return out;
            }

            /// For a note outside every key range: the zones closest to it, at its velocity if possible.
            std::vector<const SampleZone*> nearest_zones(int midi_note, int vel127) const {
                const auto distance = [midi_note](const SampleZone& z) {
                    return (midi_note < z.low_note) ? z.low_note - midi_note
                         : (midi_note > z.high_note) ? midi_note - z.high_note : 0;
                };
                int best = INT32_MAX;
                for (auto& z : zones_)
                    if (!z.is_release_sample) best = std::min(best, distance(z));
                std::vector<const SampleZone*> nearest, at_velocity;
                for (auto& z : zones_) {
                    if (z.is_release_sample || distance(z) != best) continue;
                    nearest.push_back(&z);
                    if (vel127 >= z.low_vel && vel127 <= z.high_vel) at_velocity.push_back(&z);
                }
                if (!at_velocity.empty()) return one_per_group(at_velocity, 0);
                if (nearest.size() > 1) nearest.resize(1);
                return nearest;
            }

            struct CopyableAtomicCounters {
                using Arr = std::array<std::atomic<uint32_t>, 64>;
                std::shared_ptr<Arr> v;
                CopyableAtomicCounters() : v(std::make_shared<Arr>()) {
                    for (auto& a : *v) a.store(0, std::memory_order_relaxed);
                }
                CopyableAtomicCounters(const CopyableAtomicCounters&) = default;
                CopyableAtomicCounters& operator=(const CopyableAtomicCounters&) = default;
                uint32_t fetch_add(size_t idx) const {
                    return (*v)[idx].fetch_add(1u, std::memory_order_relaxed);
                }
            };
            std::vector<SampleZone> zones_;
            mutable CopyableAtomicCounters rr_counters_;
        };

        class SamplePlayer {
        public:
            /// Equal-power pan gains, scaled so that the centre is exactly 1.
            static std::pair<float, float> pan_gains(double pan) noexcept {
                const double p = std::clamp(pan, -1.0, 1.0);
                if (p == 0.0) return { 1.0f, 1.0f };
                const double angle = (p + 1.0) * 0.25 * PI;
                return { static_cast<float>(std::cos(angle) * 1.41421356237309505),
                         static_cast<float>(std::sin(angle) * 1.41421356237309505) };
            }
            static void apply_pan(StereoBuffer& buf, double pan) noexcept {
                const auto gains = pan_gains(pan);
                if (gains.first == 1.0f && gains.second == 1.0f) return;
                for (auto& v : buf.L) v *= gains.first;
                for (auto& v : buf.R) v *= gains.second;
            }

            static StereoBuffer render(const SampleZone& zone, const Note& note, int sample_rate,
                                        InterpolationQuality quality = InterpolationQuality::Linear)
            {
                if (sample_rate <= 0) sample_rate = global_config().sample_rate;
                const size_t n_note = static_cast<size_t>(std::max(0.0, note.duration) * sample_rate);
                const StereoBuffer& src = zone.buffer();
                if (n_note == 0 || src.empty()) return StereoBuffer(n_note);
                // The release follows the note, so what is returned rings on past note.duration
                const size_t n_out = n_note + static_cast<size_t>(std::clamp(zone.envelope.release, 0.0, 30.0) * sample_rate);
                StereoBuffer out(n_out);

                const double sr_ratio  = static_cast<double>(zone.sample_rate) / static_cast<double>(sample_rate);
                const double expr_gain = std::max(0.0, std::min(1.0, note.expression));
                const double atten_gain = std::pow(10.0, zone.attenuation_db / 20.0);
                const double velocity_gain = dynamics_to_velocity(note.dynamics);
                const double tune_ratio = std::pow(2.0, (zone.coarse_tune_semitones + zone.fine_tune_cents / 100.0) / 12.0);
                const bool has_continuous_bend = !note.pitch_bend_curve.empty();
                const double const_bend_ratio = std::pow(2.0, note.pitch_bend_semitones / 12.0);

                const size_t start = std::min(zone.start, src.size());
                const size_t end   = std::min(zone.effective_end(), src.size());
                const size_t loop_s = std::min(zone.loop_start, src.size());
                const size_t loop_e = (zone.loop_end > 0) ? std::min(zone.loop_end, src.size()) : end;
                const LoopMode loop_mode = zone.effective_loop_mode();
                const bool can_loop = loop_mode != LoopMode::None && loop_e > loop_s;

                size_t crossfade = 0;
                if (can_loop && loop_mode == LoopMode::Forward) {
                    size_t loop_len = loop_e - loop_s;
                    size_t requested = zone.loop_crossfade_samples > 0 ? zone.loop_crossfade_samples : 32;
                    crossfade = std::min(requested, loop_len / 4);
                }
                // The end of the loop fades into what comes just before its start, so the jump back is seamless. A loop
                // without anything before it fades into its own start instead, and jumps back to where that fade ended.
                const size_t lead_in = loop_s > start ? loop_s - start : 0;
                const bool fade_from_lead_in = lead_in >= std::min<size_t>(crossfade, 8);
                if (fade_from_lead_in) crossfade = std::min(crossfade, lead_in);
                const double loop_back = static_cast<double>(loop_e - std::min(loop_s, loop_e)) - (fade_from_lead_in ? 0.0 : static_cast<double>(crossfade));

                const size_t zone_min = std::min(start, src.size() - 1);
                const size_t zone_max = (end > start && end <= src.size()) ? (end - 1) : (src.size() - 1);
                auto sample_raw = [&](size_t idx, int ch) -> float {
                    idx = std::clamp(idx, zone_min, zone_max);
                    return ch == 0 ? src.L[idx] : src.R[idx];
                };

                auto interp_at = [&](double pos, int ch) -> float {
                    long i0 = static_cast<long>(std::floor(pos));
                    double frac = pos - static_cast<double>(i0);
                    if (i0 < 0) i0 = 0;
                    size_t u0 = static_cast<size_t>(i0);

                    switch (quality) {
                        case InterpolationQuality::Nearest:
                            return sample_raw(frac < 0.5 ? u0 : u0 + 1, ch);
                        case InterpolationQuality::Cubic: {
                            size_t um1 = (u0 > 0) ? u0 - 1 : 0;
                            size_t u1  = u0 + 1;
                            size_t u2  = u0 + 2;
                            float ym1 = sample_raw(um1, ch), y0 = sample_raw(u0, ch);
                            float y1  = sample_raw(u1, ch),  y2 = sample_raw(u2, ch);
                            float f = static_cast<float>(frac);
                            float a0 = y0, a1 = 0.5f * (y1 - ym1);
                            float a2 = ym1 - 2.5f * y0 + 2.0f * y1 - 0.5f * y2;
                            float a3 = 0.5f * (y2 - ym1) + 1.5f * (y0 - y1);
                            return ((a3 * f + a2) * f + a1) * f + a0;
                        }
                        case InterpolationQuality::Linear:
                        default: {
                            float y0 = sample_raw(u0, ch), y1 = sample_raw(u0 + 1, ch);
                            return y0 * (1.0f - static_cast<float>(frac)) + y1 * static_cast<float>(frac);
                        }
                    }
                };

                bool looping = can_loop;
                auto read_ch = [&](double pos, int ch) -> float {
                    if (looping && crossfade > 0 && pos >= static_cast<double>(loop_e) - static_cast<double>(crossfade) &&
                        pos < static_cast<double>(loop_e)) {
                        double tail_pos = pos;
                        double head_pos = pos - loop_back;
                        double fade = (pos - (static_cast<double>(loop_e) - static_cast<double>(crossfade))) / static_cast<double>(crossfade);
                        float tail_v = interp_at(tail_pos, ch);
                        float head_v = interp_at(head_pos, ch);
                        return static_cast<float>(tail_v * (1.0 - fade) + head_v * fade);
                        }
                    return interp_at(pos, ch);
                };

                double pos = static_cast<double>(start);
                bool forward_dir = true;
                const bool needs_filter = zone.filter_cutoff_hz < 19500.0;
                wauvio::filter::SVFilter filt_l(wauvio::filter::SVFilter::Mode::LowPass, std::max(20.0, zone.filter_cutoff_hz), std::max(0.1, zone.filter_q));
                wauvio::filter::SVFilter filt_r(wauvio::filter::SVFilter::Mode::LowPass, std::max(20.0, zone.filter_cutoff_hz), std::max(0.1, zone.filter_q));

                const double base_step = std::pow(2.0, (note.midi_note - zone.root_note) * zone.scale_tuning / 12.0)
                                        * tune_ratio * sr_ratio;
                const double const_step = base_step * const_bend_ratio;
                for (size_t i = 0; i < n_out; ++i) {
                    double t = static_cast<double>(i) / sample_rate;
                    double read_step = has_continuous_bend ? (base_step * std::pow(2.0, note.bend_at(t) / 12.0)) : const_step;

                    // Leave the loop only outside its crossfade, which would jump otherwise
                    if (looping && zone.loop_until_release && i >= n_note && pos < static_cast<double>(loop_e - crossfade)) looping = false;
                    if (looping) {
                        if (loop_mode == LoopMode::Forward) {
                            if (pos >= static_cast<double>(loop_e))
                                pos = static_cast<double>(loop_e) - loop_back + std::fmod(pos - static_cast<double>(loop_e), loop_back);
                        } else if (loop_mode == LoopMode::PingPong) {
                            double loop_len = static_cast<double>(loop_e - loop_s);
                            if (forward_dir && pos >= static_cast<double>(loop_e)) {
                                double over = pos - static_cast<double>(loop_e);
                                pos = static_cast<double>(loop_e) - std::fmod(over, loop_len);
                                forward_dir = false;
                            } else if (!forward_dir && pos <= static_cast<double>(loop_s)) {
                                double under = static_cast<double>(loop_s) - pos;
                                pos = static_cast<double>(loop_s) + std::fmod(under, loop_len);
                                forward_dir = true;
                            }
                        }
                    } else if (pos >= static_cast<double>(end)) {
                        out.resize(std::max(i, n_note));
                        break;
                    }

                    float l = read_ch(pos, 0) * static_cast<float>(expr_gain * atten_gain * velocity_gain);
                    float r = src.size() > 0 ? read_ch(pos, 1) * static_cast<float>(expr_gain * atten_gain * velocity_gain) : l;
                    if (needs_filter) {
                        l = filt_l.tick(l, sample_rate);
                        r = filt_r.tick(r, sample_rate);
                    }
                    out.L[i] = l;
                    out.R[i] = r;

                    double step = read_step * (loop_mode == LoopMode::PingPong && !forward_dir ? -1.0 : 1.0);
                    pos += step;
                }

                if (zone.decibel_envelope) {
                    apply_decibel_envelope(out, zone.envelope, n_note, sample_rate);
                } else {
                    zone.envelope.apply(out.L, note.duration, note.duration, sample_rate);
                    zone.envelope.apply(out.R, note.duration, note.duration, sample_rate);
                }
                fade_in(out, 0.002, sample_rate);
                apply_pan(out, zone.pan);
                out.provenance = static_cast<uint8_t>(out.provenance | src.provenance);
                out.sub_flags  = static_cast<uint8_t>(out.sub_flags | src.sub_flags);
                merge_singers(out.singers, src.singers);
                return out;
            }

        private:
            static void apply_decibel_envelope(StereoBuffer& buf, const wauvio::env::DAHDSR& e, size_t note_off, int sample_rate) {
                const double sr = sample_rate;
                const double attack_at = e.pre_delay * sr, hold_at = attack_at + e.attack * sr, decay_at = hold_at + e.hold * sr;
                const auto falloff = [sr](double seconds) { return std::pow(10.0, -5.0 / std::max(1.0, seconds * sr)); };   // 100 dB in that time
                const double decay = falloff(e.decay), release = falloff(e.release);
                double level = 0.0;
                for (size_t i = 0; i < buf.size(); ++i) {
                    const double at = static_cast<double>(i);
                    if (i >= note_off)      level *= release;
                    else if (at < attack_at) level = 0.0;
                    else if (at < hold_at)  level = (at - attack_at) / (hold_at - attack_at);
                    else if (at < decay_at) level = 1.0;
                    else                    level = std::max(e.sustain, (at - 1.0 < decay_at ? 1.0 : level) * decay);
                    buf.L[i] *= static_cast<float>(level); buf.R[i] *= static_cast<float>(level);
                }
            }
        };

        class SampledInstrument : public Instrument {
        public:
            using SynthModel = std::function<StereoBuffer(const Note&, int sample_rate)>;

            MultiSample                samples;
            SynthModel                 fallback_model;
            std::vector<Articulation>  articulations = { Articulation::Sustain };

            StereoBuffer render_note(const Note& note, int sample_rate = 0) const override {
                if (sample_rate <= 0) sample_rate = global_config().sample_rate;
                if (note.is_rest() || note.duration <= 0.0)
                    return make_stereo(std::max(0.0, note.duration), sample_rate);

                if (!samples.empty()) {
                    double vel = dynamics_to_velocity(note.dynamics);
                    const auto zones = samples.find_zones(note.midi_note, vel, note.articulation);
                    if (!zones.empty()) {
                        StereoBuffer out = SamplePlayer::render(*zones[0], note, sample_rate, default_interpolation_quality());
                        for (size_t i = 1; i < zones.size(); ++i)
                            mix_into(out, SamplePlayer::render(*zones[i], note, sample_rate, default_interpolation_quality()));
                        SamplePlayer::apply_pan(out, note.pan);
                        return out;
                    }
                }
                StereoBuffer out = fallback_model ? fallback_model(note, sample_rate) : render_fallback(note, sample_rate);
                SamplePlayer::apply_pan(out, note.pan);
                return out;
            }

        protected:
            virtual StereoBuffer render_fallback(const Note& note, int sample_rate) const {
                return make_stereo(note.duration, sample_rate);
            }
        public:

            std::vector<Articulation> supported_articulations() const override { return articulations; }

            SampledInstrument& load_samples(std::initializer_list<SampleZone> zones) {
                for (auto& z : zones) samples.add_zone(z);
                return *this;
            }

            SampledInstrument& load_sample_file(const std::string& path, int root_note,
                                                 int low_note = 0, int high_note = 127,
                                                 int low_vel = 0, int high_vel = 127,
                                                 Articulation art = Articulation::Sustain,
                                                 int round_robin_group = 0)
            {
                WavData w = load_wav(path);
                SampleZone z;
                z.audio = std::move(w.audio);
                z.sample_rate = w.sample_rate;
                z.root_note = root_note;
                z.low_note = low_note; z.high_note = high_note;
                z.low_vel = low_vel; z.high_vel = high_vel;
                z.articulation = art;
                z.round_robin_group = round_robin_group;
                samples.add_zone(std::move(z));
                return *this;
            }
        };
    }
}