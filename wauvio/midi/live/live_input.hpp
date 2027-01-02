#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

namespace wauvio {
    namespace midi {

        // =====================================================================
        //  Live MIDI: the bytes of a keyboard -> messages -> notes of a take
        //  This header opens no device. Feed it what the system's MIDI port gives.
        // =====================================================================

        struct LiveMessage {
            enum class Type { NoteOff, NoteOn, KeyPressure, Control, Program, ChannelPressure, PitchBend };
            Type type    = Type::NoteOff;
            int  channel = 0;      ///< 0..15
            int  data1   = 0;      ///< the note, or the number of the controller
            int  data2   = 0;      ///< velocity or value
            /// Pitch bend from -1 to 1.
            double bend() const noexcept { const int v = data1 | (data2 << 7); return v >= 8192 ? (v - 8192) / 8191.0 : (v - 8192) / 8192.0; }
        };

        /// Turns a stream of bytes into messages. Messages may be cut anywhere. Running status is understood; clock, active
        /// sensing and system exclusive data are skipped.
        class LiveParser {
        public:
            /// Calls `then(LiveMessage)` for each message that is complete.
            template <class Then>
            void feed(const uint8_t* bytes, size_t n, Then&& then) {
                for (size_t i = 0; i < n; ++i) {
                    const uint8_t b = bytes[i];
                    if (b >= 0xF8) continue;                                   // real-time bytes may stand between all others
                    if (b >= 0x80) { status_ = b < 0xF0 ? b : 0; have_ = 0; continue; }
                    if (status_ == 0) continue;                                // system exclusive, or a start in the middle
                    data_[static_cast<size_t>(have_++)] = b;
                    const int kind = status_ >> 4;
                    if (have_ < ((kind == 0xC || kind == 0xD) ? 1 : 2)) continue;
                    LiveMessage m;
                    m.type    = static_cast<LiveMessage::Type>(kind - 8);
                    m.channel = status_ & 15;
                    m.data1   = data_[0];
                    m.data2   = have_ > 1 ? data_[1] : 0;
                    have_     = 0;
                    if (m.type == LiveMessage::Type::NoteOn && m.data2 == 0) m.type = LiveMessage::Type::NoteOff;
                    then(m);
                }
            }
            void reset() noexcept { status_ = 0; have_ = 0; }

        private:
            uint8_t                status_ = 0;
            int                    have_   = 0;
            std::array<uint8_t, 2> data_{};
        };

        struct TakenNote {
            double start_sec    = 0.0;
            double duration_sec = 0.0;
            int    midi         = 60;
            float  velocity     = 0.8f;
            std::vector<std::pair<double, double>> bend;    ///< seconds from the start of the note -> semitones; empty = none
        };

        /// Collects what is played. The sustain pedal holds notes, and the pitch wheel bends them.
        class TakeRecorder {
        public:
            double bend_range = 2.0;      ///< semitones at the end of the wheel
            double min_sec    = 0.02;     ///< shorter notes are made this long

            void start() { notes_.clear(); for (auto& k : keys_) k = -1; held_.fill(false); pedal_ = false; bend_ = 0.0; }

            void feed(double sec, const LiveMessage& m) {
                using T = LiveMessage::Type;
                const size_t key = static_cast<size_t>(std::clamp(m.data1, 0, 127));
                if (m.type == T::NoteOn) {
                    release(key, sec);                                         // the same key again ends the note before
                    TakenNote n;
                    n.start_sec = sec;
                    n.midi      = static_cast<int>(key);
                    n.velocity  = static_cast<float>(std::clamp(m.data2, 1, 127)) / 127.0f;
                    if (bend_ != 0.0) n.bend.push_back({0.0, bend_});
                    keys_[key] = static_cast<int>(notes_.size());
                    held_[key] = true;
                    notes_.push_back(std::move(n));
                } else if (m.type == T::NoteOff) {
                    held_[key] = false;
                    if (!pedal_) release(key, sec);
                } else if (m.type == T::Control && m.data1 == 64) {
                    pedal_ = m.data2 >= 64;
                    if (!pedal_) for (size_t k = 0; k < keys_.size(); ++k) if (!held_[k]) release(k, sec);
                } else if (m.type == T::Control && (m.data1 == 120 || m.data1 == 123)) {
                    for (size_t k = 0; k < keys_.size(); ++k) { held_[k] = false; release(k, sec); }
                } else if (m.type == T::PitchBend) {
                    const double to = m.bend() * bend_range;
                    for (const int i : keys_) {
                        if (i < 0) continue;
                        auto& n = notes_[static_cast<size_t>(i)];
                        if (n.bend.empty()) n.bend.push_back({0.0, bend_});
                        n.bend.push_back({std::max(0.0, sec - n.start_sec), to});
                    }
                    bend_ = to;
                }
            }

            /// Notes so far. One that is still held has no duration yet.
            const std::vector<TakenNote>& notes() const noexcept { return notes_; }

            /// Ends what is still held and gives the take, in the order of time.
            std::vector<TakenNote> finish(double sec) {
                for (size_t k = 0; k < keys_.size(); ++k) release(k, sec);
                std::stable_sort(notes_.begin(), notes_.end(), [](const TakenNote& a, const TakenNote& b) { return a.start_sec < b.start_sec; });
                auto out = std::move(notes_);
                start();
                return out;
            }

        private:
            void release(size_t key, double sec) {
                if (keys_[key] < 0) return;
                auto& n = notes_[static_cast<size_t>(keys_[key])];
                n.duration_sec = std::max(min_sec, sec - n.start_sec);
                keys_[key] = -1;
            }

            std::vector<TakenNote> notes_;
            std::array<int, 128>   keys_ = [] { std::array<int, 128> a{}; a.fill(-1); return a; }();
            std::array<bool, 128>  held_{};
            bool                   pedal_ = false;
            double                 bend_  = 0.0;
        };

        struct QuantizeOptions {
            double grid_sec   = 0.125;    ///< the distance of the lines
            double origin_sec = 0.0;      ///< where the first line is
            double strength   = 1.0;      ///< 0 = as played, 1 = on the line
            double swing      = 0.0;      ///< 0..1: every second line comes later, at 1 by a third of the grid (triplets)
            bool   ends       = false;    ///< the ends of the notes go to a line, too
        };

        /// The time of the nearest line.
        inline double nearest_line(double sec, const QuantizeOptions& o) noexcept {
            const double grid = std::max(1e-4, o.grid_sec);
            const double late = std::clamp(o.swing, 0.0, 1.0) * grid / 3.0;
            const double near = std::round((sec - o.origin_sec) / grid);
            double best = sec, off = 1e300;
            for (double k = near - 1.0; k <= near + 1.0; k += 1.0) {
                const double line = o.origin_sec + k * grid + (std::fmod(std::fabs(k), 2.0) > 0.5 ? late : 0.0);
                if (std::fabs(line - sec) < off) { off = std::fabs(line - sec); best = line; }
            }
            return best;
        }

        /// Moves notes towards the lines of a grid. Notes that were played as one chord stay one chord.
        inline void quantize(std::vector<TakenNote>& notes, const QuantizeOptions& o) {
            const double k = std::clamp(o.strength, 0.0, 1.0);
            constexpr double kChord = 0.03;        // fingers never land at the very same time
            std::stable_sort(notes.begin(), notes.end(), [](const TakenNote& a, const TakenNote& b) { return a.start_sec < b.start_sec; });
            for (size_t i = 0; i < notes.size();) {
                size_t end = i + 1;
                double sum = notes[i].start_sec;
                while (end < notes.size() && notes[end].start_sec - notes[i].start_sec <= std::min(kChord, o.grid_sec * 0.4)) sum += notes[end++].start_sec;
                const double line = nearest_line(sum / static_cast<double>(end - i), o);
                for (; i < end; ++i) {
                    auto& n = notes[i];
                    const double from = n.start_sec, stop = from + n.duration_sec;
                    n.start_sec = std::max(0.0, from + (line - from) * k);
                    if (!o.ends) continue;
                    double to = nearest_line(stop, o);
                    if (to <= line + 1e-6) to = line + o.grid_sec;
                    n.duration_sec = std::max(0.01, stop + (to - stop) * k - n.start_sec);
                }
            }
        }

    } // namespace midi
} // namespace wauvio
