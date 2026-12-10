#pragma once
// Spectral HNM Baker for Yune V4:
// Renders each Japanese mora flat with Yune V3, analyzes it into compact spectral HNM frames
// (48 mel-spaced log-envelope bands + 8 band aperiodicities + voicing + RMS gain at 5 ms hop),
// and packs them into a deterministic WVB2 .wvb file.
#include "../../v4.hpp"

#include <atomic>
#include <cstdio>
#include <thread>

namespace wauvio {
    namespace vocal {
        namespace v4 {
            namespace bake {

                struct Options {
                    std::string voice = "yune";
                    int step = 4;                                          // semitones between grid pitches (spectral HNM shifts cleanly over wider intervals)
                    std::vector<float> layers = { 0.4f, 0.75f };           // dynamic velocity layers
                    std::vector<std::string> personas;                     // empty = all personas
                    uint32_t seed = 0xBA4Eu;
                    int threads = 1;
                    std::vector<std::string> lyrics;                       // empty = full default Japanese kana table
                    int sample_rate = 44100;
                    uint32_t hop_samples = 220;                            // ~5 ms at 44.1 kHz
                    uint32_t n_bins = WVB_DEFAULT_BINS;
                    uint32_t n_ap   = WVB_DEFAULT_AP;
                    double onset_tail = 0.10;                              // s of vowel kept after vowel_onset
                    double sustain    = 0.35;                              // s of steady vowel / moraic n
                    int max_pitches   = 0;                                 // > 0 caps grid pitches (fast tests)
                    std::string imprint_vowels_dir;                        // optional dir with a/i/u/e/o.wav human vowel imprints
                    float imprint_strength = 0.65f;                        // 0..1 blend of human vowel spectral residual
                    bool progress     = false;
                };

                struct Result {
                    WvbWriter writer;
                    std::vector<std::string> warnings;
                    size_t unit_count = 0;
                    size_t total_frames = 0;
                };

                inline const std::vector<std::string>& default_kana() {
                    static const std::vector<std::string> k = [] {
                        const char* tab =
                            "あ い う え お か き く け こ が ぎ ぐ げ ご さ し す せ そ ざ じ ず ぜ ぞ た ち つ て と だ ぢ づ で ど な に ぬ ね の は ひ ふ へ ほ ば び ぶ べ ぼ ぱ ぴ ぷ ぺ ぽ ま み む め も や ゆ よ ら り る れ ろ わ を ん "
                            "きゃ きゅ きょ ぎゃ ぎゅ ぎょ しゃ しゅ しょ じゃ じゅ じょ ちゃ ちゅ ちょ にゃ にゅ にょ ひゃ ひゅ ひょ びゃ びゅ びょ ぴゃ ぴゅ ぴょ みゃ みゅ みょ りゃ りゅ りょ "
                            "ふぁ ふぃ ふぇ ふぉ うぃ うぇ うぉ てぃ でぃ とぅ どぅ つぁ つぃ つぇ つぉ しぇ じぇ ちぇ ゔぁ ゔぃ ゔ ゔぇ ゔぉ";
                        std::vector<std::string> v;
                        std::string cur;
                        for (const char* p = tab;; ++p) {
                            if (*p == ' ' || *p == 0) {
                                if (!cur.empty()) v.push_back(cur);
                                cur.clear();
                                if (!*p) break;
                            } else cur += *p;
                        }
                        return v;
                    }();
                    return k;
                }

                inline const char* vowel_kana(int v) { static const char* k[5] = { "あ", "い", "う", "え", "お" }; return k[v]; }
                inline v3::Style flat_look(const v3::Style& look) {
                    v3::Style s = look;
                    s.vibrato_depth = 0.f; s.scoop = 0.f; s.exit_fall = 0.f;
                    s.drift = 0.f; s.micro = 0.f; s.overshoot = 0.f; s.natural = 0.f;
                    return s;
                }

                inline bool bake(const Options& opt, Result& res, std::string* err = nullptr) {
                    auto fail = [&](const std::string& m) { if (err) *err = m; return false; };
                    v3::VoiceProfile prof;
                    if (!v3::make_voice(opt.voice, prof, err)) return false;
                    if (opt.step < 1 || opt.step > 12) return fail("step must be 1..12");
                    if (opt.layers.empty() || opt.layers.size() > WVB_MAX_LAYERS) return fail("1..8 layers required");

                    std::vector<float> layers = opt.layers;
                    std::sort(layers.begin(), layers.end());
                    const auto all_p = prof.personas.names();
                    if (all_p.empty()) return fail("profile has no personas");

                    std::vector<int> pidx;
                    if (opt.personas.empty()) {
                        for (size_t i = 0; i < all_p.size(); ++i) pidx.push_back(int(i));
                    } else {
                        for (const std::string& n : opt.personas) {
                            auto it = std::find(all_p.begin(), all_p.end(), n);
                            if (it == all_p.end()) return fail("unknown persona " + n);
                            pidx.push_back(int(it - all_p.begin()));
                        }
                    }

                    std::vector<v3::Style> looks;
                    for (const std::string& n : all_p) {
                        v3::Style s = prof.style;
                        v3::apply_persona(prof.personas, s, n, 1.f);
                        looks.push_back(s);
                    }

                    const int sr = opt.sample_rate > 0 ? opt.sample_rate : global_config().sample_rate;
                    const int grid_low = prof.model.range_low;
                    int grid_n = (prof.model.range_high - grid_low) / opt.step + 1;
                    if (opt.max_pitches > 0) grid_n = std::min(grid_n, opt.max_pitches);

                    enum Kind { ONSET = 0, VOWEL = 1, NASAL = 2 };
                    struct Task { Kind kind; std::string lyric; int persona, layer, midi; };

                    // Optional human-vowel spectral imprint: load a/i/u/e/o.wav (or あ/い/う/え/お.wav),
                    // compute smooth vocal-tract residual (log|Human| - log|V3|, zero-meaned, clamped +-6 dB).
                    std::vector<float> vowel_imprint[5];
                    if (!opt.imprint_vowels_dir.empty()) {
                        static const char* lat[5] = { "a", "i", "u", "e", "o" };
                        for (int v = 0; v < 5; ++v) {
                            std::vector<float> hwav; uint32_t hsr = 0;
                            const std::string p1 = opt.imprint_vowels_dir + "/" + lat[v] + ".wav";
                            const std::string p2 = opt.imprint_vowels_dir + "/" + vowel_kana(v) + ".wav";
                            if (!read_wav_mono(p1, hwav, hsr) && !read_wav_mono(p2, hwav, hsr)) continue;
                            const auto h_env = compute_smooth_mel_envelope(hwav, hsr, opt.n_bins);
                            // Reference V3 vowel at mid-range (MIDI 64)
                            v3::Singer sref(prof); sref.style() = flat_look(looks[0]);
                            sref.natural(0.f); sref.auto_expression(false); sref.seed(opt.seed);
                            sref.note_sec(64, 0.8, vowel_kana(v), layers[layers.size() / 2]);
                            const auto v_env = compute_smooth_mel_envelope(sref.render(sr), uint32_t(sr), opt.n_bins);
                            vowel_imprint[v].resize(opt.n_bins, 0.f);
                            double mean = 0.0;
                            for (uint32_t b = 0; b < opt.n_bins; ++b) {
                                const float d = std::max(-0.69f, std::min(0.69f, (h_env[b] - v_env[b]) * opt.imprint_strength));
                                vowel_imprint[v][b] = d;
                                mean += double(d);
                            }
                            mean /= double(opt.n_bins);
                            for (uint32_t b = 0; b < opt.n_bins; ++b) vowel_imprint[v][b] -= float(mean);
                        }
                    }

                    // Deduplicate morae by V3's own mora_key
                    const auto& lyr = opt.lyrics.empty() ? default_kana() : opt.lyrics;
                    std::vector<std::pair<std::string, bool>> morae;
                    std::vector<uint16_t> seen_keys;
                    for (const std::string& L : lyr) {
                        v3::Singer s(prof); s.natural(0.f); s.auto_expression(false); s.note_sec(grid_low, 0.5, L, layers[0]);
                        const std::vector<v3::SynthNote> ns(s.notes().begin(), s.notes().end());
                        const auto evs = v3::build_events(ns);
                        if (evs.empty()) continue;
                        const auto& e = evs[0];
                        if (e.sm.surf == v3::Surf::GEM) continue;
                        const uint16_t key = make_mora_key(int(e.sm.surf), int(e.v), e.sm.palatal, e.sm.labial);
                        if (std::find(seen_keys.begin(), seen_keys.end(), key) != seen_keys.end()) continue;
                        seen_keys.push_back(key);
                        morae.push_back({ L, e.sm.surf == v3::Surf::MORAIC_N });
                    }

                    std::vector<Task> tasks;
                    for (int pi : pidx) {
                        for (int ly = 0; ly < int(layers.size()); ++ly) {
                            for (int k = 0; k < grid_n; ++k) {
                                const int midi = grid_low + k * opt.step;
                                for (const auto& m : morae)
                                    tasks.push_back({ m.second ? NASAL : ONSET, m.first, pi, ly, midi });
                                for (int v = 0; v < 5; ++v)
                                    tasks.push_back({ VOWEL, vowel_kana(v), pi, ly, midi });
                            }
                        }
                    }

                    std::vector<UnitSpec> built(tasks.size());
                    std::vector<char> ok_flag(tasks.size(), 0);
                    std::atomic<size_t> next_idx(0), done_cnt(0);

                    auto worker = [&] {
                        for (;;) {
                            const size_t i = next_idx.fetch_add(1);
                            if (i >= tasks.size()) break;
                            const Task& t = tasks[i];

                            v3::Singer s;
                            s.set_profile(prof);
                            s.style() = flat_look(looks[size_t(t.persona)]);
                            s.natural(0.f);
                            s.auto_expression(false);
                            s.seed(opt.seed);
                            const float vel = layers[size_t(t.layer)];
                            s.rest_sec(0.25);
                            size_t ti = 0;
                            if (t.kind == NASAL) { s.note_sec(t.midi, 0.25, "あ", vel); ti = 1; }
                            s.note_sec(t.midi, t.kind == VOWEL ? 0.9 : 0.6, t.lyric, vel);

                            const Buffer b = s.render(sr);
                            const std::vector<v3::SynthNote> ns(s.notes().begin(), s.notes().end());
                            const auto evs = v3::build_events(ns);
                            if (ti >= evs.size()) continue;
                            const auto& ev = evs[ti];
                            const double t0 = ev.t0;

                            double start_s = t0, end_s = t0 + opt.onset_tail;
                            if (t.kind == ONSET) {
                                const v3::KeyTrack kt = s.key_track(sr);
                                double tc = t0;
                                for (double tt = 0.0; tt < t0; tt += 0.001) {
                                    const v3::PV pv = kt.at(tt);
                                    if (std::max({ pv[v3::AMP], pv[v3::FRIC], pv[v3::ASP] }) > 0.002f) { tc = tt; break; }
                                }
                                const double lead = std::max(0.0, t0 - tc) + 0.005;
                                start_s = std::max(0.0, t0 - lead);
                                end_s = t0 + opt.onset_tail;
                            } else if (t.kind == VOWEL) {
                                start_s = t0 + 0.25;
                                end_s = start_s + opt.sustain;
                            } else {
                                start_s = t0;
                                end_s = t0 + opt.sustain;
                            }

                            const size_t i0 = size_t(std::llround(start_s * sr));
                            const size_t i1 = std::min(b.size(), size_t(std::llround(end_s * sr)));
                            if (i1 <= i0 + opt.hop_samples) continue;

                            std::vector<float> clip(b.begin() + std::ptrdiff_t(i0), b.begin() + std::ptrdiff_t(i1));
                            const double f0 = midi_to_hz(t.midi);
                            std::vector<SpecFrame> raw_frames = analyze_unit(clip, uint32_t(sr), opt.hop_samples, f0, opt.n_bins, opt.n_ap);
                            if (raw_frames.empty()) continue;
                            // Store spectral-detail residual relative to V3 core (0 dB neutral when baked from V3;
                            // captures true human spectral-color imprint when baked from real human recordings).
                            std::vector<SpecFrame> frames = make_residual_frames(raw_frames, raw_frames);
                            const int vi = int(ev.v);
                            if (vi >= 0 && vi < 5 && !vowel_imprint[vi].empty()) {
                                for (auto& fr : frames) {
                                    if (fr.voicing < 0.3f) continue;
                                    for (uint32_t b = 0; b < opt.n_bins; ++b)
                                        fr.env[b] = vowel_imprint[vi][b] * fr.voicing;
                                }
                            }

                            UnitSpec u;
                            u.type = t.kind == ONSET ? UT_CV_ONSET : (t.kind == VOWEL ? UT_STEADY_VOWEL : UT_N_TSU);
                            u.layer = uint8_t(t.layer);
                            u.persona = uint8_t(t.persona);
                            u.surf = uint8_t(int(ev.sm.surf));
                            u.vowel = uint8_t(int(ev.v));
                            u.palatal = ev.sm.palatal;
                            u.labial = ev.sm.labial;
                            u.mora_key = make_mora_key(u.surf, u.vowel, u.palatal, u.labial);
                            u.midi = int16_t(t.midi);
                            u.f0_hz = float(f0);
                            u.seed = opt.seed;

                            double a2 = 0.0;
                            for (float x : clip) a2 += double(x) * x;
                            u.rms = float(std::sqrt(a2 / double(clip.size())));

                            if (t.kind == ONSET) {
                                u.flags = UF_PHRASE_INITIAL;
                                u.vowel_onset_frame = uint32_t(std::min<size_t>(frames.size() - 1, size_t(std::llround((t0 - start_s) * sr / double(opt.hop_samples)))));
                            } else {
                                u.vowel_onset_frame = 0;
                                if (frames.size() >= 10) {
                                    u.flags = UF_LOOPABLE;
                                    u.loop_start_frame = uint32_t(frames.size() / 5);
                                    u.loop_end_frame   = uint32_t(frames.size() * 4 / 5);
                                }
                            }
                            u.frames = std::move(frames);
                            built[i] = std::move(u);
                            ok_flag[i] = 1;

                            if (opt.progress) {
                                const size_t d = ++done_cnt;
                                if (d % 100 == 0 || d == tasks.size())
                                    std::fprintf(stderr, "baked %zu / %zu units\n", d, tasks.size());
                            }
                        }
                    };

                    const int nt = std::max(1, opt.threads);
                    std::vector<std::thread> th;
                    for (int k = 1; k < nt; ++k) th.emplace_back(worker);
                    worker();
                    for (auto& t : th) t.join();

                    WvbWriter& w = res.writer;
                    w.sample_rate = uint32_t(sr);
                    w.hop_samples = opt.hop_samples;
                    w.n_bins = opt.n_bins;
                    w.n_ap   = opt.n_ap;
                    w.layer_count = uint32_t(layers.size());
                    for (size_t k = 0; k < layers.size(); ++k) w.layer_vel[k] = layers[k];
                    w.grid_low_midi = int16_t(grid_low);
                    w.grid_step_cents = uint16_t(opt.step * 100);
                    w.grid_count = uint16_t(grid_n);
                    w.set_profile(prof);
                    w.honor_v4_defaults();

                    uint32_t uid = 1;
                    for (size_t i = 0; i < tasks.size(); ++i) {
                        if (!ok_flag[i]) continue;
                        built[i].id = uid++;
                        res.total_frames += built[i].frames.size();
                        w.add_unit(std::move(built[i]));
                        ++res.unit_count;
                    }
                    if (w.unit_count() == 0) return fail("no units baked");
                    return true;
                }

            }
        }
    }
}
