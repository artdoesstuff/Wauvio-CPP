#pragma once

#include "pitch.hpp"

#include <algorithm>
#include <cmath>
#include <vector>

namespace wauvio {
    namespace analyze {

        // =====================================================================
        //  Humming -> notes
        //
        //  track_pitch() says how high each frame is, and segment_notes() cuts wherever the pitch moves.
        //  A hummed tune needs more than that: vibrato and slides must stay inside a note, "la la la" on
        //  one pitch must become three notes, and nobody hums exactly at A = 440 Hz.
        // =====================================================================

        struct HumConfig {
            double min_hz         = 65.0;
            double max_hz         = 1000.0;
            double min_note_sec   = 0.08;  ///< Shorter pieces join a neighbouring note
            double onset_dip_db   = 3.5;   ///< A dip in level this deep starts a new note ("la la la")
            double join_gap_sec   = 0.12;  ///< Shorter silences are consonants, not rests
            double phrase_gap_sec = 0.25;  ///< Silence this long starts a new phrase (a breath)
        };

        struct HumNote {
            double start_sec    = 0.0;   ///< Where the vowel begins, after any "l" or "d"
            double duration_sec = 0.0;
            int    midi         = 60;    ///< The note meant, on the hummer's own tuning
            double center       = 60.0;  ///< The pitch hummed (fractional MIDI)
            double level_db     = 0.0;   ///< Relative to the loud parts of the take
            double attack       = 1.0;   ///< 0 = slid into from the previous note, 1 = clearly started afresh
            bool   phrase_start = false;
            double end_sec() const noexcept { return start_sec + duration_sec; }
        };

        struct HumTake {
            double seconds = 0.0;
            double tuning  = 0.0;            ///< How far the hummer's tuning is from A = 440 Hz (semitones, -0.5..0.5)
            double hop_sec = 0.005;
            std::vector<double>  pitch;      ///< Fractional MIDI per hop; silences are bridged
            std::vector<double>  level_db;   ///< Per hop, relative to the loud parts of the take
            std::vector<HumNote> notes;

            double pitch_at(double t) const { return at(pitch, t); }
            double level_at(double t) const { return at(level_db, t); }

        private:
            double at(const std::vector<double>& v, double t) const {
                if (v.empty()) return 0.0;
                const double x = std::clamp(t / hop_sec, 0.0, static_cast<double>(v.size() - 1));
                const size_t i = static_cast<size_t>(x);
                if (i + 1 >= v.size()) return v.back();
                return v[i] + (v[i + 1] - v[i]) * (x - static_cast<double>(i));
            }
        };

        namespace hum_detail {

            inline double percentile(std::vector<double> v, double p) {
                if (v.empty()) return 0.0;
                const size_t k = static_cast<size_t>(p * static_cast<double>(v.size() - 1));
                std::nth_element(v.begin(), v.begin() + static_cast<std::ptrdiff_t>(k), v.end());
                return v[k];
            }

            inline double weighted_median(const std::vector<double>& x, const std::vector<double>& w, size_t a, size_t b) {
                std::vector<std::pair<double, double>> v;
                double total = 0.0;
                for (size_t i = a; i < b; ++i) { v.push_back({ x[i], w[i] }); total += w[i]; }
                std::sort(v.begin(), v.end());
                double sum = 0.0;
                for (const auto& p : v) if ((sum += p.second) >= 0.5 * total) return p.first;
                return v.empty() ? 0.0 : v.back().first;
            }

            /// Level in dB per hop, over a 25 ms Hann window centred on each hop.
            inline std::vector<double> levels(const std::vector<float>& x, size_t frames, double hop, int sr) {
                const int half = std::max(8, static_cast<int>(0.0125 * sr));
                std::vector<double> win(static_cast<size_t>(2 * half + 1));
                double norm = 0.0;
                for (int i = -half; i <= half; ++i) norm += win[static_cast<size_t>(i + half)] = 0.5 + 0.5 * std::cos(PI * i / (half + 1));
                std::vector<double> out(frames);
                for (size_t f = 0; f < frames; ++f) {
                    const long c = std::lround(static_cast<double>(f) * hop * sr);
                    double e = 0.0;
                    for (int i = -half; i <= half; ++i) {
                        const long k = c + i;
                        if (k < 0 || k >= static_cast<long>(x.size())) continue;
                        const double s = x[static_cast<size_t>(k)];
                        e += win[static_cast<size_t>(i + half)] * s * s;
                    }
                    out[f] = 10.0 * std::log10(e / norm + 1e-12);
                }
                return out;
            }

            /// Takes steady background noise (a fan, mains hum) out of the recording. Noise is what is there in the
            /// quietest moments and also most of the rest of the time, so a note of the tune is not mistaken for it.
            inline void remove_steady_noise(std::vector<float>& x, int sr) {
                const size_t size = next_pow2(static_cast<size_t>(0.08 * sr)), step = size / 4, bins = size / 2 + 1;
                if (x.size() < 4 * size) return;
                std::vector<double> win(size);
                for (size_t i = 0; i < size; ++i) win[i] = 0.5 - 0.5 * std::cos(TWO_PI * static_cast<double>(i) / static_cast<double>(size));
                const size_t frames = (x.size() + size) / step + 1;      // the first ones start before the recording
                std::vector<Complex> buf(size);
                const auto spectrum = [&](size_t f) {
                    for (size_t i = 0; i < size; ++i) {
                        const size_t k = f * step + i;
                        buf[i] = Complex{ k >= size && k - size < x.size() ? win[i] * x[k - size] : 0.0, 0.0 };
                    }
                    fft_inplace(buf, false);
                };

                std::vector<std::pair<double, size_t>> order;            // whole frames only, digital silence left out
                std::vector<double> db;
                for (size_t f = 4; f * step <= x.size(); ++f) {
                    double e = 0.0, weakest = 1.0;
                    for (size_t q = 0; q < 4; ++q) {
                        double part = 0.0;
                        for (size_t i = q * step; i < (q + 1) * step; ++i) { const double v = x[f * step + i - size]; part += v * v; }
                        e += part; weakest = std::min(weakest, part / static_cast<double>(step));
                    }
                    if (weakest < 1e-8) continue;
                    db.push_back(10.0 * std::log10(e / static_cast<double>(size)));
                    order.push_back({ db.back(), f });
                }
                if (order.size() < 10) return;
                std::sort(order.begin(), order.end());
                const size_t quiet = std::max<size_t>(3, order.size() / 20);
                if (percentile(db, 0.95) - order[quiet - 1].first < 2.5) return;
                std::vector<double> noise(bins, 0.0);
                for (size_t q = 0; q < quiet; ++q) {
                    spectrum(order[q].second);
                    for (size_t b = 0; b < bins; ++b) noise[b] += (buf[b].re * buf[b].re + buf[b].im * buf[b].im) / static_cast<double>(quiet);
                }

                {
                    std::vector<std::vector<double>> seen(bins);
                    for (size_t i = 0; i < order.size(); ++i) {
                        if (order[i].second % 4 != 0) continue;
                        spectrum(order[i].second);
                        for (size_t b = 0; b < bins; ++b) seen[b].push_back(buf[b].re * buf[b].re + buf[b].im * buf[b].im);
                    }
                    for (size_t b = 0; b < bins; ++b) noise[b] = std::min(noise[b], 3.5 * percentile(std::move(seen[b]), 0.25));
                }

                std::vector<double> out(x.size(), 0.0);
                for (size_t f = 0; f < frames; ++f) {
                    spectrum(f);
                    for (size_t b = 0; b < bins; ++b) {
                        const double power = buf[b].re * buf[b].re + buf[b].im * buf[b].im;
                        const double gain = std::sqrt(std::max(0.003, 1.0 - 3.0 * noise[b] / (power + 1e-20)));
                        buf[b].re *= gain; buf[b].im *= gain;
                        if (b > 0 && b < size / 2) { buf[size - b].re *= gain; buf[size - b].im *= gain; }
                    }
                    fft_inplace(buf, true);
                    for (size_t i = 0; i < size; ++i) {
                        const size_t k = f * step + i;
                        if (k >= size && k - size < x.size()) out[k - size] += buf[i].re * win[i] / 1.5;
                    }
                }
                for (size_t i = 0; i < x.size(); ++i) x[i] = static_cast<float>(out[i]);
            }

            struct Restart { size_t dip, start; double depth; };   // where a new note is sung

            /// Dips in level inside [a, b): the "l" of "la", the gap of "da". Vibrato makes the level wobble too, so
            /// a dip must be deeper where the pitch swings around one note.
            inline std::vector<Restart> find_onsets(const std::vector<double>& level, const std::vector<double>& pitch,
                                                  size_t a, size_t b, double hop, double min_dip) {
                const size_t reach = static_cast<size_t>(0.12 / hop), apart = static_cast<size_t>(0.08 / hop);
                std::vector<Restart> found;
                for (size_t i = a + 1; i + 1 < b; ++i) {
                    if (level[i] > level[i - 1] || level[i] >= level[i + 1]) continue;
                    double left = level[i], right = level[i];
                    size_t peak = i;
                    for (size_t k = i; k-- > a && i - k <= reach;) { if (level[k] < level[i]) break; left = std::max(left, level[k]); }
                    for (size_t k = i + 1; k < b && k - i <= reach; ++k) { if (level[k] < level[i]) break; if (level[k] > right) { right = level[k]; peak = k; } }
                    const double depth = std::min(left, right) - level[i];
                    if (depth < min_dip) continue;
                    const size_t p = i - a > reach ? i - reach : a, q = std::min(b, i + reach);
                    double travel = 0.0;                         // how far the pitch goes back and forth, in semitones
                    size_t k = p;
                    for (; k + 4 < q; k += 4) travel += std::fabs(pitch[k + 4] - pitch[k]);
                    if (travel - std::fabs(pitch[k] - pitch[p]) > 1.2 && depth < 2.5 * min_dip) continue;
                    size_t s = i;
                    while (s < peak && level[s] < right - 0.5 * (right - level[i])) ++s;
                    if (!found.empty() && s - found.back().start < apart) {
                        if (depth > found.back().depth) found.back() = { i, s, depth };
                    } else found.push_back({ i, s, depth });
                }
                return found;
            }

            /// Both lists in time order; of two onsets closer than 80 ms the deeper one stays.
            inline std::vector<Restart> merge_onsets(std::vector<Restart> x, const std::vector<Restart>& y, double hop) {
                x.insert(x.end(), y.begin(), y.end());
                std::sort(x.begin(), x.end(), [](const Restart& p, const Restart& q) { return p.start < q.start; });
                std::vector<Restart> out;
                for (const Restart& o : x) {
                    if (!out.empty() && static_cast<double>(o.start - out.back().start) * hop < 0.08) {
                        if (o.depth > out.back().depth) out.back() = o;
                    } else out.push_back(o);
                }
                return out;
            }

            /// Splits [a, b) where the tune moves to another semitone and stays there. Each frame votes for the
            /// nearest semitones, frames in the middle of a slide hardly count, and every change has a price, so
            /// vibrato and scoops do not become notes. Returns the start of each piece.
            inline std::vector<size_t> split_by_pitch(const std::vector<double>& pitch, const std::vector<double>& weight,
                                                      size_t a, size_t b, double tuning) {
                std::vector<size_t> starts{ a };
                if (b - a < 2) return starts;
                const auto range = std::minmax_element(pitch.begin() + static_cast<std::ptrdiff_t>(a), pitch.begin() + static_cast<std::ptrdiff_t>(b));
                const int lo = static_cast<int>(std::floor(*range.first - tuning)), hi = static_cast<int>(std::ceil(*range.second - tuning));
                const size_t states = static_cast<size_t>(hi - lo + 1);
                if (states < 2) return starts;
                const double change = 9.0;
                std::vector<double> cost(states, 0.0);
                std::vector<int> from((b - a) * states);
                for (size_t f = a; f < b; ++f) {
                    const size_t best = static_cast<size_t>(std::min_element(cost.begin(), cost.end()) - cost.begin());
                    const double jump = cost[best] + (f == a ? 0.0 : change);
                    for (size_t s = 0; s < states; ++s) {
                        const bool stay = cost[s] <= jump;
                        from[(f - a) * states + s] = static_cast<int>(stay ? s : best);
                        const double d = pitch[f] - (lo + static_cast<double>(s) + tuning);
                        cost[s] = (stay ? cost[s] : jump) + weight[f] * std::min(d * d, 2.0);
                    }
                }
                size_t s = static_cast<size_t>(std::min_element(cost.begin(), cost.end()) - cost.begin());
                std::vector<size_t> cuts;
                for (size_t f = b; f-- > a;) {
                    const size_t p = static_cast<size_t>(from[(f - a) * states + s]);
                    if (p != s && f > a) cuts.push_back(f);
                    s = p;
                }
                starts.insert(starts.end(), cuts.rbegin(), cuts.rend());
                return starts;
            }

        } // namespace hum_detail

        /// Turns a recording of one voice humming (or singing "la la la") into notes, keeping the exact pitch and
        /// level curves. No notes come back if nothing in the recording has a pitch.
        inline HumTake transcribe_hum(const float* data, size_t n, int sr = 0, const HumConfig& cfg = {}) {
            using namespace hum_detail;
            if (sr <= 0) sr = global_config().sample_rate;
            HumTake take;
            if (!data || n == 0) return take;
            take.seconds = static_cast<double>(n) / sr;

            // The tracker's windows are centred by padding, so frame i is at i * hop.
            PitchConfig pc;
            pc.min_hz     = cfg.min_hz;
            pc.max_hz     = cfg.max_hz;
            pc.frame_size = 2 * static_cast<size_t>(std::lround(0.0232 * sr));
            pc.hop_size   = std::max<size_t>(1, static_cast<size_t>(std::lround(0.005 * sr)));
            pc.silence_db = -200.0;                              // the level gate below adapts to the recording
            pc.voicing_bias = 0.7;                               // a wide vibrato is still a voice
            const double hop = take.hop_sec = static_cast<double>(pc.hop_size) / sr;

            std::vector<float> x(n);                             // without DC and rumble
            {
                const double r = std::exp(-TWO_PI * 40.0 / sr);
                double x1 = 0.0, y1 = 0.0, x2 = 0.0, y2 = 0.0;
                for (size_t i = 0; i < n; ++i) {
                    const double in = std::isfinite(data[i]) ? data[i] : 0.0;
                    const double y = in - x1 + r * y1; x1 = in; y1 = y;
                    const double z = y - x2 + r * y2;  x2 = y;  y2 = z;
                    x[i] = static_cast<float>(z);
                }
            }
            remove_steady_noise(x, sr);
            const auto track = [&] {
                const size_t pad = pc.frame_size / 2;
                std::vector<float> padded(n + 2 * pad, 0.0f);
                std::copy(x.begin(), x.end(), padded.begin() + static_cast<std::ptrdiff_t>(pad));
                return track_pitch(padded.data(), padded.size(), sr, pc);
            };
            PitchContour contour = track();
            if (const double f0 = contour.median_f0_hz(); f0 > 0.0 && f0 < 150.0) {   // a low voice needs longer windows, and
                pc.voicing_bias = 2.5;                                                 // stands out less from the noise
                pc.frame_size = 2 * static_cast<size_t>(std::lround(0.036 * sr));
                contour = track();
            }
            const size_t frames = contour.frames.size();

            std::vector<double> level = levels(x, frames, hop, sr);
            const double loud = percentile(level, 0.95), quiet = percentile(level, 0.10);
            if (loud < -90.0) return take;
            const double gate = std::min(loud - 15.0, std::max(loud - 35.0, quiet + 8.0)) - loud;
            for (double& l : level) l -= loud;

            // The upper band shows an "l", "n" or "m" that barely changes the overall level. Where it holds only
            // noise (a closed-mouth "mm") it is kept flat.
            std::vector<double> bright;
            {
                std::vector<float> h(n);
                const double r = std::exp(-TWO_PI * 800.0 / sr);
                double x1 = 0.0, y1 = 0.0, x2 = 0.0, y2 = 0.0;
                for (size_t i = 0; i < n; ++i) {
                    const double y = r * (x[i] - x1 + y1); x1 = x[i]; y1 = y;
                    const double z = r * (y - x2 + y2);    x2 = y;    y2 = z;
                    h[i] = static_cast<float>(z);
                }
                bright = levels(h, frames, hop, sr);
                const double floor = percentile(bright, 0.10) + 8.0;
                for (double& l : bright) l = std::max(l, std::min(floor, loud - 25.0));
            }

            // Sounding stretches [first, second)
            std::vector<std::pair<size_t, size_t>> runs;
            for (size_t f = 0; f < frames; ++f) {
                if (!contour.frames[f].voiced || level[f] < gate) continue;
                if (runs.empty() || runs.back().second != f) runs.push_back({ f, f + 1 });
                else runs.back().second = f + 1;
            }
            {
                std::vector<std::pair<size_t, size_t>> kept;
                for (const auto& r : runs) {                     // the tracker lost the pitch but the voice went on: not a new note
                    bool same = false;
                    if (!kept.empty()) {
                        const size_t e = kept.back().second;
                        const double hole = static_cast<double>(r.first - e) * hop;
                        const double low = *std::min_element(level.begin() + static_cast<std::ptrdiff_t>(e), level.begin() + static_cast<std::ptrdiff_t>(r.first));
                        same = hole <= 0.03 || (hole <= 0.2 && low > std::min(level[e - 1], level[r.first]) - cfg.onset_dip_db);
                    }
                    if (same) kept.back().second = r.second;
                    else kept.push_back(r);
                }
                runs.clear();
                for (const auto& r : kept) if (static_cast<double>(r.second - r.first) * hop >= 0.05) runs.push_back(r);
            }
            {
                // Very short with silence on both sides: noise, not a note
                std::vector<std::pair<size_t, size_t>> kept;
                for (size_t i = 0; i < runs.size(); ++i) {
                    const auto [a, b] = runs[i];
                    const bool alone = (i == 0 || static_cast<double>(a - runs[i - 1].second) * hop >= cfg.join_gap_sec) &&
                                       (i + 1 == runs.size() || static_cast<double>(runs[i + 1].first - b) * hop >= cfg.join_gap_sec);
                    if (!alone || static_cast<double>(b - a) * hop >= 0.13) kept.push_back(runs[i]);
                }
                runs = std::move(kept);
            }
            if (runs.empty()) return take;

            // Pitch everywhere: measured inside the runs, bridged between them, single-frame errors removed
            std::vector<double> pitch(frames, 0.0);
            std::vector<bool> known(frames, false);
            for (const auto& r : runs)
                for (size_t f = r.first; f < r.second; ++f)
                    if (contour.frames[f].voiced) { pitch[f] = contour.frames[f].midi_note; known[f] = true; }
            size_t last = frames;
            for (size_t f = 0; f < frames; ++f) {
                if (!known[f]) continue;
                for (size_t k = last == frames ? 0 : last + 1; k < f; ++k)
                    pitch[k] = last == frames ? pitch[f]
                                              : pitch[last] + (pitch[f] - pitch[last]) * static_cast<double>(k - last) / static_cast<double>(f - last);
                last = f;
            }
            for (size_t k = last + 1; k < frames; ++k) pitch[k] = pitch[last];
            {
                const std::vector<double> raw = pitch;
                for (size_t f = 2; f + 2 < frames; ++f) {
                    double w[5] = { raw[f - 2], raw[f - 1], raw[f], raw[f + 1], raw[f + 2] };
                    std::nth_element(w, w + 2, w + 5);
                    pitch[f] = w[2];
                }
            }

            // How settled each frame is: 1 on a held pitch, near 0 in the middle of a slide
            std::vector<double> weight(frames, 0.0);
            for (const auto& r : runs)
                for (size_t f = r.first; f < r.second; ++f) {
                    const size_t p = std::max(r.first, f >= 4 ? f - 4 : 0), q = std::min(r.second - 1, f + 4);
                    const double slope = q > p ? (pitch[q] - pitch[p]) / (static_cast<double>(q - p) * hop) : 0.0;
                    weight[f] = 1.0 / (1.0 + (slope / 12.0) * (slope / 12.0));
                }

            double cs = 0.0, sn = 0.0;
            for (size_t f = 0; f < frames; ++f) { cs += weight[f] * std::cos(TWO_PI * pitch[f]); sn += weight[f] * std::sin(TWO_PI * pitch[f]); }
            take.tuning = std::atan2(sn, cs) / TWO_PI;

            const size_t min_len = std::max<size_t>(2, static_cast<size_t>(cfg.min_note_sec / hop));
            for (const auto& r : runs) {
                const auto dips = [&](double min_dip) {
                    std::vector<Restart> upper = find_onsets(bright, pitch, r.first, r.second, hop, 2.0 * min_dip);
                    for (Restart& s : upper) s.depth *= 0.5;
                    return merge_onsets(find_onsets(level, pitch, r.first, r.second, hop, min_dip), upper, hop);
                };
                std::vector<Restart> onsets = dips(cfg.onset_dip_db);
                while (!onsets.empty() && static_cast<double>(r.second - onsets.back().start) * hop < 0.12) onsets.pop_back();   // the note dying away
                const std::vector<Restart> faint = dips(0.4 * cfg.onset_dip_db);   // only believed next to a change of pitch
                // A run begins where its level gets near its first peak
                size_t begin = r.first;
                {
                    const size_t look = std::min(r.second, r.first + static_cast<size_t>(0.15 / hop));
                    const double top = *std::max_element(level.begin() + static_cast<std::ptrdiff_t>(r.first), level.begin() + static_cast<std::ptrdiff_t>(look));
                    while (begin + 1 < look && level[begin] < top - 8.0) ++begin;
                }
                onsets.insert(onsets.begin(), Restart{ begin, begin, 12.0 });

                if (onsets.size() > 1 && static_cast<double>(onsets[1].start - begin) * hop < cfg.min_note_sec) onsets.erase(onsets.begin());

                for (size_t o = 0; o < onsets.size(); ++o) {
                    const size_t a = onsets[o].start, b = o + 1 < onsets.size() ? onsets[o + 1].start : r.second;
                    if (b <= a) continue;
                    std::vector<size_t> cut = split_by_pitch(pitch, weight, a, b, take.tuning);
                    cut.push_back(b);
                    const auto passing = [&](size_t p, size_t q) {   // too short, or a slide that never settles
                        double held = 0.0;
                        for (size_t f = p; f < q; ++f) held += weight[f];
                        return q - p < min_len || (q - p < 2 * min_len && held < 0.6 * static_cast<double>(q - p));
                    };
                    while (cut.size() > 2) {
                        size_t k = 0;
                        while (k + 1 < cut.size() && !passing(cut[k], cut[k + 1])) ++k;
                        if (k + 1 == cut.size()) break;
                        cut.erase(cut.begin() + static_cast<std::ptrdiff_t>(k == 0 ? 1 : k));
                    }
                    const auto center = [&](size_t k) { return weighted_median(pitch, weight, cut[k], cut[k + 1]); };
                    const auto brief  = [&](size_t k) { return static_cast<double>(cut[k + 1] - cut[k]) * hop < 0.15; };
                    if (cut.size() > 2 && brief(0)) {            // scooped into from just below
                        const double up = center(1) - center(0);
                        if (up > 0.0 && up < 2.5) cut.erase(cut.begin() + 1);
                    }
                    if (cut.size() > 2 && b == r.second && brief(cut.size() - 2)) {   // falling off at the end
                        const double down = center(cut.size() - 3) - center(cut.size() - 2);
                        if (down > 0.0 && down < 2.5) cut.erase(cut.end() - 2);
                    }
                    std::vector<double> attack(cut.size(), 0.0);
                    attack[0] = std::min(1.0, onsets[o].depth / 12.0);
                    {
                        std::vector<double> middle;
                        for (size_t k = 0; k + 1 < cut.size(); ++k) middle.push_back(center(k));
                        for (size_t k = 1; k + 1 < cut.size(); ++k) {   // to the consonant beside the change, else to the middle of the slide
                            const size_t reach = static_cast<size_t>(0.12 / hop), low = std::max(cut[k - 1] + min_len, cut[k] > reach ? cut[k] - reach : 0);
                            const Restart* beside = nullptr;
                            for (const Restart& s : faint)
                                if (s.start >= low && s.start <= cut[k] + reach / 6 && s.start + min_len <= cut[k + 1] && (!beside || s.depth > beside->depth)) beside = &s;
                            if (beside) { cut[k] = beside->start; attack[k] = std::min(1.0, beside->depth / 12.0); continue; }
                            const double half = 0.5 * (middle[k - 1] + middle[k]);
                            const bool   up   = middle[k] > middle[k - 1];
                            const auto arrived = [&](size_t f) { return (pitch[f] > half) == up; };
                            while (cut[k] > low && arrived(cut[k] - 1)) --cut[k];
                            while (cut[k] + min_len < cut[k + 1] && !arrived(cut[k])) ++cut[k];
                        }
                    }
                    for (size_t k = 0; k + 1 < cut.size(); ++k) {
                        HumNote note;
                        size_t end = cut[k + 1];
                        const double top = *std::max_element(level.begin() + static_cast<std::ptrdiff_t>(cut[k]), level.begin() + static_cast<std::ptrdiff_t>(end));
                        if (end == r.second) while (end > cut[k] + 1 && level[end - 1] < top - 20.0) --end;
                        note.start_sec    = static_cast<double>(cut[k]) * hop;
                        note.duration_sec = static_cast<double>(end - cut[k]) * hop;
                        note.center       = weighted_median(pitch, weight, cut[k], end);
                        note.midi         = static_cast<int>(std::lround(note.center - take.tuning));
                        std::vector<double> lv(level.begin() + static_cast<std::ptrdiff_t>(cut[k]), level.begin() + static_cast<std::ptrdiff_t>(end));
                        note.level_db     = percentile(std::move(lv), 0.7);
                        note.attack       = attack[k];
                        const bool first = take.notes.empty();
                        const double gap = first ? 0.0 : note.start_sec - take.notes.back().end_sec();
                        note.phrase_start = first || gap >= cfg.phrase_gap_sec;
                        if (note.duration_sec < cfg.min_note_sec && cut.size() == 2 && onsets.size() == 1) continue;   // a blip between silences
                        if (!first && gap < cfg.join_gap_sec) take.notes.back().duration_sec += gap;
                        take.notes.push_back(note);
                    }
                }
            }
            take.pitch    = std::move(pitch);
            take.level_db = std::move(level);
            return take;
        }

        inline HumTake transcribe_hum(const Buffer& buf, int sr = 0, const HumConfig& cfg = {}) {
            return transcribe_hum(buf.data(), buf.size(), sr, cfg);
        }

        inline HumTake transcribe_hum(const StereoBuffer& buf, int sr = 0, const HumConfig& cfg = {}) {
            const Buffer mono = buf.to_mono();
            return transcribe_hum(mono.data(), mono.size(), sr, cfg);
        }

    } // namespace analyze
} // namespace wauvio
