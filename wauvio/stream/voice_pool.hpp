#pragma once

#include "../core/common.hpp"
#include "../core/filter.hpp"
#include "../core/theory.hpp"
#include "../ext/core/core.hpp"
#include "../ext/samples/sampler.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <unordered_map>
#include <vector>

namespace wauvio {
    namespace stream {

        // =====================================================================
        //  StreamingVoicePool — Real-Time Polyphonic Block-Rendered Voice Pool
        //
        //  Supports 3 backends for zero-latency live auditioning & playback:
        //    1. Built-in subtractive synth (zero heap allocation in render_block)
        //    2. Streaming SampledInstrument / SamplerInstrument zones (render_block does not
        //       allocate; note_on makes a few small allocations to pick the zones)
        //    3. Any wauvio::music::Instrument via pre-warmed / cached note buffers
        //       with real-time smooth release envelope on note_off()
        // =====================================================================

        class StreamingVoicePool {
        public:
            enum class Backend {
                BuiltinSynth,
                Sampler,
                CachedInstrument
            };

            struct SynthParams {
                enum class Wave { Sine, Saw, Square, Triangle };
                Wave   wave          = Wave::Saw;
                double detune_cents  = 6.0;
                double cutoff_hz     = 3800.0;
                double resonance     = 0.8;
                double attack_sec    = 0.008;
                double decay_sec     = 0.14;
                double sustain       = 0.65;
                double release_sec   = 0.18;
                float  gain          = 0.45f;
            };

            static constexpr size_t kMaxVoices = 64;

            explicit StreamingVoicePool(int sample_rate = 0)
                : sr_(sample_rate > 0 ? sample_rate : global_config().sample_rate) {}

            void prepare(int sample_rate) {
                if (sample_rate > 0) sr_ = sample_rate;
                panic();
                // Invalidate note cache if sample rate changed
                if (cache_sr_ != sr_) {
                    note_cache_.clear();
                    cache_sr_ = sr_;
                }
            }

            int sample_rate() const noexcept { return sr_; }

            void set_synth_params(const SynthParams& p) noexcept {
                synth_ = p;
                backend_ = Backend::BuiltinSynth;
            }
            SynthParams& synth_params() noexcept { return synth_; }

            /// Attach a SamplerInstrument / SampledInstrument for direct streaming.
            void set_sampler(std::shared_ptr<const music::SampledInstrument> smp) {
                sampler_ = std::move(smp);
                if (sampler_) backend_ = Backend::Sampler;
            }

            /// Attach any wauvio::music::Instrument (modeled, .winst, drum kit, SF2, etc.).
            /// Call `prewarm(low_midi, high_midi)` on a non-audio thread for zero-alloc live auditioning.
            void set_instrument(std::shared_ptr<const music::Instrument> inst, double render_hold_sec = 2.5) {
                inst_ = std::move(inst);
                inst_hold_sec_ = std::clamp(render_hold_sec, 0.25, 10.0);
                note_cache_.clear();
                cache_sr_ = sr_;
                if (auto smp = std::dynamic_pointer_cast<const music::SampledInstrument>(inst_)) {
                    if (!smp->samples.empty()) {
                        sampler_ = smp;
                        backend_ = Backend::Sampler;
                        return;
                    }
                }
                backend_ = inst_ ? Backend::CachedInstrument : Backend::BuiltinSynth;
            }

            /// Pre-render and cache a MIDI range off the audio thread so `note_on()` is allocation-free. With a `step`
            /// above 1, only every so many keys; see set_render_missing().
            void prewarm(int low_midi = 36, int high_midi = 84, int step = 1) {
                if (!inst_ || backend_ != Backend::CachedInstrument) return;
                low_midi  = std::clamp(low_midi, 0, 127);
                high_midi = std::clamp(high_midi, low_midi, 127);
                for (int m = low_midi; m <= high_midi; m += std::max(1, step)) {
                    ensure_cached_note(m);
                }
            }

            /// What note_on() does with a key that prewarm() left out. true (as it always was): render it there and then,
            /// which is too slow for an audio thread. false: play the nearest key there is, faster or slower.
            void set_render_missing(bool on) noexcept { render_missing_ = on; }

            Backend backend() const noexcept { return backend_; }

            /// Trigger a polyphonic note (`midi` 0..127, `velocity` 0..1, `pan` -1..+1).
            void note_on(int midi, float velocity = 0.8f, float pan = 0.0f) {
                midi = std::clamp(midi, 0, 127);
                velocity = std::clamp(velocity, 0.0f, 1.0f);
                pan = std::clamp(pan, -1.0f, 1.0f);
                if (velocity <= 0.0001f) { note_off(midi); return; }

                if (backend_ == Backend::Sampler && sampler_ && !sampler_->samples.empty()) {
                    bool started = false;
                    // One voice per zone: layers and stereo halves sound together.
                    for (const music::SampleZone* z : sampler_->samples.find_zones(midi, velocity, music::Articulation::Sustain)) {
                        if (z->buffer().empty()) continue;
                        started = true;
                        Voice& v = start_voice(midi, velocity, pan);
                        const auto zone_pan = music::SamplePlayer::pan_gains(z->pan);
                        v.pan_l        *= zone_pan.first;
                        v.pan_r        *= zone_pan.second;
                        v.kind          = Backend::Sampler;
                        v.zone          = z;
                        v.zone_owner    = sampler_;
                        v.sample_pos    = static_cast<double>(std::min(z->start, z->buffer().size()));
                        const double sr_ratio   = static_cast<double>(z->sample_rate) / static_cast<double>(std::max(1, sr_));
                        const double tune_ratio = std::pow(2.0, (z->coarse_tune_semitones + z->fine_tune_cents / 100.0) / 12.0);
                        v.sample_step   = std::pow(2.0, (midi - z->root_note) * z->scale_tuning / 12.0) * tune_ratio * sr_ratio;
                        v.zone_gain     = static_cast<float>(std::pow(10.0, z->attenuation_db / 20.0));
                        v.filt_l        = filter::SVFilter(filter::SVFilter::Mode::LowPass,
                                                           std::clamp(z->filter_cutoff_hz, 30.0, 20000.0),
                                                           std::clamp(z->filter_q, 0.1, 16.0));
                        v.filt_r        = v.filt_l;
                        v.use_filter    = z->filter_cutoff_hz < 19500.0;
                        v.attack_sec    = std::max(0.001, z->envelope.attack);
                        v.decay_sec     = std::max(0.001, z->envelope.decay);
                        v.sustain_lvl   = static_cast<float>(std::clamp(z->envelope.sustain, 0.0, 1.0));
                        v.release_sec   = std::max(0.005, z->envelope.release);
                    }
                    if (started) return;
                }

                if (backend_ == Backend::CachedInstrument && inst_) {
                    int  key = midi;
                    auto buf = render_missing_ ? ensure_cached_note(midi) : nearest_cached_note(midi, key);
                    if (buf && !buf->empty()) {
                        Voice& v      = start_voice(midi, velocity, pan);
                        v.kind        = Backend::CachedInstrument;
                        v.cached_buf  = buf;
                        v.sample_pos  = 0.0;
                        v.sample_step = key == midi ? 1.0 : std::pow(2.0, (midi - key) / 12.0);
                        v.env_stage   = EnvStage::Sustain;
                        v.env_level   = 1.0f;
                        v.release_sec = 0.06;
                        return;
                    }
                }

                // Default: Built-in low-latency subtractive synth
                Voice& v      = start_voice(midi, velocity, pan);
                v.kind        = Backend::BuiltinSynth;
                const double hz = theory::midi_to_freq(midi);
                const double det = std::pow(2.0, synth_.detune_cents / 1200.0);
                v.phase1      = 0.0;
                v.phase2      = 0.37;
                v.phase_inc1  = hz / static_cast<double>(std::max(1, sr_));
                v.phase_inc2  = (hz * det) / static_cast<double>(std::max(1, sr_));
                v.filt_l      = filter::SVFilter(filter::SVFilter::Mode::LowPass,
                                                 std::clamp(synth_.cutoff_hz * (0.6 + 0.6 * velocity), 60.0, 18000.0),
                                                 std::clamp(synth_.resonance, 0.2, 12.0));
                v.use_filter  = true;
                v.attack_sec  = std::max(0.001, synth_.attack_sec);
                v.decay_sec   = std::max(0.001, synth_.decay_sec);
                v.sustain_lvl = static_cast<float>(std::clamp(synth_.sustain, 0.0, 1.0));
                v.release_sec = std::max(0.005, synth_.release_sec);
            }

            void note_off(int midi) noexcept {
                for (auto& v : voices_) {
                    if (v.active && !v.releasing && v.midi == midi) {
                        v.releasing = true;
                        v.env_stage = EnvStage::Release;
                    }
                }
            }

            void all_notes_off() noexcept {
                for (auto& v : voices_) {
                    if (v.active && !v.releasing) {
                        v.releasing = true;
                        v.env_stage = EnvStage::Release;
                    }
                }
            }

            void panic() noexcept {
                for (auto& v : voices_) v.active = false;
            }

            size_t active_voice_count() const noexcept {
                size_t c = 0;
                for (const auto& v : voices_) if (v.active) ++c;
                return c;
            }

            /// Additive stereo block render into `L[0..frames-1]` and `R[0..frames-1]`.
            void render_block(float* L, float* R, size_t frames, bool clear_output = false) noexcept {
                if (!L || !R || frames == 0) return;
                if (clear_output) {
                    std::fill(L, L + frames, 0.0f);
                    std::fill(R, R + frames, 0.0f);
                }
                const double sr = static_cast<double>(std::max(1, sr_));
                const float inv_sr = static_cast<float>(1.0 / sr);

                for (auto& v : voices_) {
                    if (!v.active) continue;
                    const float atk_inc = inv_sr / static_cast<float>(std::max(0.0005, v.attack_sec));
                    const float dec_dec = inv_sr / static_cast<float>(std::max(0.0005, v.decay_sec));
                    const float rel_dec = inv_sr / static_cast<float>(std::max(0.002,  v.release_sec));

                    for (size_t i = 0; i < frames; ++i) {
                        // Advance ADSR envelope
                        switch (v.env_stage) {
                            case EnvStage::Attack:
                                v.env_level += atk_inc;
                                if (v.env_level >= 1.0f) { v.env_level = 1.0f; v.env_stage = EnvStage::Decay; }
                                break;
                            case EnvStage::Decay:
                                v.env_level -= dec_dec * (1.0f - v.sustain_lvl);
                                if (v.env_level <= v.sustain_lvl) { v.env_level = v.sustain_lvl; v.env_stage = EnvStage::Sustain; }
                                break;
                            case EnvStage::Sustain:
                                break;
                            case EnvStage::Release:
                                v.env_level -= rel_dec;
                                if (v.env_level <= 0.0f) { v.env_level = 0.0f; v.active = false; }
                                break;
                        }
                        if (!v.active) break;

                        float sl = 0.0f, sr_v = 0.0f;

                        if (v.kind == Backend::BuiltinSynth) {
                            const float o1 = eval_osc(synth_.wave, v.phase1);
                            const float o2 = eval_osc(synth_.wave, v.phase2);
                            v.phase1 += v.phase_inc1; if (v.phase1 >= 1.0) v.phase1 -= 1.0;
                            v.phase2 += v.phase_inc2; if (v.phase2 >= 1.0) v.phase2 -= 1.0;
                            float m = 0.5f * (o1 + o2);
                            if (v.use_filter) m = v.filt_l.tick(m, sr_);
                            const float amp = synth_.gain * v.velocity * v.env_level;
                            sl   = m * amp * v.pan_l;
                            sr_v = m * amp * v.pan_r;
                        } else if (v.kind == Backend::Sampler && v.zone) {
                            const StereoBuffer& src = v.zone->buffer();
                            const size_t end = std::min(v.zone->effective_end(), src.size());
                            const auto lm = v.zone->effective_loop_mode();
                            const size_t ls = std::min(v.zone->loop_start, src.size());
                            const size_t le = (v.zone->loop_end > 0) ? std::min(v.zone->loop_end, src.size()) : end;
                            if (lm == music::LoopMode::Forward && le > ls && v.sample_pos >= static_cast<double>(le)) {
                                v.sample_pos = static_cast<double>(ls) + std::fmod(v.sample_pos - static_cast<double>(le), static_cast<double>(le - ls));
                            } else if (lm == music::LoopMode::PingPong && le > ls) {
                                const double loop_len = static_cast<double>(le - ls);
                                if (!v.backwards && v.sample_pos >= static_cast<double>(le)) {
                                    v.sample_pos = static_cast<double>(le) - std::fmod(v.sample_pos - static_cast<double>(le), loop_len);
                                    v.backwards  = true;
                                } else if (v.backwards && v.sample_pos <= static_cast<double>(ls)) {
                                    v.sample_pos = static_cast<double>(ls) + std::fmod(static_cast<double>(ls) - v.sample_pos, loop_len);
                                    v.backwards  = false;
                                }
                            } else if (v.sample_pos >= static_cast<double>(end)) {
                                v.active = false;
                                break;
                            }
                            const size_t i0 = std::min(static_cast<size_t>(v.sample_pos), end - 1);
                            const size_t i1 = std::min(i0 + 1, end - 1);
                            const float frac = static_cast<float>(v.sample_pos - static_cast<double>(i0));
                            float l = src.L[i0] * (1.0f - frac) + src.L[i1] * frac;
                            float r = src.R[i0] * (1.0f - frac) + src.R[i1] * frac;
                            if (v.use_filter) {
                                l = v.filt_l.tick(l, sr_);
                                r = v.filt_r.tick(r, sr_);
                            }
                            const float amp = v.zone_gain * v.velocity * v.env_level;
                            sl   = l * amp * v.pan_l;
                            sr_v = r * amp * v.pan_r;
                            v.sample_pos += v.backwards ? -v.sample_step : v.sample_step;
                        } else if (v.kind == Backend::CachedInstrument && v.cached_buf) {
                            const size_t idx = static_cast<size_t>(v.sample_pos);
                            if (idx >= v.cached_buf->size()) {
                                v.active = false;
                                break;
                            }
                            const float amp = v.velocity * v.env_level;
                            const size_t next = std::min(idx + 1, v.cached_buf->size() - 1);
                            const float  frac = static_cast<float>(v.sample_pos - static_cast<double>(idx));
                            sl   = (v.cached_buf->L[idx] + (v.cached_buf->L[next] - v.cached_buf->L[idx]) * frac) * amp * v.pan_l;
                            sr_v = (v.cached_buf->R[idx] + (v.cached_buf->R[next] - v.cached_buf->R[idx]) * frac) * amp * v.pan_r;
                            v.sample_pos += v.sample_step;
                        }

                        L[i] += sl;
                        R[i] += sr_v;
                    }
                }
            }

        private:
            enum class EnvStage { Attack, Decay, Sustain, Release };

            struct Voice {
                bool     active      = false;
                bool     releasing   = false;
                Backend  kind        = Backend::BuiltinSynth;
                int      midi        = 60;
                float    velocity    = 0.8f;
                float    pan         = 0.0f;
                float    pan_l       = 1.0f;
                float    pan_r       = 1.0f;
                uint64_t age         = 0;

                EnvStage env_stage   = EnvStage::Attack;
                float    env_level   = 0.0f;
                double   attack_sec  = 0.008;
                double   decay_sec   = 0.14;
                float    sustain_lvl = 0.65f;
                double   release_sec = 0.18;

                double   phase1      = 0.0;
                double   phase2      = 0.0;
                double   phase_inc1  = 0.0;
                double   phase_inc2  = 0.0;

                const music::SampleZone*            zone = nullptr;
                std::shared_ptr<const music::SampledInstrument> zone_owner;   ///< keeps `zone` valid while it sounds
                bool                                backwards = false;        ///< on the way back in a ping-pong loop
                std::shared_ptr<const StereoBuffer> cached_buf;
                double   sample_pos  = 0.0;
                double   sample_step = 1.0;
                float    zone_gain   = 1.0f;

                bool             use_filter = false;
                filter::SVFilter filt_l;
                filter::SVFilter filt_r;
            };

            static float eval_osc(SynthParams::Wave w, double p) noexcept {
                switch (w) {
                    case SynthParams::Wave::Sine:     return static_cast<float>(std::sin(TWO_PI * p));
                    case SynthParams::Wave::Saw:      return static_cast<float>(2.0 * p - 1.0);
                    case SynthParams::Wave::Square:   return (p < 0.5) ? 0.85f : -0.85f;
                    case SynthParams::Wave::Triangle: return static_cast<float>(p < 0.5 ? (4.0 * p - 1.0) : (3.0 - 4.0 * p));
                }
                return 0.0f;
            }

            Voice& start_voice(int midi, float velocity, float pan) {
                Voice& v = allocate_voice();
                v = Voice{};
                v.active     = true;
                v.midi       = midi;
                v.velocity   = velocity;
                v.pan        = pan;
                v.age        = ++age_counter_;

                const double ang = (static_cast<double>(pan) + 1.0) * 0.25 * PI;
                v.pan_l = static_cast<float>(std::cos(ang) * 1.41421356);
                v.pan_r = static_cast<float>(std::sin(ang) * 1.41421356);
                return v;
            }

            Voice& allocate_voice() noexcept {
                for (auto& v : voices_) if (!v.active) return v;
                // Steal oldest releasing voice first, otherwise oldest active voice
                size_t best = 0;
                bool best_rel = voices_[0].releasing;
                uint64_t best_age = voices_[0].age;
                for (size_t i = 1; i < kMaxVoices; ++i) {
                    if (voices_[i].releasing && !best_rel) {
                        best = i; best_rel = true; best_age = voices_[i].age;
                    } else if (voices_[i].releasing == best_rel && voices_[i].age < best_age) {
                        best = i; best_age = voices_[i].age;
                    }
                }
                return voices_[best];
            }

            std::shared_ptr<const StereoBuffer> ensure_cached_note(int midi) {
                auto it = note_cache_.find(midi);
                if (it != note_cache_.end()) return it->second;
                if (!inst_) return nullptr;
                music::Note n(midi, inst_hold_sec_, music::Dynamics::f);
                auto rendered = std::make_shared<StereoBuffer>(inst_->play(n, sr_).audio);
                note_cache_[midi] = rendered;
                return rendered;
            }

            std::shared_ptr<const StereoBuffer> nearest_cached_note(int midi, int& key) const noexcept {
                for (int off = 0; off < 128; ++off)
                    for (const int k : { midi - off, midi + off }) {
                        const auto it = note_cache_.find(k);
                        if (it != note_cache_.end()) { key = k; return it->second; }
                    }
                return nullptr;
            }

            bool    render_missing_ = true;
            int     sr_ = 44100;
            int     cache_sr_ = 44100;
            Backend backend_ = Backend::BuiltinSynth;
            SynthParams synth_;
            std::shared_ptr<const music::SampledInstrument> sampler_;
            std::shared_ptr<const music::Instrument> inst_;
            double  inst_hold_sec_ = 2.5;
            std::unordered_map<int, std::shared_ptr<const StereoBuffer>> note_cache_;

            std::array<Voice, kMaxVoices> voices_{};
            uint64_t age_counter_ = 0;
        };

    } // namespace stream
} // namespace wauvio
