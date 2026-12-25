#pragma once

#include "parser.hpp"
#include "../ext.hpp"
#include "../fx.hpp"
#include "../stream/stems.hpp"

#ifndef WAUVIO_SCORE_NO_SF2
#  include "../sf2.hpp"
#endif

#ifndef WAUVIO_SCORE_NO_SFX
#  include "../sfx.hpp"
#  include "../sfx/scenes/scene.hpp"
#endif

#ifndef WAUVIO_SCORE_NO_VOCAL
#  include "../vocal/v3_fx.hpp"
#endif

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <memory>
#include <stdexcept>
#include <string>
#include <tuple>
#include <unordered_map>
#include <vector>

namespace wauvio {
    namespace score {

        struct ScoreRenderOptions {
            int   sample_rate    = 0;     ///< 0 = global_config().sample_rate
            bool  normalize      = true;  ///< normalize if no mastering preset is specified
            float normalize_peak = 0.92f;
        };

        namespace render_detail {

            inline std::string resolve_relative_path(const std::string& p, const std::string& base_dir) {
                if (p.empty() || base_dir.empty()) return p;
                std::filesystem::path fp(p);
                if (fp.is_absolute() || std::filesystem::exists(fp)) return p;
                std::filesystem::path rel = std::filesystem::path(base_dir) / fp;
                if (std::filesystem::exists(rel)) return rel.string();
                return p;
            }

            /// The limiter of music::Arrangement as an effect.
            class SoftLimit : public wauvio::fx::Effect {
            public:
                float ceiling = 0.92f;
                std::string name() const override { return "SoftLimit"; }
                void reset() override {}
                using Effect::process;
                void process(float* L, float* R, size_t n) override {
                    for (size_t i = 0; i < n; ++i) {
                        L[i] = wauvio::fx::basic::distortion::soft_limit(L[i], ceiling);
                        R[i] = wauvio::fx::basic::distortion::soft_limit(R[i], ceiling);
                    }
                }
            };

            /// Knows the names listed in the parser's is_known_fx(); others are skipped.
            inline void append_fx_specs(wauvio::fx::Chain& chain, const std::vector<FxSpec>& specs, double score_bpm = 120.0) {
                using namespace wauvio::fx;
                for (const auto& s : specs) {
                    const std::string& n = s.name;
                    if (n == "reverb" || n == "rev") {
                        auto& e = chain.add<FdnReverb>();
                        e.decay_s     = std::max(0.1, s.get("decay", 0, 1.8));
                        e.mix         = std::clamp(s.get("mix", 1, 0.25), 0.0, 1.0);
                        e.size        = std::clamp(s.get("size", 2, 1.0), 0.3, 2.0);
                        e.damping_hz  = std::clamp(s.get("damp", 3, 6000.0), 500.0, 18000.0);
                        e.predelay_ms = std::max(0.0, s.get("predelay", 4, 10.0));
                    } else if (n == "room") {
                        auto& e = chain.add<basic::Reverb>();
                        e.room_size = static_cast<float>(std::clamp(s.get("size", 0, 0.5), 0.0, 0.98));
                        e.wet       = static_cast<float>(std::clamp(s.get("mix", 1, 0.2), 0.0, 1.0));
                        e.damping   = static_cast<float>(std::clamp(s.get("damp", 2, 0.5), 0.0, 1.0));
                    } else if (n == "softlimit") {
                        chain.add<SoftLimit>().ceiling = static_cast<float>(std::clamp(s.get("ceiling", 0, 0.92), 0.05, 1.0));
                    } else if (n == "delay" || n == "echo") {
                        auto& e = chain.add<StereoDelay>();
                        e.time_ms   = std::max(5.0, s.get("ms", 0, s.get("time", 0, 250.0)));
                        e.feedback  = std::clamp(s.get("fb", 1, s.get("feedback", 1, 0.35)), 0.0, 0.92);
                        e.mix       = std::clamp(s.get("mix", 2, 0.25), 0.0, 1.0);
                        e.ping_pong = s.get("pingpong", 3, 1.0) > 0.5;
                    } else if (n == "syncdelay" || n == "tempo_delay") {
                        auto& e = chain.add<TempoSyncDelay>();
                        e.bpm         = s.get("bpm", 99, score_bpm);
                        e.left_beats  = std::max(0.0625, s.get("left", 0, s.get("div", 0, 0.75)));
                        e.right_beats = std::max(0.0625, s.get("right", 1, 0.5));
                        e.feedback    = std::clamp(s.get("fb", 2, 0.38), 0.0, 0.92);
                        e.mix         = std::clamp(s.get("mix", 3, 0.28), 0.0, 1.0);
                        e.ping_pong   = s.get("pingpong", 99, 1.0) > 0.5;
                    } else if (n == "duck" || n == "pump" || n == "sidechain_duck") {
                        auto& e = chain.add<SidechainDuck>();
                        e.bpm            = s.get("bpm", 99, score_bpm);
                        e.depth_db       = std::max(0.0, s.get("depth", 0, 14.0));
                        e.division_beats = std::max(0.0625, s.get("div", 1, 1.0));
                        e.release_ms     = std::max(10.0, s.get("rel", 2, s.get("release", 2, 180.0)));
                        e.attack_ms      = std::max(0.5, s.get("attack", 99, 4.0));
                        e.hold_ms        = std::max(0.0, s.get("hold", 99, 15.0));
                        e.mix            = std::clamp(s.get("mix", 99, 1.0), 0.0, 1.0);
                    } else if (n == "syncmod" || n == "autofilt" || n == "syncgate" || n == "synctrem" || n == "syncpan") {
                        auto& e = chain.add<TempoSyncMod>();
                        e.bpm = s.get("bpm", 99, score_bpm);
                        if (n == "autofilt")      e.mode = TempoSyncMod::Mode::AutoFilterLP;
                        else if (n == "syncgate") e.mode = TempoSyncMod::Mode::Gate;
                        else if (n == "syncpan")  e.mode = TempoSyncMod::Mode::AutoPan;
                        else {
                            const std::string ms = detail::lower_ascii(s.get_str("mode", "tremolo"));
                            if (ms == "autopan" || ms == "pan") e.mode = TempoSyncMod::Mode::AutoPan;
                            else if (ms == "lp" || ms == "filter" || ms == "autofilter") e.mode = TempoSyncMod::Mode::AutoFilterLP;
                            else if (ms == "bp") e.mode = TempoSyncMod::Mode::AutoFilterBP;
                            else if (ms == "gate") e.mode = TempoSyncMod::Mode::Gate;
                            else e.mode = TempoSyncMod::Mode::Tremolo;
                        }
                        e.division_beats = std::max(0.0625, s.get("div", 0, 0.5));
                        e.depth          = std::clamp(s.get("depth", 1, 0.7), 0.0, 1.0);
                        e.base_cutoff_hz = std::max(40.0, s.get("cutoff", 99, 500.0));
                        e.sweep_hz       = std::max(50.0, s.get("sweep", 99, 2600.0));
                        e.resonance      = std::clamp(s.get("q", 99, 2.0), 0.3, 12.0);
                        e.mix            = std::clamp(s.get("mix", 2, 1.0), 0.0, 1.0);
                    } else if (n == "chorus") {
                        auto& e = chain.add<StereoChorus>();
                        e.rate_hz  = std::max(0.05, s.get("rate", 0, 0.6));
                        e.depth_ms = std::max(0.1, s.get("depth", 1, 2.0));
                        e.mix      = std::clamp(s.get("mix", 2, 0.35), 0.0, 1.0);
                    } else if (n == "eq") {
                        auto& e = chain.add<EQ>();
                        const double hp = s.get("hp", 99, 0.0);
                        const double lp = s.get("lp", 99, 0.0);
                        const double lo = s.get("low", 0, 0.0);
                        const double md = s.get("mid", 1, 0.0);
                        const double hi = s.get("high", 2, 0.0);
                        if (hp > 20.0) e.highpass(hp, 12);
                        if (lp > 100.0) e.lowpass(lp, 12);
                        if (std::fabs(lo) > 0.01) e.low_shelf(s.get("low_hz", 99, 120.0), lo);
                        if (std::fabs(md) > 0.01) e.peak(s.get("mid_hz", 99, 1000.0), md, s.get("q", 99, 1.0));
                        if (std::fabs(hi) > 0.01) e.high_shelf(s.get("high_hz", 99, 7500.0), hi);
                    } else if (n == "comp" || n == "compressor") {
                        auto& e = chain.add<Compressor>();
                        e.threshold_db = s.get("th", 0, s.get("threshold", 0, -18.0));
                        e.ratio        = std::max(1.0, s.get("ratio", 1, 4.0));
                        e.attack_ms    = std::max(0.5, s.get("attack", 2, 10.0));
                        e.release_ms   = std::max(10.0, s.get("release", 3, 120.0));
                        e.makeup_db    = s.get("makeup", 4, 0.0);
                        e.mix          = std::clamp(s.get("mix", 5, 1.0), 0.0, 1.0);
                    } else if (n == "limiter" || n == "lim") {
                        auto& e = chain.add<Limiter>();
                        e.ceiling_db    = s.get("ceiling", 0, -1.0);
                        e.input_gain_db = s.get("gain", 1, 0.0);
                        e.release_ms    = std::max(10.0, s.get("release", 2, 80.0));
                    } else if (n == "gate") {
                        auto& e = chain.add<Gate>();
                        e.threshold_db = s.get("th", 0, -40.0);
                        e.range_db     = s.get("range", 1, -60.0);
                    } else if (n == "sat" || n == "saturator" || n == "drive") {
                        auto& e = chain.add<Saturator>();
                        e.drive_db = s.get("drive", 0, 6.0);
                        e.mix      = std::clamp(s.get("mix", 1, 0.6), 0.0, 1.0);
                    } else if (n == "crush" || n == "bitcrusher") {
                        auto& e = chain.add<Bitcrusher>();
                        e.bits       = std::max(2.0, s.get("bits", 0, 8.0));
                        e.downsample = std::max(1.0, s.get("down", 1, 2.0));
                        e.mix        = std::clamp(s.get("mix", 2, 1.0), 0.0, 1.0);
                    } else if (n == "trem" || n == "tremolo") {
                        auto& e = chain.add<Tremolo>();
                        e.rate_hz = std::max(0.1, s.get("rate", 0, 5.0));
                        e.depth   = std::clamp(s.get("depth", 1, 0.5), 0.0, 1.0);
                    } else if (n == "autopan") {
                        auto& e = chain.add<AutoPan>();
                        e.rate_hz = std::max(0.05, s.get("rate", 0, 1.0));
                        e.depth   = std::clamp(s.get("depth", 1, 0.6), 0.0, 1.0);
                    } else if (n == "width" || n == "imager") {
                        auto& e = chain.add<StereoImager>();
                        e.width         = std::clamp(s.get("width", 0, 1.25), 0.0, 2.5);
                        e.mono_below_hz = std::max(0.0, s.get("mono_below", 1, 120.0));
                    } else if (n == "utility" || n == "gain") {
                        auto& e = chain.add<Utility>();
                        e.gain_db = s.get("db", 0, s.get("gain", 0, 0.0));
                        e.pan     = std::clamp(s.get("pan", 1, 0.0), -1.0, 1.0);
                    } else if (n == "tape") {
                        auto& e = chain.add<Tape>();
                        e.wow_cents     = std::clamp(s.get("wow", 0, 7.0), 0.0, 100.0);
                        e.flutter_cents = std::clamp(s.get("flutter", 1, 2.5), 0.0, 100.0);
                        e.drive_db      = s.get("drive", 2, 8.0);
                        e.tone_hz       = std::max(500.0, s.get("tone", 3, 11000.0));
                        e.hiss_db       = std::min(-20.0, s.get("hiss", 4, -62.0));
                        e.dropouts      = std::clamp(s.get("dropouts", 99, 0.0), 0.0, 1.0);
                        e.mix           = std::clamp(s.get("mix", 99, 1.0), 0.0, 1.0);
                    } else if (n == "vinyl") {
                        auto& e = chain.add<Vinyl>();
                        e.crackle    = std::clamp(s.get("crackle", 0, 0.4), 0.0, 1.0);
                        e.pops       = std::clamp(s.get("pops", 1, 0.3), 0.0, 1.0);
                        e.warp_cents = std::clamp(s.get("warp", 2, 4.0), 0.0, 100.0);
                        e.tone_hz    = std::max(500.0, s.get("tone", 3, 9000.0));
                        e.noise_db   = std::min(-20.0, s.get("noise", 4, -54.0));
                        e.scratch    = std::clamp(s.get("scratch", 99, 0.0), 0.0, 1.0);
                        e.width      = std::clamp(s.get("width", 99, 0.7), 0.0, 2.0);
                    } else if (n == "shimmer") {
                        auto& e = chain.add<ShimmerReverb>();
                        e.shimmer   = std::clamp(s.get("amount", 0, 0.5), 0.0, 1.0);
                        e.mix       = std::clamp(s.get("mix", 1, 0.35), 0.0, 1.0);
                        e.decay_s   = std::max(0.1, s.get("decay", 2, 5.0));
                        e.octaves   = static_cast<int>(std::lround(std::clamp(s.get("octaves", 3, 1.0), -2.0, 2.0)));
                        e.tone_hz   = std::max(500.0, s.get("tone", 99, 6500.0));
                    } else if (n == "deess" || n == "deesser") {
                        auto& e = chain.add<DeEsser>();
                        e.amount_db    = std::max(0.0, s.get("amount", 0, 8.0));
                        e.freq_hz      = std::max(1000.0, s.get("freq", 1, 5000.0));
                        e.threshold_db = s.get("th", 2, s.get("threshold", 2, -12.0));
                    } else if (n == "transient") {
                        auto& e = chain.add<TransientShaper>();
                        e.attack_db  = s.get("attack", 0, 6.0);
                        e.sustain_db = s.get("sustain", 1, 0.0);
                        e.speed_ms   = s.get("speed", 2, 20.0);
                        e.mix        = std::clamp(s.get("mix", 99, 1.0), 0.0, 1.0);
                    }
                }
            }

            inline void apply_automation_lanes(StereoBuffer& buf,
                                               const std::vector<AutomationLane>& lanes,
                                               const Score& sc, int sr) {
                if (lanes.empty() || buf.empty()) return;
                const size_t n = buf.size();
                const double inv_sr = 1.0 / static_cast<double>(std::max(1, sr));

                for (const auto& lane : lanes) {
                    if (lane.points.empty()) continue;
                    const std::string& tgt = lane.target;
                    if (tgt == "gain" || tgt == "vol" || tgt == "volume" || tgt == "master.gain") {
                        for (size_t i = 0; i < n; ++i) {
                            const double b = sc.seconds_to_beat(static_cast<double>(i) * inv_sr);
                            const float g = static_cast<float>(std::max(0.0, lane.evaluate(b)));
                            buf.L[i] *= g;
                            buf.R[i] *= g;
                        }
                    } else if (tgt == "pan") {
                        for (size_t i = 0; i < n; ++i) {
                            const double b = sc.seconds_to_beat(static_cast<double>(i) * inv_sr);
                            const double p = std::clamp(lane.evaluate(b), -1.0, 1.0);
                            const double ang = (p + 1.0) * 0.25 * PI;
                            buf.L[i] *= static_cast<float>(std::cos(ang) * 1.41421356);
                            buf.R[i] *= static_cast<float>(std::sin(ang) * 1.41421356);
                        }
                    } else if (tgt == "cutoff" || tgt == "lowpass" || tgt == "lp" || tgt == "filter.cutoff" || tgt == "master.cutoff") {
                        wauvio::fx::Biquad fl, fr;
                        for (size_t i = 0; i < n; ++i) {
                            if ((i & 31) == 0) {
                                const double b  = sc.seconds_to_beat(static_cast<double>(i) * inv_sr);
                                const double fc = std::clamp(lane.evaluate(b), 30.0, sr * 0.45);
                                const auto c = wauvio::fx::design_biquad(wauvio::fx::FilterType::LowPass, sr, fc, 0.85);
                                fl.set(c); fr.set(c);
                            }
                            buf.L[i] = fl.tick(buf.L[i]);
                            buf.R[i] = fr.tick(buf.R[i]);
                        }
                        buf.sub_flags = static_cast<uint8_t>(buf.sub_flags | SUB_FX);
                    } else if (tgt == "highpass" || tgt == "hp" || tgt == "filter.hp") {
                        wauvio::fx::Biquad fl, fr;
                        for (size_t i = 0; i < n; ++i) {
                            if ((i & 31) == 0) {
                                const double b  = sc.seconds_to_beat(static_cast<double>(i) * inv_sr);
                                const double fc = std::clamp(lane.evaluate(b), 20.0, sr * 0.45);
                                const auto c = wauvio::fx::design_biquad(wauvio::fx::FilterType::HighPass, sr, fc, 0.7071);
                                fl.set(c); fr.set(c);
                            }
                            buf.L[i] = fl.tick(buf.L[i]);
                            buf.R[i] = fr.tick(buf.R[i]);
                        }
                        buf.sub_flags = static_cast<uint8_t>(buf.sub_flags | SUB_FX);
                    }
                }
            }

            inline bool parse_master_preset(const std::string& name, wauvio::fx::MasterPreset& out) {
                using P = wauvio::fx::MasterPreset;
                const std::string s = detail::lower_ascii(name);
                if (s == "clean" || s == "streaming") { out = P::Clean; return true; }
                if (s == "warm")                      { out = P::Warm; return true; }
                if (s == "club")                      { out = P::Club; return true; }
                if (s == "loud")                      { out = P::Loud; return true; }
                if (s == "gentle")                    { out = P::Gentle; return true; }
                if (s == "lofi" || s == "lo-fi")      { out = P::LoFi; return true; }
                return false;
            }

            inline void apply_pan_inplace(StereoBuffer& sb, float pan) {
                if (std::fabs(pan) < 1e-4f) return;
                const double norm = (std::clamp(static_cast<double>(pan), -1.0, 1.0) + 1.0) * 0.5;
                const float gl = static_cast<float>(std::cos(norm * PI * 0.5) * 1.41421356);
                const float gr = static_cast<float>(std::sin(norm * PI * 0.5) * 1.41421356);
                for (size_t i = 0; i < sb.size(); ++i) {
                    sb.L[i] *= gl;
                    sb.R[i] *= gr;
                }
            }

#ifndef WAUVIO_SCORE_NO_SF2
            /// SoundFonts already read for this render, by path. They are large and often shared by tracks.
            using SoundFontCache = std::unordered_map<std::string, std::shared_ptr<wauvio::sf2::SoundFont>>;
#else
            struct SoundFontCache {};
#endif

            inline StereoBuffer render_instrument_track(const TrackDef& tr, const Score& sc, int sr, SoundFontCache* fonts = nullptr) {
                wauvio::music::InstrumentPtr inst;

                // 1) WAV Sampler / Loop Slicer source
                if (!tr.sampler_path.empty()) {
                    const std::string resolved = resolve_relative_path(tr.sampler_path, sc.base_dir);
                    auto smp = std::make_shared<wauvio::music::SamplerInstrument>(
                        wauvio::music::SamplerInstrument::from_wav(resolved, tr.sampler_root_midi, tr.name));
                    if (tr.sampler_reverse) smp->reverse();
                    if (tr.sampler_slice_mode == "equal" && tr.sampler_slices > 0) {
                        smp->slice_equal(tr.sampler_slices, tr.sampler_slice_base_midi);
                    } else if (tr.sampler_slice_mode == "onsets") {
                        smp->slice_by_onsets(tr.sampler_slice_base_midi);
                    }
                    inst = smp;
                }

                // 2) SoundFont (.sf2) source
                if (!inst && !tr.sf2_path.empty()) {
#ifndef WAUVIO_SCORE_NO_SF2
                    const std::string resolved = resolve_relative_path(tr.sf2_path, sc.base_dir);
                    SoundFontCache local;
                    auto& sf = (fonts ? *fonts : local)[resolved];
                    if (!sf) sf = std::make_shared<wauvio::sf2::SoundFont>(resolved);
                    inst = sf->create_instrument(tr.sf2_bank, 0, tr.sf2_program);
                    if (!inst) {
                        throw ScoreError("wscore: SF2 '" + tr.sf2_path + "' has no preset bank=" +
                                         std::to_string(tr.sf2_bank) + " program=" + std::to_string(tr.sf2_program));
                    }
#else
                    (void)fonts;
                    throw ScoreError("wscore: SF2 track '" + tr.name + "' disabled by WAUVIO_SCORE_NO_SF2");
#endif
                }

                // 3) Registry / .winst lookup
                if (!inst) {
#ifndef WAUVIO_NO_BUILTIN_INSTRUMENTS
                    auto& reg = wauvio::instruments::ensure_builtin_instruments_registered();
#else
                    auto& reg = wauvio::instruments::registry();
#endif
                    inst = reg.create_instrument(tr.source);
                    if (!inst) {
                        const std::string resolved = resolve_relative_path(tr.source, sc.base_dir);
                        if (wauvio::music::winst::is_winst_path(resolved)) {
                            wauvio::music::winst::WinstPreset wp;
                            std::string werr;
                            if (!wauvio::music::winst::load(resolved, wp, &werr))
                                throw ScoreError("wscore: failed to load .winst '" + tr.source + "': " + werr);
                            inst = wauvio::music::winst::instantiate(wp);
                        } else {
                            inst = reg.create_instrument(resolved);
                        }
                    }
                }
                if (!inst) {
                    throw ScoreError("wscore: unknown instrument '" + tr.source + "' on track '" + tr.name + "'");
                }

                // Apply optional score-level genre styling (built-in name or external .wgp file)
                if (!sc.genre.empty() && tr.genre_style) {
                    wauvio::music::genre::GenrePresetPtr gp = wauvio::music::genre::find(sc.genre);
                    if (!gp) {
                        const std::string gpath = resolve_relative_path(sc.genre, sc.base_dir);
                        if (wauvio::music::genre::wgp::is_wgp_path(gpath)) {
                            gp = wauvio::music::genre::wgp::load_ptr(gpath);
                        }
                    }
                    if (gp) {
                        gp = wauvio::music::genre::scaled(gp, sc.genre_strength);
                        const auto role = (detail::lower_ascii(tr.name).find("bass") != std::string::npos)
                            ? wauvio::music::genre::Role::Bass
                            : wauvio::music::genre::Role::Melodic;
                        wauvio::music::genre::style_instrument(*inst, *gp, role);
                    }
                }

                wauvio::seq::MasterBus bus(sr);

                uint32_t take = 0;
                for (const Score::Played& p : sc.performance(tr)) {
                    const NoteEvent& ev = tr.events[p.event];
                    ++take;
                    const double dur_sec = std::max(0.01, p.off - p.on);

                    StereoBuffer nb;
                    if (p.midi_notes.size() > 1) {
                        wauvio::music::Chord ch(p.midi_notes, dur_sec, p.dynamics, p.articulation);
                        ch.take = take;
                        ch.strikes = p.strikes;
                        nb = inst->play_chord(ch, sr).audio;
                        if (p.expression != 1.0) apply_gain(nb, static_cast<float>(p.expression));
                    } else {
                        wauvio::music::Note n(p.midi_notes[0], dur_sec, p.dynamics, p.articulation, ev.pan);
                        n.expression = p.expression;
                        if (ev.glide_from_midi >= 0) {
                            n.glide_from_midi = ev.glide_from_midi;
                            n.glide_time      = ev.glide_time_sec;
                        }
                        n.take = take;
                        nb = inst->play(n, sr).audio;
                    }
                    bus.schedule(std::move(nb), p.on, 1.0f);
                }

                StereoBuffer out = bus.mix_stereo();
                apply_pan_inplace(out, tr.pan);
                apply_automation_lanes(out, tr.automation, sc, sr);
                out.provenance = static_cast<uint8_t>(out.provenance | PROVENANCE_USER);
                return out;
            }

            inline StereoBuffer render_drums_track(const TrackDef& tr, const Score& sc, int sr) {
#ifndef WAUVIO_NO_BUILTIN_INSTRUMENTS
                auto& reg = wauvio::instruments::ensure_builtin_instruments_registered();
#else
                auto& reg = wauvio::instruments::registry();
#endif
                auto kit = reg.create_drum_kit(tr.source);
                if (!kit) {
                    throw ScoreError("wscore: unknown drum kit '" + tr.source + "' on drums track '" + tr.name + "'");
                }

                wauvio::seq::MasterBus bus(sr);

                uint32_t take = 0;
                for (const Score::Played& p : sc.performance(tr)) {
                    ++take;
                    const double hit_dur = std::max(0.35, p.off - p.on);
                    for (int m : p.midi_notes) {
                        StereoBuffer nb = kit->play(m, p.dynamics, hit_dur, sr, take).audio;
                        if (p.expression != 1.0) apply_gain(nb, static_cast<float>(p.expression));
                        const auto level = tr.drum_levels.find(m);
                        bus.schedule(std::move(nb), p.on, level == tr.drum_levels.end() ? 1.0f : level->second);
                    }
                }

                StereoBuffer out = bus.mix_stereo();
                apply_pan_inplace(out, tr.pan);
                apply_automation_lanes(out, tr.automation, sc, sr);
                out.provenance = static_cast<uint8_t>(out.provenance | PROVENANCE_USER);
                return out;
            }

#ifndef WAUVIO_SCORE_NO_VOCAL
            inline StereoBuffer render_vocal_track(const TrackDef& tr, const Score& sc, int sr) {
                using namespace wauvio::vocal::v3;
                VoiceProfile prof;
                std::string verr;
                const std::string resolved_voice = resolve_relative_path(tr.source, sc.base_dir);
                if (!make_voice(resolved_voice, prof, &verr)) {
                    throw ScoreError("wscore: vocal voice '" + tr.source + "' on track '" + tr.name + "': " + verr);
                }

                Singer singer(prof);
                singer.set_tempo(sc.tempo);
                if (tr.vocal_seed != 0) singer.seed(tr.vocal_seed);
                if (tr.vocal_natural >= 0.0f) singer.natural(tr.vocal_natural);
                singer.auto_expression(tr.vocal_auto_expression);
                if (tr.vocal_humanize) singer.humanize();
                if (!tr.vocal_persona.empty()) singer.persona(tr.vocal_persona, tr.vocal_persona_amount);
                if (!tr.vocal_phrasing.empty()) singer.phrasing_preset(tr.vocal_phrasing, tr.vocal_phrasing_amount);
                for (const auto& [k, v] : tr.vocal_style) {
                    if (float Style::* fm = style_field(k)) singer.style().*fm = v;
                }

                const auto times = sc.note_times(tr);

                for (size_t i = 0; i < tr.events.size(); ++i) {
                    const NoteEvent& ev = tr.events[i];
                    if (ev.is_rest() || ev.duration_beats <= 0.0) continue;
                    const double start_sec = times[i].on;
                    const double dur_sec   = std::max(0.02, times[i].off - start_sec);
                    const float vel = static_cast<float>(wauvio::music::dynamics_to_velocity(ev.dynamics) * ev.expression);
                    const std::string lyr = ev.lyric.empty() ? "あ" : ev.lyric;
                    NoteRef ref = singer.note_at(start_sec, ev.midi_notes[0], dur_sec, lyr, std::clamp(vel, 0.05f, 1.0f));
                    ref.articulation(ev.articulation);
                    if (ev.portamento >= 0.0f) ref.portamento(ev.portamento);
                    if (ev.vibrato_depth == 0.0f) ref.no_vibrato();
                    else if (ev.vibrato_depth > 0.0f) ref.vibrato(ev.vibrato_depth, ev.vibrato_rate, ev.vibrato_delay);
                    if (!ev.ornament.empty()) ref.ornament(ev.ornament, ev.ornament_depth);
                    if (!ev.persona.empty()) ref.persona(ev.persona, ev.persona_amount);
                    if (!ev.phrasing.empty()) ref.phrase_preset(ev.phrasing, ev.phrasing_amount);
                    if (ev.glide_from_midi >= 0) {
                        const double diff = static_cast<double>(ev.glide_from_midi - ev.midi_notes[0]);
                        Curve c;
                        c.push_back({ 0.0, diff });
                        c.push_back({ std::min(ev.glide_time_sec, dur_sec * 0.5), 0.0 });
                        ref.bend(c);
                    }
                    for (const auto& [k, v] : ev.style_overrides) {
                        if (float Style::* fm = style_field(k)) ref.style().*fm = v;
                    }
                }

                // say() and event() work at the cursor, so put it where each of them belongs.
                const auto move_to = [&](double beat) { singer.rest_sec(sc.beat_to_seconds(beat) - singer.cursor()); };
                for (const auto& se : tr.say_events) {
                    move_to(se.start_beat);
                    singer.say(se.text, se.duration_sec, se.kind, se.midi_note, se.velocity, se.accent);
                }
                for (const auto& ve : tr.special_events) {
                    move_to(ve.start_beat);
                    singer.event(ve.kind, ve.midi_note, ve.duration_sec, ve.intensity, ve.variant);
                }

                StereoBuffer st;
                if (tr.vocal_doubles > 0 || !tr.vocal_harmonies.empty()) {
                    Ensemble ens;
                    ens.add(singer, "lead");
                    if (tr.vocal_doubles > 0) ens.add_double(singer, tr.vocal_doubles);
                    for (const auto& h : tr.vocal_harmonies) {
                        ens.add_harmony(singer, h.semitones, "", h.pan, h.gain);
                    }
                    st = ens.render_stereo(sr);
                } else {
                    st = singer.render_stereo(sr);
                }

                if (!tr.vocal_chain.empty() && detail::lower_ascii(tr.vocal_chain) != "none") {
                    st = process_vocal(std::move(st), tr.vocal_chain, sr, sc.tempo);
                }
                apply_pan_inplace(st, tr.pan);
                apply_automation_lanes(st, tr.automation, sc, sr);
                st.provenance = static_cast<uint8_t>(st.provenance | PROVENANCE_USER);
                st.sub_flags  = static_cast<uint8_t>(st.sub_flags | SUB_VOCAL);
                merge_singers(st.singers, { make_singer_tag(singer.profile().id, VOCAL_GEN_V3) });
                return st;
            }
#endif

#ifndef WAUVIO_SCORE_NO_SFX
            inline StereoBuffer render_sfx_event(const SfxEvent& ev, const Score& sc, int sr);

            /// Emojis sit a little under a voice: loud ones are turned down to the same loudness, clicks keep a lower peak.
            inline void level_emoji(StereoBuffer& b, int sr) {
                constexpr double kLoudness = -20.0;   // LUFS over the loudest 400 ms
                constexpr double kPeak = 0.45;
                float peak = 0.0f;
                for (size_t i = 0; i < b.size(); ++i) peak = std::max({ peak, std::fabs(b.L[i]), std::fabs(b.R[i]) });
                if (peak < 1e-6f) return;
                StereoBuffer padded = b;                  // the meter needs at least 400 ms
                const size_t least = b.size() + static_cast<size_t>(sr / 2);
                padded.L.resize(least, 0.0f);
                padded.R.resize(least, 0.0f);
                const double lufs = wauvio::fx::measure_loudness(padded, sr).momentary_max_lufs;
                apply_gain(b, static_cast<float>(std::min(std::pow(10.0, (kLoudness - lufs) / 20.0), kPeak / peak)));
            }

            inline StereoBuffer render_emoji(const SfxEvent& ev, const Score& sc, int sr) {
                StereoBuffer out;
                const auto rule = sc.emoji_rules.find(ev.preset);
                if (rule != sc.emoji_rules.end() && !wauvio::emoji::starts_with_emoji(rule->second.preset)) {   // the score names its own sound
                    if (rule->second.preset.empty()) return out;
                    SfxEvent own = rule->second;
                    if (ev.duration > 0.0) own.duration = ev.duration;
                    own.pan = 0.0f;
                    out = render_sfx_event(own, sc, sr);
                } else {
                    const std::string& emoji = rule != sc.emoji_rules.end() ? rule->second.preset : ev.preset;
                    const wauvio::sfx::Preset* preset = wauvio::sfx::wsfx::find_emoji(emoji, wauvio::sfx::builtin_registry());
                    if (!preset) throw ScoreError("wscore: emoji " + emoji + " has no sound");
                    wauvio::sfx::Effect fx = wauvio::sfx::make(*preset);
                    fx.tempo(std::clamp(sc.tempo, 20.0, 400.0));
                    if (ev.seed != 1) fx.seed(ev.seed);
                    const auto set = [&](const std::string& name, double v) {
                        if (const auto* spec = preset->find_param(name)) fx.set(name, std::clamp(v, spec->min, spec->max));
                    };
                    if (rule != sc.emoji_rules.end()) {
                        for (const auto& [k, v] : rule->second.params) set(k, v);
                        if (rule->second.duration > 0.0) set("duration", rule->second.duration);
                    }
                    if (rule != sc.emoji_rules.end() && rule->second.seed != 1 && ev.seed == 1) fx.seed(rule->second.seed);
                    for (const auto& [k, v] : ev.params) set(k, v);
                    // Rain can fall for a whole bar, but a shutter click cannot be stretched.
                    if (ev.duration > 0.0 && preset->behavior != wauvio::sfx::Behavior::OneShot) set("duration", ev.duration);
                    wauvio::sfx::RenderSettings rs;
                    rs.sample_rate = sr;
                    out = fx.render(rs).to_stereo();
                }
                level_emoji(out, sr);
                if (rule != sc.emoji_rules.end()) {
                    apply_gain(out, rule->second.gain);
                    apply_pan_inplace(out, rule->second.pan);
                }
                apply_pan_inplace(out, ev.pan);
                out.provenance = static_cast<uint8_t>(out.provenance | PROVENANCE_USER);
                out.sub_flags  = static_cast<uint8_t>(out.sub_flags | SUB_SFX);
                return out;
            }

            inline StereoBuffer render_sfx_event(const SfxEvent& ev, const Score& sc, int sr) {
                if (wauvio::emoji::starts_with_emoji(ev.preset)) return render_emoji(ev, sc, sr);
                const auto& builtin_reg = wauvio::sfx::builtin_registry();
                const std::string resolved = resolve_relative_path(ev.preset, sc.base_dir);
                if (wauvio::sfx::wsfx::is_wsfx_path(resolved)) {
                    wauvio::sfx::RenderSettings rs;
                    rs.sample_rate = sr;
                    StereoBuffer out;
                    if (ev.duration > 0.0 || ev.seed != 1 || !ev.params.empty()) {
                        wauvio::sfx::wsfx::WsfxPreset wp;
                        std::string err;
                        if (!wauvio::sfx::wsfx::load(resolved, wp, &err)) throw ScoreError("wscore: '" + ev.preset + "': " + err);
                        wauvio::sfx::Effect fx = wauvio::sfx::make(wauvio::sfx::wsfx::to_preset(wp, &builtin_reg));
                        fx.tempo(sc.tempo);
                        if (ev.seed != 1) fx.seed(ev.seed);
                        if (ev.duration > 0.0) fx.set("duration", ev.duration);
                        for (const auto& [k, v] : ev.params) if (fx.has(k)) fx.set(k, v);
                        out = fx.render(rs).to_stereo();
                    } else {
                        out = wauvio::sfx::wsfx::render_file(resolved, rs, &builtin_reg, sc.tempo).to_stereo();
                    }
                    apply_pan_inplace(out, ev.pan);
                    out.provenance = static_cast<uint8_t>(out.provenance | PROVENANCE_USER);
                    out.sub_flags  = static_cast<uint8_t>(out.sub_flags | SUB_SFX);
                    return out;
                }

                const auto& custom_reg = wauvio::sfx::wsfx::custom_registry();
                const std::string key  = wauvio::sfx::make_id(ev.preset);
                const wauvio::sfx::Preset* preset = custom_reg.find(key);
                if (!preset) preset = builtin_reg.find(key);
                if (!preset) {
                    auto hits = builtin_reg.search(ev.preset);
                    if (!hits.empty()) preset = hits.front();
                }
                if (!preset) {
                    throw ScoreError("wscore: unknown SFX preset '" + ev.preset + "'");
                }
                wauvio::sfx::Effect fx = wauvio::sfx::make(*preset);
                fx.tempo(sc.tempo).seed(ev.seed);
                if (ev.duration > 0.0 && fx.has("duration")) fx.set("duration", ev.duration);
                for (const auto& [k, v] : ev.params) {
                    if (fx.has(k)) fx.set(k, v);
                }
                wauvio::sfx::RenderSettings rs;
                rs.sample_rate = sr;
                StereoBuffer out = fx.render(rs).to_stereo();
                apply_pan_inplace(out, ev.pan);
                out.provenance = static_cast<uint8_t>(out.provenance | PROVENANCE_USER);
                out.sub_flags  = static_cast<uint8_t>(out.sub_flags | SUB_SFX);
                return out;
            }

            /// All scenes of a score on one timeline that starts at 0. `music_end` is where everything else has died away, in seconds.
            inline StereoBuffer render_scenes(const Score& sc, double music_end, int sr) {
                struct Stay { const SceneEvent* ev; double from, to, fade_out; };
                std::vector<Stay> stays;
                std::vector<const SceneEvent*> evs;
                for (const auto& ev : sc.scene_events) evs.push_back(&ev);
                const auto start = [&](const SceneEvent& e) { return e.start_in_seconds ? e.start_sec : sc.beat_to_seconds(e.start_beat); };
                std::stable_sort(evs.begin(), evs.end(), [&](const SceneEvent* a, const SceneEvent* b) { return start(*a) < start(*b); });
                bool open = false;                                                   // the last stay still waits for something to end it
                for (const SceneEvent* ev : evs) {
                    const double t = start(*ev);
                    if (open || (!stays.empty() && stays.back().to > t)) {
                        Stay& last = stays.back();
                        if (open && ev->duration <= 0.0 && ev->text == last.ev->text && ev->version == last.ev->version && ev->seed == last.ev->seed && ev->gain == last.ev->gain) continue;   // the same place goes on
                        last.fade_out = ev->text.empty() ? last.ev->fade : ev->fade;
                        last.to = t + last.fade_out;
                        open = false;
                    }
                    if (ev->text.empty()) continue;
                    open = ev->duration <= 0.0;
                    stays.push_back({ ev, t, t + ev->duration, ev->fade });
                }
                if (open) {
                    Stay& last = stays.back();                                       // lingers for a moment after the last note
                    last.to = music_end > last.from ? music_end + last.fade_out : last.from + 30.0;
                }

                StereoBuffer out;
                for (const Stay& s : stays) {
                    StereoBuffer b;
                    try { b = wauvio::sfx::scenes::render(wauvio::sfx::scenes::read(s.ev->text, sc.base_dir, s.ev->version), s.to - s.from, sr, s.ev->seed); }
                    catch (const std::exception& ex) { throw ScoreError(std::string("wscore: scene \"") + s.ev->text + "\": " + ex.what()); }
                    const size_t from = static_cast<size_t>(s.from * sr), n = b.size();
                    if (out.size() < from + n) { out.L.resize(from + n, 0.0f); out.R.resize(from + n, 0.0f); }
                    const double in = std::min(s.ev->fade * sr, 0.5 * static_cast<double>(n)), off = std::min(s.fade_out * sr, static_cast<double>(n));
                    for (size_t i = 0; i < n; ++i) {
                        const double x = static_cast<double>(i), left = static_cast<double>(n - i);
                        double g = s.ev->gain;
                        if (x < in) g *= std::sin(0.5 * PI * x / in);
                        if (left < off) g *= std::sin(0.5 * PI * left / off);
                        out.L[from + i] += static_cast<float>(g * b.L[i]);
                        out.R[from + i] += static_cast<float>(g * b.R[i]);
                    }
                }
                out.provenance = static_cast<uint8_t>(out.provenance | PROVENANCE_USER);
                out.sub_flags  = static_cast<uint8_t>(out.sub_flags | SUB_SFX);
                return out;
            }
#endif

            inline wauvio::fx::Mixer build_score_mixer(const Score& sc, int sr, bool& has_master_preset) {
                wauvio::fx::Mixer mixer(sr);
                bool any_solo = false;
                for (const auto& tr : sc.tracks) if (tr.solo) { any_solo = true; break; }

                std::unordered_map<std::string, size_t> name_to_src;
                SoundFontCache fonts;
                std::vector<std::pair<size_t, const TrackDef*>> pending_sc;
                double music_end = 0.0;
                const auto note_end = [&](const wauvio::fx::Source& s) { music_end = std::max(music_end, s.start_sec + static_cast<double>(s.audio.size()) / sr); };

                for (const auto& tr : sc.tracks) {
                    const bool audible = any_solo ? tr.solo : !tr.mute;
                    if (!audible) continue;

                    StereoBuffer audio;
                    if (tr.kind == TrackKind::Instrument) {
                        audio = render_instrument_track(tr, sc, sr, &fonts);
                    } else if (tr.kind == TrackKind::Drums) {
                        audio = render_drums_track(tr, sc, sr);
                    } else if (tr.kind == TrackKind::Vocal) {
#ifndef WAUVIO_SCORE_NO_VOCAL
                        audio = render_vocal_track(tr, sc, sr);
#else
                        throw ScoreError("wscore: vocal track '" + tr.name + "' requires vocal support (compiled with WAUVIO_SCORE_NO_VOCAL)");
#endif
                    }
                    if (audio.empty()) continue;

                    wauvio::fx::Source src;
                    src.name      = tr.name;
                    src.audio     = std::move(audio);
                    src.start_sec = 0.0;
                    src.gain      = tr.gain;
                    note_end(src);
                    const size_t idx = mixer.add_source(std::move(src));
                    append_fx_specs(mixer.insert(idx), tr.fx, sc.tempo);
                    name_to_src[detail::lower_ascii(tr.name)] = idx;
                    if (tr.kind == TrackKind::Vocal && sc.smart_duck > 0.0) mixer.smart_duck(idx, sc.smart_duck);
                    if (!tr.sidechain_source.empty()) {
                        pending_sc.push_back({idx, &tr});
                    }
                }

                // Wire track-to-track sidechain routing
                for (const auto& [tgt_idx, tr] : pending_sc) {
                    auto it = name_to_src.find(detail::lower_ascii(tr->sidechain_source));
                    if (it != name_to_src.end() && it->second != tgt_idx) {
                        wauvio::fx::SidechainSettings scs;
                        scs.threshold_db = tr->sidechain_threshold_db;
                        scs.ratio        = tr->sidechain_ratio;
                        scs.attack_ms    = tr->sidechain_attack_ms;
                        scs.release_ms   = tr->sidechain_release_ms;
                        mixer.sidechain(tgt_idx, it->second, scs);
                    }
                }

#ifndef WAUVIO_SCORE_NO_SFX
                // All emojis share one stem; the same emoji is rendered once.
                wauvio::seq::MasterBus emoji_bus(sr);
                bool any_emoji = false;
                std::map<std::tuple<std::string, double, float, uint64_t, std::map<std::string, double>>, StereoBuffer> emoji_audio;
                for (const auto& ev : sc.sfx_events) {
                    if (!sc.is_audible(ev)) continue;
                    if (wauvio::emoji::starts_with_emoji(ev.preset)) {
                        StereoBuffer& audio = emoji_audio[{ ev.preset, ev.duration, ev.pan, ev.seed, ev.params }];
                        if (audio.empty()) audio = render_sfx_event(ev, sc, sr);
                        if (audio.empty()) continue;
                        emoji_bus.schedule(audio, ev.start_in_seconds ? ev.start_sec : sc.beat_to_seconds(ev.start_beat), ev.gain);
                        any_emoji = true;
                        continue;
                    }
                    StereoBuffer audio = render_sfx_event(ev, sc, sr);
                    if (audio.empty()) continue;
                    wauvio::fx::Source src;
                    src.name      = ev.name;
                    src.audio     = std::move(audio);
                    src.start_sec = ev.start_in_seconds ? ev.start_sec : sc.beat_to_seconds(ev.start_beat);
                    src.gain      = ev.gain;
                    note_end(src);
                    mixer.add_source(std::move(src));
                }
                if (any_emoji) {
                    wauvio::fx::Source src;
                    src.name  = "emoji";
                    src.audio = emoji_bus.mix_stereo();
                    src.audio.provenance = static_cast<uint8_t>(src.audio.provenance | PROVENANCE_USER);
                    src.audio.sub_flags  = static_cast<uint8_t>(src.audio.sub_flags | SUB_SFX);
                    note_end(src);
                    mixer.add_source(std::move(src));
                }
                if (!sc.scene_events.empty()) {
                    wauvio::fx::Source src;
                    src.name  = "scene";
                    src.audio = render_scenes(sc, music_end, sr);
                    if (!src.audio.empty()) mixer.add_source(std::move(src));
                }
#endif

                append_fx_specs(mixer.master(), sc.master_fx, sc.tempo);

                has_master_preset = false;
                if (!sc.master_preset.empty() && sc.master_preset != "none") {
                    wauvio::fx::MasterPreset mp = wauvio::fx::MasterPreset::Clean;
                    if (parse_master_preset(sc.master_preset, mp)) {
                        wauvio::fx::MasterSettings ms = wauvio::fx::MasterSettings::for_preset(mp);
                        if (sc.has_master_lufs) ms.target_lufs = sc.master_lufs;
                        mixer.set_mastering(ms);
                        has_master_preset = true;
                    }
                }
                return mixer;
            }

        } // namespace render_detail

        /// Render a parsed Score into aligned per-track stems + master mix in one pass.
        inline wauvio::stream::StemPack render_stems(const Score& sc, const ScoreRenderOptions& opts = ScoreRenderOptions()) {
            const int sr = opts.sample_rate > 0 ? opts.sample_rate : global_config().sample_rate;
            bool has_master = false;
            auto mixer = render_detail::build_score_mixer(sc, sr, has_master);
            auto pack  = wauvio::stream::export_mixer_stems(mixer, true);
            render_detail::apply_automation_lanes(pack.master, sc.master_automation, sc, sr);
            if (sc.master_gain != 1.0f) apply_gain(pack.master, sc.master_gain);
            if (!has_master && opts.normalize && !pack.master.empty()) {
                normalize(pack.master, opts.normalize_peak);
            }
            pack.master.provenance = static_cast<uint8_t>(pack.master.provenance | PROVENANCE_USER);
            return pack;
        }

        /// Render a parsed Score into a StereoBuffer using wauvio::fx::Mixer.
        inline StereoBuffer render(const Score& sc, const ScoreRenderOptions& opts = ScoreRenderOptions()) {
            return render_stems(sc, opts).master;
        }

        /// Load a `.wscore` file and render it directly to a StereoBuffer.
        inline StereoBuffer render_file(const std::string& wscore_path,
                                        const ScoreRenderOptions& opts = ScoreRenderOptions()) {
            return render(load(wscore_path), opts);
        }

        /// Load a `.wscore` file and write the rendered WAV to `wav_path`.
        inline void render_to_wav(const std::string& wscore_path,
                                  const std::string& wav_path,
                                  const ScoreRenderOptions& opts = ScoreRenderOptions()) {
            const int sr = opts.sample_rate > 0 ? opts.sample_rate : global_config().sample_rate;
            StereoBuffer buf = render_file(wscore_path, opts);
            RenderOptions ro;
            ro.sample_rate = sr;
            ro.normalize   = false;
            wauvio::render(buf, wav_path, ro);
        }

        /// Render a `.wscore` file into sample-aligned watermarked stem WAVs + `master.wav` inside `out_dir`.
        inline std::vector<std::string> render_stems_to_dir(const std::string& wscore_path,
                                                            const std::string& out_dir,
                                                            const ScoreRenderOptions& opts = ScoreRenderOptions(),
                                                            const std::string& prefix = "") {
            const int sr = opts.sample_rate > 0 ? opts.sample_rate : global_config().sample_rate;
            auto pack = render_stems(load(wscore_path), opts);
            return wauvio::stream::save_stems_wav(pack, out_dir, sr, prefix, true);
        }

    } // namespace score
} // namespace wauvio
