#pragma once

#include "../analyze/metering.hpp"
#include "../core/common.hpp"
#include "../core/fx_effect.hpp"
#include "../ext/core/core.hpp"
#include "automation.hpp"
#include "ring_buffer.hpp"
#include "voice_pool.hpp"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace wauvio {
    namespace stream {

        // =====================================================================
        //  StreamEngine — DAW-Style Real-Time Block-Streaming Playback Engine
        //
        //  Features:
        //    - Lock-free SPSC control queue (play, pause, stop, seek, loop,
        //      mute/solo/gain/pan, live MIDI note_on/note_off/all_notes_off)
        //    - Multi-track mixing of Audio Clips + Live/Scheduled Instruments
        //    - Per-track & master streaming wauvio::fx::Chain (zero alloc)
        //    - Zipper-free smoothed gain & pan ramps
        //    - Live wauvio::analyze::RealTimeMeter taps on every track & master
        //    - One-call Arrangement loader (`load_arrangement`)
        // =====================================================================

        struct StreamClip {
            std::string                         name;
            std::shared_ptr<const StereoBuffer> audio;
            double                              start_sec         = 0.0;
            double                              source_offset_sec = 0.0;
            double                              duration_sec      = -1.0; ///< <0 = full remaining audio
            double                              fade_in_sec       = 0.0;
            double                              fade_out_sec      = 0.0;
            float                               gain              = 1.0f;
        };

        struct ScheduledNote {
            double start_sec    = 0.0;
            double duration_sec = 0.5;
            int    midi_note    = 60;
            float  velocity     = 0.8f;
            float  pan          = 0.0f;
        };

        struct StreamTrack {
            std::string               name;
            bool                      muted    = false;
            bool                      solo     = false;
            float                     gain     = 1.0f;
            float                     pan      = 0.0f;
            std::vector<StreamClip>   clips;
            std::vector<ScheduledNote> notes;
            StreamingVoicePool        voices;
            fx::Chain                 fx;
            TrackAutomation           automation;     ///< set it through StreamEngine::automate()
            analyze::RealTimeMeter    meter;

            // Runtime smoothers & playback cursor (owned by audio thread)
            SmoothedValue             smooth_gain{1.0f};
            SmoothedValue             smooth_pan{0.0f};
            size_t                    next_note_idx = 0;

            struct ActiveSchedNote {
                uint64_t end_sample = 0;
                int      midi       = 60;
            };
            std::vector<ActiveSchedNote> active_sched;
        };

        class StreamEngine {
        public:
            explicit StreamEngine(int sample_rate = 0, size_t max_block_size = 2048) {
                prepare(sample_rate, max_block_size);
            }

            void prepare(int sample_rate = 0, size_t max_block_size = 2048, int spectrum_bands = 32) {
                sr_ = (sample_rate > 0) ? sample_rate : global_config().sample_rate;
                max_block_ = std::max<size_t>(64, max_block_size);
                spectrum_bands_ = std::max(0, spectrum_bands);
                scratch_l_.assign(max_block_, 0.0f);
                scratch_r_.assign(max_block_, 0.0f);
                master_fx_.prepare(sr_);
                master_meter_.prepare(sr_, spectrum_bands_);
                for (auto& t : tracks_) {
                    t->voices.prepare(sr_);
                    t->fx.prepare(sr_);
                    t->automation.prepare(sr_);
                    t->meter.prepare(sr_, spectrum_bands_);
                    t->smooth_gain.reset(t->gain);
                    t->smooth_pan.reset(t->pan);
                }
            }

            int    sample_rate() const noexcept { return sr_; }
            size_t track_count() const noexcept { return tracks_.size(); }
            bool   is_playing() const noexcept { return playing_.load(std::memory_order_acquire); }
            double playhead_seconds() const noexcept {
                return static_cast<double>(playhead_samples_.load(std::memory_order_acquire)) / static_cast<double>(std::max(1, sr_));
            }

            /// Add an audio clip track (must be called while engine setup/paused, not concurrently with render_block).
            size_t add_audio_track(const std::string& name, float gain = 1.0f, float pan = 0.0f) {
                auto t = std::make_unique<StreamTrack>();
                t->name = name.empty() ? ("Audio " + std::to_string(tracks_.size() + 1)) : name;
                t->gain = gain;
                t->pan  = std::clamp(pan, -1.0f, 1.0f);
                t->smooth_gain.reset(t->gain);
                t->smooth_pan.reset(t->pan);
                t->voices.prepare(sr_);
                t->fx.prepare(sr_);
                t->automation.prepare(sr_);
                t->meter.prepare(sr_, spectrum_bands_);
                t->active_sched.reserve(StreamingVoicePool::kMaxVoices);
                tracks_.push_back(std::move(t));
                return tracks_.size() - 1;
            }

            /// Add a live/scheduled instrument track.
            size_t add_instrument_track(const std::string& name, std::shared_ptr<const music::Instrument> inst = nullptr,
                                        float gain = 1.0f, float pan = 0.0f) {
                const size_t idx = add_audio_track(name.empty() ? ("Inst " + std::to_string(tracks_.size() + 1)) : name, gain, pan);
                if (inst) tracks_[idx]->voices.set_instrument(std::move(inst));
                return idx;
            }

            void add_clip(size_t track_idx, StreamClip clip) {
                tracks_.at(track_idx)->clips.push_back(std::move(clip));
            }

            void add_clip(size_t track_idx, StereoBuffer audio, double start_sec = 0.0,
                          float gain = 1.0f, const std::string& name = "Clip") {
                StreamClip c;
                c.name      = name;
                c.audio     = std::make_shared<StereoBuffer>(std::move(audio));
                c.start_sec = start_sec;
                c.gain      = gain;
                add_clip(track_idx, std::move(c));
            }

            void add_note(size_t track_idx, const ScheduledNote& n) {
                auto& notes = tracks_.at(track_idx)->notes;
                notes.push_back(n);
                std::sort(notes.begin(), notes.end(),
                          [](const ScheduledNote& a, const ScheduledNote& b) { return a.start_sec < b.start_sec; });
            }

            /// Lets a value of a track follow a curve: "gain", "pan", "lowpass", "highpass", or a setting of its effects as
            /// "fx.<number>.<name>", such as "fx.0.mix" (see fx::automatable_params). A curve without points takes it away.
            /// Add the effects first. Call it while the engine is set up or paused. False when there is no such value.
            bool automate(size_t track_idx, const std::string& target, AutomationCurve curve) {
                auto& t = *tracks_.at(track_idx);
                if (target.rfind("fx.", 0) != 0) return t.automation.set(target, std::move(curve));
                const size_t dot = target.find('.', 3);
                if (dot == std::string::npos || dot == 3 || dot > 8 || target.find_first_not_of("0123456789", 3) != dot) return false;
                const size_t i = static_cast<size_t>(std::stoul(target.substr(3, dot - 3)));
                return i < t.fx.size() && t.automation.set(t.fx.at(i), target.substr(dot + 1), std::move(curve));
            }

            /// Convenience: load all tracks of a wauvio::music::Arrangement into the streaming engine.
            /// If `pre_render_tracks == true`, each track is rendered once into a StereoBuffer clip for
            /// instant scrub/loop playback; otherwise notes are scheduled live through StreamingVoicePool,
            /// with the notes each track needs rendered here, before playback starts. Instruments that were
            /// added to the arrangement by reference must then outlive the engine's tracks.
            void load_arrangement(const music::Arrangement& arr, bool pre_render_tracks = true) {
                clear_tracks();
                for (size_t i = 0; i < arr.track_count(); ++i) {
                    const auto& tr = arr.track_at(i);
                    const std::string tname = tr.name.empty()
                        ? (tr.instrument() ? tr.instrument()->name : ("Track " + std::to_string(i + 1)))
                        : tr.name;
                    const double start_sec = arr.start_time_at(i);
                    const float g = arr.gain_at(i);

                    if (pre_render_tracks) {
                        const size_t idx = add_audio_track(tname, g, 0.0f);
                        StereoBuffer rendered = tr.render(sr_);
                        add_clip(idx, std::move(rendered), start_sec, 1.0f, tname);
                    } else {
                        const size_t idx = add_audio_track(tname, g, 0.0f);
                        const auto onsets = tr.entry_onsets();
                        for (size_t e = 0; e < tr.entry_count(); ++e) {
                            const double t0 = start_sec + onsets[e];
                            if (tr.entry_is_chord(e)) {
                                const auto& ch = tr.entry_chord(e);
                                const float vel = static_cast<float>(music::dynamics_to_velocity(ch.dynamics));
                                for (int m : ch.midi_notes) {
                                    tracks_[idx]->notes.push_back({t0, ch.duration, m, vel, 0.0f});
                                }
                            } else {
                                const auto& n = tr.entry_note(e);
                                if (!n.is_rest()) {
                                    const float vel = static_cast<float>(music::dynamics_to_velocity(n.dynamics) * n.expression);
                                    tracks_[idx]->notes.push_back({t0, n.duration, n.midi_note, vel, static_cast<float>(n.pan)});
                                }
                            }
                        }
                        std::sort(tracks_[idx]->notes.begin(), tracks_[idx]->notes.end(),
                                  [](const auto& a, const auto& b) { return a.start_sec < b.start_sec; });

                        double longest = 0.0;
                        for (const auto& n : tracks_[idx]->notes) longest = std::max(longest, n.duration_sec);
                        tracks_[idx]->voices.set_instrument(tr.shared_instrument(), std::max(2.5, longest));
                        for (const auto& n : tracks_[idx]->notes) tracks_[idx]->voices.prewarm(n.midi_note, n.midi_note);
                    }
                }
            }

            void clear_tracks() {
                tracks_.clear();
                playhead_samples_.store(0, std::memory_order_release);
                playing_.store(false, std::memory_order_release);
            }

            StreamTrack&       track(size_t idx) { return *tracks_.at(idx); }
            const StreamTrack& track(size_t idx) const { return *tracks_.at(idx); }
            fx::Chain&         master_fx() noexcept { return master_fx_; }

            const analyze::RealTimeMeter& master_meter() const noexcept { return master_meter_; }
            analyze::RealTimeMeter&       master_meter() noexcept { return master_meter_; }
            const analyze::RealTimeMeter& track_meter(size_t idx) const { return tracks_.at(idx)->meter; }
            analyze::RealTimeMeter&       track_meter(size_t idx) { return tracks_.at(idx)->meter; }

            bool master_soft_clip = false;

            // =================================================================
            //  Lock-Free Control Commands (Safe to call from UI / MIDI thread)
            // =================================================================

            bool play() noexcept  { return push_cmd({CmdType::Play, 0, 0, 0.0, 0.0, false}); }
            bool pause() noexcept { return push_cmd({CmdType::Pause, 0, 0, 0.0, 0.0, false}); }
            bool stop() noexcept  { return push_cmd({CmdType::Stop, 0, 0, 0.0, 0.0, false}); }
            bool seek(double sec) noexcept { return push_cmd({CmdType::Seek, 0, 0, std::max(0.0, sec), 0.0, false}); }
            bool set_loop(bool enabled, double start_sec, double end_sec) noexcept {
                return push_cmd({CmdType::SetLoop, 0, 0, std::max(0.0, start_sec), std::max(start_sec, end_sec), enabled});
            }
            bool set_track_gain(size_t track_idx, float gain) noexcept {
                return push_cmd({CmdType::TrackGain, track_idx, 0, static_cast<double>(gain), 0.0, false});
            }
            bool set_track_pan(size_t track_idx, float pan) noexcept {
                return push_cmd({CmdType::TrackPan, track_idx, 0, static_cast<double>(std::clamp(pan, -1.0f, 1.0f)), 0.0, false});
            }
            bool set_track_mute(size_t track_idx, bool muted) noexcept {
                return push_cmd({CmdType::TrackMute, track_idx, 0, 0.0, 0.0, muted});
            }
            bool set_track_solo(size_t track_idx, bool solo) noexcept {
                return push_cmd({CmdType::TrackSolo, track_idx, 0, 0.0, 0.0, solo});
            }
            bool note_on(size_t track_idx, int midi, float velocity = 0.8f, float pan = 0.0f) noexcept {
                return push_cmd({CmdType::NoteOn, track_idx, midi, static_cast<double>(velocity), static_cast<double>(pan), false});
            }
            bool note_off(size_t track_idx, int midi) noexcept {
                return push_cmd({CmdType::NoteOff, track_idx, midi, 0.0, 0.0, false});
            }
            bool all_notes_off(size_t track_idx) noexcept {
                return push_cmd({CmdType::AllNotesOff, track_idx, 0, 0.0, 0.0, false});
            }

            // =================================================================
            //  Audio-Thread Block Render Entry Point
            // =================================================================

            /// Render `frames` stereo samples into `outL` and `outR`.
            /// Designed to be real-time safe (processes lock-free command queue, zero heap allocs
            /// when `frames <= max_block_size` and instrument voices are prewarmed or synth/sampler).
            void render_block(float* outL, float* outR, size_t frames) {
                if (!outL || !outR || frames == 0) return;
                ScopedFlushDenormals ftz;

                drain_commands();

                if (frames > scratch_l_.size()) {
                    scratch_l_.resize(frames, 0.0f);
                    scratch_r_.resize(frames, 0.0f);
                }

                std::fill(outL, outL + frames, 0.0f);
                std::fill(outR, outR + frames, 0.0f);

                bool any_solo = false;
                for (const auto& t : tracks_) if (t->solo) { any_solo = true; break; }

                const bool is_play = playing_.load(std::memory_order_relaxed);
                const bool looping = is_play && loop_enabled_ && loop_end_samples_ > loop_start_samples_;

                // Split the block at the loop end, as often as a short loop needs it.
                for (size_t done = 0; done < frames;) {
                    const uint64_t pos = playhead_samples_.load(std::memory_order_relaxed);
                    size_t n = frames - done;
                    if (looping && pos < loop_end_samples_)
                        n = static_cast<size_t>(std::min<uint64_t>(n, loop_end_samples_ - pos));
                    render_subblock(outL + done, outR + done, n, any_solo, is_play);
                    done += n;
                    if (looping && pos + n >= loop_end_samples_) seek_internal(loop_start_samples_);
                }
            }

            /// Convenience offline render through the exact streaming engine (useful for testing & bouncing).
            StereoBuffer render_offline(double duration_sec, size_t block_size = 512) {
                const size_t total = static_cast<size_t>(std::max(0.0, duration_sec) * sr_);
                StereoBuffer out(total);
                out.provenance = PROVENANCE_USER;
                if (!master_fx_.empty()) out.sub_flags = static_cast<uint8_t>(out.sub_flags | SUB_FX);
                WatermarkMix mark;
                for (const auto& t : tracks_) {
                    if (!t->notes.empty() || t->voices.active_voice_count() > 0) mark.add(false);
                    if (!t->fx.empty()) out.sub_flags = static_cast<uint8_t>(out.sub_flags | SUB_FX);
                    for (const auto& c : t->clips) {
                        if (c.audio) {
                            out.provenance  = static_cast<uint8_t>(out.provenance | c.audio->provenance);
                            mark.add(*c.audio);
                            out.sub_flags   = static_cast<uint8_t>(out.sub_flags | c.audio->sub_flags);
                            merge_singers(out.singers, c.audio->singers);
                        }
                    }
                }
                out.watermarked = mark.marked();
                block_size = std::max<size_t>(1, block_size);
                for (size_t pos = 0; pos < total; pos += block_size) {
                    const size_t n = std::min(block_size, total - pos);
                    render_block(out.L.data() + pos, out.R.data() + pos, n);
                }
                return out;
            }

        private:
            enum class CmdType {
                Play, Pause, Stop, Seek, SetLoop,
                TrackGain, TrackPan, TrackMute, TrackSolo,
                NoteOn, NoteOff, AllNotesOff
            };

            struct Command {
                CmdType type = CmdType::Play;
                size_t  track_idx = 0;
                int     midi = 0;
                double  val1 = 0.0;
                double  val2 = 0.0;
                bool    flag = false;
            };

            bool push_cmd(const Command& c) noexcept { return cmd_queue_.push(c); }

            uint64_t to_samples(double sec) const noexcept {
                return static_cast<uint64_t>(std::llround(std::max(0.0, sec) * std::max(1, sr_)));
            }

            /// Voices of one track, with scheduled notes starting and ending on their exact sample.
            void render_voices(StreamTrack& t, uint64_t pos0, size_t frames, bool is_play) {
                size_t done = 0;
                while (is_play && done < frames) {
                    const uint64_t now = pos0 + done;
                    for (size_t a = 0; a < t.active_sched.size();) {
                        if (t.active_sched[a].end_sample <= now) {
                            t.voices.note_off(t.active_sched[a].midi);
                            t.active_sched[a] = t.active_sched.back();
                            t.active_sched.pop_back();
                        } else {
                            ++a;
                        }
                    }
                    uint64_t next = pos0 + frames;   // the next sample at which a note starts or ends
                    for (; t.next_note_idx < t.notes.size(); ++t.next_note_idx) {
                        const auto& sn = t.notes[t.next_note_idx];
                        const uint64_t on  = to_samples(sn.start_sec);
                        const uint64_t off = std::max(on + 1, to_samples(sn.start_sec + sn.duration_sec));
                        if (on > now) { next = std::min(next, on); break; }
                        if (off <= now) continue;
                        t.voices.note_on(sn.midi_note, sn.velocity, sn.pan);
                        t.active_sched.push_back({off, sn.midi_note});
                    }
                    for (const auto& an : t.active_sched) next = std::min(next, an.end_sample);

                    const size_t n = static_cast<size_t>(next - now);
                    t.voices.render_block(scratch_l_.data() + done, scratch_r_.data() + done, n, false);
                    done += n;
                }
                // Live notes also sound while the transport is stopped, for auditioning.
                if (!is_play) t.voices.render_block(scratch_l_.data(), scratch_r_.data(), frames, false);
            }

            void seek_internal(uint64_t target_samples) noexcept {
                playhead_samples_.store(target_samples, std::memory_order_release);
                for (auto& t : tracks_) {
                    // Release scheduled notes on seek and reposition note cursor
                    for (const auto& an : t->active_sched) t->voices.note_off(an.midi);
                    t->active_sched.clear();
                    t->automation.reset();
                    size_t idx = 0;
                    while (idx < t->notes.size() && to_samples(t->notes[idx].start_sec) < target_samples) ++idx;
                    t->next_note_idx = idx;
                }
            }

            void drain_commands() noexcept {
                Command c;
                while (cmd_queue_.pop(c)) {
                    switch (c.type) {
                        case CmdType::Play:
                            playing_.store(true, std::memory_order_release);
                            break;
                        case CmdType::Pause:
                            playing_.store(false, std::memory_order_release);
                            for (auto& t : tracks_) {
                                for (const auto& an : t->active_sched) t->voices.note_off(an.midi);
                                t->active_sched.clear();
                            }
                            break;
                        case CmdType::Stop:
                            playing_.store(false, std::memory_order_release);
                            seek_internal(0);
                            for (auto& t : tracks_) t->voices.all_notes_off();
                            break;
                        case CmdType::Seek:
                            seek_internal(static_cast<uint64_t>(std::llround(std::max(0.0, c.val1) * sr_)));
                            break;
                        case CmdType::SetLoop:
                            loop_enabled_       = c.flag;
                            loop_start_samples_ = static_cast<uint64_t>(std::llround(std::max(0.0, c.val1) * sr_));
                            loop_end_samples_   = static_cast<uint64_t>(std::llround(std::max(c.val1, c.val2) * sr_));
                            break;
                        case CmdType::TrackGain:
                            if (c.track_idx < tracks_.size()) {
                                tracks_[c.track_idx]->gain = static_cast<float>(c.val1);
                                tracks_[c.track_idx]->smooth_gain.set_target(static_cast<float>(c.val1), sr_, 5.0);
                            }
                            break;
                        case CmdType::TrackPan:
                            if (c.track_idx < tracks_.size()) {
                                tracks_[c.track_idx]->pan = static_cast<float>(c.val1);
                                tracks_[c.track_idx]->smooth_pan.set_target(static_cast<float>(c.val1), sr_, 5.0);
                            }
                            break;
                        case CmdType::TrackMute:
                            if (c.track_idx < tracks_.size()) tracks_[c.track_idx]->muted = c.flag;
                            break;
                        case CmdType::TrackSolo:
                            if (c.track_idx < tracks_.size()) tracks_[c.track_idx]->solo = c.flag;
                            break;
                        case CmdType::NoteOn:
                            if (c.track_idx < tracks_.size()) {
                                tracks_[c.track_idx]->voices.note_on(c.midi, static_cast<float>(c.val1), static_cast<float>(c.val2));
                            }
                            break;
                        case CmdType::NoteOff:
                            if (c.track_idx < tracks_.size()) tracks_[c.track_idx]->voices.note_off(c.midi);
                            break;
                        case CmdType::AllNotesOff:
                            if (c.track_idx < tracks_.size()) tracks_[c.track_idx]->voices.all_notes_off();
                            break;
                    }
                }
            }

            void render_subblock(float* outL, float* outR, size_t frames, bool any_solo, bool is_play) {
                const uint64_t pos0 = playhead_samples_.load(std::memory_order_relaxed);
                const double sr_d = static_cast<double>(std::max(1, sr_));

                for (auto& t : tracks_) {
                    const bool audible = (!t->muted) && (!any_solo || t->solo);
                    std::fill(scratch_l_.begin(), scratch_l_.begin() + static_cast<std::ptrdiff_t>(frames), 0.0f);
                    std::fill(scratch_r_.begin(), scratch_r_.begin() + static_cast<std::ptrdiff_t>(frames), 0.0f);

                    // 1) Live and scheduled voices
                    render_voices(*t, pos0, frames, is_play);

                    // 2) Render audio clips when playing
                    if (is_play && !t->clips.empty()) {
                        for (const auto& clip : t->clips) {
                            if (!clip.audio || clip.audio->empty()) continue;
                            const uint64_t clip_start = static_cast<uint64_t>(std::llround(std::max(0.0, clip.start_sec) * sr_d));
                            const uint64_t src_off    = static_cast<uint64_t>(std::llround(std::max(0.0, clip.source_offset_sec) * sr_d));
                            if (src_off >= clip.audio->size()) continue;
                            const uint64_t avail = clip.audio->size() - src_off;
                            const uint64_t clip_len = (clip.duration_sec >= 0.0)
                                ? std::min<uint64_t>(avail, static_cast<uint64_t>(std::llround(clip.duration_sec * sr_d)))
                                : avail;
                            const uint64_t clip_end = clip_start + clip_len;

                            if (pos0 + frames <= clip_start || pos0 >= clip_end) continue;

                            const uint64_t seg_start = std::max(pos0, clip_start);
                            const uint64_t seg_end   = std::min(pos0 + frames, clip_end);
                            const double fi_samps = std::max(0.0, clip.fade_in_sec * sr_d);
                            const double fo_samps = std::max(0.0, clip.fade_out_sec * sr_d);

                            for (uint64_t gpos = seg_start; gpos < seg_end; ++gpos) {
                                const size_t out_i = static_cast<size_t>(gpos - pos0);
                                const uint64_t rel = gpos - clip_start;
                                const size_t src_i = static_cast<size_t>(src_off + rel);
                                float env = clip.gain;
                                if (fi_samps > 1.0 && static_cast<double>(rel) < fi_samps) {
                                    env *= static_cast<float>(static_cast<double>(rel) / fi_samps);
                                }
                                if (fo_samps > 1.0 && static_cast<double>(clip_len - rel) < fo_samps) {
                                    env *= static_cast<float>(static_cast<double>(clip_len - rel) / fo_samps);
                                }
                                scratch_l_[out_i] += clip.audio->L[src_i] * env;
                                scratch_r_[out_i] += clip.audio->R[src_i] * env;
                            }
                        }
                    }

                    // 3) Per-track streaming FX chain
                    // While the song stands still, live notes get the values of that moment.
                    t->automation.process(scratch_l_.data(), scratch_r_.data(), frames, pos0,
                                          [&](float* l, float* r, size_t n) { t->fx.process_block(l, r, n); });

                    const bool pans = t->automation.pans();
                    // 4) Apply smoothed fader + pan and feed per-track real-time meter
                    for (size_t i = 0; i < frames; ++i) {
                        const float g = audible ? t->smooth_gain.next() : (t->smooth_gain.next(), 0.0f);
                        float p = t->smooth_pan.next();
                        if (pans) p = static_cast<float>(std::clamp(p + t->automation.pan_at(static_cast<double>(pos0 + i) / sr_d), -1.0, 1.0));
                        const double ang = (static_cast<double>(p) + 1.0) * 0.25 * PI;
                        const float gl = g * static_cast<float>(std::cos(ang) * 1.41421356);
                        const float gr = g * static_cast<float>(std::sin(ang) * 1.41421356);
                        scratch_l_[i] *= gl;
                        scratch_r_[i] *= gr;
                        outL[i] += scratch_l_[i];
                        outR[i] += scratch_r_[i];
                    }
                    t->meter.process_block(scratch_l_.data(), scratch_r_.data(), frames);
                }

                // 5) Master FX chain + optional soft-clip safety + Master real-time meter
                master_fx_.process_block(outL, outR, frames);
                if (master_soft_clip) {
                    for (size_t i = 0; i < frames; ++i) {
                        outL[i] = std::tanh(outL[i]);
                        outR[i] = std::tanh(outR[i]);
                    }
                }
                master_meter_.process_block(outL, outR, frames);

                if (is_play) {
                    playhead_samples_.store(pos0 + frames, std::memory_order_release);
                }
            }

            int    sr_             = 44100;
            size_t max_block_      = 2048;
            int    spectrum_bands_ = 32;

            std::vector<std::unique_ptr<StreamTrack>> tracks_;
            fx::Chain                                 master_fx_;
            analyze::RealTimeMeter                    master_meter_;

            std::vector<float> scratch_l_;
            std::vector<float> scratch_r_;

            SpscQueue<Command, 512> cmd_queue_;
            std::atomic<bool>       playing_{false};
            std::atomic<uint64_t>   playhead_samples_{0};
            bool                    loop_enabled_       = false;
            uint64_t                loop_start_samples_ = 0;
            uint64_t                loop_end_samples_   = 0;
        };

    } // namespace stream
} // namespace wauvio
