#pragma once

#include "../ext/core/core.hpp"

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

        /// Lightweight FX specification parsed from track or master `fx` directives.
        /// Examples: `reverb(decay=1.8,mix=0.25)`, `delay(ms=250,fb=0.35,mix=0.2)`, `comp(th=-16,ratio=4)`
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
        };

        struct HarmonySpec {
            int   semitones = 0;
            float pan       = 0.0f;
            float gain      = 0.65f;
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
            std::string source;                      ///< Instrument name/.winst, DrumKit name, or Vocal voice id/.wvc/.mvc
            float  gain      = 1.0f;
            float  pan       = 0.0f;
            bool   mute      = false;
            bool   solo      = false;
            int    transpose = 0;
            int    default_octave = 4;
            double swing     = -1.0;                 ///< <0 inherits score swing

            std::vector<FxSpec>      fx;
            std::vector<NoteEvent>   events;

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

        /// Timeline SFX trigger (built-in SFX preset ID or external .wsfx file path).
        struct SfxEvent {
            std::string name;
            std::string preset;                      ///< built-in preset id/name or path to .wsfx
            double      start_beat = 0.0;
            bool        start_in_seconds = false;
            double      start_sec  = 0.0;
            double      duration   = -1.0;           ///< <0 = preset default
            float       gain       = 1.0f;
            float       pan        = 0.0f;
            uint64_t    seed       = 1;
            std::map<std::string, double> params;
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
            std::string master_preset;               ///< gentle|streaming|loud|warm|bright|club
            double      master_lufs   = -14.0;
            bool        has_master_lufs = false;
            float       master_gain   = 1.0f;
            std::string base_dir;                    ///< directory of source .wscore file for relative asset paths

            std::vector<FxSpec>   master_fx;
            std::vector<TrackDef> tracks;
            std::vector<SfxEvent> sfx_events;

            std::vector<std::string> warnings;

            double beat_seconds() const noexcept { return tempo > 0.0 ? 60.0 / tempo : 0.5; }

            double total_beats() const noexcept {
                double mx = 0.0;
                for (const auto& t : tracks) mx = std::max(mx, t.end_beat());
                for (const auto& s : sfx_events) {
                    const double sb = s.start_in_seconds ? (s.start_sec / beat_seconds()) : s.start_beat;
                    const double db = (s.duration > 0.0 ? s.duration : 1.0) / beat_seconds();
                    mx = std::max(mx, sb + db);
                }
                return mx;
            }
        };

    } // namespace score
} // namespace wauvio
