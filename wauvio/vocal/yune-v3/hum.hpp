#pragma once
// "Sing it to Yune": a hummed tune + Japanese lyrics -> a Singer that sings those lyrics with the hum's own
// timing, slides, vibrato and dynamics. Works with v3::Singer and v4::Singer.
//
//   auto take = wauvio::analyze::transcribe_hum(recording, sample_rate);
//   Singer yune(voice);
//   HumFit fit = sing_hum(yune, take, "きみのこえが\nきこえる");
//   yune.save("line.wav");
#include "singer.hpp"
#include "../../analyze/humming.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <string>
#include <vector>

namespace wauvio {
    namespace vocal {
        namespace v3 {

            struct HumOptions {
                bool  auto_octave = true;   ///< Move the tune by whole octaves into the voice's range (the key stays)
                int   transpose   = 0;      ///< Semitones, on top of auto_octave
                float tune        = 1.f;    ///< 1 = every note lands in tune, 0 = exactly the pitch that was hummed
                float dynamics    = 0.7f;   ///< How much of the hum's loud and soft is kept (0 = even)
            };

            struct HumFit {
                std::vector<std::string> lyrics;     ///< What each note of the take sings; "-" = holds the previous vowel
                std::vector<std::string> warnings;   ///< Things worth checking before rendering
                int transpose = 0;                   ///< Semitones moved, octaves included
            };

            namespace hum_detail {

                struct Syllables {
                    std::vector<Mora> morae;
                    std::vector<bool> line_start;    // one per mora
                    int lines = 0;
                };

                /// は / へ straight after a kanji is the particle "wa" / "e" (夜は, 空へ), which the Singer writes は^ / へ^.
                inline std::string mark_particles(const std::string& text) {
                    std::string out;
                    bool after_kanji = false;
                    for (size_t i = 0; i < text.size();) {
                        const size_t from = i;
                        uint32_t cp;
                        jp_detail::next_cp(text, i, cp);
                        out.append(text, from, i - from);
                        if (after_kanji && (cp == U'は' || cp == U'へ') && (i >= text.size() || text[i] != '^')) out += '^';
                        after_kanji = kanji::kanji_detail::is_kanji(cp) || cp == U'》';
                    }
                    return out;
                }

                /// Lines end at a line break, '|', 、 or 。
                inline Syllables read_lyrics(const std::string& text, const ParseOptions& base, const KanjiDictionary& dict, std::vector<std::string>& warnings) {
                    Syllables out;
                    std::string line;
                    const auto flush = [&] {
                        const bool blank = line.find_first_not_of(" \t\r") == std::string::npos;
                        if (!blank) {
                            ParseOptions opt = base;
                            std::vector<std::string> notes;
                            opt.kanji_dictionary = &dict;
                            opt.kanji_notes = &notes;
                            const std::vector<Mora> ms = parse_lyric(mark_particles(line), opt);
                            warnings.insert(warnings.end(), notes.begin(), notes.end());
                            bool kana = false, latin = false;
                            for (unsigned char c : line) { kana = kana || c >= 0x80; latin = latin || std::isalpha(c); }
                            if (kana && latin) warnings.push_back("the Latin letters in \"" + line + "\" are not sung; write them in kana");
                            if (ms.empty()) warnings.push_back("nothing to sing in \"" + line + "\"");
                            else ++out.lines;
                            for (size_t i = 0; i < ms.size(); ++i) { out.morae.push_back(ms[i]); out.line_start.push_back(i == 0); }
                        }
                        line.clear();
                    };
                    for (size_t i = 0; i < text.size();) {
                        const size_t from = i;
                        uint32_t cp;
                        jp_detail::next_cp(text, i, cp);
                        if (cp == 0xFEFF) continue;                                     // byte order mark of a text file
                        if (cp == '\n' || cp == '|' || cp == U'、' || cp == U'。') flush();
                        else line.append(text, from, i - from);
                    }
                    flush();
                    return out;
                }

                /// How many morae each note sings (0 = hold the previous vowel). One mora per note where the counts
                /// agree; otherwise long notes take the extra morae and slurred notes are the ones held, and lines
                /// begin where the hum begins a phrase. Finds the cheapest assignment of all.
                inline std::vector<size_t> fit_lyrics(const std::vector<analyze::HumNote>& notes, const Syllables& syl) {
                    const size_t N = notes.size(), M = syl.morae.size();
                    std::vector<size_t> count(N, 0);
                    if (N == 0 || M == 0) return count;
                    double total = 0.0;
                    for (const auto& n : notes) total += n.duration_sec;
                    const double typical = std::max(0.08, total / static_cast<double>(std::max(N, M)));
                    const size_t most = std::min(M, std::max<size_t>(8, 2 * (M / N + 1)));

                    std::vector<double> inside(M + 1, 0.0);          // running cost of a mora that does not begin a note
                    for (size_t j = 0; j < M; ++j) {
                        const Mora& m = syl.morae[j];
                        inside[j + 1] = inside[j] + (m.geminate || m.nasal || m.longv ? 0.4 : 1.5) + (syl.line_start[j] ? 5.0 : 0.0);
                    }
                    const double INF = std::numeric_limits<double>::infinity();
                    std::vector<double> best(M + 1, INF), next(M + 1);
                    best[0] = 0.0;
                    std::vector<uint32_t> took((N + 1) * (M + 1), 0);
                    for (size_t i = 0; i < N; ++i) {
                        const analyze::HumNote& n = notes[i];
                        std::fill(next.begin(), next.end(), INF);
                        for (size_t j = 0; j <= M; ++j) {
                            if (best[j] == INF) continue;
                            const auto offer = [&](size_t k, double cost) {
                                if (best[j] + cost < next[j + k]) { next[j + k] = best[j] + cost; took[(i + 1) * (M + 1) + j + k] = static_cast<uint32_t>(k); }
                            };
                            // holding on comes most naturally at the end of a phrase
                            const bool last = i + 1 == N || notes[i + 1].phrase_start;
                            if (j > 0) offer(0, 1.2 + 4.0 * n.attack + (n.phrase_start ? 6.0 : 0.0) + 0.6 * std::min(2.0, n.duration_sec / typical) - (last ? 0.3 : 0.0));
                            if (j == M) continue;
                            const Mora& first = syl.morae[j];
                            double begin = first.geminate ? 3.0 : first.longv ? 1.0 : first.nasal ? 0.3 : 0.0;
                            if (syl.lines > 1 && syl.line_start[j] != n.phrase_start) begin += syl.line_start[j] ? 3.0 : 2.0;
                            for (size_t k = 1; k <= most && j + k <= M; ++k) {
                                const double each = n.duration_sec / static_cast<double>(k);
                                double crowd = each < typical ? std::log2(typical / each) : 0.0;
                                crowd = 0.6 * crowd * crowd + (k > 1 && each < 0.12 ? 40.0 * (0.12 - each) : 0.0);
                                offer(k, begin + inside[j + k] - inside[j + 1] + crowd);
                            }
                        }
                        best.swap(next);
                    }
                    if (best[M] == INF) {                            // far more morae than the notes can hold: spread them evenly
                        for (size_t i = 0; i < N; ++i) count[i] = M * (i + 1) / N - M * i / N;
                        return count;
                    }
                    for (size_t i = N, j = M; i > 0; --i) { count[i - 1] = took[i * (M + 1) + j]; j -= count[i - 1]; }
                    return count;
                }

            } // namespace hum_detail

            /// Adds the hummed tune to `singer`, sung on `lyrics` (kana, kanji or romaji; "ら" if empty). The notes are
            /// at the same times as in the recording. Line breaks are worth writing: they are matched to the breaths of
            /// the hum. The Singer's own timing wobble (humanize) is switched off, because the hum brings its own.
            template <class S>
            HumFit sing_hum(S& singer, const analyze::HumTake& take, const std::string& lyrics, const HumOptions& opt = {}) {
                using namespace hum_detail;
                HumFit fit;
                const std::vector<analyze::HumNote>& notes = take.notes;
                if (notes.empty()) { fit.warnings.push_back("no tune found in the recording"); return fit; }

                Syllables syl = read_lyrics(lyrics, singer.parse_options(), singer.kanji_dictionary(), fit.warnings);
                std::vector<size_t> count;
                if (syl.morae.empty()) {
                    for (const auto& n : notes) count.push_back(n.phrase_start || n.attack >= 0.25 ? 1 : 0);   // slurs stay slurs
                    syl.morae.assign(notes.size(), parse_kana("ら").front());
                } else count = fit_lyrics(notes, syl);

                double sum = 0.0, weight = 0.0;
                for (const auto& n : notes) { sum += n.midi * n.duration_sec; weight += n.duration_sec; }
                fit.transpose = opt.transpose;
                if (opt.auto_octave) {
                    const double home = singer.voice().range_low + 0.4 * (singer.voice().range_high - singer.voice().range_low);
                    fit.transpose += 12 * static_cast<int>(std::lround((home - sum / weight) / 12.0));
                }

                // Hum pitch with each note's tuning error taken out. The correction moves smoothly from note to note,
                // so a slide stays a slide.
                const double tune = std::clamp(static_cast<double>(opt.tune), 0.0, 1.0);
                const auto correction = [&](size_t i) { return tune * (notes[i].midi - notes[i].center); };
                const auto pitch_at = [&](size_t i, double t) {
                    double c = correction(i);
                    const double w = 0.04;
                    if (i > 0 && t < notes[i].start_sec + w && notes[i].start_sec - notes[i - 1].end_sec() < 0.001)
                        c += (correction(i - 1) - c) * 0.5 * (1.0 - smoothstep((t - notes[i].start_sec) / w));
                    if (i + 1 < notes.size() && t > notes[i].end_sec() - w && notes[i + 1].start_sec - notes[i].end_sec() < 0.001)
                        c += (correction(i + 1) - c) * 0.5 * smoothstep((t - notes[i].end_sec() + w) / w);
                    return take.pitch_at(t) + c;
                };

                std::vector<double> lv;
                for (const auto& n : notes) lv.push_back(n.level_db);
                std::nth_element(lv.begin(), lv.begin() + static_cast<std::ptrdiff_t>(lv.size() / 2), lv.end());
                const double usual = lv[lv.size() / 2], dyn = std::clamp(static_cast<double>(opt.dynamics), 0.0, 1.0);

                singer.humanize(0.0, 0.0, 0.0);
                size_t at = 0, crowded = 0;
                for (size_t i = 0; i < notes.size(); ++i) {
                    const analyze::HumNote& n = notes[i];
                    const std::vector<Mora> ms(syl.morae.begin() + static_cast<std::ptrdiff_t>(at), syl.morae.begin() + static_cast<std::ptrdiff_t>(at + count[i]));
                    at += count[i];
                    if (ms.size() > 1 && n.duration_sec / static_cast<double>(ms.size()) < 0.07) ++crowded;
                    std::string text;
                    for (const Mora& m : ms) text += m.text;
                    fit.lyrics.push_back(ms.empty() ? "-" : text);

                    const double vel = std::clamp(0.72 + dyn * (n.level_db - usual) / 30.0, 0.25, 1.0);
                    NoteRef r = singer.note_at(n.start_sec, n.midi + fit.transpose, n.duration_sec, ms, static_cast<float>(vel));

                    // The pitch comes from the hum alone: everything the engine would add by itself is off, and the
                    // curve is read slightly ahead to make up for the time the pitch tracker takes to follow it.
                    Style& st = r.style();
                    st.vibrato_depth = st.scoop = st.exit_fall = st.overshoot = st.undershoot = st.pitch_loud = st.drift = 0.f;
                    st.porta_interval = 0.f;
                    st.portamento = 0.005f;
                    st.pitch_response = 1.f;
                    double lo = n.midi, hi = n.midi;
                    if (i > 0)                { lo = std::min<double>(lo, notes[i - 1].midi); hi = std::max<double>(hi, notes[i - 1].midi); }
                    if (i + 1 < notes.size()) { lo = std::min<double>(lo, notes[i + 1].midi); hi = std::max<double>(hi, notes[i + 1].midi); }
                    const double lag = 0.02, step = 0.01;
                    Curve bend, volume;
                    for (double t = 0.0; ; t = std::min(t + step, n.duration_sec)) {
                        const double p = pitch_at(i, std::min(n.start_sec + t + lag, n.end_sec()));
                        bend.push_back({ t, std::clamp(p, lo - 3.0, hi + 3.0) - n.midi });
                        // the dips around a consonant belong to the "la", not to the tune
                        const double edge = std::min(0.06, 0.3 * n.duration_sec), u = std::clamp(t, edge, n.duration_sec - edge);
                        double l = 0.0;
                        for (int k = -2; k <= 2; ++k) l += 0.2 * take.level_at(n.start_sec + std::clamp(u + 0.015 * k, 0.0, n.duration_sec));
                        volume.push_back({ t, std::clamp(std::pow(10.0, dyn * (l - n.level_db) / 20.0) - 1.0, -0.8, 0.5) });
                        if (t >= n.duration_sec) break;
                    }
                    r.bend(bend);
                    if (dyn > 0.0) r.lane("volume", volume);
                }

                size_t held = 0;                                     // notes left over after the last mora
                for (size_t i = notes.size(); i-- > 0 && count[i] == 0;) ++held;
                if (held > 2) fit.warnings.push_back("the lyrics end early: the last " + std::to_string(held) + " notes hold the final vowel");
                if (crowded > 0) fit.warnings.push_back("more syllables than the hum has room for: " + std::to_string(crowded) + " note(s) are very crowded");
                return fit;
            }

        }
    }
}
