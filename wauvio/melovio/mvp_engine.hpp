#pragma once

#include "../ext.hpp"
#include "../fx.hpp"
#include "../compose.hpp"
#include "../sf2.hpp"
#include "../vocal/v3_fx.hpp"
#include "mvc_resolver.hpp"
#include "mvp_schema.hpp"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <stdexcept>
#include <string>
#include <vector>

namespace wauvio {

    // ---- Expose .mvc direct loading & unified voicebank loader inside wauvio::vocal::v3 ----
    namespace vocal {
        namespace v3 {

            /// Directly parses a Melovio .mvc derived voicebank via Cask into a Yune V3 VoiceProfile.
            inline bool load_mvc(const std::string& path, VoiceProfile& out, std::string* err = nullptr) {
                auto r = ::melovio::format::loadMvc(path);
                if (!r.ok()) {
                    if (err) *err = r.error();
                    return false;
                }
                out = ::melovio::format::resolveMvcToProfile(r.value());
                return true;
            }

            /// Unified external voicebank loader: accepts either .mvc (Melovio Cask) or .wvc (Wauvio text).
            inline bool load_voicebank(const std::string& path, VoiceProfile& out, std::string* err = nullptr) {
                return ::melovio::format::loadAnyVoicebank(path, out, err);
            }

            /// Translates a Melovio .mvc voicebank into a plain-text Wauvio .wvc file.
            inline bool translate_mvc_to_wvc(const std::string& mvc_path,
                                             const std::string& wvc_out_path,
                                             std::string* err = nullptr) {
                VoiceProfile prof;
                if (!load_mvc(mvc_path, prof, err)) return false;
                if (!save_profile(prof, wvc_out_path)) {
                    if (err) *err = "Failed to write .wvc file: " + wvc_out_path;
                    return false;
                }
                return true;
            }

            /// Translates a plain-text Wauvio .wvc voicebank into a self-contained Melovio .mvc file.
            inline bool translate_wvc_to_mvc(const std::string& wvc_path,
                                             const std::string& mvc_out_path,
                                             std::string* err = nullptr) {
                return ::melovio::format::exportWvcToMvc(wvc_path, mvc_out_path, err);
            }

        } // namespace v3
    } // namespace vocal

    // ---- Melovio Project (.mvp) Load / Render / Export API inside Wauvio-CPP ----
    namespace melovio {

        using Document      = ::melovio::format::MvpDocument;
        using Track         = ::melovio::format::MvpTrack;
        using Clip          = ::melovio::format::MvpClip;
        using FxSlot        = ::melovio::format::MvpFxSlot;
        using VocalNote     = ::melovio::format::MvpVocalNote;
        using VocalTrack    = ::melovio::format::MvpVocalTrack;
        using MvcVoice      = ::melovio::format::MvcVoice;

        inline Document load_mvp(const std::string& path) {
            auto r = ::melovio::format::loadMvpDocument(path);
            if (!r.ok()) throw std::runtime_error("load_mvp failed: " + r.error());
            return r.value();
        }

        inline void save_mvp(const std::string& path, const Document& doc) {
            auto r = ::melovio::format::saveMvpDocument(path, doc);
            if (!r.ok()) throw std::runtime_error("save_mvp failed: " + r.error());
        }

        namespace detail {
            inline fx::Chain build_fx_chain(const std::vector<FxSlot>& slots, int sr) {
                using namespace wauvio::fx;
                Chain chain;
                for (const auto& s : slots) {
                    if (s.bypass) continue;
                    const auto& p = s.params;
                    switch (s.type) {
                        case 0: { auto e = std::make_unique<Utility>(); e->gain_db = p[0]; e->pan = p[1]; e->mono = p[2] > 0.5f; chain.add(std::move(e)); break; }
                        case 1: { auto e = std::make_unique<EQ>(); if (p[0] > 20.f) e->highpass(p[0], 12); e->low_shelf(120, p[1]); e->peak(std::max(60.f, p[2]), p[3], std::max(0.2f, p[4])); e->high_shelf(8000, p[5]); chain.add(std::move(e)); break; }
                        case 2: { auto e = std::make_unique<Compressor>(); e->threshold_db = p[0]; e->ratio = std::max(1.f, p[1]); e->attack_ms = std::max(0.5f, p[2]); e->release_ms = std::max(10.f, p[3]); e->makeup_db = p[4]; e->mix = p[5]; chain.add(std::move(e)); break; }
                        case 3: { auto e = std::make_unique<Limiter>(); e->ceiling_db = p[0]; e->input_gain_db = p[1]; e->release_ms = std::max(10.f, p[2]); chain.add(std::move(e)); break; }
                        case 4: { auto e = std::make_unique<Gate>(); e->threshold_db = p[0]; e->range_db = p[1]; chain.add(std::move(e)); break; }
                        case 7: { auto e = std::make_unique<Saturator>(); e->drive_db = p[1]; e->mix = p[3]; chain.add(std::move(e)); break; }
                        case 8: { auto e = std::make_unique<Bitcrusher>(); e->bits = std::max(2.f, p[0]); e->downsample = std::max(1.f, p[1]); e->mix = p[2]; chain.add(std::move(e)); break; }
                        case 11:{ auto e = std::make_unique<StereoChorus>(); e->rate_hz = std::max(0.05f, p[0]); e->depth_ms = std::max(0.1f, p[1]); e->mix = p[4]; chain.add(std::move(e)); break; }
                        case 12:{ auto e = std::make_unique<StereoDelay>(); e->time_ms = std::max(10.f, p[0]); e->feedback = std::clamp(static_cast<double>(p[1]), 0.0, 0.92); e->ping_pong = p[2] > 0.5f; e->mix = p[4]; chain.add(std::move(e)); break; }
                        case 13:{ auto e = std::make_unique<StereoImager>(); e->width = p[0]; e->mono_below_hz = p[3]; chain.add(std::move(e)); break; }
                        case 14:{ auto e = std::make_unique<FdnReverb>(); e->decay_s = std::max(0.1f, p[0]); e->size = std::max(0.4f, p[2]); e->mix = p[5]; chain.add(std::move(e)); break; }
                        default: break;
                    }
                }
                (void)sr;
                return chain;
            }

            inline StereoBuffer render_vocal_track(const VocalTrack& vt, double bpm, int sr) {
                using namespace wauvio::vocal::v3;
                static const char* kExprNames[13] = {
                    "volume", "brightness", "breath", "tension", "formant_shift", "mouth_open",
                    "growl", "tremor", "fry", "air", "register", "reg_auto", "natural"
                };

                VoiceProfile prof = ::melovio::format::findBuiltinVoiceProfile(vt.voice_id);
                if (!vt.external_voicebank_path.empty()) {
                    VoiceProfile ext;
                    if (load_voicebank(vt.external_voicebank_path, ext)) prof = std::move(ext);
                }

                Singer singer(prof);
                singer.set_tempo(bpm > 0.0 ? bpm : 120.0);
                singer.natural(vt.natural_amount);
                singer.auto_expression(vt.auto_expression);
                if (vt.humanize_on) singer.humanize();
                if (!vt.persona_name.empty() && vt.persona_name != "Normal") {
                    singer.persona(vt.persona_name, vt.persona_amount);
                }
                if (!vt.phrasing_preset.empty()) {
                    singer.phrasing_preset(vt.phrasing_preset, vt.phrasing_amount);
                }
                singer.elision(vt.elision);
                singer.phrase_shaping(vt.phrase_shaping);
                singer.fast_clarity(vt.fast_clarity);
                singer.fricative_polish(vt.fricative_polish);
                singer.body_warmth(vt.body_warmth);
                singer.low_reg_identity(vt.low_reg_identity);
                singer.transition_glue(vt.transition_glue);
                singer.glottal_realism(vt.glottal_realism);
                singer.open_tract(vt.open_tract);
                singer.source_realism(vt.source_realism);
                singer.coart_bursts(vt.coart_bursts);
                singer.head_bloom(vt.head_bloom);
                singer.micro_prosody(vt.micro_prosody);

                for (const auto& n : vt.notes) {
                    if (n.duration_sec <= 0.005) continue;
                    if (n.speech_mode) {
                        singer.rest_sec(n.start_sec - singer.cursor());   // say() speaks at the cursor
                        singer.say(n.lyric.empty() ? "あ" : n.lyric, n.duration_sec, n.speech_kind,
                                   n.midi_note, n.velocity, n.speech_accent);
                        continue;
                    }
                    NoteRef ref = singer.note_at(n.start_sec, n.midi_note, n.duration_sec,
                                                 n.lyric.empty() ? "あ" : n.lyric, n.velocity);
                    ref.portamento(n.portamento);
                    if (n.vibrato_depth >= 0.0f) {
                        ref.vibrato(n.vibrato_depth, n.vibrato_rate, n.vibrato_delay, n.vibrato_fade);
                    }
                    if (!n.phrasing_preset.empty()) {
                        ref.phrase_preset(n.phrasing_preset, n.phrasing_amount);
                    }
                    Curve bend = n.pitch_bend;
                    if (!n.ornament.empty()) {
                        Curve orn = make_ornament(n.ornament, n.duration_sec, n.ornament_depth);
                        bend = bend.empty() ? std::move(orn) : curve_add(bend, orn);
                    }
                    if (!bend.empty()) ref.bend(bend);
                }
                if (!vt.phrase_pitch_curve.empty()) singer.phrase_pitch_curve(vt.phrase_pitch_curve);
                for (size_t ch = 0; ch < 13; ++ch) {
                    if (!vt.expr_lanes[ch].empty()) singer.lane(kExprNames[ch], vt.expr_lanes[ch]);
                }

                MicModel mic;
                mic.proximity = vt.mic_proximity; mic.air = vt.mic_air;
                mic.de_ess = vt.mic_de_ess; mic.mouth_noise = vt.mic_mouth_noise;
                const bool use_mic = (mic.proximity > 0.f || mic.air > 0.f || mic.de_ess > 0.f || mic.mouth_noise > 0.f);
                const bool use_fx = !vt.vocal_fx_preset.empty() && vt.vocal_fx_preset != "none";
                StereoBuffer st;
                if (vt.ensemble_doubles > 0 || vt.ensemble_harmony_semitones != 0) {
                    Ensemble ens;
                    ens.add(singer, "lead");
                    if (vt.ensemble_doubles > 0) ens.add_double(singer, vt.ensemble_doubles);
                    if (vt.ensemble_harmony_semitones != 0)
                        ens.add_harmony(singer, vt.ensemble_harmony_semitones, "", 0.0f, vt.ensemble_harmony_gain);
                    st = ens.render_stereo(sr);
                    if (use_mic) { apply_mic(st.L, sr, mic); apply_mic(st.R, sr, mic); }
                    if (use_fx) st = process_vocal(std::move(st), vt.vocal_fx_preset, sr, bpm);
                } else {
                    Buffer mono = singer.render(sr);
                    if (use_fx) {
                        st = process_vocal(std::move(mono), vt.vocal_fx_preset, use_mic ? &mic : nullptr, sr, bpm);
                    } else {
                        if (use_mic) apply_mic(mono, sr, mic);
                        st = pan_mono(mono, 0.0f, sr);
                    }
                }
                st.sub_flags = static_cast<uint8_t>(st.sub_flags | SUB_VOCAL);
                merge_singers(st.singers, { make_singer_tag(singer.profile().id, VOCAL_GEN_V3) });
                return st;
            }

            /// The track's SoundFont preset if it can be loaded, else its named instrument, else a piano,
            /// so a project from another computer still plays every note.
            inline wauvio::music::InstrumentPtr find_midi_instrument(const ::melovio::format::MvpMidiTrack& mt) {
                if (!mt.sf2_path.empty() && std::filesystem::exists(mt.sf2_path)) {
                    if (auto inst = wauvio::sf2::SoundFont(mt.sf2_path).create_instrument(mt.sf2_bank, 0, mt.sf2_program))
                        return inst;
                }
                if (auto inst = wauvio::instruments::create_by_name(mt.instrument_name)) return inst;
#ifndef WAUVIO_NO_BUILTIN_INSTRUMENTS
                return std::make_shared<wauvio::instruments::AcousticGrandPiano>();
#else
                return std::make_shared<wauvio::music::BasicSynthInstrument>();
#endif
            }

            inline StereoBuffer render_midi_track(const ::melovio::format::MvpMidiTrack& mt, int sr) {
                std::shared_ptr<wauvio::music::DrumKit> kit;
                if (mt.sf2_path.empty()) kit = wauvio::instruments::create_kit_by_name(mt.instrument_name);
                const wauvio::music::InstrumentPtr inst = kit ? nullptr : find_midi_instrument(mt);

                wauvio::seq::MasterBus bus(sr);
                uint32_t take = 0;
                for (const auto& n : mt.notes) {
                    ++take;
                    if (n.duration_sec <= 0.0 || n.velocity <= 0.0f || n.midi_note < 0 || n.midi_note > 127) continue;
                    const double velocity = std::min(1.0, static_cast<double>(n.velocity));
                    const auto   dynamics = wauvio::music::velocity_to_dynamics(velocity);
                    const double level    = velocity / wauvio::music::dynamics_to_velocity(dynamics);
                    StereoBuffer audio;
                    if (kit) {
                        audio = kit->play(n.midi_note, dynamics, std::max(0.35, n.duration_sec), sr, take).audio;
                        apply_gain(audio, static_cast<float>(level));
                    } else {
                        wauvio::music::Note note(n.midi_note, n.duration_sec, dynamics);
                        note.expression = level;
                        note.take = take;
                        audio = inst->play(note, sr).audio;
                    }
                    if (!audio.empty()) bus.schedule(std::move(audio), n.start_sec);
                }
                return bus.mix_stereo();
            }
        } // namespace detail

        /// Renders a loaded Melovio .mvp Document completely headlessly inside Wauvio-CPP.
        inline StereoBuffer render_mvp(const Document& doc, int sample_rate = 0) {
            const int sr = sample_rate > 0 ? sample_rate : static_cast<int>(doc.sample_rate > 0 ? doc.sample_rate : 48000u);
            wauvio::seq::MasterBus bus(sr);

            bool any_solo = false;
            for (const auto& t : doc.tracks) if (t.solo) { any_solo = true; break; }

            for (const auto& t : doc.tracks) {
                const bool audible = any_solo ? t.solo : !t.mute;
                if (!audible) continue;

                StereoBuffer tr_audio;
                if (t.type == 1u && !t.vocal.notes.empty()) {
                    tr_audio = detail::render_vocal_track(t.vocal, doc.bpm, sr);
                } else if (t.type == 2u && !t.midi.notes.empty()) {
                    tr_audio = detail::render_midi_track(t.midi, sr);
                } else {
                    wauvio::seq::MasterBus tr_bus(sr);
                    std::unordered_map<std::string, StereoBuffer> wav_cache;
                    for (const auto& c : t.clips) {
                        StereoBuffer clip_sb;
                        if (c.embedded_asset_index >= 0 &&
                            static_cast<std::size_t>(c.embedded_asset_index) < doc.embedded_assets.size()) {
                            const auto& ea = doc.embedded_assets[static_cast<std::size_t>(c.embedded_asset_index)];
                            if (ea.left.empty()) continue;
                            const int esr = ea.sample_rate > 0u ? static_cast<int>(ea.sample_rate) : sr;
                            clip_sb.L = (esr == sr) ? ea.left : wauvio::fx::resample_linear(ea.left, esr, sr);
                            const auto& er = (ea.right.size() == ea.left.size()) ? ea.right : ea.left;
                            clip_sb.R = (esr == sr) ? er : wauvio::fx::resample_linear(er, esr, sr);
                        } else if (!c.audio_path.empty() && std::filesystem::exists(c.audio_path)) {
                            auto it = wav_cache.find(c.audio_path);
                            if (it == wav_cache.end()) {
                                auto wav = wauvio::fx::read_wav(c.audio_path);
                                if (wav.channels.empty() || wav.sample_rate <= 0) continue;
                                StereoBuffer decoded;
                                decoded.provenance  = wav.provenance;
                                decoded.watermarked = wav.watermarked;
                                decoded.sub_flags   = wav.sub_flags;
                                decoded.singers     = wav.singers;
                                decoded.L = (wav.sample_rate == sr) ? wav.channels[0]
                                                                    : wauvio::fx::resample_linear(wav.channels[0], wav.sample_rate, sr);
                                decoded.R = (wav.channels.size() >= 2)
                                    ? ((wav.sample_rate == sr) ? wav.channels[1]
                                                               : wauvio::fx::resample_linear(wav.channels[1], wav.sample_rate, sr))
                                    : decoded.L;
                                it = wav_cache.emplace(c.audio_path, std::move(decoded)).first;
                            }
                            clip_sb = it->second;
                        } else {
                            continue;
                        }
                        // Honour MvpClip trim (source_offset_sec, duration_sec) and fade_in_sec / fade_out_sec
                        const size_t full_n = clip_sb.size();
                        const size_t off_s = (c.source_offset_sec > 0.0) ? std::min(full_n, static_cast<size_t>(c.source_offset_sec * sr)) : 0u;
                        const size_t dur_s = (c.duration_sec > 0.0) ? std::min(full_n - off_s, static_cast<size_t>(c.duration_sec * sr)) : (full_n - off_s);
                        if (dur_s == 0u) continue;
                        if (off_s > 0u || dur_s < full_n) {
                            clip_sb.L.assign(clip_sb.L.begin() + static_cast<std::ptrdiff_t>(off_s), clip_sb.L.begin() + static_cast<std::ptrdiff_t>(off_s + dur_s));
                            clip_sb.R.assign(clip_sb.R.begin() + static_cast<std::ptrdiff_t>(off_s), clip_sb.R.begin() + static_cast<std::ptrdiff_t>(off_s + dur_s));
                        }
                        const size_t fi = (c.fade_in_sec > 0.0) ? std::min(dur_s, static_cast<size_t>(c.fade_in_sec * sr)) : 0u;
                        const size_t fo = (c.fade_out_sec > 0.0) ? std::min(dur_s, static_cast<size_t>(c.fade_out_sec * sr)) : 0u;
                        for (size_t k = 0; k < fi; ++k) { const float g = static_cast<float>(k) / static_cast<float>(fi); clip_sb.L[k] *= g; clip_sb.R[k] *= g; }
                        for (size_t k = 0; k < fo; ++k) { const float g = static_cast<float>(k) / static_cast<float>(fo); clip_sb.L[dur_s - 1 - k] *= g; clip_sb.R[dur_s - 1 - k] *= g; }
                        tr_bus.schedule(std::move(clip_sb), c.start_sec, c.gain);
                    }
                    tr_audio = tr_bus.mix_stereo();
                }

                if (tr_audio.empty()) continue;
                auto chain = detail::build_fx_chain(t.fx_chain, sr);
                if (!chain.empty()) chain.process(tr_audio, sr, true);

                // Apply track pan & gain
                const double pan_norm = (std::clamp(static_cast<double>(t.pan), -1.0, 1.0) + 1.0) * 0.5;
                const float gl = t.gain * static_cast<float>(std::cos(pan_norm * PI * 0.5));
                const float gr = t.gain * static_cast<float>(std::sin(pan_norm * PI * 0.5));
                for (size_t i = 0; i < tr_audio.size(); ++i) {
                    tr_audio.L[i] *= gl;
                    tr_audio.R[i] *= gr;
                }
                bus.schedule(std::move(tr_audio), 0.0, 1.0f);
            }

            StereoBuffer out = bus.mix_stereo();
            if (!out.empty()) {
                auto mchain = detail::build_fx_chain(doc.master_fx_chain, sr);
                if (!mchain.empty()) mchain.process(out, sr, true);
                apply_gain(out, doc.master_gain);
                if (doc.master_settings.enabled) {
                    wauvio::fx::MasterSettings ms;
                    ms.preset = static_cast<wauvio::fx::MasterPreset>(std::clamp(doc.master_settings.preset, 0, 5));
                    ms.target_lufs = doc.master_settings.target_lufs;
                    ms.ceiling_dbtp = doc.master_settings.ceiling_dbtp;
                    ms.glue = doc.master_settings.glue;
                    ms.saturation = doc.master_settings.saturation;
                    ms.width = doc.master_settings.width;
                    ms.tilt_db = doc.master_settings.tilt_db;
                    ms.bass_mono = doc.master_settings.bass_mono;
                    wauvio::fx::master(out, sr, ms);
                    out.sub_flags = static_cast<uint8_t>(out.sub_flags | SUB_FX);
                }
            }
            return out;
        }

        inline StereoBuffer render_mvp_file(const std::string& mvp_path, int sample_rate = 0) {
            return render_mvp(load_mvp(mvp_path), sample_rate);
        }

        /// Exports a Wauvio Yune V3 Singer directly into a Melovio Studio .mvp project file!
        inline void export_mvp_from_singer(const wauvio::vocal::v3::Singer& singer,
                                           const std::string& mvp_path,
                                           const std::string& project_name = "Wauvio Vocal Export",
                                           double bpm = 120.0) {
            Document doc;
            doc.name = project_name;
            doc.bpm = bpm;
            doc.sample_rate = static_cast<std::uint32_t>(global_config().sample_rate);

            Track tr;
            tr.name = singer.profile().display;
            tr.type = 1u; // VocalSynth
            tr.color = {0.82f, 0.36f, 0.58f, 1.0f};
            tr.vocal.voice_id = singer.profile().id;
            tr.vocal.natural_amount = singer.style().natural;
            tr.vocal.elision = singer.style().elision;
            tr.vocal.phrase_shaping = singer.style().phrase_shaping;
            tr.vocal.fast_clarity = singer.style().fast_clarity;
            tr.vocal.fricative_polish = singer.style().fricative_polish;
            tr.vocal.body_warmth = singer.style().body_warmth;
            tr.vocal.low_reg_identity = singer.style().low_reg_identity;
            tr.vocal.transition_glue = singer.style().transition_glue;
            tr.vocal.glottal_realism = singer.style().glottal_realism;
            tr.vocal.open_tract = singer.style().open_tract;
            tr.vocal.source_realism = singer.style().source_realism;
            tr.vocal.coart_bursts = singer.style().coart_bursts;
            tr.vocal.head_bloom = singer.style().head_bloom;
            tr.vocal.micro_prosody = singer.style().micro_prosody;

            for (const auto& sn : singer.notes()) {
                VocalNote vn;
                vn.start_sec = sn.start;
                vn.duration_sec = sn.dur;
                vn.midi_note = static_cast<int>(std::llround(sn.midi));
                vn.velocity = sn.vel;
                if (!sn.event.empty()) {
                    vn.lyric = sn.event;
                } else {
                    std::string lyr;
                    for (const auto& m : sn.morae) lyr += m.text;
                    vn.lyric = lyr.empty() ? "あ" : lyr;
                }
                vn.pitch_bend = sn.bend;
                tr.vocal.notes.push_back(std::move(vn));
            }
            doc.tracks.push_back(std::move(tr));
            save_mvp(mvp_path, doc);
        }

        /// Exports a Wauvio music::Arrangement into a Melovio Studio .mvp project (writing track WAV stems alongside).
        inline void export_mvp_from_arrangement(const wauvio::music::Arrangement& arr,
                                                const std::string& mvp_path,
                                                const std::string& project_name = "Wauvio Arrangement",
                                                int sample_rate = 48000) {
            if (sample_rate <= 0) sample_rate = 48000;
            namespace fs = std::filesystem;
            const fs::path p(mvp_path);
            const fs::path stems_dir = p.parent_path() / (p.stem().string() + "_stems");
            fs::create_directories(stems_dir);

            Document doc;
            doc.name = project_name;
            doc.bpm = arr.tempo.bpm > 0.0 ? arr.tempo.bpm : 120.0;
            doc.sample_rate = static_cast<std::uint32_t>(sample_rate);

            StereoBuffer rendered = arr.render(sample_rate);
            const fs::path stem_wav = stems_dir / "arrangement_mix.wav";
            RenderOptions ro;
            ro.sample_rate = sample_rate;
            ro.bit_depth = 24;
            ro.normalize = false;
            wauvio::render(rendered, stem_wav.string(), ro);

            Track tr;
            tr.name = "Arrangement";
            tr.type = 0u; // Audio
            Clip cl;
            cl.name = project_name;
            cl.audio_path = stem_wav.string();
            cl.start_sec = 0.0;
            cl.duration_sec = static_cast<double>(rendered.L.size()) / static_cast<double>(sample_rate);
            tr.clips.push_back(std::move(cl));
            doc.tracks.push_back(std::move(tr));
            save_mvp(mvp_path, doc);
        }

        /// Exports a Wauvio ComposedSong into a Melovio Studio .mvp project.
        inline void export_mvp_from_song(const wauvio::compose::ComposedSong& song,
                                         const std::string& mvp_path,
                                         const std::string& project_name = "Wauvio Composed Song",
                                         int sample_rate = 48000) {
            export_mvp_from_arrangement(song.arrangement, mvp_path, project_name, sample_rate);
        }

    } // namespace melovio
} // namespace wauvio
