#pragma once

#include "../../../wauvio.hpp"

#include <map>
#include <memory>
#include <string>
#include <vector>
#include <functional>
#include <algorithm>
#include <stdexcept>

namespace wauvio {
    namespace music {
        enum class Dynamics { ppp, pp, p, mp, mf, f, ff, fff };

        inline double dynamics_to_velocity(Dynamics d) noexcept {
            switch (d) {
                case Dynamics::ppp: return 0.12;
                case Dynamics::pp:  return 0.24;
                case Dynamics::p:   return 0.38;
                case Dynamics::mp:  return 0.52;
                case Dynamics::mf:  return 0.66;
                case Dynamics::f:   return 0.80;
                case Dynamics::ff:  return 0.92;
                case Dynamics::fff: return 1.00;
            }
            return 0.66;
        }

        inline Dynamics velocity_to_dynamics(double v) noexcept {
            if (v < 0.18) return Dynamics::ppp;
            if (v < 0.31) return Dynamics::pp;
            if (v < 0.45) return Dynamics::p;
            if (v < 0.59) return Dynamics::mp;
            if (v < 0.73) return Dynamics::mf;
            if (v < 0.86) return Dynamics::f;
            if (v < 0.96) return Dynamics::ff;
            return Dynamics::fff;
        }

        /// Splits an exact velocity (0..1) into the softest dynamic that reaches it and what is left of it: `dyn` is set, and
        /// `dynamics_to_velocity(dyn)` times the result (at most 1, so it fits Note::expression) is the velocity again.
        inline double split_velocity(double velocity, Dynamics& dyn) noexcept {
            const double v = std::max(0.0, std::min(1.0, velocity));
            dyn = Dynamics::ppp;
            while (dyn != Dynamics::fff && v > dynamics_to_velocity(dyn) + 0.5 / 127.0) dyn = static_cast<Dynamics>(static_cast<int>(dyn) + 1);   // half a MIDI step of room, so a saved dynamic loads as itself
            return std::min(1.0, v / dynamics_to_velocity(dyn));
        }

        enum class Articulation {
            Sustain,
            Legato,
            Staccato,
            Marcato,
            Accent,
            Soft,
            Hard,
            Pizzicato,
            Tremolo,
            PalmMute,
            Harmonic,
            Muted,
            Fall,
            Doit,
            FlutterTongue,
            Rimshot,
            Spiccato,
            SulPonticello,
            ColLegno,
            ShortStab,
            Whisper,
            Breath,
            Humming
        };

        inline const char* to_string(Articulation a) noexcept {
            switch (a) {
                case Articulation::Sustain:       return "Sustain";
                case Articulation::Legato:        return "Legato";
                case Articulation::Staccato:      return "Staccato";
                case Articulation::Marcato:       return "Marcato";
                case Articulation::Accent:        return "Accent";
                case Articulation::Soft:          return "Soft";
                case Articulation::Hard:          return "Hard";
                case Articulation::Pizzicato:     return "Pizzicato";
                case Articulation::Tremolo:       return "Tremolo";
                case Articulation::PalmMute:      return "PalmMute";
                case Articulation::Harmonic:      return "Harmonic";
                case Articulation::Muted:         return "Muted";
                case Articulation::Fall:          return "Fall";
                case Articulation::Doit:          return "Doit";
                case Articulation::FlutterTongue: return "FlutterTongue";
                case Articulation::Rimshot:       return "Rimshot";
                case Articulation::Spiccato:      return "Spiccato";
                case Articulation::SulPonticello: return "SulPonticello";
                case Articulation::ColLegno:      return "ColLegno";
                case Articulation::ShortStab:     return "ShortStab";
                case Articulation::Whisper:       return "Whisper";
                case Articulation::Breath:        return "Breath";
                case Articulation::Humming:       return "Humming";
            }
            return "Sustain";
        }

        struct TimeSignature {
            int beats_per_bar = 4;
            int beat_unit     = 4;
            TimeSignature() = default;
            TimeSignature(int bpb, int bu) : beats_per_bar(bpb), beat_unit(bu) {}
        };

        struct Tempo {
            double bpm = 120.0;
            Tempo() = default;
            explicit Tempo(double b) : bpm(b) {}

            double beat_seconds() const noexcept { return bpm > 0.0 ? 60.0 / bpm : 0.0; }

            double beats_to_seconds(double beats) const noexcept { return beats * beat_seconds(); }
        };

        constexpr int REST_NOTE = -1;

        struct Note {
            int          midi_note   = 60;
            double       duration    = 0.5;
            Dynamics     dynamics    = Dynamics::mf;
            Articulation articulation = Articulation::Sustain;
            double       pan         = 0.0;

            double       expression          = 1.0;
            double       pitch_bend_semitones = 0.0;
            int          glide_from_midi     = -1;
            double       glide_time          = 0.08;

            std::vector<std::pair<double,double>> pitch_bend_curve;

            double       mod_wheel   = 0.0;
            double       aftertouch  = 0.0;

            /// Which playing of the note this is. Modeled instruments play every take a little differently, the way a
            /// person would; the same take always sounds the same. 0 = no variation. Tracks, scores, MIDI and drum
            /// parts number their notes themselves.
            uint32_t     take        = 0;

            Note() = default;
            Note(int midi, double dur, Dynamics dyn = Dynamics::mf,
                 Articulation art = Articulation::Sustain, double p = 0.0)
                : midi_note(midi), duration(dur), dynamics(dyn), articulation(art), pan(p) {}

            bool is_rest() const noexcept { return midi_note < 0; }

            double bend_at(double t) const {
                if (pitch_bend_curve.empty()) return pitch_bend_semitones;
                if (t <= pitch_bend_curve.front().first) return pitch_bend_curve.front().second;
                if (t >= pitch_bend_curve.back().first) return pitch_bend_curve.back().second;
                for (size_t i = 1; i < pitch_bend_curve.size(); ++i) {
                    if (t <= pitch_bend_curve[i].first) {
                        double t0 = pitch_bend_curve[i-1].first, t1 = pitch_bend_curve[i].first;
                        double v0 = pitch_bend_curve[i-1].second, v1 = pitch_bend_curve[i].second;
                        double f = (t1 > t0) ? (t - t0) / (t1 - t0) : 0.0;
                        return v0 + (v1 - v0) * f;
                    }
                }
                return pitch_bend_curve.back().second;
            }

            /// Build a music::Note from a frequency in Hz (exact micro-pitch preserved in pitch_bend_semitones).
            static Note from_hz(double hz, double dur, double amplitude = 0.8) noexcept {
                if (hz < 1.0) return Note(REST_NOTE, dur);
                const double exact = wauvio::theory::freq_to_midi(hz);
                const int    nearest = std::clamp(static_cast<int>(std::llround(exact)), 0, 127);
                Note n(nearest, dur);
                n.expression = split_velocity(amplitude, n.dynamics);
                n.pitch_bend_semitones = exact - static_cast<double>(nearest);
                return n;
            }

            /// Convert a core wauvio::seq::Note into a wauvio::music::Note.
            static Note from_seq(const wauvio::seq::Note& sn) noexcept {
                return from_hz(sn.frequency, sn.duration, sn.amplitude);
            }

            /// Convert this music::Note into a core wauvio::seq::Note.
            wauvio::seq::Note to_seq() const noexcept {
                if (is_rest()) return wauvio::seq::Note(0.0, duration, 0.0);
                const double f = wauvio::theory::midi_to_freq_f(static_cast<double>(midi_note) + pitch_bend_semitones);
                return wauvio::seq::Note(f, duration, dynamics_to_velocity(dynamics) * expression);
            }
        };

        inline Note rest(double duration) { return Note(REST_NOTE, duration); }

        enum class ModSource {
            Velocity,
            ModWheel,
            Aftertouch,
            Expression,
            KeyPosition,
            LFO1,
            LFO2,
            Envelope1
        };

        enum class ModTarget {
            Pitch,
            FilterCutoff,
            Volume,
            VibratoDepth,
            TremoloDepth,
            Pan
        };

        struct ModRoute {
            ModSource source = ModSource::Velocity;
            ModTarget target = ModTarget::Pitch;
            double    amount = 0.0;
        };

        struct Chord {
            /// When and how one note of the chord is struck.
            struct Strike {
                double delay    = 0.0;    ///< seconds after the start of the chord
                double duration = -1.0;   ///< seconds from there; <0 = until the end of the chord
                double level    = 1.0;
            };

            std::vector<int> midi_notes;
            double           duration    = 0.5;
            Dynamics         dynamics    = Dynamics::mf;
            Articulation     articulation = Articulation::Sustain;
            uint32_t         take        = 0;   ///< see Note::take
            std::vector<Strike> strikes;        ///< one per note, for strums and rolls; empty = all together

            Chord() = default;
            Chord(std::vector<int> notes, double dur, Dynamics dyn = Dynamics::mf,
                  Articulation art = Articulation::Sustain)
                : midi_notes(std::move(notes)), duration(dur), dynamics(dyn), articulation(art) {}

            /// Strikes the notes one after the other within `seconds`: a downstroke from the first to the last, or an upstroke back.
            Chord& strum(double seconds, bool up = false) {
                strikes.assign(midi_notes.size(), Strike{});
                const size_t last = midi_notes.empty() ? 0 : midi_notes.size() - 1;
                for (size_t i = 0; i < strikes.size() && last > 0; ++i)
                    strikes[i].delay = std::max(0.0, seconds) * static_cast<double>(up ? last - i : i) / static_cast<double>(last);
                return *this;
            }
        };

        using Melody = std::vector<Note>;

        namespace scale {

            inline std::vector<int> build(int root, const std::vector<int>& steps, int octaves = 1) {
                std::vector<int> out;
                int note = root;
                for (int o = 0; o < octaves; ++o) {
                    for (size_t i = 0; i < steps.size(); ++i) {
                        out.push_back(note);
                        note += steps[i];
                    }
                }
                out.push_back(note);
                return out;
            }

            inline std::vector<int> major(int root, int octaves = 1)          { return build(root, {2,2,1,2,2,2,1}, octaves); }
            inline std::vector<int> natural_minor(int root, int octaves = 1)  { return build(root, {2,1,2,2,1,2,2}, octaves); }
            inline std::vector<int> harmonic_minor(int root, int octaves = 1) { return build(root, {2,1,2,2,1,3,1}, octaves); }
            inline std::vector<int> major_pentatonic(int root, int octaves=1) { return build(root, {2,2,3,2,3}, octaves); }
            inline std::vector<int> minor_pentatonic(int root, int octaves=1) { return build(root, {3,2,2,3,2}, octaves); }
            inline std::vector<int> blues(int root, int octaves = 1)          { return build(root, {3,2,1,1,3,2}, octaves); }
            inline std::vector<int> chromatic(int root, int octaves = 1)      { return build(root, {1,1,1,1,1,1,1,1,1,1,1,1}, octaves); }
            inline std::vector<int> dorian(int root, int octaves = 1)         { return build(root, {2,1,2,2,2,1,2}, octaves); }
            inline std::vector<int> mixolydian(int root, int octaves = 1)     { return build(root, {2,2,1,2,2,1,2}, octaves); }

        }

        struct PlayedNote {
            StereoBuffer audio;
            int          sample_rate = 44100;

            Buffer to_mono() const { return audio.to_mono(); }
            double duration_seconds() const {
                return sample_rate > 0 ? static_cast<double>(audio.size()) / sample_rate : 0.0;
            }
        };

        class Instrument {
        public:
            std::string name;
            float       gain = 1.0f;
            float       pan  = 0.0f;

            bool     reverb_on     = false;  wauvio::fx::basic::Reverb           reverb_fx;
            bool     chorus_on     = false;  wauvio::fx::basic::Chorus           chorus_fx;
            bool     delay_on      = false;  wauvio::fx::basic::DelayLine        delay_fx;
            bool     eq_on         = false;  wauvio::filter::ParametricEQ     eq_fx;
            bool     distortion_on = false;  float            distortion_drive = 2.0f;

            virtual ~Instrument() = default;

            virtual StereoBuffer render_note(const Note& note, int sample_rate = 0) const = 0;

            virtual std::vector<Articulation> supported_articulations() const {
                return { Articulation::Sustain };
            }

            bool supports(Articulation a) const {
                auto v = supported_articulations();
                return std::find(v.begin(), v.end(), a) != v.end();
            }

            PlayedNote play(int midi_note, double duration,
                             Dynamics dyn = Dynamics::mf,
                             Articulation art = Articulation::Sustain,
                             int sample_rate = 0) const
            {
                return play(Note(midi_note, duration, dyn, art), sample_rate);
            }

            PlayedNote play(const Note& note, int sample_rate = 0) const {
                if (sample_rate <= 0) sample_rate = global_config().sample_rate;
                StereoBuffer buf = render_note(note, sample_rate);
                buf = apply_fx_chain(std::move(buf), sample_rate);
                apply_gain(buf, gain);
                apply_instrument_pan(buf);
                return PlayedNote{ std::move(buf), sample_rate };
            }

            PlayedNote play_chord(const Chord& chord, int sample_rate = 0) const {
                if (sample_rate <= 0) sample_rate = global_config().sample_rate;
                StereoBuffer out = make_stereo(chord.duration, sample_rate);
                const float share = 1.0f / std::max(1.0f, static_cast<float>(chord.midi_notes.size()) * 0.6f + 0.4f);
                for (size_t k = 0; k < chord.midi_notes.size(); ++k) {
                    const Chord::Strike s = k < chord.strikes.size() ? chord.strikes[k] : Chord::Strike{};
                    const double delay = std::max(0.0, s.delay);
                    const double length = s.duration >= 0.0 ? s.duration : delay > 0.0 ? std::max(0.01, chord.duration - delay) : chord.duration;
                    Note n(chord.midi_notes[k], length, chord.dynamics, chord.articulation);
                    n.take = chord.take;
                    StereoBuffer nb = render_note(n, sample_rate);
                    if (const size_t late = static_cast<size_t>(std::llround(delay * sample_rate)); late > 0) {
                        nb.L.insert(nb.L.begin(), late, 0.0f);
                        nb.R.insert(nb.R.begin(), late, 0.0f);
                    }
                    if (nb.size() > out.size()) out.resize(nb.size());   // strings and bells ring on past the written length
                    mix_into(out, nb, share * static_cast<float>(s.level));
                }
                out = apply_fx_chain(std::move(out), sample_rate);
                apply_gain(out, gain);
                apply_instrument_pan(out);
                return PlayedNote{ std::move(out), sample_rate };
            }

            Instrument& reverb(float room_size = 0.6f, float wet = 0.3f, float damping = 0.5f) {
                reverb_fx.room_size = room_size; reverb_fx.wet = wet; reverb_fx.damping = damping;
                reverb_on = true; return *this;
            }
            Instrument& chorus(double rate_hz = 0.5, double depth_ms = 1.5, float wet = 0.4f) {
                chorus_fx.rate_hz = rate_hz; chorus_fx.depth_ms = depth_ms; chorus_fx.wet = wet;
                chorus_on = true; return *this;
            }
            Instrument& delay(double time_ms = 250.0, float feedback = 0.35f, float wet = 0.3f) {
                delay_fx.time_ms = time_ms; delay_fx.feedback = feedback; delay_fx.wet = wet;
                delay_on = true; return *this;
            }
            Instrument& eq(wauvio::filter::ParametricEQ e) { eq_fx = e; eq_on = true; return *this; }
            Instrument& distortion(float drive = 2.0f) { distortion_drive = drive; distortion_on = true; return *this; }

            /// Unified FX chain (accepts any wauvio::fx::Effect, including fx::FdnReverb, fx::EQ, fx::Compressor, and fx::basic effects).
            wauvio::fx::Chain& fx() {
                if (!fx_chain_) fx_chain_ = std::make_shared<wauvio::fx::Chain>();
                return *fx_chain_;
            }
            template <class E, class... A>
            E& add_fx(A&&... a) { return fx().template add<E>(std::forward<A>(a)...); }
            bool has_fx_chain() const noexcept { return fx_chain_ && !fx_chain_->empty(); }

        protected:
            std::shared_ptr<wauvio::fx::Chain> fx_chain_;

            void apply_instrument_pan(StereoBuffer& buf) const {
                if (pan == 0.0f) return;
                pan_stereo(buf, pan);
                apply_gain(buf, 1.41421356f);   // a centred instrument is not turned down, so match it
            }

            StereoBuffer apply_fx_chain(StereoBuffer buf, int sample_rate) const {
                if (distortion_on) {
                    for (auto& s : buf.L) s = wauvio::fx::basic::distortion::soft_clip(s, distortion_drive);
                    for (auto& s : buf.R) s = wauvio::fx::basic::distortion::soft_clip(s, distortion_drive);
                    buf.sub_flags = static_cast<uint8_t>(buf.sub_flags | SUB_FX);
                }
                if (eq_on)     { wauvio::filter::ParametricEQ e = eq_fx; e.process(buf, sample_rate); buf.sub_flags = static_cast<uint8_t>(buf.sub_flags | SUB_FX); }
                if (chorus_on) { wauvio::fx::basic::Chorus c = chorus_fx; c.process(buf, sample_rate); }
                if (delay_on)  { wauvio::fx::basic::DelayLine d = delay_fx; d.process(buf, sample_rate); }
                if (reverb_on) { wauvio::fx::basic::Reverb r = reverb_fx; r.process(buf, sample_rate); }
                if (fx_chain_ && !fx_chain_->empty()) {
                    fx_chain_->process(buf, sample_rate, true);
                }
                return buf;
            }
        };

        using InstrumentPtr = std::shared_ptr<Instrument>;

        /// Adapter that brings a core `wauvio::seq::Instrument` into the unified `wauvio::music::Instrument`
        /// hierarchy so it can be used in `music::Track`, `music::Arrangement`, `fx::Mixer`, and `.wscore`.
        class BasicSynthInstrument : public Instrument {
        public:
            wauvio::seq::Instrument synth;

            BasicSynthInstrument() { name = "BasicSynth"; }
            explicit BasicSynthInstrument(wauvio::seq::Instrument s, std::string label = "BasicSynth")
                : synth(std::move(s)) { name = std::move(label); }

            StereoBuffer render_note(const Note& note, int sample_rate = 0) const override {
                if (sample_rate <= 0) sample_rate = global_config().sample_rate;
                if (note.is_rest() || note.duration <= 0.0)
                    return make_stereo(std::max(0.0, note.duration), sample_rate);
                Buffer mono = synth.render_note(note.to_seq(), sample_rate);
                return pan_mono(mono, static_cast<float>(note.pan), sample_rate);
            }
        };

        class IBankProvider {
        public:
            virtual ~IBankProvider() = default;
            virtual bool has_preset(int bank_msb, int bank_lsb, int program) const = 0;
            virtual InstrumentPtr create_instrument(int bank_msb, int bank_lsb, int program) const = 0;
            virtual bool has_percussion_preset(int bank_msb, int bank_lsb, int gm_note) const = 0;
            virtual InstrumentPtr create_percussion_instrument(int bank_msb, int bank_lsb, int gm_note) const = 0;
        };

        class Track {
        public:
            std::string name;

            Track() = default;
            explicit Track(const Instrument& instr) : instrument_(&instr) {}
            explicit Track(InstrumentPtr instr) : owned_instrument_(std::move(instr)), instrument_(owned_instrument_.get()) {}

            /// Convert a core `wauvio::seq::Track` into a self-contained `wauvio::music::Track`.
            static Track from_seq(const wauvio::seq::Track& st, std::string track_name = "SeqTrack") {
                Track t(std::make_shared<BasicSynthInstrument>(st.instrument, track_name));
                t.name = std::move(track_name);
                for (const auto& n : st.notes()) t.add(Note::from_seq(n));
                return t;
            }

            Track& add(const Note& n)              { entries_.push_back({n, false}); return *this; }
            Track& add(const wauvio::seq::Note& n) { entries_.push_back({Note::from_seq(n), false}); return *this; }
            Track& add(const Melody& mel)          { for (auto& n : mel) entries_.push_back({n, false}); return *this; }
            Track& add_chord(const Chord& c)       { entries_.push_back({Note(REST_NOTE, c.duration), true, c}); return *this; }
            Track& rest(double duration)           { entries_.push_back({wauvio::music::rest(duration), false}); return *this; }

            double total_duration() const {
                double t = 0.0;
                for (auto& e : entries_) t += e.note.duration;
                return t;
            }

            /// Renders every entry at its onset. The result runs past total_duration() when the last
            /// notes ring on (reverb, delay or a long release), and is never shorter than it.
            StereoBuffer render(int sample_rate = 0) const {
                if (!instrument_) throw std::runtime_error("Track::render: no instrument attached");
                if (sample_rate <= 0) sample_rate = global_config().sample_rate;
                const size_t musical_end = samples_at(total_duration(), sample_rate);
                StereoBuffer out(musical_end);
                WatermarkMix marks;
                double t = 0.0;
                uint32_t take = 0;
                for (auto& e : entries_) {
                    ++take;
                    StereoBuffer nb;
                    if (e.is_chord) {
                        Chord c = e.chord;
                        if (c.take == 0) c.take = take;
                        nb = instrument_->play_chord(c, sample_rate).audio;
                    } else {
                        Note n = e.note;
                        if (n.take == 0) n.take = take;
                        nb = instrument_->play(n, sample_rate).audio;
                    }
                    const size_t off = samples_at(t, sample_rate);
                    const size_t end = off + audible_size(nb);
                    if (end > out.size()) out.resize(end);
                    out.sub_flags  = static_cast<uint8_t>(out.sub_flags | nb.sub_flags);
                    out.provenance = static_cast<uint8_t>(out.provenance | nb.provenance);
                    merge_singers(out.singers, nb.singers);
                    marks.add(nb);
                    for (size_t i = 0, n = std::min(nb.size(), out.size() - off); i < n; ++i) {
                        out.L[off + i] += nb.L[i];
                        out.R[off + i] += nb.R[i];
                    }
                    t += std::max(0.0, e.note.duration);
                }
                out.watermarked = marks.marked();
                return out;
            }

            const Instrument* instrument() const { return instrument_; }

            /// The instrument as a shared pointer. If the track was built from a plain reference, the
            /// pointer does not keep the instrument alive; whoever created the instrument must.
            std::shared_ptr<const Instrument> shared_instrument() const {
                if (owned_instrument_) return owned_instrument_;
                return std::shared_ptr<const Instrument>(std::shared_ptr<const Instrument>(), instrument_);
            }

            size_t entry_count() const noexcept { return entries_.size(); }
            bool entry_is_chord(size_t i) const { return entries_.at(i).is_chord; }
            const Note& entry_note(size_t i) const { return entries_.at(i).note; }
            const Chord& entry_chord(size_t i) const { return entries_.at(i).chord; }

            std::vector<double> entry_onsets() const {
                std::vector<double> out;
                out.reserve(entries_.size());
                double t = 0.0;
                for (auto& e : entries_) { out.push_back(t); t += e.note.duration; }
                return out;
            }

        private:
            static size_t samples_at(double seconds, int sample_rate) {
                return static_cast<size_t>(std::llround(std::max(0.0, seconds) * sample_rate));
            }
            /// Length of a note without its inaudible end (below -100 dBFS).
            static size_t audible_size(const StereoBuffer& b) {
                size_t n = b.size();
                while (n > 0 && std::abs(b.L[n - 1]) < 1e-5f && std::abs(b.R[n - 1]) < 1e-5f) --n;
                return n;
            }

            struct Entry { Note note; bool is_chord = false; Chord chord = Chord({}, 0.0); };
            InstrumentPtr      owned_instrument_;
            const Instrument*  instrument_ = nullptr;
            std::vector<Entry> entries_;
        };

        /// Instrument adapter that plays a pre-rendered buffer (used to schedule core DrumSequencer or audio stems inside Arrangement).
        class StaticAudioInstrument : public Instrument {
        public:
            StereoBuffer clip;
            explicit StaticAudioInstrument(StereoBuffer b, std::string label = "AudioClip")
                : clip(std::move(b)) { name = std::move(label); }
            StereoBuffer render_note(const Note&, int) const override { return clip; }
        };

        /// Plays a core DrumSequencer, rendered at whatever sample rate the arrangement asks for.
        class DrumSequenceInstrument : public Instrument {
        public:
            wauvio::seq::DrumSequencer sequencer;
            int                        num_bars = 1;
            DrumSequenceInstrument(wauvio::seq::DrumSequencer ds, int bars, std::string label = "DrumSequencer")
                : sequencer(std::move(ds)), num_bars(bars) { name = std::move(label); }
            StereoBuffer render_note(const Note& note, int sample_rate = 0) const override {
                if (sample_rate <= 0) sample_rate = global_config().sample_rate;
                if (note.is_rest()) return make_stereo(std::max(0.0, note.duration), sample_rate);
                return pan_mono(sequencer.render(num_bars, sample_rate), 0.0f, sample_rate);
            }
        };

        using MasterBus = wauvio::seq::MasterBus;

        class Arrangement {
        public:
            Tempo          tempo;
            TimeSignature  time_signature;

            Track& add(const Instrument& instr, const Melody& melody,
                       double start_time = 0.0, float track_gain = 1.0f)
            {
                tracks_.push_back(std::make_unique<Track>(instr));
                tracks_.back()->add(melody);
                placements_.push_back({start_time, track_gain});
                provenance_ = static_cast<uint8_t>(provenance_ | PROVENANCE_USER);
                return *tracks_.back();
            }

            Track& add(InstrumentPtr instr, const Melody& melody,
                       double start_time = 0.0, float track_gain = 1.0f)
            {
                tracks_.push_back(std::make_unique<Track>(std::move(instr)));
                tracks_.back()->add(melody);
                placements_.push_back({start_time, track_gain});
                provenance_ = static_cast<uint8_t>(provenance_ | PROVENANCE_USER);
                return *tracks_.back();
            }

            /// Add a core `wauvio::seq::Track` directly to this `music::Arrangement`.
            Track& add(const wauvio::seq::Track& st, double start_time = 0.0, float track_gain = 1.0f) {
                tracks_.push_back(std::make_unique<Track>(Track::from_seq(st)));
                placements_.push_back({start_time, track_gain});
                provenance_ = static_cast<uint8_t>(provenance_ | PROVENANCE_USER);
                return *tracks_.back();
            }

            /// Add a core `wauvio::seq::DrumSequencer` as a track on this `music::Arrangement`. It is rendered
            /// at the arrangement's own sample rate, so `sample_rate` is only kept for existing callers.
            Track& add_drum_sequence(const wauvio::seq::DrumSequencer& ds, int num_bars = 1,
                                     double start_time = 0.0, float track_gain = 1.0f, int sample_rate = 0)
            {
                (void)sample_rate;
                const double dur = (num_bars > 0 && ds.bpm > 0.0 && ds.steps_per_bar > 0) ? num_bars * 240.0 / ds.bpm : 0.0;
                auto inst = std::make_shared<DrumSequenceInstrument>(ds, num_bars);
                tracks_.push_back(std::make_unique<Track>(std::move(inst)));
                tracks_.back()->add(Note(60, std::max(0.01, dur)));
                placements_.push_back({start_time, track_gain});
                provenance_ = static_cast<uint8_t>(provenance_ | PROVENANCE_USER);
                return *tracks_.back();
            }

            void add_track(const Track& t, double start_time = 0.0, float track_gain = 1.0f) {
                tracks_.push_back(std::make_unique<Track>(t));
                placements_.push_back({start_time, track_gain});
                provenance_ = static_cast<uint8_t>(provenance_ | PROVENANCE_USER);
            }

            void add_compose_track(const Track& t, double start_time = 0.0, float track_gain = 1.0f) {
                tracks_.push_back(std::make_unique<Track>(t));
                placements_.push_back({start_time, track_gain});
                provenance_ = static_cast<uint8_t>(provenance_ | PROVENANCE_COMPOSE);
            }

            uint8_t provenance() const noexcept {
                return (provenance_ != PROVENANCE_NONE) ? provenance_ : PROVENANCE_USER;
            }

            Arrangement& limiter(float threshold = 0.9f) { limiter_on_ = true; limiter_threshold_ = threshold; return *this; }
            Arrangement& master_reverb(float room = 0.5f, float wet = 0.2f) {
                master_reverb_on_ = true; master_reverb_.room_size = room; master_reverb_.wet = wet; return *this;
            }

            /// Unified master FX chain (supports any wauvio::fx::Effect with latency compensation & tail extension).
            wauvio::fx::Chain& master_fx() {
                if (!master_fx_chain_) master_fx_chain_ = std::make_shared<wauvio::fx::Chain>();
                return *master_fx_chain_;
            }
            template <class E, class... A>
            E& add_master_fx(A&&... a) { return master_fx().template add<E>(std::forward<A>(a)...); }
            bool has_master_fx() const noexcept { return master_fx_chain_ && !master_fx_chain_->empty(); }
            std::shared_ptr<wauvio::fx::Chain> master_fx_ptr() const noexcept { return master_fx_chain_; }

            size_t track_count() const noexcept { return tracks_.size(); }
            const Track& track_at(size_t i) const { return *tracks_.at(i); }
            double start_time_at(size_t i) const { return placements_.at(i).start_time; }
            float gain_at(size_t i) const { return placements_.at(i).gain; }
            /// Length in seconds up to the end of the last written note, without effect tails.
            double musical_duration() const {
                double t = 0.0;
                for (size_t i = 0; i < tracks_.size(); ++i)
                    t = std::max(t, std::max(0.0, placements_[i].start_time) + tracks_[i]->total_duration());
                return t;
            }
            bool has_limiter() const noexcept { return limiter_on_; }
            float limiter_threshold() const noexcept { return limiter_threshold_; }
            bool has_master_reverb() const noexcept { return master_reverb_on_; }
            const wauvio::fx::basic::Reverb& master_reverb_settings() const noexcept { return master_reverb_; }

            StereoBuffer render(int sample_rate = 0) const {
                if (sample_rate <= 0) sample_rate = global_config().sample_rate;
                wauvio::seq::MasterBus bus(sample_rate);
                for (size_t i = 0; i < tracks_.size(); ++i) {
                    StereoBuffer rendered = tracks_[i]->render(sample_rate);
                    bus.schedule(std::move(rendered), placements_[i].start_time, placements_[i].gain);
                }
                StereoBuffer out = bus.mix_stereo();
                if (master_fx_chain_ && !master_fx_chain_->empty()) {
                    master_fx_chain_->process(out, sample_rate, true);
                }
                if (master_reverb_on_) {
                    wauvio::fx::basic::Reverb r = master_reverb_;
                    r.process(out, sample_rate);
                }
                if (limiter_on_) {
                    wauvio::fx::basic::distortion::soft_limit(out, limiter_threshold_);
                    out.sub_flags = static_cast<uint8_t>(out.sub_flags | SUB_FX);
                }
                normalize(out, 0.95f);
                out.provenance = provenance();
                return out;
            }

        private:
            struct Placement { double start_time; float gain; };
            std::vector<std::unique_ptr<Track>> tracks_;
            std::vector<Placement>              placements_;
            uint8_t provenance_ = PROVENANCE_NONE;
            bool   limiter_on_ = false;
            float  limiter_threshold_ = 0.9f;
            bool   master_reverb_on_ = false;
            wauvio::fx::basic::Reverb master_reverb_;
            std::shared_ptr<wauvio::fx::Chain> master_fx_chain_;
        };
    }
}