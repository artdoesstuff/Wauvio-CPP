#ifndef MELOVIO_FORMAT_MVP_SCHEMA_HPP
#define MELOVIO_FORMAT_MVP_SCHEMA_HPP
#pragma once

#include "Cask.hpp"

#include <array>
#include <cstdint>
#include <filesystem>
#include <string>
#include <utility>
#include <vector>

namespace melovio::format {

inline constexpr const char* MVP_EXT = ".mvp";

struct MvpFxSlot {
    std::uint8_t type = 0u;
    bool bypass = false;
    std::array<float, 8> params = {0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f};
    std::string extra_path;
};

struct MvpEmbeddedAsset {
    std::string display_name;
    std::string source_path;
    std::uint32_t sample_rate = 48000u;
    std::vector<float> left;
    std::vector<float> right;
};

struct MvpClip {
    std::string name;
    std::string audio_path;
    std::int32_t embedded_asset_index = -1;
    double start_sec = 0.0;
    double duration_sec = 4.0;
    double source_offset_sec = 0.0;
    double fade_in_sec = 0.0;
    double fade_out_sec = 0.0;
    float gain = 1.0f;
};

struct MvpVocalNote {
    double start_sec = 0.0;
    double duration_sec = 0.5;
    int midi_note = 69;
    std::string lyric = "あ";
    float velocity = 0.78f;
    std::string ornament;
    float ornament_depth = 1.0f;
    float vibrato_depth = -1.0f;
    float vibrato_rate = -1.0f;
    float vibrato_delay = -1.0f;
    float vibrato_fade = -1.0f;
    float portamento = 0.06f;
    bool speech_mode = false;
    std::string speech_kind = "statement";
    int speech_accent = -1;
    std::vector<std::pair<double, double>> pitch_bend;
    std::string phrasing_preset;
    float phrasing_amount = 1.0f;
};

struct MvpVocalTrack {
    int vocal_generation = 3;
    std::string voice_id;
    std::string external_voicebank_path;
    std::string persona_name = "Normal";
    float persona_amount = 1.0f;
    float natural_amount = 0.6f;
    bool auto_expression = true;
    bool humanize_on = false;
    float elision = 0.55f;
    float phrase_shaping = 0.60f;
    float fast_clarity = 0.65f;
    float fricative_polish = 0.65f;
    float body_warmth = 0.55f;
    float low_reg_identity = 0.65f;
    float transition_glue = 0.60f;
    float glottal_realism = 0.60f;
    float open_tract = 0.65f;
    float source_realism = 0.60f;
    float coart_bursts = 0.65f;
    float head_bloom = 0.65f;
    float micro_prosody = 0.60f;
    std::string phrasing_preset;
    float phrasing_amount = 1.0f;
    std::string vocal_fx_preset = "natural";
    float mic_proximity = 0.0f;
    float mic_air = 0.0f;
    float mic_de_ess = 0.0f;
    float mic_mouth_noise = 0.0f;
    int ensemble_doubles = 0;
    int ensemble_harmony_semitones = 0;
    float ensemble_harmony_gain = 0.55f;
    std::vector<MvpVocalNote> notes;
    std::vector<std::pair<double, double>> phrase_pitch_curve;
    std::array<std::vector<std::pair<double, double>>, 13> expr_lanes;
};

struct MvpMidiNote {
    double start_sec = 0.0;
    double duration_sec = 0.5;
    int midi_note = 60;
    float velocity = 0.8f;
};

struct MvpMidiTrack {
    std::string instrument_name = "AcousticGrandPiano";
    std::string sf2_path;
    int sf2_bank = 0;
    int sf2_program = 0;
    std::vector<MvpMidiNote> notes;
};

struct MvpTrack {
    std::string name;
    std::uint8_t type = 0u; ///< 0=Audio, 1=VocalSynth, 2=Midi
    std::array<float, 4> color = {0.26f, 0.58f, 0.78f, 1.0f};
    float gain = 0.85f;
    float pan = 0.0f;
    bool mute = false;
    bool solo = false;
    bool record_arm = false;
    float send_reverb = 0.0f;
    float send_delay = 0.0f;
    std::vector<MvpClip> clips;
    std::vector<MvpFxSlot> fx_chain;
    MvpVocalTrack vocal;
    MvpMidiTrack midi;
};

struct MvpMasterSettings {
    bool enabled = false;
    int preset = 0;
    double target_lufs = -14.0;
    double ceiling_dbtp = -1.0;
    double glue = 1.0;
    double saturation = 1.0;
    double width = 1.0;
    double tilt_db = 0.0;
    bool bass_mono = true;
};

struct MvpDocument {
    std::uint32_t schema_version = 5u;
    std::string name = "Untitled Project";
    std::string author;
    double bpm = 120.0;
    std::int32_t time_sig_num = 4;
    std::int32_t time_sig_den = 4;
    std::uint32_t sample_rate = 48000u;
    float master_gain = 0.85f;
    std::vector<MvpEmbeddedAsset> embedded_assets;
    std::vector<MvpTrack> tracks;
    std::vector<MvpFxSlot> master_fx_chain;
    MvpMasterSettings master_settings;
};

// Legacy v2 mirror structs for seamless backward-compatible loading of pre-V3.7 .mvp files.
namespace legacy_v2 {
struct MvpVocalNote {
    double start_sec = 0.0;
    double duration_sec = 0.5;
    int midi_note = 69;
    std::string lyric = "あ";
    float velocity = 0.78f;
    std::string ornament;
    float ornament_depth = 1.0f;
    float vibrato_depth = -1.0f;
    float vibrato_rate = -1.0f;
    float vibrato_delay = -1.0f;
    float vibrato_fade = -1.0f;
    float portamento = 0.06f;
    bool speech_mode = false;
    std::string speech_kind = "statement";
    int speech_accent = -1;
    std::vector<std::pair<double, double>> pitch_bend;
};

struct MvpVocalTrack {
    int vocal_generation = 3;
    std::string voice_id;
    std::string external_voicebank_path;
    std::string persona_name = "Normal";
    float persona_amount = 1.0f;
    float natural_amount = 0.6f;
    bool auto_expression = true;
    bool humanize_on = false;
    std::string vocal_fx_preset = "natural";
    float mic_proximity = 0.0f;
    float mic_air = 0.0f;
    float mic_de_ess = 0.0f;
    float mic_mouth_noise = 0.0f;
    int ensemble_doubles = 0;
    int ensemble_harmony_semitones = 0;
    float ensemble_harmony_gain = 0.55f;
    std::vector<MvpVocalNote> notes;
    std::vector<std::pair<double, double>> phrase_pitch_curve;
    std::array<std::vector<std::pair<double, double>>, 13> expr_lanes;
};

struct MvpTrack {
    std::string name;
    std::uint8_t type = 0u;
    std::array<float, 4> color = {0.26f, 0.58f, 0.78f, 1.0f};
    float gain = 0.85f;
    float pan = 0.0f;
    bool mute = false;
    bool solo = false;
    bool record_arm = false;
    float send_reverb = 0.0f;
    float send_delay = 0.0f;
    std::vector<melovio::format::MvpClip> clips;
    std::vector<melovio::format::MvpFxSlot> fx_chain;
    MvpVocalTrack vocal;
    melovio::format::MvpMidiTrack midi;
};

struct MvpDocument {
    std::uint32_t schema_version = 2u;
    std::string name = "Untitled Project";
    std::string author;
    double bpm = 120.0;
    std::int32_t time_sig_num = 4;
    std::int32_t time_sig_den = 4;
    std::uint32_t sample_rate = 48000u;
    float master_gain = 0.85f;
    std::vector<melovio::format::MvpEmbeddedAsset> embedded_assets;
    std::vector<MvpTrack> tracks;
    std::vector<melovio::format::MvpFxSlot> master_fx_chain;
    melovio::format::MvpMasterSettings master_settings;
};
} // namespace legacy_v2

// Legacy v3 mirror structs for seamless backward-compatible loading of V3.7 .mvp files.
namespace legacy_v3 {
struct MvpVocalTrack {
    std::uint8_t vocal_generation = 3u;
    std::string voice_id = "yune";
    std::string external_voicebank_path;
    std::string persona_name = "normal";
    float persona_amount = 1.0f;
    float natural_amount = 0.3f;
    bool auto_expression = true;
    bool humanize_on = false;
    float elision = 0.55f;
    float phrase_shaping = 0.60f;
    float fast_clarity = 0.65f;
    float fricative_polish = 0.65f;
    float body_warmth = 0.55f;
    std::string phrasing_preset;
    float phrasing_amount = 1.0f;
    std::string vocal_fx_preset = "natural";
    float mic_proximity = 0.0f;
    float mic_air = 0.0f;
    float mic_de_ess = 0.0f;
    float mic_mouth_noise = 0.0f;
    int ensemble_doubles = 0;
    int ensemble_harmony_semitones = 0;
    float ensemble_harmony_gain = 0.5f;
    std::vector<melovio::format::MvpVocalNote> notes;
    std::vector<std::pair<double, double>> phrase_pitch_curve;
    std::array<std::vector<std::pair<double, double>>, 13> expr_lanes;
};

struct MvpTrack {
    std::string name = "Track";
    std::uint8_t type = 0u;
    std::array<float, 4> color = {0.35f, 0.65f, 0.95f, 1.0f};
    float gain = 1.0f;
    float pan = 0.0f;
    bool mute = false;
    bool solo = false;
    bool record_arm = false;
    float send_reverb = 0.0f;
    float send_delay = 0.0f;
    std::vector<melovio::format::MvpClip> clips;
    std::vector<melovio::format::MvpFxSlot> fx_chain;
    MvpVocalTrack vocal;
    melovio::format::MvpMidiTrack midi;
};

struct MvpDocument {
    std::uint32_t schema_version = 3u;
    std::string name = "Untitled Project";
    std::string author;
    double bpm = 120.0;
    std::int32_t time_sig_num = 4;
    std::int32_t time_sig_den = 4;
    int sample_rate = 48000;
    float master_gain = 1.0f;
    std::vector<melovio::format::MvpEmbeddedAsset> embedded_assets;
    std::vector<MvpTrack> tracks;
    std::vector<melovio::format::MvpFxSlot> master_fx_chain;
    melovio::format::MvpMasterSettings master_settings;
};
} // namespace legacy_v3

// Legacy v4 mirror structs for seamless backward-compatible loading of V3.8 .mvp files.
namespace legacy_v4 {
struct MvpVocalTrack {
    int vocal_generation = 3;
    std::string voice_id;
    std::string external_voicebank_path;
    std::string persona_name = "Normal";
    float persona_amount = 1.0f;
    float natural_amount = 0.6f;
    bool auto_expression = true;
    bool humanize_on = false;
    float elision = 0.55f;
    float phrase_shaping = 0.60f;
    float fast_clarity = 0.65f;
    float fricative_polish = 0.65f;
    float body_warmth = 0.55f;
    float low_reg_identity = 0.65f;
    float transition_glue = 0.60f;
    float glottal_realism = 0.60f;
    std::string phrasing_preset;
    float phrasing_amount = 1.0f;
    std::string vocal_fx_preset = "natural";
    float mic_proximity = 0.0f;
    float mic_air = 0.0f;
    float mic_de_ess = 0.0f;
    float mic_mouth_noise = 0.0f;
    int ensemble_doubles = 0;
    int ensemble_harmony_semitones = 0;
    float ensemble_harmony_gain = 0.55f;
    std::vector<melovio::format::MvpVocalNote> notes;
    std::vector<std::pair<double, double>> phrase_pitch_curve;
    std::array<std::vector<std::pair<double, double>>, 13> expr_lanes;
};

struct MvpTrack {
    std::string name;
    std::uint8_t type = 0u;
    std::array<float, 4> color = {0.26f, 0.58f, 0.78f, 1.0f};
    float gain = 0.85f;
    float pan = 0.0f;
    bool mute = false;
    bool solo = false;
    bool record_arm = false;
    float send_reverb = 0.0f;
    float send_delay = 0.0f;
    std::vector<melovio::format::MvpClip> clips;
    std::vector<melovio::format::MvpFxSlot> fx_chain;
    MvpVocalTrack vocal;
    melovio::format::MvpMidiTrack midi;
};

struct MvpDocument {
    std::uint32_t schema_version = 4u;
    std::string name = "Untitled Project";
    std::string author;
    double bpm = 120.0;
    std::int32_t time_sig_num = 4;
    std::int32_t time_sig_den = 4;
    std::uint32_t sample_rate = 48000u;
    float master_gain = 0.85f;
    std::vector<melovio::format::MvpEmbeddedAsset> embedded_assets;
    std::vector<MvpTrack> tracks;
    std::vector<melovio::format::MvpFxSlot> master_fx_chain;
    melovio::format::MvpMasterSettings master_settings;
};
} // namespace legacy_v4

} // namespace melovio::format

CASK_STRUCT(melovio::format::MvpFxSlot, type, bypass, params, extra_path)

CASK_STRUCT(melovio::format::MvpEmbeddedAsset,
            display_name, source_path, sample_rate, left, right)

CASK_STRUCT(melovio::format::MvpClip,
            name, audio_path, embedded_asset_index, start_sec, duration_sec,
            source_offset_sec, fade_in_sec, fade_out_sec, gain)

CASK_STRUCT(melovio::format::MvpVocalNote,
            start_sec, duration_sec, midi_note, lyric, velocity,
            ornament, ornament_depth, vibrato_depth, vibrato_rate,
            vibrato_delay, vibrato_fade, portamento,
            speech_mode, speech_kind, speech_accent, pitch_bend,
            phrasing_preset, phrasing_amount)

CASK_STRUCT(melovio::format::MvpVocalTrack,
            vocal_generation, voice_id, external_voicebank_path, persona_name, persona_amount,
            natural_amount, auto_expression, humanize_on,
            elision, phrase_shaping, fast_clarity, fricative_polish, body_warmth,
            low_reg_identity, transition_glue, glottal_realism,
            open_tract, source_realism, coart_bursts, head_bloom, micro_prosody,
            phrasing_preset, phrasing_amount, vocal_fx_preset,
            mic_proximity, mic_air, mic_de_ess, mic_mouth_noise,
            ensemble_doubles, ensemble_harmony_semitones, ensemble_harmony_gain,
            notes, phrase_pitch_curve, expr_lanes)

CASK_STRUCT(melovio::format::MvpMidiNote,
            start_sec, duration_sec, midi_note, velocity)

CASK_STRUCT(melovio::format::MvpMidiTrack,
            instrument_name, sf2_path, sf2_bank, sf2_program, notes)

CASK_STRUCT(melovio::format::MvpTrack,
            name, type, color, gain, pan, mute, solo, record_arm,
            send_reverb, send_delay, clips, fx_chain, vocal, midi)

CASK_STRUCT(melovio::format::MvpMasterSettings,
            enabled, preset, target_lufs, ceiling_dbtp, glue,
            saturation, width, tilt_db, bass_mono)

CASK_STRUCT(melovio::format::MvpDocument,
            schema_version, name, author, bpm, time_sig_num, time_sig_den,
            sample_rate, master_gain, embedded_assets, tracks, master_fx_chain, master_settings)

CASK_STRUCT(melovio::format::legacy_v2::MvpVocalNote,
            start_sec, duration_sec, midi_note, lyric, velocity,
            ornament, ornament_depth, vibrato_depth, vibrato_rate,
            vibrato_delay, vibrato_fade, portamento,
            speech_mode, speech_kind, speech_accent, pitch_bend)

CASK_STRUCT(melovio::format::legacy_v2::MvpVocalTrack,
            vocal_generation, voice_id, external_voicebank_path, persona_name, persona_amount,
            natural_amount, auto_expression, humanize_on, vocal_fx_preset,
            mic_proximity, mic_air, mic_de_ess, mic_mouth_noise,
            ensemble_doubles, ensemble_harmony_semitones, ensemble_harmony_gain,
            notes, phrase_pitch_curve, expr_lanes)

CASK_STRUCT(melovio::format::legacy_v2::MvpTrack,
            name, type, color, gain, pan, mute, solo, record_arm,
            send_reverb, send_delay, clips, fx_chain, vocal, midi)

CASK_STRUCT(melovio::format::legacy_v2::MvpDocument,
            schema_version, name, author, bpm, time_sig_num, time_sig_den,
            sample_rate, master_gain, embedded_assets, tracks, master_fx_chain, master_settings)

CASK_STRUCT(melovio::format::legacy_v3::MvpVocalTrack,
            vocal_generation, voice_id, external_voicebank_path, persona_name, persona_amount,
            natural_amount, auto_expression, humanize_on,
            elision, phrase_shaping, fast_clarity, fricative_polish, body_warmth,
            phrasing_preset, phrasing_amount, vocal_fx_preset,
            mic_proximity, mic_air, mic_de_ess, mic_mouth_noise,
            ensemble_doubles, ensemble_harmony_semitones, ensemble_harmony_gain,
            notes, phrase_pitch_curve, expr_lanes)

CASK_STRUCT(melovio::format::legacy_v3::MvpTrack,
            name, type, color, gain, pan, mute, solo, record_arm,
            send_reverb, send_delay, clips, fx_chain, vocal, midi)

CASK_STRUCT(melovio::format::legacy_v3::MvpDocument,
            schema_version, name, author, bpm, time_sig_num, time_sig_den,
            sample_rate, master_gain, embedded_assets, tracks, master_fx_chain, master_settings)

CASK_STRUCT(melovio::format::legacy_v4::MvpVocalTrack,
            vocal_generation, voice_id, external_voicebank_path, persona_name, persona_amount,
            natural_amount, auto_expression, humanize_on,
            elision, phrase_shaping, fast_clarity, fricative_polish, body_warmth,
            low_reg_identity, transition_glue, glottal_realism,
            phrasing_preset, phrasing_amount, vocal_fx_preset,
            mic_proximity, mic_air, mic_de_ess, mic_mouth_noise,
            ensemble_doubles, ensemble_harmony_semitones, ensemble_harmony_gain,
            notes, phrase_pitch_curve, expr_lanes)

CASK_STRUCT(melovio::format::legacy_v4::MvpTrack,
            name, type, color, gain, pan, mute, solo, record_arm,
            send_reverb, send_delay, clips, fx_chain, vocal, midi)

CASK_STRUCT(melovio::format::legacy_v4::MvpDocument,
            schema_version, name, author, bpm, time_sig_num, time_sig_den,
            sample_rate, master_gain, embedded_assets, tracks, master_fx_chain, master_settings)

namespace melovio::format {

inline cask::Result<void> saveMvpDocument(const std::filesystem::path& path, const MvpDocument& doc) {
    return cask::try_save(path, doc, cask::SaveOptions{true, false});
}

inline cask::Result<MvpDocument> loadMvpDocument(const std::filesystem::path& path) {
    auto r = cask::try_load<MvpDocument>(path);
    if (r.ok()) return r;
    auto r4 = cask::try_load<legacy_v4::MvpDocument>(path);
    if (r4.ok()) {
        const auto& src = r4.value();
        MvpDocument dst;
        dst.schema_version = 5u;
        dst.name = src.name; dst.author = src.author; dst.bpm = src.bpm;
        dst.time_sig_num = src.time_sig_num; dst.time_sig_den = src.time_sig_den;
        dst.sample_rate = src.sample_rate; dst.master_gain = src.master_gain;
        dst.embedded_assets = src.embedded_assets;
        dst.master_fx_chain = src.master_fx_chain; dst.master_settings = src.master_settings;
        dst.tracks.reserve(src.tracks.size());
        for (const auto& t : src.tracks) {
            MvpTrack dt;
            dt.name = t.name; dt.type = t.type; dt.color = t.color; dt.gain = t.gain; dt.pan = t.pan;
            dt.mute = t.mute; dt.solo = t.solo; dt.record_arm = t.record_arm;
            dt.send_reverb = t.send_reverb; dt.send_delay = t.send_delay;
            dt.clips = t.clips; dt.fx_chain = t.fx_chain; dt.midi = t.midi;
            dt.vocal.vocal_generation = t.vocal.vocal_generation;
            dt.vocal.voice_id = t.vocal.voice_id;
            dt.vocal.external_voicebank_path = t.vocal.external_voicebank_path;
            dt.vocal.persona_name = t.vocal.persona_name;
            dt.vocal.persona_amount = t.vocal.persona_amount;
            dt.vocal.natural_amount = t.vocal.natural_amount;
            dt.vocal.auto_expression = t.vocal.auto_expression;
            dt.vocal.humanize_on = t.vocal.humanize_on;
            dt.vocal.elision = t.vocal.elision;
            dt.vocal.phrase_shaping = t.vocal.phrase_shaping;
            dt.vocal.fast_clarity = t.vocal.fast_clarity;
            dt.vocal.fricative_polish = t.vocal.fricative_polish;
            dt.vocal.body_warmth = t.vocal.body_warmth;
            dt.vocal.low_reg_identity = t.vocal.low_reg_identity;
            dt.vocal.transition_glue = t.vocal.transition_glue;
            dt.vocal.glottal_realism = t.vocal.glottal_realism;
            dt.vocal.phrasing_preset = t.vocal.phrasing_preset;
            dt.vocal.phrasing_amount = t.vocal.phrasing_amount;
            dt.vocal.vocal_fx_preset = t.vocal.vocal_fx_preset;
            dt.vocal.mic_proximity = t.vocal.mic_proximity;
            dt.vocal.mic_air = t.vocal.mic_air;
            dt.vocal.mic_de_ess = t.vocal.mic_de_ess;
            dt.vocal.mic_mouth_noise = t.vocal.mic_mouth_noise;
            dt.vocal.ensemble_doubles = t.vocal.ensemble_doubles;
            dt.vocal.ensemble_harmony_semitones = t.vocal.ensemble_harmony_semitones;
            dt.vocal.ensemble_harmony_gain = t.vocal.ensemble_harmony_gain;
            dt.vocal.notes = t.vocal.notes;
            dt.vocal.phrase_pitch_curve = t.vocal.phrase_pitch_curve;
            dt.vocal.expr_lanes = t.vocal.expr_lanes;
            dst.tracks.push_back(std::move(dt));
        }
        return cask::Result<MvpDocument>::success(std::move(dst));
    }
    auto r3 = cask::try_load<legacy_v3::MvpDocument>(path);
    if (r3.ok()) {
        const auto& src = r3.value();
        MvpDocument dst;
        dst.schema_version = 5u;
        dst.name = src.name; dst.author = src.author; dst.bpm = src.bpm;
        dst.time_sig_num = src.time_sig_num; dst.time_sig_den = src.time_sig_den;
        dst.sample_rate = src.sample_rate; dst.master_gain = src.master_gain;
        dst.embedded_assets = src.embedded_assets;
        dst.master_fx_chain = src.master_fx_chain; dst.master_settings = src.master_settings;
        dst.tracks.reserve(src.tracks.size());
        for (const auto& t : src.tracks) {
            MvpTrack dt;
            dt.name = t.name; dt.type = t.type; dt.color = t.color; dt.gain = t.gain; dt.pan = t.pan;
            dt.mute = t.mute; dt.solo = t.solo; dt.record_arm = t.record_arm;
            dt.send_reverb = t.send_reverb; dt.send_delay = t.send_delay;
            dt.clips = t.clips; dt.fx_chain = t.fx_chain; dt.midi = t.midi;
            dt.vocal.vocal_generation = t.vocal.vocal_generation;
            dt.vocal.voice_id = t.vocal.voice_id;
            dt.vocal.external_voicebank_path = t.vocal.external_voicebank_path;
            dt.vocal.persona_name = t.vocal.persona_name;
            dt.vocal.persona_amount = t.vocal.persona_amount;
            dt.vocal.natural_amount = t.vocal.natural_amount;
            dt.vocal.auto_expression = t.vocal.auto_expression;
            dt.vocal.humanize_on = t.vocal.humanize_on;
            dt.vocal.elision = t.vocal.elision;
            dt.vocal.phrase_shaping = t.vocal.phrase_shaping;
            dt.vocal.fast_clarity = t.vocal.fast_clarity;
            dt.vocal.fricative_polish = t.vocal.fricative_polish;
            dt.vocal.body_warmth = t.vocal.body_warmth;
            dt.vocal.phrasing_preset = t.vocal.phrasing_preset;
            dt.vocal.phrasing_amount = t.vocal.phrasing_amount;
            dt.vocal.vocal_fx_preset = t.vocal.vocal_fx_preset;
            dt.vocal.mic_proximity = t.vocal.mic_proximity;
            dt.vocal.mic_air = t.vocal.mic_air;
            dt.vocal.mic_de_ess = t.vocal.mic_de_ess;
            dt.vocal.mic_mouth_noise = t.vocal.mic_mouth_noise;
            dt.vocal.ensemble_doubles = t.vocal.ensemble_doubles;
            dt.vocal.ensemble_harmony_semitones = t.vocal.ensemble_harmony_semitones;
            dt.vocal.ensemble_harmony_gain = t.vocal.ensemble_harmony_gain;
            dt.vocal.notes = t.vocal.notes;
            dt.vocal.phrase_pitch_curve = t.vocal.phrase_pitch_curve;
            dt.vocal.expr_lanes = t.vocal.expr_lanes;
            dst.tracks.push_back(std::move(dt));
        }
        return cask::Result<MvpDocument>::success(std::move(dst));
    }
    auto r2 = cask::try_load<legacy_v2::MvpDocument>(path);
    if (!r2.ok()) return r;
    const auto& src = r2.value();
    MvpDocument dst;
    dst.schema_version = 5u;
    dst.name = src.name;
    dst.author = src.author;
    dst.bpm = src.bpm;
    dst.time_sig_num = src.time_sig_num;
    dst.time_sig_den = src.time_sig_den;
    dst.sample_rate = src.sample_rate;
    dst.master_gain = src.master_gain;
    dst.embedded_assets = src.embedded_assets;
    dst.master_fx_chain = src.master_fx_chain;
    dst.master_settings = src.master_settings;
    dst.tracks.reserve(src.tracks.size());
    for (const auto& t : src.tracks) {
        MvpTrack nt;
        nt.name = t.name; nt.type = t.type; nt.color = t.color;
        nt.gain = t.gain; nt.pan = t.pan; nt.mute = t.mute; nt.solo = t.solo;
        nt.record_arm = t.record_arm; nt.send_reverb = t.send_reverb; nt.send_delay = t.send_delay;
        nt.clips = t.clips; nt.fx_chain = t.fx_chain; nt.midi = t.midi;
        nt.vocal.vocal_generation = t.vocal.vocal_generation;
        nt.vocal.voice_id = t.vocal.voice_id;
        nt.vocal.external_voicebank_path = t.vocal.external_voicebank_path;
        nt.vocal.persona_name = t.vocal.persona_name;
        nt.vocal.persona_amount = t.vocal.persona_amount;
        nt.vocal.natural_amount = t.vocal.natural_amount;
        nt.vocal.auto_expression = t.vocal.auto_expression;
        nt.vocal.humanize_on = t.vocal.humanize_on;
        nt.vocal.vocal_fx_preset = t.vocal.vocal_fx_preset;
        nt.vocal.mic_proximity = t.vocal.mic_proximity;
        nt.vocal.mic_air = t.vocal.mic_air;
        nt.vocal.mic_de_ess = t.vocal.mic_de_ess;
        nt.vocal.mic_mouth_noise = t.vocal.mic_mouth_noise;
        nt.vocal.ensemble_doubles = t.vocal.ensemble_doubles;
        nt.vocal.ensemble_harmony_semitones = t.vocal.ensemble_harmony_semitones;
        nt.vocal.ensemble_harmony_gain = t.vocal.ensemble_harmony_gain;
        nt.vocal.phrase_pitch_curve = t.vocal.phrase_pitch_curve;
        nt.vocal.expr_lanes = t.vocal.expr_lanes;
        nt.vocal.notes.reserve(t.vocal.notes.size());
        for (const auto& n : t.vocal.notes) {
            MvpVocalNote nn;
            nn.start_sec = n.start_sec; nn.duration_sec = n.duration_sec; nn.midi_note = n.midi_note;
            nn.lyric = n.lyric; nn.velocity = n.velocity; nn.ornament = n.ornament; nn.ornament_depth = n.ornament_depth;
            nn.vibrato_depth = n.vibrato_depth; nn.vibrato_rate = n.vibrato_rate;
            nn.vibrato_delay = n.vibrato_delay; nn.vibrato_fade = n.vibrato_fade;
            nn.portamento = n.portamento; nn.speech_mode = n.speech_mode;
            nn.speech_kind = n.speech_kind; nn.speech_accent = n.speech_accent; nn.pitch_bend = n.pitch_bend;
            nt.vocal.notes.push_back(std::move(nn));
        }
        dst.tracks.push_back(std::move(nt));
    }
    return cask::Result<MvpDocument>::success(std::move(dst));
}

} // namespace melovio::format

#endif // MELOVIO_FORMAT_MVP_SCHEMA_HPP
