#pragma once

#include "types.hpp"
#include "parser.hpp"
#include "render.hpp"
#include "serializer.hpp"
#include "../melovio/mvp_schema.hpp"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <stdexcept>
#include <string>
#include <vector>

namespace wauvio {
    namespace score {

        // =====================================================================
        //  Melovio Studio (.mvp) <-> Wauvio Score (.wscore) Interoperability
        //
        //  Converts full multi-track projects losslessly between .wscore and
        //  Melovio Studio's schema-v5 MvpDocument format:
        //    - Instrument, Drum, and SoundFont (.sf2 + bank/program) tracks <-> MvpMidiTrack
        //    - Yune V3 vocal tracks (lyrics, glides, ornaments, vibrato, persona,
        //      phrasing, doubles, harmony, vocal chain, speech/say) <-> MvpVocalTrack
        //    - Per-track & master FX specs <-> MvpFxSlot (all Melovio FX types)
        //    - Timeline SFX events -> rendered MvpEmbeddedAsset + MvpClip Audio track
        // =====================================================================

        namespace mvp_detail {

            inline bool fx_spec_to_mvp_slot(const FxSpec& s, ::melovio::format::MvpFxSlot& out) {
                const std::string& n = s.name;
                out = ::melovio::format::MvpFxSlot{};
                if (n == "utility" || n == "gain") {
                    out.type = 0u;
                    out.params[0] = static_cast<float>(s.get("db", 0, s.get("gain", 0, 0.0)));
                    out.params[1] = static_cast<float>(s.get("pan", 1, 0.0));
                    out.params[2] = static_cast<float>(s.get("mono", 2, 0.0));
                    return true;
                }
                if (n == "eq") {
                    out.type = 1u;
                    out.params[0] = static_cast<float>(s.get("hp", 99, 0.0));
                    out.params[1] = static_cast<float>(s.get("low", 0, 0.0));
                    out.params[2] = static_cast<float>(s.get("mid_hz", 99, 1000.0));
                    out.params[3] = static_cast<float>(s.get("mid", 1, 0.0));
                    out.params[4] = static_cast<float>(s.get("q", 99, 1.0));
                    out.params[5] = static_cast<float>(s.get("high", 2, 0.0));
                    return true;
                }
                if (n == "comp" || n == "compressor") {
                    out.type = 2u;
                    out.params[0] = static_cast<float>(s.get("th", 0, s.get("threshold", 0, -18.0)));
                    out.params[1] = static_cast<float>(s.get("ratio", 1, 4.0));
                    out.params[2] = static_cast<float>(s.get("attack", 2, 10.0));
                    out.params[3] = static_cast<float>(s.get("release", 3, 120.0));
                    out.params[4] = static_cast<float>(s.get("makeup", 4, 0.0));
                    out.params[5] = static_cast<float>(s.get("mix", 5, 1.0));
                    return true;
                }
                if (n == "limiter" || n == "lim") {
                    out.type = 3u;
                    out.params[0] = static_cast<float>(s.get("ceiling", 0, -1.0));
                    out.params[1] = static_cast<float>(s.get("gain", 1, 0.0));
                    out.params[2] = static_cast<float>(s.get("release", 2, 80.0));
                    return true;
                }
                if (n == "gate") {
                    out.type = 4u;
                    out.params[0] = static_cast<float>(s.get("th", 0, -40.0));
                    out.params[1] = static_cast<float>(s.get("range", 1, -60.0));
                    return true;
                }
                if (n == "sat" || n == "saturator" || n == "drive") {
                    out.type = 7u;
                    out.params[1] = static_cast<float>(s.get("drive", 0, 6.0));
                    out.params[3] = static_cast<float>(s.get("mix", 1, 0.6));
                    return true;
                }
                if (n == "crush" || n == "bitcrusher") {
                    out.type = 8u;
                    out.params[0] = static_cast<float>(s.get("bits", 0, 8.0));
                    out.params[1] = static_cast<float>(s.get("down", 1, 2.0));
                    out.params[2] = static_cast<float>(s.get("mix", 2, 1.0));
                    return true;
                }
                if (n == "chorus") {
                    out.type = 11u;
                    out.params[0] = static_cast<float>(s.get("rate", 0, 0.6));
                    out.params[1] = static_cast<float>(s.get("depth", 1, 2.0));
                    out.params[4] = static_cast<float>(s.get("mix", 2, 0.35));
                    return true;
                }
                if (n == "delay" || n == "echo") {
                    out.type = 12u;
                    out.params[0] = static_cast<float>(s.get("ms", 0, s.get("time", 0, 250.0)));
                    out.params[1] = static_cast<float>(s.get("fb", 1, s.get("feedback", 1, 0.35)));
                    out.params[2] = static_cast<float>(s.get("pingpong", 3, 1.0));
                    out.params[4] = static_cast<float>(s.get("mix", 2, 0.25));
                    return true;
                }
                if (n == "width" || n == "imager") {
                    out.type = 13u;
                    out.params[0] = static_cast<float>(s.get("width", 0, 1.25));
                    out.params[3] = static_cast<float>(s.get("mono_below", 1, 120.0));
                    return true;
                }
                if (n == "softlimit") {                 // Melovio's own limiter at the same ceiling
                    out.type = 3u;
                    out.params[0] = static_cast<float>(20.0 * std::log10(std::clamp(s.get("ceiling", 0, 0.92), 0.05, 1.0)));
                    out.params[2] = 80.0f;
                    return true;
                }
                if (n == "room") {                      // the nearest Melovio has: its reverb, about as long and as loud
                    out.type = 14u;
                    out.params[0] = static_cast<float>(0.4 + 3.2 * std::clamp(s.get("size", 0, 0.5), 0.0, 0.98));
                    out.params[2] = 1.0f;
                    out.params[5] = static_cast<float>(s.get("mix", 1, 0.2));
                    return true;
                }
                if (n == "reverb" || n == "rev") {
                    out.type = 14u;
                    out.params[0] = static_cast<float>(s.get("decay", 0, 1.8));
                    out.params[2] = static_cast<float>(s.get("size", 2, 1.0));
                    out.params[5] = static_cast<float>(s.get("mix", 1, 0.25));
                    return true;
                }
                return false;
            }

            inline bool mvp_slot_to_fx_spec(const ::melovio::format::MvpFxSlot& s, FxSpec& out) {
                if (s.bypass) return false;
                out = FxSpec{};
                const auto& p = s.params;
                switch (s.type) {
                    case 0u:
                        out.name = "utility";
                        out.named["db"]  = p[0];
                        out.named["pan"] = p[1];
                        return true;
                    case 1u:
                        out.name = "eq";
                        if (p[0] > 20.f) out.named["hp"] = p[0];
                        if (std::fabs(p[1]) > 0.01f) out.named["low"] = p[1];
                        if (std::fabs(p[3]) > 0.01f) { out.named["mid_hz"] = p[2]; out.named["mid"] = p[3]; out.named["q"] = p[4]; }
                        if (std::fabs(p[5]) > 0.01f) out.named["high"] = p[5];
                        return true;
                    case 2u:
                        out.name = "comp";
                        out.named["th"]      = p[0];
                        out.named["ratio"]   = std::max(1.f, p[1]);
                        out.named["attack"]  = std::max(0.5f, p[2]);
                        out.named["release"] = std::max(10.f, p[3]);
                        if (std::fabs(p[4]) > 0.01f) out.named["makeup"] = p[4];
                        out.named["mix"]     = p[5];
                        return true;
                    case 3u:
                        out.name = "limiter";
                        out.named["ceiling"] = p[0];
                        out.named["gain"]    = p[1];
                        out.named["release"] = std::max(10.f, p[2]);
                        return true;
                    case 4u:
                        out.name = "gate";
                        out.named["th"]    = p[0];
                        out.named["range"] = p[1];
                        return true;
                    case 7u:
                        out.name = "sat";
                        out.named["drive"] = p[1];
                        out.named["mix"]   = p[3];
                        return true;
                    case 8u:
                        out.name = "crush";
                        out.named["bits"] = std::max(2.f, p[0]);
                        out.named["down"] = std::max(1.f, p[1]);
                        out.named["mix"]  = p[2];
                        return true;
                    case 11u:
                        out.name = "chorus";
                        out.named["rate"]  = std::max(0.05f, p[0]);
                        out.named["depth"] = std::max(0.1f, p[1]);
                        out.named["mix"]   = p[4];
                        return true;
                    case 12u:
                        out.name = "delay";
                        out.named["ms"]       = std::max(10.f, p[0]);
                        out.named["fb"]       = p[1];
                        out.named["pingpong"] = p[2] > 0.5f ? 1.0 : 0.0;
                        out.named["mix"]      = p[4];
                        return true;
                    case 13u:
                        out.name = "width";
                        out.named["width"]      = p[0];
                        out.named["mono_below"] = p[3];
                        return true;
                    case 14u:
                        out.name = "reverb";
                        out.named["decay"] = std::max(0.1f, p[0]);
                        out.named["size"]  = std::max(0.4f, p[2]);
                        out.named["mix"]   = p[5];
                        return true;
                    default:
                        return false;
                }
            }

            inline int master_preset_to_mvp_index(const std::string& name) {
                const std::string s = detail::lower_ascii(name);
                if (s == "clean" || s == "streaming") return 0;
                if (s == "warm")   return 1;
                if (s == "club")   return 2;
                if (s == "loud")   return 3;
                if (s == "gentle") return 4;
                if (s == "lofi" || s == "lo-fi") return 5;
                return 0;
            }

            inline std::string mvp_master_preset_name(int idx) {
                switch (idx) {
                    case 0: return "clean";
                    case 1: return "warm";
                    case 2: return "club";
                    case 3: return "loud";
                    case 4: return "gentle";
                    case 5: return "lofi";
                    default: return "clean";
                }
            }

        } // namespace mvp_detail

        // =====================================================================
        //  Export .wscore Score -> Melovio Studio MvpDocument (.mvp)
        // =====================================================================

        inline ::melovio::format::MvpDocument to_mvp(const Score& sc,
                                                     int sample_rate = 48000,
                                                     bool embed_sfx = true) {
            using namespace ::melovio::format;
            if (sample_rate <= 0) sample_rate = 48000;

            MvpDocument doc;
            doc.schema_version = 5u;
            doc.name           = sc.title.empty() ? "Untitled Score" : sc.title;
            doc.author         = sc.author;
            doc.bpm            = sc.tempo > 0.0 ? sc.tempo : 120.0;
            doc.time_sig_num   = sc.meter_num;
            doc.time_sig_den   = sc.meter_den;
            doc.sample_rate    = static_cast<uint32_t>(sample_rate);
            doc.master_gain    = sc.master_gain;

            for (const auto& fx : sc.master_fx) {
                MvpFxSlot slot;
                if (mvp_detail::fx_spec_to_mvp_slot(fx, slot)) doc.master_fx_chain.push_back(std::move(slot));
            }
            if (!sc.master_preset.empty() && sc.master_preset != "none") {
                doc.master_settings.enabled = true;
                doc.master_settings.preset  = mvp_detail::master_preset_to_mvp_index(sc.master_preset);
                if (sc.has_master_lufs) doc.master_settings.target_lufs = sc.master_lufs;
            }

            static constexpr std::array<std::array<float, 4>, 6> kPalette = {{
                {0.26f, 0.58f, 0.85f, 1.0f},
                {0.85f, 0.42f, 0.52f, 1.0f},
                {0.34f, 0.76f, 0.56f, 1.0f},
                {0.88f, 0.66f, 0.30f, 1.0f},
                {0.62f, 0.44f, 0.88f, 1.0f},
                {0.32f, 0.74f, 0.78f, 1.0f}
            }};

            size_t color_idx = 0;
            for (const auto& tr : sc.tracks) {
                MvpTrack mt;
                mt.name  = tr.name.empty() ? tr.source : tr.name;
                mt.color = kPalette[color_idx++ % kPalette.size()];
                mt.gain  = tr.gain;
                mt.pan   = tr.pan;
                mt.mute  = tr.mute;
                mt.solo  = tr.solo;

                for (const auto& fx : tr.fx) {
                    MvpFxSlot slot;
                    if (mvp_detail::fx_spec_to_mvp_slot(fx, slot)) mt.fx_chain.push_back(std::move(slot));
                }

                const auto times = sc.note_times(tr);

                if (tr.kind == TrackKind::Vocal) {
                    mt.type = 1u; // VocalSynth
                    mt.vocal.vocal_generation = 3;
                    const std::string resolved_v = render_detail::resolve_relative_path(tr.source, sc.base_dir);
                    const std::string lsrc = detail::lower_ascii(resolved_v);
                    if ((lsrc.size() > 4 && (lsrc.substr(lsrc.size() - 4) == ".wvc" || lsrc.substr(lsrc.size() - 4) == ".mvc"))) {
                        mt.vocal.voice_id = "yune";
                        mt.vocal.external_voicebank_path = resolved_v;
                    } else {
                        mt.vocal.voice_id = tr.source.empty() ? "yune" : tr.source;
                    }
                    if (!tr.vocal_persona.empty()) mt.vocal.persona_name = tr.vocal_persona;
                    mt.vocal.persona_amount   = tr.vocal_persona_amount;
                    if (tr.vocal_natural >= 0.0f) mt.vocal.natural_amount = tr.vocal_natural;
                    mt.vocal.auto_expression  = tr.vocal_auto_expression;
                    mt.vocal.humanize_on      = tr.vocal_humanize;
                    mt.vocal.phrasing_preset  = tr.vocal_phrasing;
                    mt.vocal.phrasing_amount  = tr.vocal_phrasing_amount;
                    mt.vocal.vocal_fx_preset  = tr.vocal_chain.empty() ? "natural" : tr.vocal_chain;
                    mt.vocal.ensemble_doubles = tr.vocal_doubles;
                    if (!tr.vocal_harmonies.empty()) {
                        mt.vocal.ensemble_harmony_semitones = tr.vocal_harmonies[0].semitones;
                        mt.vocal.ensemble_harmony_gain      = tr.vocal_harmonies[0].gain;
                    }

                    for (size_t i = 0; i < tr.events.size(); ++i) {
                        const NoteEvent& ev = tr.events[i];
                        if (ev.is_rest() || ev.duration_beats <= 0.0) continue;
                        const auto [t0, t1] = times[i];
                        MvpVocalNote vn;
                        vn.start_sec       = t0;
                        vn.duration_sec    = std::max(0.02, t1 - t0);
                        vn.midi_note       = ev.midi_notes[0];
                        vn.lyric           = ev.lyric.empty() ? "あ" : ev.lyric;
                        vn.velocity        = std::clamp(static_cast<float>(wauvio::music::dynamics_to_velocity(ev.dynamics) * ev.expression), 0.05f, 1.0f);
                        vn.ornament        = ev.ornament;
                        vn.ornament_depth  = ev.ornament_depth;
                        vn.vibrato_depth   = ev.vibrato_depth;
                        vn.vibrato_rate    = ev.vibrato_rate;
                        vn.vibrato_delay   = ev.vibrato_delay;
                        vn.portamento      = ev.portamento >= 0.0f ? ev.portamento : 0.06f;
                        vn.phrasing_preset = ev.phrasing;
                        vn.phrasing_amount = ev.phrasing_amount;
                        if (ev.glide_from_midi >= 0) {
                            const double diff = static_cast<double>(ev.glide_from_midi - ev.midi_notes[0]);
                            vn.pitch_bend.push_back({0.0, diff});
                            vn.pitch_bend.push_back({std::min(ev.glide_time_sec, vn.duration_sec * 0.5), 0.0});
                        }
                        mt.vocal.notes.push_back(std::move(vn));
                    }
                    for (const auto& se : tr.say_events) {
                        MvpVocalNote vn;
                        vn.start_sec     = sc.beat_to_seconds(se.start_beat);
                        vn.duration_sec  = std::max(0.05, se.duration_sec);
                        vn.midi_note     = se.midi_note;
                        vn.lyric         = se.text;
                        vn.velocity      = se.velocity;
                        vn.speech_mode   = true;
                        vn.speech_kind   = se.kind;
                        vn.speech_accent = se.accent;
                        mt.vocal.notes.push_back(std::move(vn));
                    }
                } else {
                    mt.type = 2u; // Midi
                    mt.midi.instrument_name = tr.source.empty() ? "AcousticGrandPiano" : tr.source;
                    if (!tr.sf2_path.empty()) {
                        mt.midi.sf2_path    = render_detail::resolve_relative_path(tr.sf2_path, sc.base_dir);
                        mt.midi.sf2_bank    = tr.sf2_bank;
                        mt.midi.sf2_program = tr.sf2_program;
                    }
                    for (size_t i = 0; i < tr.events.size(); ++i) {
                        const NoteEvent& ev = tr.events[i];
                        if (ev.is_rest() || ev.duration_beats <= 0.0) continue;
                        const auto [t0, t1] = times[i];
                        for (int m : ev.midi_notes) {
                            const auto level = tr.drum_levels.find(m);
                            const double gain = ev.expression * (level == tr.drum_levels.end() ? 1.0 : level->second);
                            const float vel = std::clamp(static_cast<float>(wauvio::music::dynamics_to_velocity(ev.dynamics) * gain), 0.05f, 1.0f);
                            MvpMidiNote mn;
                            mn.start_sec    = t0;
                            mn.duration_sec = std::max(0.02, t1 - t0);
                            mn.midi_note    = m;
                            mn.velocity     = vel;
                            mt.midi.notes.push_back(mn);
                        }
                    }
                }
                doc.tracks.push_back(std::move(mt));
            }

#ifndef WAUVIO_SCORE_NO_SFX
            if (embed_sfx && !sc.sfx_events.empty()) {
                MvpTrack sfx_track;
                sfx_track.name  = "SFX";
                sfx_track.type  = 0u; // Audio
                sfx_track.color = {0.92f, 0.54f, 0.26f, 1.0f};
                sfx_track.gain  = 1.0f;
                for (const auto& ev : sc.sfx_events) {
                    if (!sc.is_audible(ev)) continue;
                    StereoBuffer audio = render_detail::render_sfx_event(ev, sc, sample_rate);
                    if (audio.empty()) continue;
                    const int32_t asset_idx = static_cast<int32_t>(doc.embedded_assets.size());
                    MvpEmbeddedAsset asset;
                    asset.display_name = ev.name.empty() ? ev.preset : ev.name;
                    asset.source_path  = ev.preset;
                    asset.sample_rate  = static_cast<uint32_t>(sample_rate);
                    asset.left         = std::move(audio.L);
                    asset.right        = std::move(audio.R);
                    const double dur_sec = static_cast<double>(asset.left.size()) / static_cast<double>(sample_rate);
                    doc.embedded_assets.push_back(std::move(asset));

                    MvpClip clip;
                    clip.name                 = ev.name.empty() ? ev.preset : ev.name;
                    clip.embedded_asset_index = asset_idx;
                    clip.start_sec            = ev.start_in_seconds ? ev.start_sec : sc.beat_to_seconds(ev.start_beat);
                    clip.duration_sec         = dur_sec;
                    clip.gain                 = ev.gain;
                    sfx_track.clips.push_back(std::move(clip));
                }
                if (!sfx_track.clips.empty()) doc.tracks.push_back(std::move(sfx_track));
            }
            if (embed_sfx && !sc.scene_events.empty()) {
                StereoBuffer audio = render_detail::render_scenes(sc, sc.total_seconds(), sample_rate);
                if (!audio.empty()) {
                    MvpTrack scene_track;
                    scene_track.name  = "Scene";
                    scene_track.type  = 0u; // Audio
                    scene_track.color = {0.36f, 0.62f, 0.55f, 1.0f};
                    scene_track.gain  = 1.0f;
                    MvpClip clip;
                    clip.name                 = "Scene";
                    clip.embedded_asset_index = static_cast<int32_t>(doc.embedded_assets.size());
                    clip.start_sec            = 0.0;
                    clip.duration_sec         = static_cast<double>(audio.size()) / static_cast<double>(sample_rate);
                    clip.gain                 = 1.0f;
                    MvpEmbeddedAsset asset;
                    asset.display_name = "Scene";
                    asset.source_path  = "scene";
                    asset.sample_rate  = static_cast<uint32_t>(sample_rate);
                    asset.left         = std::move(audio.L);
                    asset.right        = std::move(audio.R);
                    doc.embedded_assets.push_back(std::move(asset));
                    scene_track.clips.push_back(std::move(clip));
                    doc.tracks.push_back(std::move(scene_track));
                }
            }
#else
            (void)embed_sfx;
#endif

            return doc;
        }

        /// Export a Score directly to a Melovio Studio `.mvp` project file on disk.
        inline void export_mvp(const Score& sc, const std::string& mvp_path,
                               int sample_rate = 48000, bool embed_sfx = true) {
            const auto doc = to_mvp(sc, sample_rate, embed_sfx);
            auto r = ::melovio::format::saveMvpDocument(mvp_path, doc);
            if (!r.ok()) throw ScoreError("export_mvp failed: " + r.error());
        }

        /// Convert a `.wscore` file on disk directly to a Melovio Studio `.mvp` project file.
        inline void export_mvp_file(const std::string& wscore_path, const std::string& mvp_path,
                                    int sample_rate = 48000, bool embed_sfx = true) {
            export_mvp(load(wscore_path), mvp_path, sample_rate, embed_sfx);
        }

        // =====================================================================
        //  Import Melovio Studio MvpDocument (.mvp) -> Score AST (.wscore)
        // =====================================================================

        inline Score from_mvp(const ::melovio::format::MvpDocument& doc) {
            Score sc;
            sc.title       = doc.name;
            sc.author      = doc.author;
            sc.tempo       = (doc.bpm > 10.0) ? doc.bpm : 120.0;
            sc.meter_num   = (doc.time_sig_num > 0) ? doc.time_sig_num : 4;
            sc.meter_den   = (doc.time_sig_den > 0) ? doc.time_sig_den : 4;
            sc.master_gain = doc.master_gain;

            for (const auto& slot : doc.master_fx_chain) {
                FxSpec fx;
                if (mvp_detail::mvp_slot_to_fx_spec(slot, fx)) sc.master_fx.push_back(std::move(fx));
            }
            if (doc.master_settings.enabled) {
                sc.master_preset   = mvp_detail::mvp_master_preset_name(doc.master_settings.preset);
                sc.master_lufs     = doc.master_settings.target_lufs;
                sc.has_master_lufs = true;
            }

            const double bsec = sc.beat_seconds();

            for (const auto& mt : doc.tracks) {
                if (mt.type == 0u) continue; // Audio tracks don't map to note tracks (SFX/clips remain audio)

                TrackDef tr;
                tr.name = mt.name;
                tr.gain = mt.gain;
                tr.pan  = mt.pan;
                tr.mute = mt.mute;
                tr.solo = mt.solo;
                for (const auto& slot : mt.fx_chain) {
                    FxSpec fx;
                    if (mvp_detail::mvp_slot_to_fx_spec(slot, fx)) tr.fx.push_back(std::move(fx));
                }

                if (mt.type == 1u) {
                    tr.kind = TrackKind::Vocal;
                    tr.source = !mt.vocal.external_voicebank_path.empty()
                              ? mt.vocal.external_voicebank_path
                              : (mt.vocal.voice_id.empty() ? "yune" : mt.vocal.voice_id);
                    tr.vocal_persona         = mt.vocal.persona_name;
                    tr.vocal_persona_amount  = mt.vocal.persona_amount;
                    tr.vocal_natural         = mt.vocal.natural_amount;
                    tr.vocal_auto_expression = mt.vocal.auto_expression;
                    tr.vocal_humanize        = mt.vocal.humanize_on;
                    tr.vocal_phrasing        = mt.vocal.phrasing_preset;
                    tr.vocal_phrasing_amount = mt.vocal.phrasing_amount;
                    tr.vocal_chain           = mt.vocal.vocal_fx_preset;
                    tr.vocal_doubles         = mt.vocal.ensemble_doubles;
                    if (mt.vocal.ensemble_harmony_semitones != 0) {
                        tr.vocal_harmonies.push_back({mt.vocal.ensemble_harmony_semitones, 0.0f, mt.vocal.ensemble_harmony_gain});
                    }
                    for (const auto& vn : mt.vocal.notes) {
                        if (vn.speech_mode) {
                            VocalSayEvent se;
                            se.start_beat   = vn.start_sec / bsec;
                            se.duration_sec = vn.duration_sec;
                            se.text         = vn.lyric;
                            se.kind         = vn.speech_kind;
                            se.midi_note    = vn.midi_note;
                            se.velocity     = vn.velocity;
                            se.accent       = vn.speech_accent;
                            tr.say_events.push_back(std::move(se));
                            continue;
                        }
                        NoteEvent ev;
                        ev.start_beat      = vn.start_sec / bsec;
                        ev.duration_beats  = std::max(0.0625, vn.duration_sec / bsec);
                        ev.midi_notes      = { vn.midi_note };
                        ev.lyric           = vn.lyric;
                        ev.dynamics        = wauvio::music::velocity_to_dynamics(vn.velocity);
                        ev.ornament        = vn.ornament;
                        ev.ornament_depth  = vn.ornament_depth;
                        ev.vibrato_depth   = vn.vibrato_depth;
                        ev.vibrato_rate    = vn.vibrato_rate;
                        ev.vibrato_delay   = vn.vibrato_delay;
                        ev.portamento      = vn.portamento;
                        ev.phrasing        = vn.phrasing_preset;
                        ev.phrasing_amount = vn.phrasing_amount;
                        if (vn.pitch_bend.size() >= 2 && std::fabs(vn.pitch_bend[0].second) >= 0.5 &&
                            std::fabs(vn.pitch_bend[1].second) < 0.25) {
                            ev.glide_from_midi = std::clamp(vn.midi_note + static_cast<int>(std::llround(vn.pitch_bend[0].second)), 0, 127);
                            ev.glide_time_sec  = std::max(0.02, vn.pitch_bend[1].first);
                        }
                        tr.events.push_back(std::move(ev));
                    }
                } else {
                    // Midi track (type == 2)
                    const std::string lin = detail::lower_ascii(mt.midi.instrument_name);
                    const bool looks_kit = (lin.find("kit") != std::string::npos || lin == "808" || lin == "909");
                    tr.kind   = looks_kit ? TrackKind::Drums : TrackKind::Instrument;
                    tr.source = mt.midi.instrument_name.empty() ? "AcousticGrandPiano" : mt.midi.instrument_name;
                    if (!mt.midi.sf2_path.empty()) {
                        tr.sf2_path    = mt.midi.sf2_path;
                        tr.sf2_bank    = mt.midi.sf2_bank;
                        tr.sf2_program = mt.midi.sf2_program;
                    }

                    auto notes = mt.midi.notes;
                    std::stable_sort(notes.begin(), notes.end(),
                                     [](const ::melovio::format::MvpMidiNote& a, const ::melovio::format::MvpMidiNote& b) {
                                         if (std::fabs(a.start_sec - b.start_sec) > 1e-4) return a.start_sec < b.start_sec;
                                         return a.midi_note < b.midi_note;
                                     });
                    for (size_t i = 0; i < notes.size();) {
                        NoteEvent ev;
                        ev.start_beat     = notes[i].start_sec / bsec;
                        ev.duration_beats = std::max(0.0625, notes[i].duration_sec / bsec);
                        ev.dynamics       = wauvio::music::velocity_to_dynamics(notes[i].velocity);
                        ev.midi_notes.push_back(notes[i].midi_note);
                        size_t j = i + 1;
                        if (tr.kind == TrackKind::Instrument) {
                            while (j < notes.size() &&
                                   std::fabs(notes[j].start_sec - notes[i].start_sec) < 0.01 &&
                                   std::fabs(notes[j].duration_sec - notes[i].duration_sec) < 0.05) {
                                ev.midi_notes.push_back(notes[j].midi_note);
                                ++j;
                            }
                        }
                        tr.events.push_back(std::move(ev));
                        i = j;
                    }
                }
                sc.tracks.push_back(std::move(tr));
            }
            return sc;
        }

        /// Load a Melovio Studio `.mvp` project file into a Score AST.
        inline Score import_mvp(const std::string& mvp_path) {
            auto r = ::melovio::format::loadMvpDocument(mvp_path);
            if (!r.ok()) throw ScoreError("import_mvp failed: " + r.error());
            return from_mvp(r.value());
        }

        /// Convert a Melovio Studio `.mvp` project file into an editable `.wscore` file on disk.
        inline void mvp_to_wscore_file(const std::string& mvp_path, const std::string& wscore_path) {
            save_wscore(import_mvp(mvp_path), wscore_path);
        }

    } // namespace score
} // namespace wauvio
