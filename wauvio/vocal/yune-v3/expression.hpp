#pragma once

#include "events.hpp"

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

namespace wauvio {
    namespace vocal {
        namespace v3 {

            // ---- Pitch ornaments: named bend curves (semitones vs seconds from note start) -------------------
            //   fall, doit, shakuri, scoop_in, kobushi, turn, trill, mordent
            // `depth` scales the size (1 = typical). Unknown names return an empty curve.
            inline Curve make_ornament(const std::string& name, double dur, float depth = 1.f) {
                const double d = static_cast<double>(depth);
                Curve c;
                auto P = [&](double t, double v) { c.push_back({ std::max(0.0, std::min(dur, t)), v }); };
                if (name == "fall") { P(0, 0); P(std::max(0.0, dur - 0.22), 0); P(dur, -2.2 * d); }
                else if (name == "doit") { P(0, 0); P(std::max(0.0, dur - 0.18), 0); P(dur, 2.5 * d); }
                else if (name == "shakuri") { P(0, -2.6 * d); P(std::min(0.14, 0.4 * dur), 0); P(dur, 0); }
                else if (name == "scoop_in") { P(0, 1.5 * d); P(std::min(0.10, 0.4 * dur), 0); P(dur, 0); }
                else if (name == "kobushi") {                                   // enka-style quick turn at the start
                    const double s = std::min(1.0, 0.8 * dur / 0.24);
                    P(0, 0); P(0.05 * s, 1.6 * d); P(0.11 * s, -0.5 * d); P(0.17 * s, 0.9 * d); P(0.24 * s, 0); P(dur, 0);
                } else if (name == "turn") {                                    // main-upper-main-lower-main
                    const double t0 = 0.25 * dur, s = std::min(1.0, 0.5 * dur / 0.24);
                    P(0, 0); P(t0, 0); P(t0 + 0.06 * s, 2.0 * d); P(t0 + 0.12 * s, 0); P(t0 + 0.18 * s, -1.0 * d); P(t0 + 0.24 * s, 0); P(dur, 0);
                } else if (name == "mordent") { P(0, 0); P(0.03, 0); P(0.07, -1.5 * d); P(0.12, 0); P(dur, 0); }
                else if (name == "trill") {                                     // alternate with the upper neighbour at ~7 Hz
                    const double t0 = 0.35 * dur, half = 1.0 / 14.0; bool up = true; P(0, 0); P(t0, 0);
                    for (double t = t0 + half; t < dur - 0.02; t += half, up = !up) P(t, up ? 1.6 * d : 0.0);
                    P(dur, 0);
                }
                return c;
            }

            // ---- Humanisation: small deterministic imperfections --------------------------------------------
            struct Humanize {
                bool   on = false;
                double timing = 0.0;    // s, spread of note-start offsets
                double bias = 0.0;      // s, constant push (+ late / lazy, - ahead)
                double length = 0.0;    // fraction, spread of note-length changes
                double pitch = 0.0;     // semitones, spread of per-note tuning offsets
                double tone = 0.0;      // 0..1: per-note random brightness / breathiness / mouth-opening (no two notes sound identical)
                double entry = 0.0;     // semitones, spread of the pitch error a note starts with (corrected within ~90 ms)
                double pressure = 0.0;  // 0..1: breath pressure sags over a phrase (slightly quieter and flatter toward its end)
                double phrase_gap = 0.30; // s of silence that starts a new phrase
                uint32_t seed = 1;      // different seed = a different "take"
            };

            namespace expr_detail {
                inline float hash01(uint32_t x) { x ^= x >> 16; x *= 0x7feb352dU; x ^= x >> 15; x *= 0x846ca68bU; x ^= x >> 16; return static_cast<float>(x & 0xFFFFFF) / 16777216.f; }
                inline float sym3(uint32_t seed, uint32_t i, uint32_t k) {      // ~triangular in [-1,1]
                    return (hash01(seed * 7919u + i * 104729u + k * 31u) + hash01(seed * 1299709u + i * 15485863u + k * 7u + 1u) - 1.f);
                }
            }

            inline void apply_humanize(std::vector<SynthNote>& ns, const Humanize& h) {
                if (!h.on) return;
                using expr_detail::sym3;
                for (size_t i = 0; i < ns.size(); ++i) {
                    SynthNote& n = ns[i];
                    if (n.kind != NoteKind::Normal) continue;
                    const uint32_t ii = static_cast<uint32_t>(i);
                    const bool conn = i > 0 && std::fabs(n.start - (ns[i - 1].start + ns[i - 1].dur)) < 0.012;
                    double sh = h.bias + h.timing * static_cast<double>(sym3(h.seed, ii, 1));
                    sh = std::max(-0.4 * n.dur, std::min(0.4 * n.dur, sh));
                    if (conn) { SynthNote& p = ns[i - 1]; sh = std::max(-0.4 * p.dur, std::min(0.4 * p.dur, sh)); p.dur += sh; }
                    if (n.start + sh < 0.0) sh = -n.start;
                    n.start += sh; n.dur = std::max(0.02, n.dur - sh);
                    if (h.length > 0.0) n.dur = std::max(0.05, n.dur * (1.0 + h.length * static_cast<double>(sym3(h.seed, ii, 2))));
                    if (n.event.empty() && h.tone > 0.0) {
                        auto hold = [&](Ch c, double amt, uint32_t k) { const double v = h.tone * amt * static_cast<double>(sym3(h.seed, ii, k)); n.lanes.push_back({ c, Curve{ { 0.0, v }, { n.dur, v } } }); };
                        hold(Ch::Brightness, 0.20, 5); hold(Ch::Breath, 0.12, 6); hold(Ch::MouthOpen, 0.14, 7);
                    }
                    if (n.event.empty() && h.entry > 0.0) {
                        const double e = h.entry * static_cast<double>(sym3(h.seed, ii, 4)) * (conn ? 0.5 : 1.0);
                        Curve o{ { 0.0, e }, { std::min(0.09, 0.5 * n.dur), 0.0 }, { n.dur, 0.0 } };
                        n.bend = curve_add(n.bend, o);
                    }
                    if (h.pitch > 0.0) {
                        const double off = h.pitch * static_cast<double>(sym3(h.seed, ii, 3));
                        Curve o{ { 0.0, off }, { n.dur, off } };
                        n.bend = curve_add(n.bend, o);
                    }
                }
            }

            // Breath pressure over phrases: a gentle level and pitch sag that resets at each new phrase.
            inline void apply_pressure(std::vector<SynthNote>& ns, const Humanize& h) {
                if (!h.on || h.pressure <= 0.0 || ns.empty()) return;
                size_t s0 = 0; double last_end = ns[0].start + ns[0].dur;
                auto run = [&](size_t a, size_t b) {
                    const double t0 = ns[a].start, t1 = last_end, len = t1 - t0, k = std::min(1.0, len / 4.0) * h.pressure;
                    if (len <= 0.0) return;
                    for (size_t i = a; i < b; ++i) {
                        SynthNote& n = ns[i]; if (n.kind != NoteKind::Normal || !n.event.empty()) continue;
                        const double u0 = (n.start - t0) / len, u1 = (n.start + n.dur - t0) / len;
                        n.lanes.push_back({ Ch::Volume, Curve{ { 0.0, -0.10 * k * u0 }, { n.dur, -0.10 * k * u1 } } });
                        n.bend = curve_add(n.bend, Curve{ { 0.0, -0.05 * k * u0 * u0 }, { n.dur, -0.05 * k * u1 * u1 } });
                    }
                };
                for (size_t i = 1; i < ns.size(); ++i) {
                    if (ns[i].start - last_end >= h.phrase_gap) { run(s0, i); s0 = i; }
                    last_end = std::max(last_end, ns[i].start + ns[i].dur);
                }
                run(s0, ns.size());
            }

            // ---- Auto-expression: rule-based defaults. Touches only fields still at their Style defaults. ---
            struct AutoExpr {
                bool on = false;
                bool vibrato = true;      // onset/fade/depth follow note length
                bool dynamics = true;     // louder toward the phrase's high point
                bool phrase_end = true;   // longer fall + release on a phrase's last note
                bool articulation = true; // crisper consonants on fast notes
                double phrase_gap = 0.30; // s of silence that starts a new phrase
            };

            inline void apply_auto_expression(std::vector<SynthNote>& ns, const AutoExpr& a, const VoiceModel& voice) {
                if (!a.on || ns.empty()) return;
                const Style D;
                // phrases = runs of normal notes separated by gaps >= phrase_gap
                std::vector<std::pair<size_t, size_t>> ph; size_t s0 = 0; double last_end = ns[0].start + ns[0].dur;
                for (size_t i = 1; i < ns.size(); ++i) {
                    if (ns[i].start - last_end >= a.phrase_gap) { ph.push_back({ s0, i }); s0 = i; }
                    last_end = std::max(last_end, ns[i].start + ns[i].dur);
                }
                ph.push_back({ s0, ns.size() });
                for (auto& pr : ph) {
                    double mn = 1e9, mx = -1e9, sum = 0; int cnt = 0;
                    for (size_t i = pr.first; i < pr.second; ++i) if (ns[i].kind == NoteKind::Normal && ns[i].event.empty()) { mn = std::min(mn, double(ns[i].midi)); mx = std::max(mx, double(ns[i].midi)); sum += ns[i].midi; ++cnt; }
                    const double mean = cnt ? sum / cnt : 0.0, half = std::max(1.0, 0.5 * (mx - mn));
                    for (size_t i = pr.first; i < pr.second; ++i) {
                        SynthNote& n = ns[i]; Style& s = n.style;
                        if (n.kind != NoteKind::Normal || !n.event.empty()) continue;
                        if (a.vibrato && n.dur >= 0.4) {
                            if (s.vibrato_delay < 0.f) s.vibrato_delay = static_cast<float>(std::max(0.12, std::min(0.40, 0.30 * n.dur)));
                            if (s.vibrato_fade < 0.f)  s.vibrato_fade  = static_cast<float>(std::max(0.15, std::min(0.50, 0.45 * (n.dur - s.vibrato_delay))));
                            if (s.vibrato_depth < 0.f) s.vibrato_depth = voice.vib_depth_st * static_cast<float>(smoothstep((n.dur - 0.3) / 0.7));
                        }
                        if (a.dynamics && cnt > 2) n.vel = std::min(1.f, std::max(0.05f, n.vel * (1.f + 0.12f * static_cast<float>(std::max(-1.0, std::min(1.0, (n.midi - mean) / half))))));
                        if (a.phrase_end && i + 1 == pr.second && n.dur >= 0.25) {
                            if (s.exit_fall == D.exit_fall) s.exit_fall = 0.35f;
                            if (s.release == D.release)     s.release = 0.75f;
                        }
                        if (a.articulation && n.dur < 0.18 && s.consonant_strength == D.consonant_strength) s.consonant_strength = std::min(1.f, D.consonant_strength + 0.15f);
                    }
                }
            }

            // ---- Phrase arcs: volume shape across a group of notes -------------------------------------------
            inline double phrase_arc_shape(const std::string& kind, double u) {
                u = std::max(0.0, std::min(1.0, u));
                if (kind == "crescendo")   return -0.30 + 0.45 * u;
                if (kind == "decrescendo") return 0.15 - 0.45 * u;
                if (kind == "swell")       return -0.25 + 0.45 * std::sin(PI * u);
                return -0.20 + 0.40 * std::sin(PI * u);                       // "arch" (default)
            }

            // ---- Speech: intonation contours (semitones vs 0..1 across the utterance) ----------------------
            /// V3: Tokyo-type pitch accent as a contour (semitones vs seconds from the start of an utterance).
            /// nucleus: 0 = heiban (L H H H ... no fall), 1 = atamadaka (H L L ...), n >= 2 = L H .. H(n) L ...
            /// (the pitch falls after mora n; a nucleus past the last mora means accent on the last mora, as in
            /// "otouto" + particle). height_st is the L-H distance; declination_st is the slow downdrift over the utterance.
            /// Mora timing follows mora_cum(), i.e. exactly what the engine will do with those morae.
            inline Curve accent_contour(const std::vector<Mora>& ms, double dur, int nucleus,
                                        float height_st = 3.0f, float declination_st = 1.0f, float mora_weighting = 1.f) {
                Curve c;
                const size_t M = ms.size();
                if (M == 0 || dur <= 0.0) return c;
                const std::vector<double> cum = mora_cum(ms, mora_weighting);
                auto level = [&](size_t i) -> int {
                    if (nucleus <= 0) return i == 0 ? 0 : 1;
                    if (nucleus == 1) return i == 0 ? 1 : 0;
                    const size_t n = std::min<size_t>(static_cast<size_t>(nucleus), M);
                    return i == 0 ? 0 : (i < n ? 1 : 0);
                };
                auto val = [&](int lv, double t) { return (static_cast<double>(lv) - 0.5) * static_cast<double>(height_st) - static_cast<double>(declination_st) * (t / dur); };
                c.push_back({ 0.0, val(level(0), 0.0) });
                for (size_t i = 1; i < M; ++i) {
                    if (level(i) == level(i - 1)) continue;
                    const double tb = dur * cum[i];
                    const double len_a = dur * (cum[i] - cum[i - 1]), len_b = dur * (cum[i + 1] - cum[i]);
                    const double w = std::min(0.07, 0.4 * std::min(len_a, len_b));
                    c.push_back({ tb - 0.5 * w, val(level(i - 1), tb - 0.5 * w) });
                    c.push_back({ tb + 0.5 * w, val(level(i), tb + 0.5 * w) });
                }
                c.push_back({ dur, val(level(M - 1), dur) });
                return c;
            }

            inline double speech_contour(const std::string& kind, double u) {
                u = std::max(0.0, std::min(1.0, u));
                if (kind == "question") return 1.0 * (1.0 - u) - 0.5 + 4.5 * smoothstep((u - 0.7) / 0.3);
                if (kind == "flat")     return 0.0;
                if (kind == "trail")    return -3.0 * u;
                if (kind == "emphatic") return 2.2 * std::sin(PI * u) + 0.5 * (1.0 - u);
                if (kind == "ne")       return 3.5 * smoothstep((u - 0.35) / 0.65);       // ね↗
                if (kind == "yo")       return 1.5 - 3.5 * smoothstep(u);                 // よ↘
                if (kind == "ka")       return 4.0 * smoothstep((u - 0.4) / 0.6);         // か↗
                if (kind == "no")       return 2.0 * smoothstep((u - 0.5) / 0.5);         // の (soft rise)
                return 1.5 * (1.0 - u) - 0.8 - 1.5 * smoothstep((u - 0.8) / 0.2);        // "statement"
            }

            // ---- V3.7: Phrase-aware effort & release shaping (pure glottal/tract physics, no fake breath samples) ----
            inline void apply_phrase_shaping(std::vector<SynthNote>& ns, double phrase_gap = 0.30) {
                if (ns.empty()) return;
                std::vector<std::pair<size_t, size_t>> ph;
                size_t s0 = 0;
                double last_end = ns[0].start + ns[0].dur;
                for (size_t i = 1; i < ns.size(); ++i) {
                    if (ns[i].start - last_end >= phrase_gap) { ph.push_back({ s0, i }); s0 = i; }
                    last_end = std::max(last_end, ns[i].start + ns[i].dur);
                }
                ph.push_back({ s0, ns.size() });

                for (const auto& pr : ph) {
                    double mn = 1e9, mx = -1e9, sum = 0.0;
                    int cnt = 0;
                    size_t first_norm = pr.second, last_norm = pr.second;
                    for (size_t i = pr.first; i < pr.second; ++i) {
                        if (ns[i].kind != NoteKind::Normal || !ns[i].event.empty()) continue;
                        if (first_norm == pr.second) first_norm = i;
                        last_norm = i;
                        mn = std::min(mn, double(ns[i].midi));
                        mx = std::max(mx, double(ns[i].midi));
                        sum += double(ns[i].midi);
                        ++cnt;
                    }
                    if (cnt == 0) continue;
                    const double mean = sum / double(cnt);
                    const double half = std::max(2.0, 0.5 * (mx - mn));

                    for (size_t i = pr.first; i < pr.second; ++i) {
                        SynthNote& n = ns[i];
                        if (n.kind != NoteKind::Normal || !n.event.empty()) continue;
                        const double ps = static_cast<double>(clamp01(n.style.phrase_shaping));
                        const double gr = static_cast<double>(clamp01(n.style.glottal_realism));
                        const double mp = static_cast<double>(clamp01(n.style.micro_prosody));
                        const bool is_whisper = (n.art == wauvio::music::Articulation::Whisper);
                        if (ps <= 1e-4 && gr <= 1e-4 && mp <= 1e-4) continue;
                        if (ps > 1e-4) {

                        // 1. Melodic peak effort: build vocal tension & focus smoothly into phrase peaks
                        if (cnt >= 2) {
                            const double rel_p = std::max(-1.0, std::min(1.0, (double(n.midi) - mean) / half));
                            const double peak_u = std::max(0.0, rel_p);
                            if (peak_u > 0.05) {
                                const double t_mid = 0.5 * n.dur;
                                n.lanes.push_back({ Ch::Tension,    Curve{ { 0.0, 0.08 * ps * peak_u }, { t_mid, 0.16 * ps * peak_u }, { n.dur, 0.10 * ps * peak_u } } });
                                n.lanes.push_back({ Ch::Brightness, Curve{ { 0.0, 0.04 * ps * peak_u }, { t_mid, 0.08 * ps * peak_u }, { n.dur, 0.05 * ps * peak_u } } });
                                n.lanes.push_back({ Ch::Breath,     Curve{ { 0.0, -0.02 * ps * peak_u }, { t_mid, -0.04 * ps * peak_u }, { n.dur, -0.02 * ps * peak_u } } });
                            }
                        }

                        // 2. Phrase-initial gentle bloom after rest
                        if (i == first_norm && n.dur >= 0.20) {
                            const double bloom = std::min(0.08, 0.25 * n.dur);
                            n.lanes.push_back({ Ch::Tension, Curve{ { 0.0, -0.08 * ps }, { bloom, 0.0 }, { n.dur, 0.0 } } });
                        }

                        // 3. Phrase-final release taper: relax glottal tension & warm timbre into rests (no fake breath noise)
                        if (i == last_norm && n.dur >= 0.22) {
                            const double tail = std::min(0.32, 0.48 * n.dur);
                            const double t_rel = std::max(0.0, n.dur - tail);
                            n.lanes.push_back({ Ch::Tension,    Curve{ { 0.0, 0.0 }, { t_rel, 0.0 }, { n.dur, -0.22 * ps } } });
                            n.lanes.push_back({ Ch::Breath,     Curve{ { 0.0, 0.0 }, { t_rel, 0.0 }, { n.dur,  0.15 * ps } } });
                            n.lanes.push_back({ Ch::Brightness, Curve{ { 0.0, 0.0 }, { t_rel, 0.0 }, { n.dur, -0.14 * ps } } });
                            n.lanes.push_back({ Ch::Volume,     Curve{ { 0.0, 0.0 }, { t_rel, 0.0 }, { n.dur, -0.12 * ps } } });
                        }
                        } // end if (ps > 1e-4)

                        // V3.8: glottal micro-physics, phrase vibrato bloom & interval-aware pitch inflection (strictly bypassed on <whisper>)
                        if (gr > 1e-4 && !is_whisper) {
                            // a) Pitch-leap glottal lighten: upward leaps >= 5 st briefly lighten Rd/tension at landing
                            if (i > first_norm && ns[i - 1].kind == NoteKind::Normal && ns[i - 1].event.empty()) {
                                const int leap = n.midi - ns[i - 1].midi;
                                if (leap >= 5 && n.dur >= 0.16) {
                                    const double lm = std::min(1.0, double(leap - 4) / 7.0) * gr;
                                    const double lt = std::min(0.055, 0.28 * n.dur);
                                    n.lanes.push_back({ Ch::Breath,  Curve{ { 0.0,  0.10 * lm }, { lt, 0.0 }, { n.dur, 0.0 } } });
                                    n.lanes.push_back({ Ch::Tension, Curve{ { 0.0, -0.08 * lm }, { lt, 0.0 }, { n.dur, 0.0 } } });
                                }
                                // Interval-sensitive scoop nudge so repeated notes vs leaps feel distinct
                                if (leap >= 3 && n.style.scoop > 0.f && n.style.scoop < 0.8f) {
                                    n.style.scoop = std::min(0.95f, n.style.scoop + static_cast<float>(0.08 * std::min(1.0, double(leap) / 7.0) * gr));
                                }
                            }
                            // b) Phrase-aware vibrato bloom on climax sustains
                            if (cnt >= 2 && n.dur >= 0.45 && n.style.vibrato_depth > 0.f && double(n.midi) >= mx - 1.0) {
                                n.style.vibrato_depth *= static_cast<float>(1.0 + 0.15 * gr);
                            }
                            // c) Subtle phrase-end glottal taper on very soft phrase-final notes (never on <whisper>)
                            if (i == last_norm && n.dur >= 0.35 && n.vel < 0.48f) {
                                const double ft = std::min(0.055, 0.16 * n.dur);
                                n.lanes.push_back({ Ch::Fry, Curve{ { 0.0, 0.0 }, { std::max(0.0, n.dur - ft), 0.0 }, { n.dur, 0.06 * gr } } });
                            }
                        }

                        // V3.9: Human micro-prosody (upward-leap pitch overshoot/settle + gentle vowel-body swell arc)
                        if (mp > 1e-4 && !is_whisper) {
                            if (i > first_norm && ns[i - 1].kind == NoteKind::Normal && ns[i - 1].event.empty()) {
                                const double gap_prev = n.start - (ns[i - 1].start + ns[i - 1].dur);
                                const int leap = n.midi - ns[i - 1].midi;
                                if (leap >= 4 && gap_prev < 0.08 && n.dur >= 0.14) {
                                    // ~12-22 cents overshoot peaking around 12-16 ms and settling by 28-40 ms
                                    const double lm = std::min(1.0, double(leap - 3) / 6.0);
                                    const double os_st = (0.12 + 0.10 * lm) * mp;
                                    const double t_pk  = std::min(0.015, 0.14 * n.dur);
                                    const double t_set = std::min(0.036, 0.34 * n.dur);
                                    if (t_set > t_pk + 0.004) {
                                        Curve os{ { 0.0, 0.0 }, { t_pk, os_st }, { t_set, 0.0 }, { n.dur, 0.0 } };
                                        n.bend = curve_add(n.bend, os);
                                    }
                                }
                            }
                            if (n.dur >= 0.14) {
                                // Gentle vowel-body swell into ~45% of note duration, slight ease before next closure
                                const double t_mid = 0.45 * n.dur;
                                const double t_end_ease = std::min(n.dur, 0.88 * n.dur);
                                const double vol_sw = 0.055 * mp;
                                const double br_sw  = 0.045 * mp;
                                n.lanes.push_back({ Ch::Volume,     Curve{ { 0.0, -0.025 * mp }, { t_mid, vol_sw }, { t_end_ease, 0.008 * mp }, { n.dur, -0.020 * mp } } });
                                n.lanes.push_back({ Ch::Brightness, Curve{ { 0.0, -0.015 * mp }, { t_mid, br_sw  }, { t_end_ease, 0.005 * mp }, { n.dur, -0.012 * mp } } });
                            }
                        }
                    }
                }
            }

            // ---- V3.7: Expressive Japanese Phrasing Presets & Inline Lyric Shortcuts -------------------------
            // Inline lyric markers (outside {...} phoneme blocks and <...> event tags):
            //   leading '/'  -> subtle shakuri entry scoop
            //   leading '~'  -> emotional breathy onset
            //   leading '!'  -> crisp glottal catch (glottal_onset)
            //   trailing '\' -> natural phrase-end fall-off
            struct LyricShortcuts {
                bool shakuri = false;
                bool breathy_onset = false;
                bool glottal_catch = false;
                bool fall_off = false;
                std::string clean;
            };

            inline LyricShortcuts extract_lyric_shortcuts(const std::string& raw) {
                LyricShortcuts out;
                out.clean = raw;
                if (raw.empty()) return out;
                const size_t first_nb = raw.find_first_not_of(" 	");
                if (first_nb == std::string::npos) return out;
                if (raw[first_nb] == '<' || raw[first_nb] == '{') return out; // never alter event tags or phoneme blocks
                size_t a = first_nb;
                size_t b = raw.find_last_not_of(" 	") + 1;
                while (a < b) {
                    const char c = raw[a];
                    if (c == '/')      { out.shakuri = true; ++a; }
                    else if (c == '~') { out.breathy_onset = true; ++a; }
                    else if (c == '!') { out.glottal_catch = true; ++a; }
                    else break;
                }
                while (b > a && raw[b - 1] == '\\') {
                    out.fall_off = true;
                    --b;
                }
                out.clean = raw.substr(a, b - a);
                return out;
            }

            inline bool apply_note_phrasing_preset(SynthNote& n, const std::string& name, float amount = 1.f) {
                const float a = std::max(0.f, std::min(1.5f, amount));
                if (name == "shakuri") {
                    Curve c = make_ornament("shakuri", n.dur, 0.65f * a);
                    if (!c.empty()) n.bend = curve_add(n.bend, c);
                    return true;
                }
                if (name == "breathy_onset") {
                    const double span = std::min(0.13, 0.45 * n.dur);
                    n.lanes.push_back({ Ch::Breath,  Curve{ { 0.0, 0.28 * a }, { span, 0.0 }, { n.dur, 0.0 } } });
                    n.lanes.push_back({ Ch::Tension, Curve{ { 0.0, -0.14 * a }, { span, 0.0 }, { n.dur, 0.0 } } });
                    n.style.attack_sharpness = std::max(0.15f, n.style.attack_sharpness - 0.18f * std::min(1.f, a));
                    return true;
                }
                if (name == "glottal_catch") {
                    n.style.glottal_onset = std::max(n.style.glottal_onset, std::min(1.f, 0.72f * a));
                    n.style.attack_sharpness = std::min(1.f, n.style.attack_sharpness + 0.16f * std::min(1.f, a));
                    return true;
                }
                if (name == "fall_off") {
                    Curve c = make_ornament("fall", n.dur, 0.75f * a);
                    if (!c.empty()) n.bend = curve_add(n.bend, c);
                    const double tail = std::min(0.24, 0.45 * n.dur);
                    const double t0 = std::max(0.0, n.dur - tail);
                    n.lanes.push_back({ Ch::Breath,  Curve{ { 0.0, 0.0 }, { t0, 0.0 }, { n.dur, 0.20 * a } } });
                    n.lanes.push_back({ Ch::Tension, Curve{ { 0.0, 0.0 }, { t0, 0.0 }, { n.dur, -0.22 * a } } });
                    n.lanes.push_back({ Ch::Volume,  Curve{ { 0.0, 0.0 }, { t0, 0.0 }, { n.dur, -0.18 * a } } });
                    return true;
                }
                if (name == "emotional_peak") {
                    Curve c = make_ornament("shakuri", n.dur, 0.45f * a);
                    if (!c.empty()) n.bend = curve_add(n.bend, c);
                    const double t_mid = 0.45 * n.dur;
                    n.lanes.push_back({ Ch::Tension,    Curve{ { 0.0, 0.05 * a }, { t_mid, 0.24 * a }, { n.dur, 0.12 * a } } });
                    n.lanes.push_back({ Ch::Brightness, Curve{ { 0.0, 0.04 * a }, { t_mid, 0.14 * a }, { n.dur, 0.06 * a } } });
                    n.lanes.push_back({ Ch::Volume,     Curve{ { 0.0, 0.00 },     { t_mid, 0.12 * a }, { n.dur, 0.04 * a } } });
                    return true;
                }
                if (name == "whisper_tail") {
                    const double tail = std::min(0.30, 0.55 * n.dur);
                    const double t0 = std::max(0.0, n.dur - tail);
                    n.lanes.push_back({ Ch::Breath,     Curve{ { 0.0, 0.0 }, { t0, 0.0 }, { n.dur, 0.36 * a } } });
                    n.lanes.push_back({ Ch::Air,        Curve{ { 0.0, 0.0 }, { t0, 0.0 }, { n.dur, 0.25 * a } } });
                    n.lanes.push_back({ Ch::Brightness, Curve{ { 0.0, 0.0 }, { t0, 0.0 }, { n.dur, -0.20 * a } } });
                    n.lanes.push_back({ Ch::Volume,     Curve{ { 0.0, 0.0 }, { t0, 0.0 }, { n.dur, -0.22 * a } } });
                    return true;
                }
                return false;
            }

            inline bool apply_singer_phrasing_preset(Style& s, const std::string& name, float amount = 1.f) {
                const float a = clamp01(amount);
                auto mix = [&](float& field, float target) { field = field + (target - field) * a; };
                if (name == "jpop") {
                    mix(s.elision, 0.60f);
                    mix(s.phrase_shaping, 0.65f);
                    mix(s.fast_clarity, 0.70f);
                    mix(s.fricative_polish, 0.70f);
                    mix(s.body_warmth, 0.55f);
                    mix(s.open_tract, 0.68f);
                    mix(s.source_realism, 0.62f);
                    mix(s.coart_bursts, 0.68f);
                    mix(s.head_bloom, 0.70f);
                    mix(s.micro_prosody, 0.62f);
                    mix(s.reg_auto, 0.45f);
                    mix(s.scoop, 0.35f);
                    return true;
                }
                if (name == "ballad") {
                    mix(s.elision, 0.72f);
                    mix(s.phrase_shaping, 0.85f);
                    mix(s.fast_clarity, 0.45f);
                    mix(s.fricative_polish, 0.75f);
                    mix(s.body_warmth, 0.70f);
                    mix(s.open_tract, 0.72f);
                    mix(s.source_realism, 0.75f);
                    mix(s.coart_bursts, 0.60f);
                    mix(s.head_bloom, 0.75f);
                    mix(s.micro_prosody, 0.70f);
                    mix(s.reg_auto, 0.60f);
                    mix(s.portamento, 0.075f);
                    mix(s.release, 0.72f);
                    mix(s.softness, 0.14f);
                    return true;
                }
                if (name == "fast_rock" || name == "upbeat") {
                    mix(s.elision, 0.45f);
                    mix(s.phrase_shaping, 0.55f);
                    mix(s.fast_clarity, 0.90f);
                    mix(s.fricative_polish, 0.65f);
                    mix(s.body_warmth, 0.50f);
                    mix(s.open_tract, 0.65f);
                    mix(s.source_realism, 0.55f);
                    mix(s.coart_bursts, 0.78f);
                    mix(s.head_bloom, 0.65f);
                    mix(s.micro_prosody, 0.58f);
                    mix(s.reg_auto, 0.35f);
                    mix(s.attack_sharpness, 0.65f);
                    mix(s.portamento, 0.042f);
                    return true;
                }
                if (name == "intimate") {
                    mix(s.elision, 0.78f);
                    mix(s.phrase_shaping, 0.80f);
                    mix(s.fast_clarity, 0.45f);
                    mix(s.fricative_polish, 0.80f);
                    mix(s.body_warmth, 0.75f);
                    mix(s.open_tract, 0.74f);
                    mix(s.source_realism, 0.78f);
                    mix(s.coart_bursts, 0.58f);
                    mix(s.head_bloom, 0.65f);
                    mix(s.micro_prosody, 0.68f);
                    mix(s.breathiness, 0.24f);
                    mix(s.softness, 0.25f);
                    mix(s.reg_auto, 0.50f);
                    return true;
                }
                if (name == "classic_v36") {
                    mix(s.phrase_shaping, 0.f);
                    mix(s.fast_clarity, 0.f);
                    mix(s.fricative_polish, 0.f);
                    mix(s.body_warmth, 0.f);
                    mix(s.low_reg_identity, 0.f);
                    mix(s.transition_glue, 0.f);
                    mix(s.glottal_realism, 0.f);
                    mix(s.open_tract, 0.f);
                    mix(s.source_realism, 0.f);
                    mix(s.coart_bursts, 0.f);
                    mix(s.head_bloom, 0.f);
                    mix(s.micro_prosody, 0.f);
                    return true;
                }
                if (name == "classic_v37") {
                    mix(s.low_reg_identity, 0.f);
                    mix(s.transition_glue, 0.f);
                    mix(s.glottal_realism, 0.f);
                    mix(s.open_tract, 0.f);
                    mix(s.source_realism, 0.f);
                    mix(s.coart_bursts, 0.f);
                    mix(s.head_bloom, 0.f);
                    mix(s.micro_prosody, 0.f);
                    return true;
                }
                if (name == "classic_v38") {
                    mix(s.open_tract, 0.f);
                    mix(s.source_realism, 0.f);
                    mix(s.coart_bursts, 0.f);
                    mix(s.head_bloom, 0.f);
                    mix(s.micro_prosody, 0.f);
                    return true;
                }
                return false;
            }

        }
    }
}
