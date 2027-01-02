#pragma once

#include "../core/common.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>

namespace wauvio {
    namespace analyze {

        // =====================================================================
        //  Recorded takes: where they belong in the song, and the delay of the sound card
        // =====================================================================

        /// A short click to play through the speakers and record again, for measure_latency().
        inline Buffer latency_click(int sr = 0) {
            if (sr <= 0) sr = global_config().sample_rate;
            Buffer b(static_cast<size_t>(0.012 * sr));
            for (size_t i = 0; i < b.size(); ++i) {       // a falling sweep: its echo in a room looks less like it than one of a tone
                const double t = static_cast<double>(i) / sr, u = static_cast<double>(i) / static_cast<double>(b.size());
                b[i] = static_cast<float>(0.8 * std::sin(TWO_PI * (5000.0 * t - 150000.0 * t * t)) * std::sin(PI * u));
            }
            return b;
        }

        struct LatencyResult {
            double seconds    = 0.0;
            double confidence = 0.0;     ///< 0..1; below about 0.3 the click wasn't heard clearly
            bool   found() const noexcept { return confidence >= 0.3; }
        };

        /// How long after it was played the click is heard in `recorded`. Both start at the same moment.
        inline LatencyResult measure_latency(const Buffer& recorded, const Buffer& click, int sr = 0, double max_sec = 1.0) {
            if (sr <= 0) sr = global_config().sample_rate;
            LatencyResult out;
            if (click.empty() || recorded.size() < click.size()) return out;
            double energy = 0.0;
            for (const float x : click) energy += static_cast<double>(x) * x;
            const size_t last = std::min(recorded.size() - click.size(), static_cast<size_t>(std::max(0.0, max_sec) * sr));
            double power = 0.0;
            for (size_t i = 0; i < click.size(); ++i) power += static_cast<double>(recorded[i]) * recorded[i];
            for (size_t at = 0; at <= last; ++at) {
                double sum = 0.0;
                for (size_t i = 0; i < click.size(); ++i) sum += static_cast<double>(recorded[at + i]) * click[i];
                const double like = power > 1e-9 ? std::fabs(sum) / std::sqrt(power * std::max(1e-12, energy)) : 0.0;
                if (like > out.confidence + 1e-9) { out.confidence = std::min(1.0, like); out.seconds = static_cast<double>(at) / sr; }
                if (at < last) power = std::max(0.0, power + static_cast<double>(recorded[at + click.size()]) * recorded[at + click.size()] - static_cast<double>(recorded[at]) * recorded[at]);
            }
            return out;
        }

        struct Attack {
            double time_sec = 0.0;      ///< where the note is heard to begin: a third of the way up
            double rise_db  = 0.0;
        };

        /// The starts of the notes of one voice or instrument, by its level. This is finer in time than detect_onsets(),
        /// which looks for changes of sound in a whole mix, and it also hears soft starts.
        inline std::vector<Attack> detect_attacks(const Buffer& take, int sr = 0, double min_rise_db = 6.0) {
            if (sr <= 0) sr = global_config().sample_rate;
            std::vector<Attack> out;
            const size_t hop = std::max<size_t>(1, static_cast<size_t>(0.002 * sr)), frames = take.size() / hop;
            if (frames < 8) return out;
            std::vector<double> part(frames, 0.0), level(frames, 0.0);
            for (size_t t = 0; t < frames; ++t)
                for (size_t i = 0; i < hop; ++i) part[t] += static_cast<double>(take[t * hop + i]) * take[t * hop + i];
            double loudest = 0.0;
            for (size_t t = 0; t < frames; ++t) {                  // 10 ms around each step
                double sum = 0.0;
                int    n   = 0;
                for (size_t k = t > 2 ? t - 2 : 0; k < std::min(frames, t + 3); ++k, ++n) sum += part[k];
                level[t] = std::sqrt(sum / (static_cast<double>(n) * static_cast<double>(hop)));
                loudest  = std::max(loudest, level[t]);
            }
            if (loudest < 1e-3) return out;
            const double floor = loudest * 0.03, rise = std::pow(10.0, std::max(1.0, min_rise_db) / 20.0);
            size_t low = 0;
            for (size_t t = 1; t < frames; ++t) {
                if (level[t] <= level[low]) { low = t; continue; }
                if (level[t] < std::max(level[low], floor) * rise) continue;
                size_t top = t;                                    // on to the top of this note
                while (t + 1 < frames && t - top < 15 && level[t + 1] > level[top] * 0.7) if (level[++t] > level[top]) top = t;
                const double third = level[low] + (level[top] - level[low]) / 3.0;
                size_t at = top;
                while (at > low && level[at - 1] > third) --at;
                out.push_back({(static_cast<double>(at) + 0.5) * static_cast<double>(hop) / sr, 20.0 * std::log10(level[top] / std::max(level[low], floor))});
                low = t = top;
            }
            return out;
        }

        struct GridFit {
            double shift_sec  = 0.0;     ///< add this to the start of the take
            double confidence = 0.0;     ///< 0..1: how well the notes of the take agree about it
            size_t onsets     = 0;
            bool   sure() const noexcept { return onsets >= 4 && confidence >= 0.5; }
        };

        /// How far a take that begins at `start_sec` is beside the beat. `grid_sec` is the distance of the lines, such as half a
        /// beat. Everything that is early or late by the same time is found, up to half the grid; a loose rhythm gives a low
        /// confidence and should stay as it was played.
        inline GridFit fit_to_grid(const Buffer& take, int sr, double start_sec, double grid_sec, double origin_sec = 0.0) {
            GridFit out;
            if (sr <= 0) sr = global_config().sample_rate;
            grid_sec = std::max(0.02, grid_sec);
            double x = 0.0, y = 0.0, weight = 0.0;
            for (const auto& o : detect_attacks(take, sr)) {
                const double a = TWO_PI * (start_sec + o.time_sec - origin_sec) / grid_sec, w = std::clamp(o.rise_db / 20.0, 0.2, 1.0);
                x += w * std::cos(a);
                y += w * std::sin(a);
                weight += w;
                ++out.onsets;
            }
            if (weight <= 0.0) return out;
            out.confidence = std::sqrt(x * x + y * y) / weight;
            out.shift_sec  = -std::atan2(y, x) / TWO_PI * grid_sec;
            return out;
        }

        struct PlacedTake {
            StereoBuffer audio;
            double       start_sec = 0.0;      ///< in the song
        };

        /// Cuts a recording to what belongs into the song. Its first sample was heard at `first_sec` of the song, which is
        /// below 0 for what came in during the count-in before the very beginning. Nothing before `from_sec` or after `to_sec`
        /// stays (to_sec < 0 = all of it). The constant offset of cheap sound cards is taken out, and the cut ends are faded
        /// over a few milliseconds.
        inline PlacedTake place_take(const Buffer& recorded, int sr, double first_sec, double from_sec = 0.0, double to_sec = -1.0) {
            if (sr <= 0) sr = global_config().sample_rate;
            PlacedTake out;
            const auto at = [&](double sec) { return static_cast<size_t>(std::clamp(std::llround((sec - first_sec) * sr), 0LL, static_cast<long long>(recorded.size()))); };
            const size_t a = at(std::max(0.0, from_sec)), b = to_sec < 0.0 ? recorded.size() : at(to_sec);
            out.start_sec = std::max({0.0, from_sec, first_sec});
            if (b <= a) return out;
            double mean = 0.0;
            for (size_t i = a; i < b; ++i) mean += recorded[i];
            mean /= static_cast<double>(b - a);
            Buffer cut(recorded.begin() + static_cast<std::ptrdiff_t>(a), recorded.begin() + static_cast<std::ptrdiff_t>(b));
            const size_t fade = std::min(cut.size() / 2, static_cast<size_t>(0.004 * sr));
            for (float& s : cut) s = static_cast<float>(s - mean);
            for (size_t i = 0; i < fade; ++i) {
                const float g = static_cast<float>(i) / static_cast<float>(fade);
                cut[i] *= g;
                cut[cut.size() - 1 - i] *= g;
            }
            out.audio.R = cut;
            out.audio.L = std::move(cut);
            out.audio.provenance = PROVENANCE_USER;
            return out;
        }

    } // namespace analyze
} // namespace wauvio
