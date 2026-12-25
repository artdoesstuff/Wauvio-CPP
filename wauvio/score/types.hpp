#pragma once

#include "../ext/core/core.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <map>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <vector>

namespace wauvio {
    namespace score {

        inline constexpr const char* WSCORE_EXT = ".wscore";

        inline bool is_wscore_path(const std::string& path) {
            const std::string ext = WSCORE_EXT;
            return path.size() > ext.size() &&
                   path.compare(path.size() - ext.size(), ext.size(), ext) == 0;
        }

        class ScoreError : public std::runtime_error {
        public:
            explicit ScoreError(const std::string& msg) : std::runtime_error(msg) {}
        };

        namespace detail {

            inline double apply_swing_beat(double beat, double swing) noexcept {
                if (swing <= 0.0) return beat;
                const double pos = std::fmod(beat, 1.0);
                if (pos > 0.35 && pos < 0.65) {
                    return beat + swing * (1.0 / 6.0);
                }
                return beat;
            }

        } // namespace detail

        /// Lightweight FX specification parsed from track or master `fx` directives.
        /// Examples: `reverb(decay=1.8,mix=0.25)`, `delay(ms=250,fb=0.35,mix=0.2)`, `duck(depth=14,div=1)`
        struct FxSpec {
            std::string name;
            std::vector<double> positional;
            std::map<std::string, double> named;
            std::map<std::string, std::string> named_str;

            double get(const std::string& key, size_t pos_idx, double def) const {
                auto it = named.find(key);
                if (it != named.end()) return it->second;
                if (pos_idx < positional.size()) return positional[pos_idx];
                return def;
            }

            std::string get_str(const std::string& key, const std::string& def = {}) const {
                auto it = named_str.find(key);
                return (it != named_str.end()) ? it->second : def;
            }
        };

        struct HarmonySpec {
            int   semitones = 0;
            float pan       = 0.0f;
            float gain      = 0.65f;
        };

        // =====================================================================
        //  Tempo Map, Meter/Key Changes & Automation Lanes
        // =====================================================================

        /// Tempo change or smooth tempo ramp (`rit.` / `accel.`) starting at `beat`.
        struct TempoEvent {
            double beat       = 0.0;
            double bpm        = 120.0;
            double ramp_beats = 0.0; ///< 0 = instant step; >0 = linear BPM ramp over [beat, beat + ramp_beats]
        };

        struct MeterEvent {
            double beat = 0.0;
            int    num  = 4;
            int    den  = 4;
        };

        struct KeyEvent {
            double      beat = 0.0;
            std::string key_name;
        };

        enum class AutoCurve { Linear, Smooth, Step };

        struct AutoPoint {
            double    beat  = 0.0;
            double    value = 0.0;
            AutoCurve curve = AutoCurve::Linear;
        };

        /// Per-track or master automation lane (e.g. `gain`, `pan`, `cutoff`/`lowpass`, `highpass`).
        struct AutomationLane {
            std::string            target;
            std::vector<AutoPoint> points;

            double evaluate(double beat) const noexcept {
                if (points.empty()) return 0.0;
                if (beat <= points.front().beat) return points.front().value;
                if (beat >= points.back().beat)  return points.back().value;
                for (size_t i = 1; i < points.size(); ++i) {
                    if (beat <= points[i].beat) {
                        const auto& p0 = points[i - 1];
                        const auto& p1 = points[i];
                        if (p0.curve == AutoCurve::Step) return p0.value;
                        const double span = p1.beat - p0.beat;
                        double u = (span > 1e-9) ? std::clamp((beat - p0.beat) / span, 0.0, 1.0) : 1.0;
                        if (p0.curve == AutoCurve::Smooth || p1.curve == AutoCurve::Smooth) {
                            u = u * u * (3.0 - 2.0 * u); // smoothstep
                        }
                        return p0.value + (p1.value - p0.value) * u;
                    }
                }
                return points.back().value;
            }
        };

        /// Single musical event on a beat timeline (melodic note, chord, drum hit, or vocal note).
        struct NoteEvent {
            double start_beat    = 0.0;
            double duration_beats = 1.0;
            std::vector<int> midi_notes;             ///< empty = rest; 1 = single note; >1 = chord
            int    glide_from_midi = -1;             ///< >= 0 when written as C4~E4
            double glide_time_sec  = 0.08;
            wauvio::music::Dynamics     dynamics     = wauvio::music::Dynamics::mf;
            wauvio::music::Articulation articulation = wauvio::music::Articulation::Sustain;
            double expression = 1.0;
            double pan        = 0.0;
            double gate       = 1.0;                 ///< part of its length the note is held for, 0..1
            double start_shift_ms = 0.0;             ///< `timing 12`: played this much later (<0 = earlier) than written
            double end_shift_ms   = 0.0;             ///< `timing 12:-30`: released this much later than it otherwise would be

            // Optional vocal fields (used on Vocal tracks)
            std::string lyric;
            float  vibrato_depth = -1.0f;            ///< <0 = voice default, 0 = novib
            float  vibrato_rate  = -1.0f;
            float  vibrato_delay = -1.0f;
            float  portamento    = -1.0f;            ///< <0 = default
            std::string ornament;
            float  ornament_depth = 1.0f;
            std::string persona;
            float  persona_amount = 1.0f;
            std::string phrasing;
            float  phrasing_amount = 1.0f;
            std::map<std::string, float> style_overrides;

            bool is_rest()  const noexcept { return midi_notes.empty(); }
            bool is_chord() const noexcept { return midi_notes.size() > 1; }
        };

        struct VocalSayEvent {
            double start_beat   = 0.0;
            double duration_sec = 1.0;
            std::string text;
            std::string kind = "statement";
            int   midi_note  = 64;
            float velocity   = 0.7f;
            int   accent     = -1;
        };

        struct VocalSpecialEvent {
            double start_beat   = 0.0;
            double duration_sec = 0.3;
            std::string kind;    ///< breath, gasp, sigh, laugh, etc.
            int   midi_note = 64;
            float intensity = 0.6f;
            std::string variant;
        };

        enum class TrackKind { Instrument, Drums, Vocal };

        struct TrackDef {
            std::string name;
            TrackKind   kind = TrackKind::Instrument;
            std::string source;                      ///< Instrument name/.winst, DrumKit name, sf2:..., sampler:..., or Vocal voice
            float  gain      = 1.0f;
            float  pan       = 0.0f;
            bool   mute      = false;
            bool   solo      = false;
            int    transpose = 0;
            double gate      = 1.0;                  ///< NoteEvent::gate of the notes to come, until a `gate` line changes it
            bool   genre_style = true;               ///< `genre=off` keeps the score's genre away from this instrument
            std::map<int, float> drum_levels;        ///< `levels hat=0.4`: gain by drum note, on top of `gain`
            int    default_octave = 4;
            double swing     = -1.0;                 ///< <0 inherits score swing

            // SoundFont (.sf2) source fields (used when source starts with `sf2:` or ends in `.sf2`)
            std::string sf2_path;
            int         sf2_bank    = 0;
            int         sf2_program = 0;

            // WAV Sampler / Loop Slicer source fields (used when source starts with `sampler:` or ends in `.wav`)
            std::string sampler_path;
            int         sampler_root_midi       = 60;
            std::string sampler_slice_mode      = "none"; ///< "none", "equal", "onsets"
            int         sampler_slices          = 0;
            int         sampler_slice_base_midi = 36;
            bool        sampler_reverse         = false;

            // External sidechain routing (duck this track by another track's name)
            std::string sidechain_source;
            double      sidechain_threshold_db = -28.0;
            double      sidechain_ratio        = 6.0;
            double      sidechain_attack_ms    = 5.0;
            double      sidechain_release_ms   = 140.0;

            std::vector<FxSpec>         fx;
            std::vector<AutomationLane> automation;
            std::vector<NoteEvent>      events;

            // Vocal track settings (Yune V3)
            std::string vocal_persona;
            float       vocal_persona_amount = 1.0f;
            std::string vocal_phrasing;
            float       vocal_phrasing_amount = 1.0f;
            float       vocal_natural = -1.0f;       ///< <0 = voice default
            bool        vocal_auto_expression = true;
            bool        vocal_humanize = false;
            int         vocal_doubles = 0;
            std::vector<HarmonySpec> vocal_harmonies;
            std::string vocal_chain;                 ///< natural|pop|intimate|hall
            unsigned    vocal_seed = 0;
            std::map<std::string, float> vocal_style;
            std::vector<VocalSayEvent>     say_events;
            std::vector<VocalSpecialEvent> special_events;

            double end_beat() const noexcept {
                double end = 0.0;
                for (const auto& e : events) end = std::max(end, e.start_beat + e.duration_beats);
                return end;
            }
        };

        /// Timeline SFX trigger (built-in SFX preset ID, external .wsfx file path, or an emoji).
        struct SfxEvent {
            std::string name;
            std::string preset;                      ///< built-in preset id/name, path to .wsfx, or an emoji such as 📸
            std::string track;                       ///< track an emoji was written in; muting that track mutes it too
            double      start_beat = 0.0;
            bool        start_in_seconds = false;
            double      start_sec  = 0.0;
            double      duration   = -1.0;           ///< <0 = preset default
            float       gain       = 1.0f;
            float       pan        = 0.0f;
            uint64_t    seed       = 1;
            std::map<std::string, double> params;
        };

        /// A living background: `scene "rainy street at night"`. It plays until the next scene, `scene off` or the end of the music.
        struct SceneEvent {
            std::string text;                        ///< what to hear; empty = silence from here on (`scene off`)
            int         version    = 1;              ///< `scene "rainy street at night":2` plays the second version
            double      start_beat = 0.0;
            bool        start_in_seconds = false;
            double      start_sec  = 0.0;
            double      duration   = -1.0;           ///< seconds; <0 = until something ends it
            float       gain       = 1.0f;
            double      fade       = 3.0;            ///< seconds to fade in, out and into the next scene
            uint64_t    seed       = 1;              ///< another seed is another evening in the same place
        };

        struct Score {
            std::string title;
            std::string author;
            double      tempo = 120.0;
            int         meter_num = 4;
            int         meter_den = 4;
            std::string key_name  = "C major";
            double      swing     = 0.0;             ///< 0..1 eighth-note swing
            std::string genre;                       ///< optional genre preset name or .wgp path
            double      genre_strength = 1.0;        ///< 0..1, how much of the genre's sound the instruments take on
            std::string master_preset;               ///< clean|streaming|warm|club|loud|gentle|lofi
            double      master_lufs   = -14.0;
            bool        has_master_lufs = false;
            float       master_gain   = 1.0f;
            std::string base_dir;                    ///< directory of source .wscore file for relative asset paths

            std::vector<TempoEvent>     tempo_events;
            std::vector<MeterEvent>     meter_events;
            std::vector<KeyEvent>       key_events;
            std::vector<AutomationLane> master_automation;

            std::vector<FxSpec>   master_fx;
            std::vector<TrackDef> tracks;
            std::vector<SfxEvent> sfx_events;
            std::vector<SceneEvent> scene_events;

            bool emoji_sounds = true;                ///< `emoji off` keeps emojis in tracks and lyrics silent
            std::map<std::string, SfxEvent> emoji_rules; ///< `emoji 🥑 : "splat" gain=0.8`, by emoji; an empty preset is silent

            /// Things the parser accepted but could not make full sense of (unknown effect names and so on).
            std::vector<std::string> warnings;

            /// False when the track the effect was written in is muted, or another track is soloed.
            bool is_audible(const SfxEvent& ev) const {
                if (ev.track.empty()) return true;
                const bool any_solo = std::any_of(tracks.begin(), tracks.end(), [](const TrackDef& t) { return t.solo; });
                for (const auto& t : tracks) if (t.name == ev.track && (any_solo ? t.solo : !t.mute)) return true;
                return false;
            }

            double beat_seconds() const noexcept { return tempo > 0.0 ? 60.0 / tempo : 0.5; }

            /// Exact instantaneous BPM at `beat` accounting for mid-song tempo changes & smooth ramps.
            double bpm_at(double beat) const noexcept {
                double cur_bpm = (tempo > 0.0) ? tempo : 120.0;
                if (tempo_events.empty()) return cur_bpm;
                for (const auto& te : tempo_events) {
                    if (beat < te.beat) break;
                    if (te.ramp_beats > 1e-6 && beat < te.beat + te.ramp_beats) {
                        const double u = (beat - te.beat) / te.ramp_beats;
                        return cur_bpm + (te.bpm - cur_bpm) * u;
                    }
                    cur_bpm = te.bpm;
                }
                return cur_bpm;
            }

            /// Exact closed-form integral converting beat position to seconds across tempo steps & linear ramps.
            double beat_to_seconds(double target_beat) const noexcept {
                if (target_beat <= 0.0) return 0.0;
                if (tempo_events.empty()) return target_beat * beat_seconds();

                double t_sec   = 0.0;
                double cur_b   = 0.0;
                double cur_bpm = (tempo > 0.0) ? tempo : 120.0;

                auto integrate_ramp = [](double db, double b0, double b1) noexcept -> double {
                    if (db <= 0.0) return 0.0;
                    b0 = std::max(10.0, b0);
                    b1 = std::max(10.0, b1);
                    if (std::fabs(b1 - b0) < 1e-6) return db * 60.0 / b0;
                    return (60.0 * db / (b1 - b0)) * std::log(b1 / b0);
                };

                for (const auto& te : tempo_events) {
                    if (te.beat >= target_beat) break;
                    if (te.beat > cur_b) {
                        t_sec += (te.beat - cur_b) * 60.0 / std::max(10.0, cur_bpm);
                        cur_b = te.beat;
                    }
                    if (te.ramp_beats > 1e-6) {
                        const double ramp_end = cur_b + te.ramp_beats;
                        if (target_beat <= ramp_end) {
                            const double u = (target_beat - cur_b) / te.ramp_beats;
                            const double end_bpm = cur_bpm + (te.bpm - cur_bpm) * u;
                            t_sec += integrate_ramp(target_beat - cur_b, cur_bpm, end_bpm);
                            return t_sec;
                        }
                        t_sec += integrate_ramp(te.ramp_beats, cur_bpm, te.bpm);
                        cur_b = ramp_end;
                        cur_bpm = te.bpm;
                    } else {
                        cur_bpm = te.bpm;
                    }
                }
                if (target_beat > cur_b) {
                    t_sec += (target_beat - cur_b) * 60.0 / std::max(10.0, cur_bpm);
                }
                return t_sec;
            }

            struct NoteTime { double on = 0.0, off = 0.0; };   ///< seconds

            /// When each event of `tr` sounds, with swing, `timing` and `gate`. A note that is written up to the next one still
            /// reaches it when that one comes early or late.
            std::vector<NoteTime> note_times(const TrackDef& tr) const {
                const double sw = tr.swing >= 0.0 ? tr.swing : swing;
                std::vector<NoteTime> out;
                out.reserve(tr.events.size());
                for (const NoteEvent& e : tr.events) {
                    const double b0 = detail::apply_swing_beat(e.start_beat, sw);
                    out.push_back({ beat_to_seconds(b0), beat_to_seconds(b0 + e.duration_beats) });
                }
                std::vector<double> late(out.size(), 0.0);
                for (size_t i = 0; i < out.size(); ++i) {
                    late[i] = std::max(0.0, out[i].on + tr.events[i].start_shift_ms / 1000.0) - out[i].on;
                    if (late[i] != 0.0) out[i].on += late[i];
                }
                for (size_t i = 0; i < out.size(); ++i) {
                    const NoteEvent& e = tr.events[i];
                    if (i + 1 < out.size() && late[i + 1] != 0.0 && std::fabs(tr.events[i + 1].start_beat - e.start_beat - e.duration_beats) < 1e-6)
                        out[i].off += late[i + 1];
                    if (e.gate < 1.0) out[i].off = out[i].on + (out[i].off - out[i].on) * e.gate;
                    if (e.end_shift_ms != 0.0) out[i].off += e.end_shift_ms / 1000.0;
                }
                return out;
            }

            /// Exact inverse of `beat_to_seconds()`: walks the same tempo steps and ramps.
            double seconds_to_beat(double target_sec) const noexcept {
                if (target_sec <= 0.0) return 0.0;
                if (tempo_events.empty()) return target_sec / beat_seconds();

                double t_sec   = 0.0;
                double cur_b   = 0.0;
                double cur_bpm = (tempo > 0.0) ? tempo : 120.0;

                for (const auto& te : tempo_events) {
                    if (te.beat > cur_b) {
                        const double sec_per_beat = 60.0 / std::max(10.0, cur_bpm);
                        const double span = (te.beat - cur_b) * sec_per_beat;
                        if (t_sec + span >= target_sec) return cur_b + (target_sec - t_sec) / sec_per_beat;
                        t_sec += span;
                        cur_b = te.beat;
                    }
                    if (te.ramp_beats > 1e-6) {
                        const double b0 = std::max(10.0, cur_bpm);
                        const double b1 = std::max(10.0, te.bpm);
                        const bool   flat = std::fabs(b1 - b0) < 1e-6;
                        const double span = flat ? te.ramp_beats * 60.0 / b0
                                                 : (60.0 * te.ramp_beats / (b1 - b0)) * std::log(b1 / b0);
                        if (t_sec + span >= target_sec) {
                            const double dt = target_sec - t_sec;
                            if (flat) return cur_b + dt * b0 / 60.0;
                            const double bpm_here = b0 * std::exp(dt * (b1 - b0) / (60.0 * te.ramp_beats));
                            return cur_b + (bpm_here - b0) * te.ramp_beats / (b1 - b0);
                        }
                        t_sec += span;
                        cur_b += te.ramp_beats;
                    }
                    cur_bpm = te.bpm;
                }
                return cur_b + (target_sec - t_sec) * std::max(10.0, cur_bpm) / 60.0;
            }

            double total_beats() const noexcept {
                double mx = 0.0;
                for (const auto& t : tracks) mx = std::max(mx, t.end_beat());
                for (const auto& s : sfx_events) {
                    const double sb = s.start_in_seconds ? seconds_to_beat(s.start_sec) : s.start_beat;
                    const double db = (s.duration > 0.0 ? s.duration : 1.0) / beat_seconds();
                    mx = std::max(mx, sb + db);
                }
                for (const auto& s : scene_events) {
                    if (s.duration <= 0.0) continue;
                    mx = std::max(mx, seconds_to_beat((s.start_in_seconds ? s.start_sec : beat_to_seconds(s.start_beat)) + s.duration));
                }
                return mx;
            }

            double total_seconds() const noexcept {
                return beat_to_seconds(total_beats());
            }
        };

    } // namespace score
} // namespace wauvio
