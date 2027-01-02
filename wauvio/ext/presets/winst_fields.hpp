#pragma once

// Every number of a TimbreRecipe under the name that .winst files use for it, so that reading and writing presets can't miss one.
// A new field of a model goes into the list below; its key is `model.field` in lower case.

#include "../core/model_instruments.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace wauvio {
    namespace music {
        namespace winst {
            namespace detail {
                /// A field as the numbers a .winst line holds: one for most, several for resonances, stops, modes and envelopes.
                struct FieldValue {
                    std::vector<double> v;
                    size_t needed = 1;                       ///< a line that sets the field must give at least this many
                };

                inline FieldValue get_field(const double& x)   { return { { x } }; }
                inline FieldValue get_field(const int& x)      { return { { static_cast<double>(x) } }; }
                inline FieldValue get_field(const uint32_t& x) { return { { static_cast<double>(x) } }; }
                inline FieldValue get_field(const bool& x)     { return { { x ? 1.0 : 0.0 } }; }
                inline FieldValue get_field(const TimbreRecipe::Wind::Res& x)     { return { { x.hz, x.gain_db, x.q }, 2 }; }
                inline FieldValue get_field(const TimbreRecipe::Organ::Stop& x)   { return { { x.ratio, x.level, x.tilt, x.odd_only, x.detune_cents, static_cast<double>(x.partials) }, 2 }; }
                inline FieldValue get_field(const TimbreRecipe::Plucked::Mode& x) { return { { x.ratio, x.level, x.tau_mult }, 2 }; }
                inline FieldValue get_field(const TimbreRecipe::Perc::Mode& x)    { return { { x.ratio, x.level, x.tau_ms }, 2 }; }
                inline FieldValue get_field(const TimbreRecipe::Perc::Noise& x)   { return { { x.hz, x.q, x.db, x.tau_ms, x.attack_ms, x.rise_ms }, 3 }; }
                inline FieldValue get_field(const TimbreRecipe::Perc::Wash& x)    { return { { x.db, x.tau_ms, x.tail_db, x.tail_ms }, 2 }; }

                inline void set_field(double& x, const std::vector<double>& v)   { x = v[0]; }
                inline void set_field(int& x, const std::vector<double>& v)      { x = static_cast<int>(std::lround(v[0])); }
                inline void set_field(uint32_t& x, const std::vector<double>& v) { x = static_cast<uint32_t>(std::max(0.0, std::min(4294967295.0, v[0]))); }
                inline void set_field(bool& x, const std::vector<double>& v)     { x = v[0] != 0.0; }
                inline void set_field(TimbreRecipe::Wind::Res& x, const std::vector<double>& v)     { x = { v[0], v[1], v[2] }; }
                inline void set_field(TimbreRecipe::Organ::Stop& x, const std::vector<double>& v)   { x = { v[0], v[1], v[2], v[3], v[4], static_cast<int>(std::lround(v[5])) }; }
                inline void set_field(TimbreRecipe::Plucked::Mode& x, const std::vector<double>& v) { x = { v[0], v[1], v[2] }; }
                inline void set_field(TimbreRecipe::Perc::Mode& x, const std::vector<double>& v)    { x = { v[0], v[1], v[2] }; }
                inline void set_field(TimbreRecipe::Perc::Noise& x, const std::vector<double>& v)   { x = { v[0], v[1], v[2], v[3], v[4], v[5] }; }
                inline void set_field(TimbreRecipe::Perc::Wash& x, const std::vector<double>& v)    { x = { v[0], v[1], v[2], v[3] }; }

                inline std::string field_key(const char* group, const char* name, int index = -1) {
                    std::string k = *group ? std::string(group) + "." + name : std::string(name);
                    for (char& c : k) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
                    if (index >= 0) k += std::to_string(index);      // wind.res0, organ.stops2, perc.modes11
                    return k;
                }

                /// Calls fn(group, name, index, field) for every field; `group` is "" for the shared engine.
                /// Recipe is TimbreRecipe or const TimbreRecipe.
                template <class Recipe, class Fn>
                void each_field(Recipe& r, Fn&& fn) {
#define C(name) fn("", #name, -1, r.name);
#define F(model, name) fn(#model, #name, -1, r.model.name);
#define A(model, name) for (size_t i = 0; i < sizeof(r.model.name) / sizeof(r.model.name[0]); ++i) fn(#model, #name, static_cast<int>(i), r.model.name[i]);
#define V(name, field) for (int i = 0; i < 5; ++i) fn("vocal", name, i, r.vocal.field[i]);
                    C(osc2_ratio) C(osc_mix) C(detune_cents) C(use_fm) C(fm_ratio) C(fm_index) C(noise_mix) C(noise_attack_burst) C(pink_noise)
                    C(percussive) C(filter_cutoff) C(filter_q) C(filter_env) C(filter_env_amount) C(vibrato_rate_hz) C(vibrato_depth_cents)
                    C(vibrato_delay_sec) C(pitch_attack_cents) C(pitch_attack_time) C(fixed_pitch_hz) C(pitch_instability)
                    C(formant1_hz) C(formant1_gain_db) C(formant1_q) C(formant2_hz) C(formant2_gain_db) C(formant2_q)
                    C(mode_decay_pitch_exp) C(mode_vel_brightness) C(stereo_width)
                    fn("", "recipe_gain", -1, r.gain);
                    F(wind, tilt_soft) F(wind, tilt_loud) F(wind, g_soft) F(wind, g_loud) F(wind, g_pow) F(wind, tilt_per_octave)
                    F(wind, fund_drop_db) F(wind, even_low) F(wind, even_open_hz) F(wind, cutoff_hz) F(wind, cutoff_order) F(wind, cutoff_loud_gain)
                    F(wind, bell_hz) F(wind, bell_depth) A(wind, res) F(wind, mute_res) F(wind, mute_cutoff_mult) F(wind, breath_db)
                    F(wind, breath_center_hz) F(wind, breath_center_mult) F(wind, breath_q) F(wind, breath_follow) F(wind, breath_tone_mod)
                    F(wind, chiff_db) F(wind, chiff_ms) F(wind, chiff_center_hz) F(wind, chiff_q) F(wind, attack_ms) F(wind, attack_shape)
                    F(wind, attack_vel_exp) F(wind, overshoot) F(wind, overshoot_ms) F(wind, release_ms) F(wind, scoop_cents) F(wind, scoop_ms)
                    F(wind, pressure_pitch_cents) F(wind, vib_rate_hz) F(wind, vib_depth_cents) F(wind, vib_delay_s) F(wind, vib_onset_s)
                    F(wind, vib_am) F(wind, vib_wander) F(wind, jitter_cents) F(wind, amp_jitter) F(wind, ensemble_voices) F(wind, ensemble_cents)
                    F(wind, ensemble_stagger_ms) F(wind, power_comp) F(wind, level)
                    F(bowed, tilt_soft) F(bowed, tilt_loud) F(bowed, tilt_per_octave) F(bowed, bow_pos) F(bowed, bow_tilt_per_beta)
                    F(bowed, cutoff_hz) F(bowed, cutoff_order) F(bowed, mute_cutoff_mult) A(bowed, res) F(bowed, bow_noise_db)
                    F(bowed, bow_noise_center_hz) F(bowed, bow_noise_q) F(bowed, bow_noise_follow) F(bowed, scrape_db) F(bowed, scrape_ms)
                    F(bowed, scrape_center_hz) F(bowed, onset_tilt) F(bowed, onset_ms) F(bowed, attack_ms) F(bowed, attack_shape)
                    F(bowed, attack_vel_exp) F(bowed, overshoot) F(bowed, overshoot_ms) F(bowed, release_ms) F(bowed, scoop_cents) F(bowed, scoop_ms)
                    F(bowed, vib_rate_hz) F(bowed, vib_depth_cents) F(bowed, vib_delay_s) F(bowed, vib_onset_s) F(bowed, vib_am) F(bowed, vib_wander)
                    F(bowed, jitter_cents) F(bowed, amp_jitter) F(bowed, pluck_pos) F(bowed, pluck_tau_s) F(bowed, pluck_hf_damp)
                    F(bowed, pluck_gain) F(bowed, pluck_tilt) F(bowed, pluck_thump_db) F(bowed, pluck_thump_hz) F(bowed, pluck_wood_db)
                    F(bowed, pluck_wood_hz) F(bowed, ensemble_voices) F(bowed, ensemble_cents) F(bowed, ensemble_stagger_ms)
                    F(bowed, ensemble_vib_spread) F(bowed, ensemble_drift_cents) F(bowed, power_comp) F(bowed, level)
                    F(plucked, inharm_B) F(plucked, tau_s) F(plucked, tau_reg_exp) F(plucked, hf_damp) F(plucked, hf_pow) F(plucked, stage2_mix)
                    F(plucked, stage2_tau_mult) F(plucked, pluck_pos) F(plucked, comb_depth) F(plucked, exc_tilt) F(plucked, exc_tilt_soft)
                    F(plucked, pickup_pos) F(plucked, pickup_depth) F(plucked, pickup_res) A(plucked, res) F(plucked, cutoff_hz)
                    F(plucked, cutoff_order) F(plucked, palm_cutoff_mult) F(plucked, palm_tau_mult) F(plucked, muted_tau_mult) F(plucked, pick_db)
                    F(plucked, pick_ms) F(plucked, pick_hz) F(plucked, thump_db) F(plucked, thump_hz) F(plucked, thump_ms) F(plucked, attack_ms)
                    F(plucked, twang_cents) F(plucked, twang_ms) F(plucked, extra_strings) F(plucked, course_ratio)
                    F(plucked, course_octave_below_midi) F(plucked, course_mix) F(plucked, course_detune_cents) F(plucked, course_stagger_ms)
                    F(plucked, chord_notes) F(plucked, chord_ratio1) F(plucked, chord_ratio2) F(plucked, chord_mix) F(plucked, strum_ms)
                    F(plucked, drive) F(plucked, cab_lp_hz) F(plucked, cab_mid_hz) F(plucked, cab_mid_db) F(plucked, inharm_B_oct)
                    F(plucked, cutoff_vel_gain) F(plucked, vel_sens) A(plucked, modes) F(plucked, buzz_db) F(plucked, buzz_hz) F(plucked, buzz_tau_s)
                    F(plucked, pickup_asym) F(plucked, pickup_bark) F(plucked, pickup_offset) F(plucked, pickup_bark_oct) F(plucked, struck)
                    F(plucked, level)
                    A(organ, stops) A(organ, res) F(organ, cutoff_hz) F(organ, cutoff_order) F(organ, attack_ms) F(organ, attack_shape)
                    F(organ, release_ms) F(organ, onset_ms) F(organ, click_db) F(organ, click_ms) F(organ, click_hz) F(organ, chiff_db)
                    F(organ, chiff_ms) F(organ, chiff_hz) F(organ, wind_db) F(organ, wind_hz) F(organ, wind_q) F(organ, perc_ratio)
                    F(organ, perc_level) F(organ, perc_ms) F(organ, vib_rate_hz) F(organ, vib_depth_cents) F(organ, vib_delay_s)
                    F(organ, vib_onset_s) F(organ, am_depth) F(organ, leslie_rate_hz) F(organ, leslie_cents) F(organ, leslie_am) F(organ, wow_cents)
                    F(organ, flutter_cents) F(organ, drift_cents) F(organ, vel_sens) F(organ, level)
                    F(perc, f_ref) F(perc, pitch_follow) A(perc, modes) F(perc, dense_n) F(perc, dense_lo_hz) F(perc, dense_hi_hz)
                    F(perc, dense_tilt) F(perc, dense_tau_ms) F(perc, dense_tau_hf) F(perc, dense_level) F(perc, dense_jitter) F(perc, dense_seed)
                    F(perc, bloom_ms) F(perc, roll) F(perc, bow_ms) F(perc, pitch_drop) F(perc, drop_ms) F(perc, pitch_wobble_cents) A(perc, noise)
                    F(perc, rim_noise_gain) F(perc, grain_n) F(perc, grain_span_ms) F(perc, grain_ms) F(perc, grain_hz) F(perc, grain_q)
                    F(perc, grain_db) F(perc, grain_shape) F(perc, grain_seed) F(perc, grain_ring_hz) F(perc, grain_ring_hz2)
                    F(perc, grain_ring_rand) F(perc, grain_ring_db) F(perc, grain_ring_tau_ms) F(perc, click_db) F(perc, click_ms) F(perc, click_hz)
                    F(perc, click_double_ms) F(perc, rim_click_gain) F(perc, rim_level) A(perc, res) F(perc, cutoff_hz) F(perc, cutoff_order)
                    F(perc, cutoff_vel_gain) F(perc, mode_vel) F(perc, vel_sens) F(perc, level) A(perc, wash) F(perc, wash_db)
                    F(perc, wash_attack_ms) F(perc, wash_rise_ms) F(perc, wash_vel) F(perc, wash_tone_db)
                    F(vocal, formant_scale) F(vocal, f1_track) F(vocal, f1_effort) F(vocal, singer_hz) F(vocal, singer_db) F(vocal, singer_q)
                    F(vocal, nasal_zero_hz) F(vocal, nasal_zero_db) F(vocal, nasal_q) F(vocal, tilt_soft) F(vocal, tilt_loud) F(vocal, nasal)
                    F(vocal, voicing) F(vocal, breath_db) F(vocal, whisper_db) F(vocal, breath_follow) F(vocal, breath_tone_mod) F(vocal, cutoff_hz)
                    F(vocal, cutoff_order) F(vocal, attack_ms) F(vocal, attack_shape) F(vocal, attack_vel_exp) F(vocal, overshoot)
                    F(vocal, release_ms) F(vocal, scoop_cents) F(vocal, scoop_ms) F(vocal, vib_rate_hz) F(vocal, vib_depth_cents)
                    F(vocal, vib_delay_s) F(vocal, vib_onset_s) F(vocal, vib_am) F(vocal, vib_wander) F(vocal, jitter_cents) F(vocal, shimmer)
                    F(vocal, ensemble_voices) F(vocal, ensemble_cents) F(vocal, ensemble_stagger_ms) F(vocal, ensemble_vib_spread)
                    F(vocal, ensemble_formant_scatter) F(vocal, ensemble_drift_cents) F(vocal, power_comp) F(vocal, level)
                    F(nuance, ripple_db) F(nuance, ripple_hz) F(nuance, motion_db) F(nuance, motion_hz) F(nuance, noise_lp) F(nuance, vary)
                    F(nuance, carry) F(nuance, ring_s) F(nuance, damp_s) F(nuance, split_cents) F(nuance, trem_hz) F(nuance, trem_depth)
                    F(nuance, seed)
                    V("formant_hz", F) V("formant_bw", B) V("formant_db", A)
#undef C
#undef F
#undef A
#undef V
                }
            } // namespace detail
        } // namespace winst
    } // namespace music
} // namespace wauvio
