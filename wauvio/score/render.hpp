#pragma once

#include "parser.hpp"
#include "../ext.hpp"
#include "../fx.hpp"

#ifndef WAUVIO_SCORE_NO_SFX
#  include "../sfx.hpp"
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
#include <vector>

namespace wauvio {
    namespace score {

        struct ScoreRenderOptions {
            int  sample_rate = 0;          ///< 0 = global_config().sample_rate
            bool normalize   = true;       ///< normalize if no mastering preset is specified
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

            inline double apply_swing_beat(double beat, double swing) noexcept {
                if (swing <= 0.0) return beat;
                const double pos = std::fmod(beat, 1.0);
                if (pos > 0.35 && pos < 0.65) {
                    return beat + swing * (1.0 / 6.0);
                }
                return beat;
            }

            inline void append_fx_specs(wauvio::fx::Chain& chain, const std::vector<FxSpec>& specs) {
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
                    } else if (n == "delay" || n == "echo") {
                        auto& e = chain.add<StereoDelay>();
                        e.time_ms   = std::max(5.0, s.get("ms", 0, s.get("time", 0, 250.0)));
                        e.feedback  = std::clamp(s.get("fb", 1, s.get("feedback", 1, 0.35)), 0.0, 0.92);
                        e.mix       = std::clamp(s.get("mix", 2, 0.25), 0.0, 1.0);
                        e.ping_pong = s.get("pingpong", 3, 1.0) > 0.5;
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

            inline StereoBuffer render_instrument_track(const TrackDef& tr, const Score& sc, int sr) {
#ifndef WAUVIO_NO_BUILTIN_INSTRUMENTS
                auto& reg = wauvio::instruments::ensure_builtin_instruments_registered();
#else
                auto& reg = wauvio::instruments::registry();
#endif
                wauvio::music::InstrumentPtr inst = reg.create_instrument(tr.source);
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
                if (!inst) {
                    throw ScoreError("wscore: unknown instrument '" + tr.source + "' on track '" + tr.name + "'");
                }

                // Apply optional score-level genre styling (built-in name or external .wgp file)
                if (!sc.genre.empty()) {
                    wauvio::music::genre::GenrePresetPtr gp = wauvio::music::genre::find(sc.genre);
                    if (!gp) {
                        const std::string gpath = resolve_relative_path(sc.genre, sc.base_dir);
                        if (wauvio::music::genre::wgp::is_wgp_path(gpath)) {
                            gp = wauvio::music::genre::wgp::load_ptr(gpath);
                        }
                    }
                    if (gp) {
                        const auto role = (detail::lower_ascii(tr.name).find("bass") != std::string::npos)
                            ? wauvio::music::genre::Role::Bass
                            : wauvio::music::genre::Role::Melodic;
                        wauvio::music::genre::style_instrument(*inst, *gp, role);
                    }
                }

                const double bsec = sc.beat_seconds();
                const double sw = (tr.swing >= 0.0) ? tr.swing : sc.swing;
                wauvio::seq::MasterBus bus(sr);

                for (const auto& ev : tr.events) {
                    if (ev.is_rest() || ev.duration_beats <= 0.0) continue;
                    const double onset_sec = apply_swing_beat(ev.start_beat, sw) * bsec;
                    const double dur_sec   = ev.duration_beats * bsec;

                    if (ev.is_chord()) {
                        wauvio::music::Chord ch(ev.midi_notes, dur_sec, ev.dynamics, ev.articulation);
                        StereoBuffer nb = inst->play_chord(ch, sr).audio;
                        if (ev.expression != 1.0) apply_gain(nb, static_cast<float>(ev.expression));
                        bus.schedule(std::move(nb), onset_sec, 1.0f);
                    } else {
                        wauvio::music::Note n(ev.midi_notes[0], dur_sec, ev.dynamics, ev.articulation, ev.pan);
                        n.expression = ev.expression;
                        if (ev.glide_from_midi >= 0) {
                            n.glide_from_midi = ev.glide_from_midi;
                            n.glide_time      = ev.glide_time_sec;
                        }
                        StereoBuffer nb = inst->play(n, sr).audio;
                        bus.schedule(std::move(nb), onset_sec, 1.0f);
                    }
                }

                StereoBuffer out = bus.mix_stereo();
                apply_pan_inplace(out, tr.pan);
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

                const double bsec = sc.beat_seconds();
                const double sw = (tr.swing >= 0.0) ? tr.swing : sc.swing;
                wauvio::seq::MasterBus bus(sr);

                for (const auto& ev : tr.events) {
                    if (ev.is_rest() || ev.duration_beats <= 0.0) continue;
                    const double onset_sec = apply_swing_beat(ev.start_beat, sw) * bsec;
                    const double hit_dur   = std::max(0.35, ev.duration_beats * bsec);
                    for (int m : ev.midi_notes) {
                        StereoBuffer nb = kit->play(m, ev.dynamics, hit_dur, sr).audio;
                        if (ev.expression != 1.0) apply_gain(nb, static_cast<float>(ev.expression));
                        bus.schedule(std::move(nb), onset_sec, 1.0f);
                    }
                }

                StereoBuffer out = bus.mix_stereo();
                apply_pan_inplace(out, tr.pan);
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

                const double bsec = sc.beat_seconds();
                const double sw = (tr.swing >= 0.0) ? tr.swing : sc.swing;

                for (const auto& ev : tr.events) {
                    if (ev.is_rest() || ev.duration_beats <= 0.0) continue;
                    const double start_sec = apply_swing_beat(ev.start_beat, sw) * bsec;
                    const double dur_sec   = ev.duration_beats * bsec;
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

                for (const auto& se : tr.say_events) {
                    singer.say(se.text, se.duration_sec, se.kind, se.midi_note, se.velocity, se.accent);
                }
                for (const auto& ve : tr.special_events) {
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
                st.provenance = static_cast<uint8_t>(st.provenance | PROVENANCE_USER);
                st.sub_flags  = static_cast<uint8_t>(st.sub_flags | SUB_VOCAL);
                merge_singers(st.singers, { make_singer_tag(singer.profile().id, VOCAL_GEN_V3) });
                return st;
            }
#endif

#ifndef WAUVIO_SCORE_NO_SFX
            inline StereoBuffer render_sfx_event(const SfxEvent& ev, const Score& sc, int sr) {
                const auto& builtin_reg = wauvio::sfx::builtin_registry();
                const std::string resolved = resolve_relative_path(ev.preset, sc.base_dir);
                if (wauvio::sfx::wsfx::is_wsfx_path(resolved)) {
                    wauvio::sfx::RenderSettings rs;
                    rs.sample_rate = sr;
                    StereoBuffer out = wauvio::sfx::wsfx::render_file(resolved, rs, &builtin_reg, sc.tempo).to_stereo();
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
#endif

        } // namespace render_detail

        /// Render a parsed Score into a StereoBuffer using wauvio::fx::Mixer.
        inline StereoBuffer render(const Score& sc, const ScoreRenderOptions& opts = ScoreRenderOptions()) {
            const int sr = opts.sample_rate > 0 ? opts.sample_rate : global_config().sample_rate;
            wauvio::fx::Mixer mixer(sr);

            bool any_solo = false;
            for (const auto& tr : sc.tracks) if (tr.solo) { any_solo = true; break; }

            for (const auto& tr : sc.tracks) {
                const bool audible = any_solo ? tr.solo : !tr.mute;
                if (!audible) continue;

                StereoBuffer audio;
                if (tr.kind == TrackKind::Instrument) {
                    audio = render_detail::render_instrument_track(tr, sc, sr);
                } else if (tr.kind == TrackKind::Drums) {
                    audio = render_detail::render_drums_track(tr, sc, sr);
                } else if (tr.kind == TrackKind::Vocal) {
#ifndef WAUVIO_SCORE_NO_VOCAL
                    audio = render_detail::render_vocal_track(tr, sc, sr);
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
                const size_t idx = mixer.add_source(std::move(src));
                render_detail::append_fx_specs(mixer.insert(idx), tr.fx);
            }

#ifndef WAUVIO_SCORE_NO_SFX
            const double bsec = sc.beat_seconds();
            for (const auto& ev : sc.sfx_events) {
                StereoBuffer audio = render_detail::render_sfx_event(ev, sc, sr);
                if (audio.empty()) continue;
                wauvio::fx::Source src;
                src.name      = ev.name;
                src.audio     = std::move(audio);
                src.start_sec = ev.start_in_seconds ? ev.start_sec : (ev.start_beat * bsec);
                src.gain      = ev.gain;
                mixer.add_source(std::move(src));
            }
#endif

            render_detail::append_fx_specs(mixer.master(), sc.master_fx);

            bool has_master = false;
            if (!sc.master_preset.empty() && sc.master_preset != "none") {
                wauvio::fx::MasterPreset mp = wauvio::fx::MasterPreset::Clean;
                if (render_detail::parse_master_preset(sc.master_preset, mp)) {
                    wauvio::fx::MasterSettings ms = wauvio::fx::MasterSettings::for_preset(mp);
                    if (sc.has_master_lufs) ms.target_lufs = sc.master_lufs;
                    mixer.set_mastering(ms);
                    has_master = true;
                }
            }

            StereoBuffer out = mixer.render();
            if (sc.master_gain != 1.0f) apply_gain(out, sc.master_gain);
            if (!has_master && opts.normalize && !out.empty()) {
                normalize(out, opts.normalize_peak);
            }
            out.provenance = static_cast<uint8_t>(out.provenance | PROVENANCE_USER);
            return out;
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

    } // namespace score
} // namespace wauvio
