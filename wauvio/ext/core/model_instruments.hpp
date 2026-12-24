#pragma once

#include "../samples/sampling.hpp"
#include <map>
#include <unordered_map>
#include <cmath>
#include <memory>
#include <utility>

namespace wauvio {
    namespace music {
        struct TimbreRecipe {
            wauvio::osc::WaveShape osc1_shape   = wauvio::osc::WaveShape::BL_Sawtooth;
            wauvio::osc::WaveShape osc2_shape   = wauvio::osc::WaveShape::Sine;
            double    osc2_ratio   = 2.0;
            double    osc_mix      = 0.35;
            double    detune_cents = 4.0;

            bool      use_fm       = false;
            double    fm_ratio     = 2.0;
            double    fm_index     = 2.0;

            double noise_mix   = 0.0;
            double noise_attack_burst = 0.0;
            bool   pink_noise  = true;

            wauvio::env::DAHDSR envelope { 0.0, 0.015, 0.0, 0.12, 0.72, 0.18 };
            bool   percussive = false;

            double filter_cutoff     = 5000.0;
            double filter_q          = 0.8;
            bool   filter_env        = true;
            double filter_env_amount = 0.0;

            double vibrato_rate_hz     = 5.2;
            double vibrato_depth_cents = 0.0;
            double vibrato_delay_sec   = 0.18;
            double pitch_attack_cents  = 0.0;
            double pitch_attack_time   = 0.035;
            double fixed_pitch_hz      = -1.0;
            double pitch_instability   = 0.0;

            double formant1_hz = 0.0, formant1_gain_db = 0.0, formant1_q = 3.0;
            double formant2_hz = 0.0, formant2_gain_db = 0.0, formant2_q = 3.0;

            double stereo_width = 0.18;
            double gain          = 0.9;

            std::map<Articulation, double> art_decay_scale;
            std::map<Articulation, double> art_noise_boost;
            std::map<Articulation, double> art_pitch_shift;
            std::map<Articulation, double> art_filter_scale;

            std::vector<ModRoute> modulation;

            struct Mode { double ratio; double amp; double t60; };
            std::vector<Mode> modes;
            double mode_decay_pitch_exp = 0.6;
            double mode_vel_brightness  = 0.7;

            // Wind-instrument model (air jet, single reed, double reed, lip reed). Opt-in: with kind == None (the default) the
            // legacy subtractive path runs and nothing below is read. See render_wind() for how the fields are used.
            struct Wind {
                enum class Kind { None, AirJet, SingleReed, DoubleReed, LipReed };
                struct Res { double hz = 0.0, gain_db = 0.0, q = 2.0; };
                Kind kind = Kind::None;

                // source spectrum: harmonic k has amplitude k^-tilt * g^(k-1); tilt and g move with blowing pressure (0..1)
                double tilt_soft = 1.0, tilt_loud = 1.0;
                double g_soft = 0.5, g_loud = 0.8, g_pow = 1.0;
                double tilt_per_octave = 0.0;        // added to tilt per octave above C4
                double fund_drop_db = 0.0;           // fundamental weakens by this much from pp to ff (reeds)

                // bore: even harmonics suppressed below even_open_hz (cylinder closed at one end), lattice/bell cutoff, radiation
                double even_low = 1.0, even_open_hz = 1500.0;
                double cutoff_hz = 6000.0, cutoff_order = 2.0, cutoff_loud_gain = 0.0;
                double bell_hz = 0.0, bell_depth = 0.0;
                Res res[4];                          // bore / bell / mouthpiece resonances
                Res mute_res;                        // extra resonance engaged by Muted / PalmMute
                double mute_cutoff_mult = 0.55;

                // breath: band-limited turbulence relative to tone level, plus a short attack chiff
                double breath_db = -40.0, breath_center_hz = 3000.0, breath_center_mult = 0.0, breath_q = 0.8;
                double breath_follow = 0.5, breath_tone_mod = 0.0;
                double chiff_db = -100.0, chiff_ms = 20.0, chiff_center_hz = 3000.0, chiff_q = 0.9;

                // blowing pressure envelope
                double attack_ms = 40.0, attack_shape = 1.0, attack_vel_exp = 0.0;
                double overshoot = 0.0, overshoot_ms = 100.0, release_ms = 80.0;

                // pitch behaviour
                double scoop_cents = 0.0, scoop_ms = 40.0, pressure_pitch_cents = 0.0;
                double vib_rate_hz = 5.2, vib_depth_cents = 0.0, vib_delay_s = 0.3, vib_onset_s = 0.3, vib_am = 0.0, vib_wander = 0.1;
                double jitter_cents = 0.0, amp_jitter = 0.0;

                // sections: several detuned, staggered voices
                int    ensemble_voices = 1;
                double ensemble_cents = 0.0, ensemble_stagger_ms = 0.0;

                double power_comp = 0.5;             // 0 = brightness adds loudness, 1 = loudness held constant as spectrum brightens
                double level = 0.28;                 // overall output level before recipe.gain
            } wind;

            // Bowed-string model (Helmholtz sawtooth, body resonances, bow noise, scrape, sections). Opt-in like `wind`.
            struct Bowed {
                enum class Kind { None, Bowed };
                Kind kind = Kind::None;
                double tilt_soft = 1.3, tilt_loud = 0.9, tilt_per_octave = 0.0;     // harmonic k ~ k^-tilt (ideal Helmholtz = 1)
                double bow_pos = 0.12, bow_tilt_per_beta = 6.0;                      // bow-bridge distance / length; nearer the bridge is brighter
                double cutoff_hz = 9000.0, cutoff_order = 1.5, mute_cutoff_mult = 0.5;
                Wind::Res res[8];                                                    // body modes, bridge hill
                double bow_noise_db = -34.0, bow_noise_center_hz = 3500.0, bow_noise_q = 0.7, bow_noise_follow = 1.0;
                double scrape_db = -11.0, scrape_ms = 30.0, scrape_center_hz = 2500.0;
                double onset_tilt = 1.5, onset_ms = 35.0;                            // extra tilt that decays while the string settles into Helmholtz motion
                double attack_ms = 60.0, attack_shape = 1.0, attack_vel_exp = 0.5, overshoot = 0.05, overshoot_ms = 100.0, release_ms = 120.0;
                double scoop_cents = 6.0, scoop_ms = 25.0;
                double vib_rate_hz = 5.5, vib_depth_cents = 18.0, vib_delay_s = 0.2, vib_onset_s = 0.3, vib_am = 0.0, vib_wander = 0.15;
                double jitter_cents = 1.0, amp_jitter = 0.01;
                double pluck_pos = 0.15, pluck_tau_s = 0.5, pluck_hf_damp = 0.25, pluck_gain = 1.0, pluck_tilt = 1.2;
                double pluck_thump_db = -18.0, pluck_thump_hz = 300.0, pluck_wood_db = -6.0, pluck_wood_hz = 1800.0;
                int    ensemble_voices = 1;
                double ensemble_cents = 0.0, ensemble_stagger_ms = 0.0, ensemble_vib_spread = 0.12, ensemble_drift_cents = 0.0;
                double power_comp = 0.5, level = 0.26;
            } bowed;

            // Plucked-string model (stiff string partials, per-partial decay, excitation comb, pickup/body, amp). Opt-in like `wind`.
            struct Plucked {
                enum class Kind { None, Plucked };
                Kind kind = Kind::None;
                double inharm_B = 1.5e-4;                                            // partial k at k f0 sqrt(1 + B k^2)
                double tau_s = 0.6, tau_reg_exp = 0.4, hf_damp = 0.3, hf_pow = 1.3;  // fundamental decay (1/e), register scaling, tau_k = tau/(1+c(k-1)^p)
                double stage2_mix = 0.0, stage2_tau_mult = 4.0;                      // fraction decaying in a slower second stage
                double pluck_pos = 0.17, comb_depth = 0.85, exc_tilt = 1.0, exc_tilt_soft = 0.8;
                double pickup_pos = 0.0, pickup_depth = 0.9;                         // electric: pickup comb (0 = no pickup)
                Wind::Res pickup_res;                                                // pickup resonance
                Wind::Res res[6];                                                    // body modes
                double cutoff_hz = 8000.0, cutoff_order = 1.5, palm_cutoff_mult = 0.35;
                double palm_tau_mult = 0.2, muted_tau_mult = 0.25;
                double pick_db = -22.0, pick_ms = 3.0, pick_hz = 4500.0, thump_db = -26.0, thump_hz = 200.0, thump_ms = 15.0;
                double attack_ms = 1.5;                                              // pick / finger release time
                double twang_cents = 0.0, twang_ms = 60.0;                           // pitch rises briefly after a hard pluck
                int    extra_strings = 0;
                double course_ratio = 1.0, course_octave_below_midi = -1.0, course_mix = 0.6, course_detune_cents = 6.0, course_stagger_ms = 3.0;
                int    chord_notes = 0;
                double chord_ratio1 = 1.5, chord_ratio2 = 2.0, chord_mix = 0.8, strum_ms = 8.0;
                double drive = 0.0, cab_lp_hz = 0.0, cab_mid_hz = 0.0, cab_mid_db = 0.0;
                // keyboards: stiffness that grows with register, hammer brightness vs velocity, velocity sensitivity, bar/tine modes, pickup nonlinearity
                double inharm_B_oct = 0.0;                                           // B scales by 2^(inharm_B_oct * octaves above C4)
                double cutoff_vel_gain = 0.0;                                        // cutoff *= 1 + gain * (velocity - 0.66)
                double vel_sens = 1.0;                                               // amplitude ~ (velocity/0.66)^vel_sens
                struct Mode { double ratio = 0.0, level = 0.0, tau_mult = 1.0; };
                Mode modes[6];                                                       // if modes[0].ratio > 0 these replace the harmonic series (tines, bars)
                double buzz_db = 0.0, buzz_hz = 4000.0, buzz_tau_s = 0.5;             // curved bridge (sitar, tanpura) or sawari: a bright band that sweeps down through the partials
                double pickup_asym = 0.0;                                            // electromagnetic / electrostatic pickup: y = x + a x^2 (adds 2f, fades as the note decays)
                double pickup_bark = 0.0, pickup_offset = 0.6, pickup_bark_oct = 0.5; // tine swinging past a magnet: many harmonics on low and hard notes, fewer per octave up
                bool struck = false;                                                 // a hammer sets a resting tine or reed moving: attack_ms is the body, the bell speaks before it
                double level = 0.13;
            } plucked;

            // Organ / reed model: additive stops (drawbars, ranks, reeds) with key click, chiff, wind, percussion, tremulant and rotary. Opt-in like `wind`.
            struct Organ {
                enum class Kind { None, Organ };
                struct Stop { double ratio = 0.0, level = 0.0, tilt = 0.0, odd_only = 0.0, detune_cents = 0.0; int partials = 1; };
                Kind kind = Kind::None;
                Stop stops[10];                                                      // ratio 0 = unused; ratio relative to the played pitch (0.5 = 16', 2 = 4')
                Wind::Res res[4];                                                    // reed box / pipe-scale formants
                double cutoff_hz = 8000.0, cutoff_order = 1.5;
                double attack_ms = 10.0, attack_shape = 1.0, release_ms = 60.0, onset_ms = 0.0;   // onset: partial k speaks (1-1/k)*onset later
                double click_db = -100.0, click_ms = 3.0, click_hz = 3000.0;
                double chiff_db = -100.0, chiff_ms = 40.0, chiff_hz = 2500.0;
                double wind_db = -100.0, wind_hz = 1500.0, wind_q = 0.6;
                double perc_ratio = 0.0, perc_level = 0.0, perc_ms = 300.0;
                double vib_rate_hz = 6.0, vib_depth_cents = 0.0, vib_delay_s = 0.0, vib_onset_s = 0.2, am_depth = 0.0;
                double leslie_rate_hz = 0.0, leslie_cents = 0.0, leslie_am = 0.0;
                double wow_cents = 0.0, flutter_cents = 0.0, drift_cents = 0.0;
                double vel_sens = 0.5;
                double level = 0.17;
            } organ;

            // Percussion model: membrane / bar / bell modes, dense inharmonic modes (cymbals, gongs), noise bands (snare wires), event trains (shakers,
            // jingles, scrapers), stick click. Opt-in like `wind`. Loudness is normalised by measuring the first 1.5 s, so `level` is the C4-mf rms.
            struct Perc {
                enum class Kind { None, Perc };
                struct Mode { double ratio = 0.0, level = 0.0, tau_ms = 100.0; };
                struct Noise { double hz = 0.0, q = 1.0, db = -100.0, tau_ms = 100.0, attack_ms = 0.5, rise_ms = 0.0; };
                Kind kind = Kind::None;
                double f_ref = 200.0, pitch_follow = 0.0;                            // reference frequency; 1.0 = follows the MIDI note
                Mode modes[16];                                                      // explicit modes (ratio relative to f_ref)
                int dense_n = 0; double dense_lo_hz = 800.0, dense_hi_hz = 9000.0, dense_tilt = 0.5, dense_tau_ms = 1500.0, dense_tau_hf = 0.5, dense_level = 1.0, dense_jitter = 0.3;
                int dense_seed = 1; double bloom_ms = 0.0; bool roll = false; double bow_ms = 0.0;   // bloom: upper modes enter later; roll: sustained re-excitation; bow: drawn with a bow for the whole note, this long to speak
                double pitch_drop = 0.0, drop_ms = 40.0, pitch_wobble_cents = 0.0;   // f(t) = f (1 + drop exp(-t/drop_ms)); negative drop = rising
                Noise noise[3]; double rim_noise_gain = 1.0;                         // noise[0] is the snare-wire / main noise band
                int grain_n = 0; double grain_span_ms = 100.0, grain_ms = 8.0, grain_hz = 6000.0, grain_q = 0.8, grain_db = -6.0; int grain_shape = 0, grain_seed = 1;
                double grain_ring_hz = 0.0, grain_ring_hz2 = 0.0, grain_ring_rand = 0.0, grain_ring_db = -12.0, grain_ring_tau_ms = 200.0;
                double click_db = -100.0, click_ms = 1.5, click_hz = 4000.0, click_double_ms = 0.0, rim_click_gain = 2.5, rim_level = 1.5;
                Wind::Res res[4]; double cutoff_hz = 16000.0, cutoff_order = 1.5, cutoff_vel_gain = 0.0, mode_vel = 0.3;
                double vel_sens = 1.0, level = 0.09;
                // Wash: the broadband part of a real drum (wires, the shimmer of a cymbal, shell and room), one entry per octave from 63 Hz to 16 kHz.
                // db/tau_ms is the hit itself, tail_db/tail_ms what lingers after it; levels are relative to a mode of level 1.
                struct Wash { double db = -100.0, tau_ms = 30.0, tail_db = -100.0, tail_ms = 200.0; };
                Wash wash[9]; double wash_db = -100.0;                               // wash_db: overall level; -100 = no wash
                double wash_attack_ms = 0.3, wash_rise_ms = 0.0, wash_vel = 0.15;    // rise: the tail builds up after the hit (crash); vel: hard hits are brighter
                double wash_tone_db = -100.0;                                        // dense modes follow the wash curve at this level instead of dense_tilt/tau
            } perc;

            // Vocal model: glottal harmonic source through an all-pole formant tract (vowel table x vocal-tract scale), singer's formant, F1 tuning,
            // nasal zero for humming, aspiration noise through the same tract, sung-onset scoop, choir voices. Opt-in like `wind`.
            struct Vocal {
                enum class Kind { None, Vocal };
                Kind kind = Kind::None;
                double F[5] = { 730.0, 1090.0, 2440.0, 3500.0, 4500.0 };            // male /a/ (Peterson & Barney 1952); F4, F5 nominal
                double B[5] = { 70.0, 100.0, 150.0, 200.0, 250.0 };
                double A[5] = { 0.0, -7.0, -14.0, -22.0, -32.0 };                    // formant amplitudes in dB re F1 (parallel formant form)
                double formant_scale = 1.0;                                          // vocal-tract length: ~1.17 female, ~1.3 child, ~0.9 bass
                double f1_track = 0.0, f1_effort = 0.10;                             // F1 follows f0 above F1 (sopranos); jaw opening with effort
                double singer_hz = 2900.0, singer_db = 0.0, singer_q = 3.0;
                double nasal_zero_hz = 1000.0, nasal_zero_db = -14.0, nasal_q = 2.0; // used for humming / murmur
                double tilt_soft = 1.4, tilt_loud = 0.8;                             // glottal source: harmonic k ~ k^-tilt (flatter with effort)
                bool nasal = false;                                                  // closed-mouth murmur (Mmm, humming)
                double voicing = 1.0, breath_db = -32.0, whisper_db = -2.0, breath_follow = 0.5, breath_tone_mod = 0.5;
                double cutoff_hz = 8000.0, cutoff_order = 1.5;
                double attack_ms = 55.0, attack_shape = 1.0, attack_vel_exp = 0.3, overshoot = 0.04, release_ms = 140.0;
                double scoop_cents = 25.0, scoop_ms = 90.0;
                double vib_rate_hz = 5.8, vib_depth_cents = 30.0, vib_delay_s = 0.3, vib_onset_s = 0.4, vib_am = 0.05, vib_wander = 0.15;
                double jitter_cents = 1.2, shimmer = 0.02;
                int    ensemble_voices = 1;
                double ensemble_cents = 0.0, ensemble_stagger_ms = 0.0, ensemble_vib_spread = 0.1, ensemble_formant_scatter = 0.03, ensemble_drift_cents = 0.0;
                double power_comp = 0.5, level = 0.3;
            } vocal;

            // What keeps a modeled note from sounding synthetic. Every field is off by default; the family classes below switch them on.
            struct Nuance {
                double   ripple_db = 0.0, ripple_hz = 90.0;      // uneven body / bore response: rms depth, and spacing of the peaks at low frequencies
                double   motion_db = 0.0, motion_hz = 4.0;       // every partial drifts in level on its own: rms depth and speed
                double   noise_lp = 0.0;                         // extra low-pass on breath and bow noise, as a multiple of its centre frequency
                double   vary = 0.0;                             // how much repeated notes differ (needs Note::take, which the renderers set); 1 = a good player
                bool     carry = false;                          // blown, bowed and sung notes: the release follows the written end, so phrases connect
                double   ring_s = 0.0, damp_s = 0.0;             // struck and plucked notes: ring on for up to ring_s; damp_s = damper time (1/e), 0 = undamped
                double   split_cents = 0.0;                      // bells, gongs: each mode is a close pair that beats
                double   trem_hz = 0.0, trem_depth = 0.0;        // amplitude tremolo (vibraphone motor)
                uint32_t seed = 1;                               // picks the ripple pattern; set from the instrument name
            } nuance;
        };

        namespace detail_nuance {
            using Nuance = TimbreRecipe::Nuance;

            /// Repeatable random number in -1..1 for three keys.
            inline double hash11(uint32_t a, uint32_t b, uint32_t c) {
                uint32_t h = a * 0x9E3779B1u ^ (b + 0x7F4A7C15u) * 0x85EBCA6Bu ^ (c + 0x165667B1u) * 0xC2B2AE35u;
                h ^= h >> 15; h *= 0x2C1B3C6Du; h ^= h >> 12; h *= 0x297A2D39u; h ^= h >> 15;
                return static_cast<double>(h) * (2.0 / 4294967295.0) - 1.0;
            }

            /// Uneven response of a body or bore, as a gain at frequency f. Peaks are ripple_hz apart at low frequencies and about a
            /// quarter tone apart higher up, so neighbouring harmonics differ and vibrato moves each of them its own way.
            inline double ripple(const Nuance& u, uint32_t voice, double f) {
                if (u.ripple_db == 0.0) return 1.0;
                const double knee = 22.0 * std::max(5.0, u.ripple_hz);
                const double x = 22.0 * std::log1p(std::max(0.0, f) / knee) + 0.37 * voice, i = std::floor(x), t = x - i;
                const uint32_t n = static_cast<uint32_t>(i), sd = u.seed + 7919u * voice;
                const double a = hash11(sd, n, 1), b = hash11(sd, n + 1, 1), w = t * t * (3.0 - 2.0 * t);
                return std::pow(10.0, u.ripple_db * 2.0 * (a + (b - a) * w) / 20.0);
            }

            /// A response sampled once per note, so that the per-partial work stays a lookup.
            struct Table {
                std::vector<double> v; double per_unit = 1.0;
                template <class F> Table(double range, double step, F fn) : per_unit(1.0 / step) {
                    v.resize(static_cast<size_t>(range / step) + 2);
                    for (size_t i = 0; i < v.size(); ++i) v[i] = fn(static_cast<double>(i) * step);
                }
                double operator()(double x) const {
                    const double p = std::max(0.0, x) * per_unit; const size_t i = static_cast<size_t>(p);
                    if (i + 1 >= v.size()) return v.back();
                    const double t = p - static_cast<double>(i); return v[i] + (v[i + 1] - v[i]) * t;
                }
            };

            /// Slow independent level drift for each partial. The fundamental is the steadiest.
            class Motion {
            public:
                Motion(const Nuance& u, size_t partials, uint32_t seed, double updates_per_s) : depth_(u.motion_db * 0.11513), rng_(seed) {
                    if (depth_ == 0.0) return;
                    a_ = std::min(0.9, TWO_PI * u.motion_hz / updates_per_s); g_ = std::sqrt(3.0 * (1.0 - (1.0 - a_) * (1.0 - a_)));
                    x_.assign(partials + 1, 0.0); y_ = x_;
                }
                bool on() const { return depth_ != 0.0; }
                void step() {
                    if (!on()) return;
                    for (size_t k = 0; k < x_.size(); ++k) { x_[k] += (g_ * rng_.tick_white() - a_ * x_[k]); y_[k] += (x_[k] - y_[k]) * 0.25; }
                }
                double gain(int k) const { return on() ? std::exp(depth_ * (0.5 + 0.5 * std::min(1.0, (k - 1) / 5.0)) * std::max(-2.5, std::min(2.5, y_[static_cast<size_t>(k)]))) : 1.0; }
            private:
                double depth_, a_ = 0.0, g_ = 0.0; wauvio::osc::NoiseGenerator rng_; std::vector<double> x_, y_;
            };

            /// How this playing of a note differs from the last one. Take 0 (a note played on its own) is always the same.
            struct Take {
                double gain = 1.0, cents = 0.0, bright = 1.0, time = 1.0, place = 1.0; uint32_t seed = 0; double amount = 0.0;
                Take(const Nuance& u, const Note& n) {
                    if (n.take == 0 || u.vary <= 0.0) return;
                    amount = u.vary; seed = n.take * 0x9E3779B1u;
                    const auto h = [&](uint32_t c) { return hash11(u.seed ^ n.take * 2654435761u, static_cast<uint32_t>(n.midi_note + 128), c) * amount; };
                    gain = std::pow(10.0, 0.8 * h(1) / 20.0); cents = 2.5 * h(2); bright = 1.0 + 0.06 * h(3); time = std::exp2(0.25 * h(4)); place = 1.0 + 0.10 * h(5);
                }
            };

            /// The part of a struck or plucked note after its written end.
            struct Tail {
                double start, length, damp;
                Tail(const Nuance& u, double duration, double damp_mult = 1.0, double longest = 1e9) : start(duration), damp(u.damp_s * damp_mult) {
                    length = std::max(0.0, std::min(longest, damp > 0.0 ? std::min(u.ring_s, 7.0 * damp) : u.ring_s));
                }
                double gain(double t) const {
                    const double d = t - start; if (d <= 0.0 || length <= 0.0) return 1.0;
                    const double open = 0.5 * length, g = damp > 0.0 ? std::exp(-d / damp) : 1.0;
                    return d <= open ? g : g * (0.5 + 0.5 * std::cos(wauvio::PI * std::min(1.0, (d - open) / (length - open))));
                }
            };

            /// Drops the silent end of a buffer, but never the written length of the note.
            inline void trim(StereoBuffer& b, size_t keep) {
                size_t n = b.size(); while (n > keep && std::fabs(b.L[n - 1]) < 1e-5f && std::fabs(b.R[n - 1]) < 1e-5f) --n;
                if (n < b.size()) { b.L.resize(n); b.R.resize(n); }
            }
        }

        namespace detail_wind {
            struct Biquad {
                double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
                static Biquad bandpass(double f0, double q, double sr) {
                    f0 = std::max(20.0, std::min(f0, 0.45 * sr));
                    const double w = 2.0 * wauvio::PI * f0 / sr, al = std::sin(w) / (2.0 * std::max(0.1, q)), c = std::cos(w), a0 = 1.0 + al;
                    Biquad b; b.b0 = al / a0; b.b1 = 0.0; b.b2 = -al / a0; b.a1 = -2.0 * c / a0; b.a2 = (1.0 - al) / a0;
                    return b;
                }
                static Biquad lowpass(double f0, double q, double sr) {
                    f0 = std::max(20.0, std::min(f0, 0.45 * sr));
                    const double w = 2.0 * wauvio::PI * f0 / sr, al = std::sin(w) / (2.0 * std::max(0.1, q)), c = std::cos(w), a0 = 1.0 + al;
                    Biquad b; b.b0 = (1.0 - c) / 2.0 / a0; b.b1 = (1.0 - c) / a0; b.b2 = (1.0 - c) / 2.0 / a0; b.a1 = -2.0 * c / a0; b.a2 = (1.0 - al) / a0;
                    return b;
                }
                double tick(double x) { const double y = b0 * x + z1; z1 = b1 * x - a1 * y + z2; z2 = b2 * x - a2 * y; return y; }
            };
            inline double smooth01(double x) { x = std::max(0.0, std::min(1.0, x)); return x * x * (3.0 - 2.0 * x); }
            inline double lerp(double a, double b, double t) { return a + (b - a) * t; }
            inline double res_mag(double f, const TimbreRecipe::Wind::Res& r) {
                if (r.gain_db == 0.0 || r.hz <= 0.0 || f <= 0.0) return 1.0;
                const double G = std::pow(10.0, r.gain_db / 20.0), x = f / r.hz - r.hz / f;
                return 1.0 + (G - 1.0) / std::sqrt(1.0 + r.q * r.q * x * x);
            }
            // O(1) analytical Parseval/Jury RMS calibration of a 2nd-order IIR filter under uniform [-1, 1] white noise (var = 1/3).
            inline double bp_noise_calib(const Biquad& proto, uint32_t /*seed*/) {
                const double b0 = proto.b0, b1 = proto.b1, b2 = proto.b2;
                const double a1 = proto.a1, a2 = proto.a2;
                const double denom = (1.0 - a2) * ((1.0 + a2) * (1.0 + a2) - a1 * a1);
                if (denom <= 1e-15) return 1.0;
                const double num = (1.0 + a2) * (b0 * b0 + b1 * b1 + b2 * b2)
                                 - 2.0 * a1 * (b0 * b1 + b1 * b2)
                                 + 2.0 * (a1 * a1 - a2 - a2 * a2) * b0 * b2;
                const double var_out = std::max(1e-12, (num / denom) * (1.0 / 3.0));
                return 1.0 / std::sqrt(var_out);
            }

            inline StereoBuffer render(const TimbreRecipe& r, const Note& note, int sample_rate) {
                using W = TimbreRecipe::Wind;
                const W& w = r.wind;
                const double duration = std::max(0.02, note.duration);
                const double sr = static_cast<double>(sample_rate);
                const detail_nuance::Take take(r.nuance, note);

                const Articulation art = note.articulation;
                auto get = [](const std::map<Articulation, double>& m, Articulation a, double def) { auto it = m.find(a); return it != m.end() ? it->second : def; };
                double filter_scale = get(r.art_filter_scale, art, 1.0);
                const double pitch_shift_semi = get(r.art_pitch_shift, art, 0.0) + (art == Articulation::Harmonic ? 12.0 : 0.0);
                double att_mult = 1.0, over_add = 0.0, chiff_mult = 1.0, rel_mult = 1.0, tone_scale = 1.0, breath_extra = 0.0, tilt_add = 0.0;
                double gate_len = duration, flutter = 0.0, fall_cents = 0.0;
                bool muted = false;
                switch (art) {
                    case Articulation::Staccato:  att_mult = 0.6; chiff_mult = 1.3; gate_len = std::min(duration, 0.26); rel_mult = 0.35; break;
                    case Articulation::ShortStab: att_mult = 0.5; chiff_mult = 1.3; gate_len = std::min(duration, 0.12); rel_mult = 0.3; break;
                    case Articulation::Marcato:   att_mult = 0.55; over_add = 0.12; chiff_mult = 1.5; break;
                    case Articulation::Legato:    att_mult = 1.7; chiff_mult = 0.15; break;
                    case Articulation::FlutterTongue: flutter = 1.0; breath_extra = 0.04; break;
                    case Articulation::Fall:      fall_cents = -700.0; break;
                    case Articulation::Doit:      fall_cents = 450.0; break;
                    case Articulation::Muted: case Articulation::PalmMute: muted = true; break;
                    case Articulation::Harmonic:  tilt_add = 1.0; break;
                    case Articulation::Breath:    tone_scale = 0.15; breath_extra = 0.35; break;
                    case Articulation::Whisper:   tone_scale = 0.05; breath_extra = 0.55; break;
                    default: break;
                }
                if (art == Articulation::Hard) filter_scale *= 1.3;
                if (art == Articulation::Soft) filter_scale *= 0.7;

                const double base_freq = (r.fixed_pitch_hz > 0.0 ? r.fixed_pitch_hz : wauvio::theory::midi_to_freq(note.midi_note)) * std::pow(2.0, pitch_shift_semi / 12.0);
                const double velocity = dynamics_to_velocity(note.dynamics) * std::max(0.0, std::min(1.0, note.expression));
                const bool has_glide = (note.glide_from_midi >= 0);
                const double glide_start_cents = has_glide ? 1200.0 * std::log2(wauvio::theory::midi_to_freq(note.glide_from_midi) / std::max(1.0, base_freq)) : 0.0;
                const double glide_time = std::max(0.001, note.glide_time);

                auto eval_mod_sum = [&](ModTarget target, double t) -> double {
                    double sum = 0.0;
                    for (auto& route : r.modulation) {
                        if (route.target != target) continue;
                        double v = 0.0;
                        switch (route.source) {
                            case ModSource::Velocity:    v = velocity; break;
                            case ModSource::ModWheel:    v = note.mod_wheel; break;
                            case ModSource::Aftertouch:  v = note.aftertouch; break;
                            case ModSource::Expression:  v = note.expression; break;
                            case ModSource::KeyPosition: v = note.midi_note / 127.0; break;
                            case ModSource::LFO1:        v = std::sin(TWO_PI * 5.0 * t); break;
                            case ModSource::LFO2:        v = std::sin(TWO_PI * 0.5 * t); break;
                            case ModSource::Envelope1:   v = std::max(0.0, 1.0 - t / duration); break;
                        }
                        sum += v * route.amount;
                    }
                    return sum;
                };

                // ---- spectrum: harmonic amplitudes at fundamental f0 and blowing pressure qb ---------------------------------
                static const int KMAX = 96;
                double logk[KMAX + 2]; for (int k = 1; k <= KMAX + 1; ++k) logk[k] = std::log(static_cast<double>(k));
                const double cutoff_base = w.cutoff_hz * (muted ? w.mute_cutoff_mult : 1.0);
                const double global_fc = std::max(60.0, r.filter_cutoff * filter_scale);   // recipe.filter_cutoff stays a live tone control (genre presets use it)
                const double fund_lin = std::pow(10.0, -w.fund_drop_db / 20.0);
                const detail_nuance::Table cut(48.0, 1.0 / 64.0, [&](double x) { return 1.0 / std::sqrt(1.0 + std::pow(x, 2.0 * w.cutoff_order)); });
                const detail_nuance::Table bore(0.46 * sr, 4.0, [&](double f) {
                    double a = detail_nuance::ripple(r.nuance, 0, f);
                    if (w.bell_depth > 0.0 && w.bell_hz > 0.0) {
                        const double x = f / w.bell_hz, rad = x / std::sqrt(1.0 + x * x);
                        a *= (1.0 - w.bell_depth) + w.bell_depth * rad;
                    }
                    for (int j = 0; j < 4; ++j) a *= res_mag(f, w.res[j]);
                    if (muted) a *= res_mag(f, w.mute_res);
                    return a / std::sqrt(1.0 + std::pow(f / global_fc, 4.0));
                });
                auto spectrum = [&](double f0, double qb, double* A) -> double {
                    const double qs = std::max(0.0, std::min(1.0, qb));
                    double tilt = lerp(w.tilt_soft, w.tilt_loud, qs) + w.tilt_per_octave * std::log2(std::max(20.0, f0) / 261.6256) + tilt_add;
                    tilt = std::max(0.0, tilt);
                    const double g = std::max(0.01, std::min(1.0, lerp(w.g_soft, w.g_loud, std::pow(qs, w.g_pow))));
                    const double lg = std::log(g);
                    const double fc = std::max(100.0, cutoff_base * (1.0 + w.cutoff_loud_gain * qs));
                    double power = 0.0;
                    const int K = std::max(1, std::min(KMAX, static_cast<int>(0.45 * sr / std::max(20.0, f0))));
                    for (int k = 1; k <= KMAX; ++k) {
                        if (k > K) { A[k] = 0.0; continue; }
                        const double f = k * f0;
                        double a = std::exp(-tilt * logk[k] + (k - 1) * lg);
                        if (k == 1) a *= lerp(1.0, fund_lin, qs);
                        if ((k & 1) == 0 && w.even_low < 1.0) {
                            const double x = smooth01((f / std::max(1.0, w.even_open_hz) - 0.3) / 0.7);
                            a *= w.even_low + (1.0 - w.even_low) * x;
                        }
                        a *= cut(f / fc) * bore(f);
                        A[k] = a; power += a * a;
                    }
                    return power;
                };
                double Aref[KMAX + 2];
                const double P_ref = std::max(1e-12, spectrum(base_freq, 0.66, Aref));
                const double norm = 1.0 / std::sqrt(0.5 * P_ref);

                // ---- envelope timing ----------------------------------------------------------------------------------------
                const bool carry = r.nuance.carry;
                const double rel_s = std::max(0.004, carry ? w.release_ms * 0.001 * rel_mult : std::min(0.45 * duration, w.release_ms * 0.001 * rel_mult));
                const double gate_end = std::min(gate_len, carry ? duration - 0.35 * std::min(rel_s, duration) : duration - rel_s);
                const size_t n = static_cast<size_t>((carry ? std::max(duration, gate_end + rel_s + (w.ensemble_voices > 1 ? w.ensemble_stagger_ms * 0.001 : 0.0)) : duration) * sample_rate);
                if (n == 0) return StereoBuffer();
                const double attack_s = std::max(0.003, std::min(0.6 * std::max(0.01, gate_end),
                                        w.attack_ms * 0.001 * att_mult * take.time * std::pow(0.66 / std::max(0.1, velocity), w.attack_vel_exp)));
                const double over = w.overshoot + over_add, over_tau = std::max(0.01, w.overshoot_ms * 0.001);
                const double scoop_s = std::max(0.005, w.scoop_ms * 0.001);

                // ---- voices ---------------------------------------------------------------------------------------------------
                const int nv = std::max(1, w.ensemble_voices);
                Buffer mono(n);
                std::vector<double> voice(n);
                std::fill(mono.begin(), mono.end(), 0.0f);
                for (int v = 0; v < nv; ++v) {
                    const double vpos = (nv == 1) ? 0.0 : (static_cast<double>(v) / (nv - 1) - 0.5);          // -0.5 .. +0.5
                    const double v_detune = vpos * w.ensemble_cents + take.cents;
                    const uint32_t seed = static_cast<uint32_t>(note.midi_note * 7919u + 17u + static_cast<uint32_t>(v) * 1013u) ^ take.seed;
                    const double stagger = (nv == 1) ? 0.0 : w.ensemble_stagger_ms * 0.001 * (0.5 + 0.5 * std::sin(1.7 * v + 0.9));
                    wauvio::osc::NoiseGenerator noise(seed), chiff_noise(seed ^ 0x9E3779B9u), jit(seed + 5u), rnd(seed + 11u);

                    const double bc = std::max(w.breath_center_hz, w.breath_center_mult * base_freq);
                    Biquad breath_bp = Biquad::bandpass(bc, w.breath_q, sr);
                    Biquad chiff_bp  = Biquad::bandpass(w.chiff_center_hz, w.chiff_q, sr);
                    const bool soft_noise = r.nuance.noise_lp > 0.0;
                    Biquad breath_lp = Biquad::lowpass(bc * std::max(0.1, r.nuance.noise_lp), 0.6, sr);
                    detail_nuance::Motion motion(r.nuance, 96, seed + 101u, sr / 32.0);
                    const double breath_cal = bp_noise_calib(breath_bp, seed), chiff_cal = bp_noise_calib(chiff_bp, seed ^ 0x9E3779B9u);
                    const double breath_lin = std::pow(10.0, w.breath_db / 20.0) + r.noise_mix * 0.35 + breath_extra;
                    const double chiff_lin  = std::pow(10.0, w.chiff_db / 20.0) * chiff_mult;
                    const double chiff_tau  = std::max(0.002, w.chiff_ms * 0.001 / 2.5);

                    double phase = 0.0, lfo_ph = 2.0 * wauvio::PI * (0.37 * v), rate_walk = 0.0, jn = 0.0, an = 0.0;
                    double Acur[KMAX + 2], Adel[KMAX + 2], Atgt[KMAX + 2];
                    for (int k = 0; k <= KMAX + 1; ++k) { Acur[k] = 0.0; Adel[k] = 0.0; Atgt[k] = 0.0; }
                    const int BLK = 32;
                    bool primed = false;

                    for (size_t i = 0; i < n; ++i) {
                        const double t = static_cast<double>(i) / sr, ton = t - stagger;
                        double a = 0.0;
                        if (ton > 0.0) {
                            a = (ton < attack_s) ? std::pow(ton / attack_s, w.attack_shape) * (1.0 + over)
                                                 : 1.0 + over * std::exp(-(ton - attack_s) / over_tau);
                            if (t > gate_end) { const double rel = (t - gate_end) / rel_s; a *= (rel >= 1.0) ? 0.0 : 0.5 + 0.5 * std::cos(wauvio::PI * rel); }
                        }
                        const double qb = velocity * a;

                        // pitch (cents)
                        double cents = v_detune;
                        if (note.bend_at(t) != 0.0) cents += 100.0 * note.bend_at(t);
                        if (has_glide && t < glide_time) cents += glide_start_cents * (1.0 - t / glide_time);
                        if (ton > 0.0 && ton < scoop_s) cents -= w.scoop_cents * (1.0 - smooth01(ton / scoop_s));
                        cents += w.pressure_pitch_cents * (qb - velocity);
                        const double vib_scale = 1.0 + eval_mod_sum(ModTarget::VibratoDepth, t);
                        double vib_wave = 0.0, vib_ramp = 0.0;
                        if (w.vib_depth_cents > 0.0 && t > w.vib_delay_s) {
                            rate_walk += (rnd.tick_white() - rate_walk) * 0.0002;
                            lfo_ph += TWO_PI * w.vib_rate_hz * (1.0 + w.vib_wander * 3.0 * rate_walk) / sr;
                            vib_ramp = smooth01((t - w.vib_delay_s) / std::max(0.01, w.vib_onset_s));
                            vib_wave = std::sin(lfo_ph);
                            cents += vib_wave * w.vib_depth_cents * vib_ramp * vib_scale;
                        }
                        if (w.jitter_cents > 0.0) { jn += (jit.tick_white() - jn) * 0.002; cents += w.jitter_cents * jn * 55.0; }
                        if (fall_cents != 0.0) { const double s0 = (fall_cents < 0.0) ? 0.55 : 0.62; cents += fall_cents * smooth01((t / duration - s0) / (1.0 - s0 - 0.04)); }
                        cents += eval_mod_sum(ModTarget::Pitch, t) * 100.0;
                        const double f = base_freq * std::pow(2.0, cents / 1200.0);
                        phase += TWO_PI * f / sr; if (phase > TWO_PI) phase -= TWO_PI;

                        // spectrum update per block (amplitudes interpolate linearly inside the block)
                        static thread_local int Kact_w = KMAX;
                        static thread_local double breath_q_w = 1.0;
                        if (static_cast<int>(i % BLK) == 0) {
                            const double qs = std::max(qb, 0.0) * take.bright;
                            motion.step();
                            double P = spectrum(f, qs, Atgt);
                            const double comp = std::pow(P_ref / std::max(P, 1e-12), 0.5 * w.power_comp);
                            const double scale = norm * comp;
                            if (!primed) { for (int k = 1; k <= KMAX; ++k) Acur[k] = Atgt[k] * scale; primed = true; }
                            int kmax_active = 1;
                            const int Kpart = std::min(KMAX, static_cast<int>(0.45 * sr / std::max(20.0, f)));
                            for (int k = 1; k <= KMAX; ++k) {
                                const double nxt = Atgt[k] * scale * (motion.on() && k <= Kpart ? motion.gain(k) : 1.0);
                                Adel[k] = (nxt - Acur[k]) / BLK;
                                Atgt[k] = nxt;
                                if (std::fabs(Acur[k]) > 1e-4 || std::fabs(nxt) > 1e-4) kmax_active = k;
                            }
                            Kact_w = kmax_active;
                            breath_q_w = (breath_lin > 0.0 && w.breath_follow != 0.0)
                                ? std::pow(std::max(qb, 0.02) / 0.66, w.breath_follow) : 1.0;
                        }
                        const double c1 = std::cos(phase), s1 = std::sin(phase);
                        double sk_prev = 0.0, sk = s1, tone = 0.0;
                        for (int k = 1; k <= Kact_w; ++k) {
                            tone += Acur[k] * sk;
                            const double sn = 2.0 * c1 * sk - sk_prev; sk_prev = sk; sk = sn;
                            Acur[k] += Adel[k];
                        }

                        // amplitude behaviour: vibrato AM, reed/lip amplitude jitter, flutter-tongue
                        double am = 1.0 + w.vib_am * vib_wave * vib_ramp;
                        if (w.amp_jitter > 0.0) { an += (jit.tick_white() - an) * 0.004; am *= 1.0 + w.amp_jitter * an * 40.0; }
                        if (flutter > 0.0) am *= 1.0 - 0.7 * flutter * (0.5 + 0.5 * std::sin(TWO_PI * 24.0 * t));

                        // breath turbulence follows pressure (and, optionally, is modulated at the tone frequency)
                        double nz = 0.0;
                        if (breath_lin > 0.0 && ton > 0.0) {
                            double raw = breath_bp.tick(noise.tick_white()); if (soft_noise) raw = breath_lp.tick(raw);
                            nz = raw * breath_cal * breath_lin
                               * breath_q_w * (1.0 + w.breath_tone_mod * c1);
                        }
                        double ch = 0.0;
                        if (chiff_lin > 0.0 && ton > 0.0) ch = chiff_bp.tick(chiff_noise.tick_white()) * chiff_cal * chiff_lin * std::exp(-ton / chiff_tau);

                        const double mod_volume = std::max(0.0, 1.0 + eval_mod_sum(ModTarget::Volume, t));
                        voice[i] = ((tone * tone_scale * am + nz) * velocity * a + ch * velocity) * mod_volume;
                    }
                    for (size_t i = 0; i < n; ++i) mono[i] += static_cast<float>(voice[i] / std::sqrt(static_cast<double>(nv)));
                }
                apply_gain(mono, static_cast<float>(r.gain * w.level * take.gain));
                for (auto& v : mono) v = static_cast<float>(std::tanh(static_cast<double>(v)));   // soft ceiling: brassy ff peaks round off instead of hard-clipping
                clamp_buffer(mono);

                StereoBuffer out = pan_mono(mono, 0.0f, sample_rate);
                if (r.stereo_width > 0.0) {
                    StereoBuffer widened = haas_widen(mono, r.stereo_width * 18.0, sample_rate);
                    for (size_t i = 0; i < out.size(); ++i)
                        out.R[i] = out.R[i] * static_cast<float>(1.0 - r.stereo_width) + widened.R[i] * static_cast<float>(r.stereo_width);
                }
                const size_t f = std::min(out.L.size() / 4, static_cast<size_t>(0.006 * sample_rate));
                for (size_t i = 0; i < f; ++i) {
                    const float g = static_cast<float>(0.5 - 0.5 * std::cos(wauvio::PI * static_cast<double>(i) / static_cast<double>(std::max<size_t>(1, f))));
                    out.L[out.L.size() - 1 - i] *= g; out.R[out.R.size() - 1 - i] *= g;
                }
                detail_nuance::trim(out, static_cast<size_t>(duration * sample_rate));
                return out;
            }
        }

        namespace detail_bowed {
            inline StereoBuffer render(const TimbreRecipe& r, const Note& note, int sample_rate) {
                using detail_wind::Biquad; using detail_wind::smooth01; using detail_wind::lerp; using detail_wind::res_mag; using detail_wind::bp_noise_calib;
                const TimbreRecipe::Bowed& b = r.bowed;
                const double duration = std::max(0.02, note.duration);
                const double sr = static_cast<double>(sample_rate);
                const detail_nuance::Take take(r.nuance, note);

                const Articulation art = note.articulation;
                auto get = [](const std::map<Articulation, double>& m, Articulation a, double def) { auto it = m.find(a); return it != m.end() ? it->second : def; };
                double filter_scale = get(r.art_filter_scale, art, 1.0);
                const double pitch_shift_semi = get(r.art_pitch_shift, art, 0.0) + (art == Articulation::Harmonic ? 12.0 : 0.0);
                double att_mult = 1.0, scrape_mult = 1.0, noise_mult = 1.0, tilt_add = 0.0, bow_pos = b.bow_pos, gate_len = duration, ring_s = 0.0, rel_mult = 1.0;
                bool pluck = false, wood = false, tremolo = false, muted = false;
                switch (art) {
                    case Articulation::Staccato:  att_mult = 0.6; scrape_mult = 1.5; gate_len = std::min(duration, 0.28); ring_s = 0.12; break;
                    case Articulation::ShortStab: att_mult = 0.5; scrape_mult = 1.6; gate_len = std::min(duration, 0.14); ring_s = 0.10; break;
                    case Articulation::Spiccato:  att_mult = 0.25; scrape_mult = 2.0; gate_len = std::min(duration, 0.10); ring_s = 0.14; break;
                    case Articulation::Tremolo:   tremolo = true; break;
                    case Articulation::Harmonic:  tilt_add = 2.0; noise_mult = 1.3; break;       // flautando natural harmonic: nearly sinusoidal
                    case Articulation::SulPonticello: bow_pos = 0.035; scrape_mult = 1.4; noise_mult = 2.2; break;
                    case Articulation::Pizzicato: pluck = true; break;
                    case Articulation::ColLegno:  pluck = true; wood = true; break;
                    case Articulation::Muted: case Articulation::PalmMute: muted = true; break;
                    case Articulation::Legato:    att_mult = 1.6; scrape_mult = 0.3; break;
                    case Articulation::Whisper: case Articulation::Breath: noise_mult = 4.0; tilt_add = 1.0; break;
                    default: break;
                }
                if (art == Articulation::Hard) filter_scale *= 1.3;
                if (art == Articulation::Soft) filter_scale *= 0.7;

                const double base_freq = wauvio::theory::midi_to_freq(note.midi_note) * std::pow(2.0, pitch_shift_semi / 12.0);
                const double velocity = dynamics_to_velocity(note.dynamics) * std::max(0.0, std::min(1.0, note.expression));
                const bool has_glide = (note.glide_from_midi >= 0);
                const double glide_start_cents = has_glide ? 1200.0 * std::log2(wauvio::theory::midi_to_freq(note.glide_from_midi) / std::max(1.0, base_freq)) : 0.0;
                const double glide_time = std::max(0.001, note.glide_time);

                auto eval_mod_sum = [&](ModTarget target, double t) -> double {
                    double sum = 0.0;
                    for (auto& route : r.modulation) {
                        if (route.target != target) continue;
                        double v = 0.0;
                        switch (route.source) {
                            case ModSource::Velocity:    v = velocity; break;
                            case ModSource::ModWheel:    v = note.mod_wheel; break;
                            case ModSource::Aftertouch:  v = note.aftertouch; break;
                            case ModSource::Expression:  v = note.expression; break;
                            case ModSource::KeyPosition: v = note.midi_note / 127.0; break;
                            case ModSource::LFO1:        v = std::sin(TWO_PI * 5.0 * t); break;
                            case ModSource::LFO2:        v = std::sin(TWO_PI * 0.5 * t); break;
                            case ModSource::Envelope1:   v = std::max(0.0, 1.0 - t / duration); break;
                        }
                        sum += v * route.amount;
                    }
                    return sum;
                };

                static const int KMAX = 96;
                double logk[KMAX + 2]; for (int k = 1; k <= KMAX + 1; ++k) logk[k] = std::log(static_cast<double>(k));
                const double cutoff_base = b.cutoff_hz * (muted ? b.mute_cutoff_mult : 1.0);
                const double global_fc = std::max(60.0, r.filter_cutoff * filter_scale);
                // body: string/bridge roll-off and resonances, evaluated at the partial's instantaneous frequency
                auto body_at = [&](double f, uint32_t player) {
                    double a = detail_nuance::ripple(r.nuance, player, f) / std::sqrt(1.0 + std::pow(f / std::max(100.0, cutoff_base), 2.0 * b.cutoff_order));
                    for (int j = 0; j < 8; ++j) a *= res_mag(f, b.res[j]);
                    a /= std::sqrt(1.0 + std::pow(f / global_fc, 4.0));
                    return a;
                };
                auto body_table = [&](uint32_t player) { return detail_nuance::Table(0.46 * sr, 4.0, [&](double f) { return body_at(f, player); }); };
                const detail_nuance::Table body0 = body_table(0);
                // bowed spectrum: Helmholtz sawtooth k^-tilt; bow position, bow pressure (qb) and the onset scrape move the tilt
                auto bowed_spectrum = [&](const detail_nuance::Table& body, double f0, double qb, double onset_extra, double* A) -> double {
                    const double qs = std::max(0.0, std::min(1.0, qb));
                    double tilt = lerp(b.tilt_soft, b.tilt_loud, qs) + b.tilt_per_octave * std::log2(std::max(20.0, f0) / 261.6256)
                                + b.bow_tilt_per_beta * (bow_pos - 0.12) + tilt_add + onset_extra;
                    tilt = std::max(0.0, tilt);
                    const int K = std::max(1, std::min(KMAX, static_cast<int>(0.45 * sr / std::max(20.0, f0))));
                    double power = 0.0;
                    for (int k = 1; k <= KMAX; ++k) {
                        if (k > K) { A[k] = 0.0; continue; }
                        const double f = k * f0, a = std::exp(-tilt * logk[k]) * body(f);
                        A[k] = a; power += a * a;
                    }
                    return power;
                };
                // plucked spectrum at t=0: pluck-position comb |sin(k pi x)|, k^-tilt (brighter with velocity), same body
                const double pluck_tilt = b.pluck_tilt + 0.8 * (1.0 - velocity);
                auto pluck_spectrum = [&](const detail_nuance::Table& body, double f0, double* A) -> double {
                    const int K = std::max(1, std::min(KMAX, static_cast<int>(0.45 * sr / std::max(20.0, f0))));
                    double power = 0.0;
                    for (int k = 1; k <= KMAX; ++k) {
                        if (k > K) { A[k] = 0.0; continue; }
                        const double f = k * f0, comb = std::fabs(std::sin(wauvio::PI * k * b.pluck_pos));
                        const double a = std::exp(-pluck_tilt * logk[k]) * (0.15 + 0.85 * comb) * body(f);
                        A[k] = a; power += a * a;
                    }
                    return power;
                };
                double Aref[KMAX + 2];
                const double P_ref = std::max(1e-12, pluck ? pluck_spectrum(body0, base_freq, Aref) : bowed_spectrum(body0, base_freq, 0.66, 0.0, Aref));
                const double norm = 1.0 / std::sqrt(0.5 * P_ref);

                const bool carry = r.nuance.carry;
                const double rel_s = std::max(0.004, carry ? b.release_ms * 0.001 * rel_mult : std::min(0.45 * duration, b.release_ms * 0.001 * rel_mult));
                const double gate_end = std::min(gate_len, carry ? duration - 0.35 * std::min(rel_s, duration) : duration - rel_s);
                const size_t n = static_cast<size_t>((carry ? std::max(duration, gate_end + rel_s + (pluck ? 0.6 : 5.0 * ring_s + (b.ensemble_voices > 1 ? b.ensemble_stagger_ms * 0.001 : 0.0))) : duration) * sample_rate);
                if (n == 0) return StereoBuffer();
                const double attack_s = std::max(0.002, std::min(0.6 * std::max(0.01, gate_end),
                                        b.attack_ms * 0.001 * att_mult * take.time * std::pow(0.66 / std::max(0.1, velocity), b.attack_vel_exp)));
                const double over = b.overshoot, over_tau = std::max(0.01, b.overshoot_ms * 0.001);
                const double scoop_s = std::max(0.005, b.scoop_ms * 0.001);
                const double onset_s = std::max(0.004, b.onset_ms * 0.001);

                const int nv = std::max(1, b.ensemble_voices);
                std::vector<double> Lacc(n, 0.0), Racc(n, 0.0), voice(n);
                for (int v = 0; v < nv; ++v) {
                    const double vpos = (nv == 1) ? 0.0 : (static_cast<double>(v) / (nv - 1) - 0.5);        // -0.5 .. +0.5
                    const double v_detune = vpos * b.ensemble_cents + take.cents;
                    const detail_nuance::Table body = v == 0 ? body0 : body_table(static_cast<uint32_t>(v));
                    const uint32_t seed = static_cast<uint32_t>(note.midi_note * 6007u + 29u + static_cast<uint32_t>(v) * 1543u) ^ take.seed;
                    const double hv = 0.5 + 0.5 * std::sin(2.3 * v + 0.7), hv2 = 0.5 + 0.5 * std::sin(4.1 * v + 1.9);
                    const double stagger = (nv == 1) ? 0.0 : b.ensemble_stagger_ms * 0.001 * hv;
                    const double rate_v = b.vib_rate_hz * (1.0 + 0.06 * (take.time - 1.0)) * (1.0 + b.ensemble_vib_spread * (2.0 * hv2 - 1.0));
                    const double drift_rate = 0.30 + 0.45 * hv2, drift_ph = 6.2831853 * hv;
                    wauvio::osc::NoiseGenerator noise(seed), scrape_noise(seed ^ 0x85EBCA6Bu), jit(seed + 3u), rnd(seed + 13u), thump_noise(seed + 77u);

                    Biquad bow_bp = Biquad::bandpass(b.bow_noise_center_hz, b.bow_noise_q, sr);
                    Biquad scr_bp = Biquad::bandpass(wood ? b.pluck_wood_hz : b.scrape_center_hz, 0.9, sr);
                    Biquad thump_bp = Biquad::bandpass(b.pluck_thump_hz, 1.2, sr);
                    const bool soft_noise = r.nuance.noise_lp > 0.0;
                    Biquad bow_lp = Biquad::lowpass(b.bow_noise_center_hz * std::max(0.1, r.nuance.noise_lp), 0.6, sr);
                    detail_nuance::Motion motion(r.nuance, 96, seed + 101u, sr / 32.0);
                    const double bow_cal = bp_noise_calib(bow_bp, seed), scr_cal = bp_noise_calib(scr_bp, seed ^ 0x85EBCA6Bu), thump_cal = bp_noise_calib(thump_bp, seed + 77u);
                    const double bow_lin = (std::pow(10.0, b.bow_noise_db / 20.0) + r.noise_mix * 0.35) * noise_mult;
                    const double scr_lin = std::pow(10.0, (wood ? b.pluck_wood_db : b.scrape_db) / 20.0) * scrape_mult;
                    const double thump_lin = std::pow(10.0, b.pluck_thump_db / 20.0);
                    const double scr_tau = std::max(0.002, (wood ? 8.0 : b.scrape_ms) * 0.001 / 2.5);

                    double phase = 0.0, lfo_ph = 6.2831853 * hv2, rate_walk = 0.0, jn = 0.0, an = 0.0;
                    double Acur[KMAX + 2], Adel[KMAX + 2], Atgt[KMAX + 2];
                    for (int k = 0; k <= KMAX + 1; ++k) { Acur[k] = 0.0; Adel[k] = 0.0; Atgt[k] = 0.0; }
                    double A0[KMAX + 2]; for (int k = 0; k <= KMAX + 1; ++k) A0[k] = 0.0;
                    if (pluck) pluck_spectrum(body, base_freq * std::pow(2.0, v_detune / 1200.0), A0);
                    const int BLK = 32; bool primed = false;

                    for (size_t i = 0; i < n; ++i) {
                        const double t = static_cast<double>(i) / sr, ton = t - stagger;
                        double a = 0.0;
                        if (ton > 0.0) {
                            if (pluck) { a = std::min(1.0, ton / 0.0012); if (carry && t > gate_end) a *= std::exp(-(t - gate_end) / 0.15); }
                            else {
                                a = (ton < attack_s) ? std::pow(ton / attack_s, b.attack_shape) * (1.0 + over) : 1.0 + over * std::exp(-(ton - attack_s) / over_tau);
                                if (t > gate_end) {
                                    const double rel = t - gate_end;
                                    a *= (ring_s > 0.0) ? std::exp(-rel / ring_s) : ((rel / rel_s >= 1.0) ? 0.0 : 0.5 + 0.5 * std::cos(wauvio::PI * rel / rel_s));
                                }
                            }
                        }
                        const double qb = velocity * a;

                        double cents = v_detune;
                        if (note.bend_at(t) != 0.0) cents += 100.0 * note.bend_at(t);
                        if (has_glide && t < glide_time) cents += glide_start_cents * (1.0 - t / glide_time);
                        if (!pluck && ton > 0.0 && ton < scoop_s) cents -= b.scoop_cents * (1.0 - smooth01(ton / scoop_s));
                        double vib_wave = 0.0, vib_ramp = 0.0;
                        if (!pluck && b.vib_depth_cents > 0.0 && t > b.vib_delay_s) {
                            rate_walk += (rnd.tick_white() - rate_walk) * 0.0002;
                            lfo_ph += TWO_PI * rate_v * (1.0 + b.vib_wander * 3.0 * rate_walk) / sr;
                            vib_ramp = smooth01((t - b.vib_delay_s) / std::max(0.01, b.vib_onset_s));
                            vib_wave = std::sin(lfo_ph);
                            cents += vib_wave * b.vib_depth_cents * vib_ramp * (1.0 + eval_mod_sum(ModTarget::VibratoDepth, t));
                        }
                        if (nv > 1 && b.ensemble_drift_cents > 0.0) cents += b.ensemble_drift_cents * std::sin(TWO_PI * drift_rate * t + drift_ph);
                        if (!pluck && b.jitter_cents > 0.0) { jn += (jit.tick_white() - jn) * 0.002; cents += b.jitter_cents * jn * 55.0; }
                        cents += eval_mod_sum(ModTarget::Pitch, t) * 100.0;
                        const double f = base_freq * std::pow(2.0, cents / 1200.0);
                        phase += TWO_PI * f / sr; if (phase > TWO_PI) phase -= TWO_PI;

                        if (static_cast<int>(i % BLK) == 0) {
                            double scale;
                            motion.step();
                            if (pluck) {
                                // each partial decays at its own rate: high partials die first
                                const double tt = std::max(0.0, ton);
                                double P = 0.0; const double fscale = f / base_freq;
                                for (int k = 1; k <= KMAX; ++k) {
                                    const double tau = b.pluck_tau_s / (1.0 + b.pluck_hf_damp * (k - 1) * fscale);
                                    Atgt[k] = A0[k] * std::exp(-tt / std::max(0.003, tau)); P += Atgt[k] * Atgt[k];
                                }
                                (void)P; scale = norm * b.pluck_gain;
                            } else {
                                const double onset_extra = b.onset_tilt * std::exp(-std::max(0.0, ton) / onset_s);
                                const double P = bowed_spectrum(body, f, std::max(qb, 0.0) * take.bright, onset_extra, Atgt);
                                scale = norm * std::pow(P_ref / std::max(P, 1e-12), 0.5 * b.power_comp);
                            }
                            if (!primed) { for (int k = 1; k <= KMAX; ++k) Acur[k] = Atgt[k] * scale; primed = true; }
                            int kmax_active = 1;
                            const int Kpart = std::min(KMAX, static_cast<int>(0.45 * sr / std::max(20.0, f)));
                            for (int k = 1; k <= KMAX; ++k) {
                                const double nxt = Atgt[k] * scale * (motion.on() && !pluck && k <= Kpart ? motion.gain(k) : 1.0);
                                Adel[k] = (nxt - Acur[k]) / BLK;
                                Atgt[k] = nxt;
                                if (std::fabs(Acur[k]) > 1e-4 || std::fabs(nxt) > 1e-4) kmax_active = k;
                            }
                            Acur[0] = static_cast<double>(kmax_active);
                            Adel[0] = (!pluck && b.bow_noise_follow != 0.0)
                                ? std::pow(std::max(qb, 0.02) / 0.66, b.bow_noise_follow) : 1.0;
                        }
                        const int Kact_b = std::clamp(static_cast<int>(Acur[0]), 1, KMAX);
                        const double c1 = std::cos(phase), s1 = std::sin(phase);
                        double sk_prev = 0.0, sk = s1, tone = 0.0;
                        for (int k = 1; k <= Kact_b; ++k) { tone += Acur[k] * sk; const double sn = 2.0 * c1 * sk - sk_prev; sk_prev = sk; sk = sn; Acur[k] += Adel[k]; }

                        double am = 1.0;
                        if (!pluck) {
                            am += b.vib_am * vib_wave * vib_ramp;
                            if (b.amp_jitter > 0.0) { an += (jit.tick_white() - an) * 0.004; am *= 1.0 + b.amp_jitter * an * 40.0; }
                            if (tremolo) am *= 1.0 - 0.8 * (0.5 - 0.5 * std::cos(TWO_PI * 13.0 * t));        // bow reversals ~13 Hz
                        }
                        double nz = 0.0, sc = 0.0;
                        if (!pluck && ton > 0.0) {
                            double raw = bow_bp.tick(noise.tick_white()); if (soft_noise) raw = bow_lp.tick(raw);
                            nz = raw * bow_cal * bow_lin * Adel[0];
                            sc = scr_bp.tick(scrape_noise.tick_white()) * scr_cal * scr_lin * std::exp(-ton / scr_tau);
                            if (tremolo) sc *= 1.0 + 3.0 * (0.5 + 0.5 * std::cos(TWO_PI * 13.0 * t));
                        } else if (pluck && ton > 0.0) {
                            const double th = thump_bp.tick(thump_noise.tick_white()) * thump_cal * thump_lin * std::exp(-ton / 0.006);
                            sc = th + scr_bp.tick(scrape_noise.tick_white()) * scr_cal * scr_lin * (wood ? 1.0 : 0.0) * std::exp(-ton / scr_tau);
                        }
                        const double mod_volume = std::max(0.0, 1.0 + eval_mod_sum(ModTarget::Volume, t));
                        voice[i] = pluck ? ((tone * a + sc) * velocity * mod_volume)
                                         : ((tone * am + nz) * velocity * a + sc * velocity) * mod_volume;
                    }
                    const double pan = (nv == 1) ? 0.0 : std::max(-0.95, std::min(0.95, vpos * 2.0 * std::min(1.0, r.stereo_width * 1.6)));
                    const double gl = std::cos((pan + 1.0) * wauvio::PI / 4.0), gr = std::sin((pan + 1.0) * wauvio::PI / 4.0), vs = 1.0 / std::sqrt(static_cast<double>(nv));
                    for (size_t i = 0; i < n; ++i) { Lacc[i] += voice[i] * gl * vs * 1.4142135; Racc[i] += voice[i] * gr * vs * 1.4142135; }
                }
                const double G = r.gain * b.level * take.gain;
                StereoBuffer out; out.L.resize(n); out.R.resize(n);
                for (size_t i = 0; i < n; ++i) { out.L[i] = static_cast<float>(std::tanh(Lacc[i] * G)); out.R[i] = static_cast<float>(std::tanh(Racc[i] * G)); }
                if (nv == 1 && r.stereo_width > 0.0) {
                    Buffer m(n); for (size_t i = 0; i < n; ++i) m[i] = out.L[i];
                    StereoBuffer widened = haas_widen(m, r.stereo_width * 18.0, sample_rate);
                    for (size_t i = 0; i < n; ++i) out.R[i] = out.R[i] * static_cast<float>(1.0 - r.stereo_width) + widened.R[i] * static_cast<float>(r.stereo_width);
                }
                const size_t fd = std::min(out.L.size() / 4, static_cast<size_t>(0.006 * sample_rate));
                for (size_t i = 0; i < fd; ++i) {
                    const float g = static_cast<float>(0.5 - 0.5 * std::cos(wauvio::PI * static_cast<double>(i) / static_cast<double>(std::max<size_t>(1, fd))));
                    out.L[out.L.size() - 1 - i] *= g; out.R[out.R.size() - 1 - i] *= g;
                }
                detail_nuance::trim(out, static_cast<size_t>(duration * sample_rate));
                return out;
            }
        }

        namespace detail_plucked {
            inline StereoBuffer render(const TimbreRecipe& r, const Note& note, int sample_rate) {
                using detail_wind::Biquad; using detail_wind::res_mag; using detail_wind::bp_noise_calib;
                const TimbreRecipe::Plucked& p = r.plucked;
                const double duration = std::max(0.02, note.duration);
                const double sr = static_cast<double>(sample_rate);
                const detail_nuance::Take take(r.nuance, note);

                const Articulation art = note.articulation;
                auto get = [](const std::map<Articulation, double>& m, Articulation a, double def) { auto it = m.find(a); return it != m.end() ? it->second : def; };
                double filter_scale = get(r.art_filter_scale, art, 1.0);
                const double pitch_shift_semi = get(r.art_pitch_shift, art, 0.0) + (art == Articulation::Harmonic ? 12.0 : 0.0);
                double tau_mult = 1.0, tilt_add = 0.0, pos_override = -1.0, thump_mult = 1.0, gate_len = duration;
                switch (art) {
                    case Articulation::PalmMute: tau_mult = p.palm_tau_mult; thump_mult = 2.0; break;
                    case Articulation::Muted:    tau_mult = p.muted_tau_mult; break;
                    case Articulation::Harmonic: tilt_add = 1.2; pos_override = 0.5; tau_mult = 0.8; break;     // node touched at the 12th fret
                    case Articulation::Staccato: gate_len = std::min(duration, 0.25); break;
                    default: break;
                }
                if (art == Articulation::Hard) filter_scale *= 1.3;
                if (art == Articulation::Soft) filter_scale *= 0.7;

                const double base_freq = wauvio::theory::midi_to_freq(note.midi_note) * std::pow(2.0, pitch_shift_semi / 12.0);
                const double velocity = dynamics_to_velocity(note.dynamics) * std::max(0.0, std::min(1.0, note.expression));
                const bool has_glide = (note.glide_from_midi >= 0);
                const double glide_start_cents = has_glide ? 1200.0 * std::log2(wauvio::theory::midi_to_freq(note.glide_from_midi) / std::max(1.0, base_freq)) : 0.0;
                const double glide_time = std::max(0.001, note.glide_time);
                auto eval_mod_sum = [&](ModTarget target, double t) -> double {
                    double sum = 0.0;
                    for (auto& route : r.modulation) {
                        if (route.target != target) continue;
                        double v = 0.0;
                        switch (route.source) {
                            case ModSource::Velocity:    v = velocity; break;
                            case ModSource::ModWheel:    v = note.mod_wheel; break;
                            case ModSource::Aftertouch:  v = note.aftertouch; break;
                            case ModSource::Expression:  v = note.expression; break;
                            case ModSource::KeyPosition: v = note.midi_note / 127.0; break;
                            case ModSource::LFO1:        v = std::sin(TWO_PI * 5.0 * t); break;
                            case ModSource::LFO2:        v = std::sin(TWO_PI * 0.5 * t); break;
                            case ModSource::Envelope1:   v = std::max(0.0, 1.0 - t / duration); break;
                        }
                        sum += v * route.amount;
                    }
                    return sum;
                };

                static const int KMAX = 96;
                const double global_fc = std::max(60.0, r.filter_cutoff * filter_scale);
                const double cutoff = p.cutoff_hz * (art == Articulation::PalmMute ? p.palm_cutoff_mult : (art == Articulation::Muted ? p.palm_cutoff_mult : 1.0)) * (1.0 + p.cutoff_vel_gain * (velocity - 0.66)) * take.bright;
                const double tilt = p.exc_tilt + p.exc_tilt_soft * (1.0 - velocity) + tilt_add;
                const double pos = pos_override > 0.0 ? pos_override : p.pluck_pos * take.place;
                const double tau_longest = p.tau_s * tau_mult * std::pow(261.6256 / std::max(30.0, base_freq), p.tau_reg_exp) * (p.stage2_mix > 0.0 ? std::max(1.0, p.stage2_tau_mult) : 1.0);
                const detail_nuance::Tail tail(r.nuance, duration, std::pow(261.6256 / std::max(30.0, base_freq), 0.35), 8.0 * tau_longest);   // dampers stop low strings more slowly
                const size_t n = static_cast<size_t>((duration + tail.length) * sample_rate);
                if (n == 0) return StereoBuffer();
                const double tau_f0 = p.tau_s * tau_mult * std::pow(261.6256 / std::max(30.0, base_freq), p.tau_reg_exp);

                struct StringSpec { double ratio, mix, stagger_s, detune_cents; };
                std::vector<StringSpec> strings; strings.push_back({ 1.0, 1.0, 0.0, 0.0 });
                if (p.extra_strings > 0) {
                    const double ratio = (p.course_octave_below_midi > 0 && note.midi_note < p.course_octave_below_midi) ? 2.0 : p.course_ratio;
                    for (int e = 0; e < p.extra_strings; ++e) strings.push_back({ ratio, p.course_mix, p.course_stagger_ms * 0.001 * (e + 1), p.course_detune_cents * (e % 2 == 0 ? 1.0 : -1.0) });
                }
                if (p.chord_notes > 0) {
                    const double rs[2] = { p.chord_ratio1, p.chord_ratio2 };
                    for (int c = 0; c < std::min(2, p.chord_notes); ++c) strings.push_back({ rs[c], p.chord_mix, p.strum_ms * 0.001 * (c + 1), (c % 2 == 0 ? 3.0 : -3.0) });
                }

                // per-partial static amplitude (excitation comb, pickup comb and resonance, body), partial frequency (stiffness), decay
                struct Partial { double f, A, tau; };
                auto comb = [](double x, double depth) {          // signed: the strike point sets each partial's polarity as well as its level
                    const double v = std::sin(x); return (v < 0.0 ? -1.0 : 1.0) * ((1.0 - depth) + depth * std::fabs(v));
                };
                // neighbouring partials of a real string decay at different rates, because the body takes energy from each of them differently
                const double uneven = r.nuance.ripple_db * 0.09;
                auto tau_spread = [&](double f, int k) { return uneven == 0.0 ? 1.0 : std::exp2(uneven * detail_nuance::hash11(r.nuance.seed + 77u, static_cast<uint32_t>(f / 25.0), static_cast<uint32_t>(k))); };
                auto build = [&](double f0, std::vector<Partial>& out) {
                    out.clear();
                    if (p.modes[0].ratio > 0.0) {                                    // bar / tine modes
                        for (int j = 0; j < 6; ++j) {
                            const auto& m = p.modes[j]; if (m.ratio <= 0.0) break;
                            const double fk = f0 * m.ratio; if (fk > 0.45 * sr) break;
                            double a = m.level;
                            a *= res_mag(fk, p.pickup_res);
                            for (int q = 0; q < 6; ++q) a *= res_mag(fk, p.res[q]);
                            a /= std::sqrt(1.0 + std::pow(fk / std::max(100.0, cutoff), 2.0 * p.cutoff_order));
                            a /= std::sqrt(1.0 + std::pow(fk / global_fc, 4.0));
                            out.push_back({ fk, a, std::max(0.004, tau_f0 * m.tau_mult) });
                        }
                        return;
                    }
                    for (int k = 1; k <= KMAX; ++k) {
                        const double Bk = (p.inharm_B_oct == 0.0) ? p.inharm_B : p.inharm_B * std::pow(2.0, p.inharm_B_oct * std::log2(std::max(20.0, f0) / 261.6256));
                        const double fk = k * f0 * std::sqrt(1.0 + Bk * k * k);
                        if (fk > 0.45 * sr) break;
                        double a = std::pow(static_cast<double>(k), -tilt) * comb(wauvio::PI * k * pos, p.comb_depth);
                        if (p.pickup_pos > 0.0) a *= comb(wauvio::PI * k * p.pickup_pos, p.pickup_depth);
                        a *= res_mag(fk, p.pickup_res);
                        a *= detail_nuance::ripple(r.nuance, 0, fk);
                        for (int j = 0; j < 6; ++j) a *= res_mag(fk, p.res[j]);
                        a /= std::sqrt(1.0 + std::pow(fk / std::max(100.0, cutoff), 2.0 * p.cutoff_order));
                        a /= std::sqrt(1.0 + std::pow(fk / global_fc, 4.0));
                        out.push_back({ fk, a, std::max(0.004, tau_f0 / (1.0 + p.hf_damp * std::pow(static_cast<double>(k - 1), p.hf_pow)) * tau_spread(fk, k)) });
                    }
                };
                // calibrate: energy of the primary string over the 1.5 s the audit measures, so decay time does not move loudness
                std::vector<Partial> ref; build(base_freq, ref);
                double E = 0.0; const double T = 1.5, m2 = p.stage2_mix, mult = std::max(1.0, p.stage2_tau_mult);
                for (auto& q : ref) {
                    const double t1 = q.tau, t2 = q.tau * mult;
                    auto I = [&](double tau) { return 0.5 * tau * (1.0 - std::exp(-2.0 * T / tau)); };
                    E += q.A * q.A * ((1.0 - m2) * (1.0 - m2) * I(t1) + 2.0 * (1.0 - m2) * m2 * (1.0 / (1.0 / t1 + 1.0 / t2)) * (1.0 - std::exp(-T * (1.0 / t1 + 1.0 / t2))) + m2 * m2 * I(t2));
                }
                const double norm = 1.0 / std::sqrt(std::max(1e-12, 0.5 * E / T));
                const double amp = norm * ((p.vel_sens == 1.0) ? (velocity / 0.66) : std::pow(std::max(1e-6, velocity / 0.66), p.vel_sens)) * p.level * take.gain;

                std::vector<double> mono(n, 0.0);
                const double heard = 1e-6 / std::max(1e-9, norm * p.level), buzz_lin = std::pow(10.0, p.buzz_db / 20.0) - 1.0;
                const uint32_t seed0 = static_cast<uint32_t>(note.midi_note * 4999u + 31u) ^ take.seed;
                for (size_t si = 0; si < strings.size(); ++si) {
                    const StringSpec& sp = strings[si];
                    std::vector<Partial> parts; build(base_freq * sp.ratio * std::pow(2.0, sp.detune_cents / 1200.0), parts);
                    const int K = static_cast<int>(parts.size());
                    int Kact = K;                                                    // partials that can still be heard (the high ones die first)
                    std::vector<double> x(K), y(K), c(K), s(K), cur(K, 0.0), del(K, 0.0);
                    const bool struck = p.struck;                                      // starts at zero, where a released string starts at full stretch
                    for (int k = 0; k < K; ++k) { x[k] = struck ? 1.0 : 0.0; y[k] = struck ? 0.0 : 1.0; }
                    const int BLK = 32; bool primed = false;
                    for (size_t i = 0; i < n; ++i) {
                        const double t = static_cast<double>(i) / sr, ts = t - sp.stagger_s;
                        if (ts < 0.0) continue;
                        if (!primed || static_cast<int>(i % BLK) == 0) {
                            double cents = 0.0;
                            if (note.bend_at(t) != 0.0) cents += 100.0 * note.bend_at(t);
                            if (has_glide && t < glide_time) cents += glide_start_cents * (1.0 - t / glide_time);
                            cents += p.twang_cents * velocity * std::exp(-ts / std::max(0.005, p.twang_ms * 0.001 / 2.5));
                            cents += eval_mod_sum(ModTarget::Pitch, t) * 100.0;
                            const double fs = std::pow(2.0, cents / 1200.0);
                            const double gate = ((t > gate_len) ? std::exp(-(t - gate_len) / 0.05) : 1.0) * tail.gain(t);
                            const double after = (tail.damp > 0.0 && t > duration) ? (t - duration) / tail.damp * 0.08 : 0.0;   // a damper stops high partials first
                            const double buzz_fc = p.buzz_hz * std::exp(-ts / std::max(0.02, p.buzz_tau_s)) + 2.0 * base_freq;
                            while (Kact > 1 && t > 0.05 && ts > 0.02 && std::fabs(cur[Kact - 1]) < heard) { cur[Kact - 1] = del[Kact - 1] = 0.0; --Kact; }
                            for (int k = 0; k < Kact; ++k) {
                                const double w = TWO_PI * parts[k].f * fs / sr; c[k] = std::cos(w); s[k] = std::sin(w);
                                const double e1 = std::exp(-ts / parts[k].tau), e2 = std::exp(-ts / (parts[k].tau * mult));
                                const double rise = 0.5 - 0.5 * std::cos(wauvio::PI * std::min(1.0, ts / std::max(0.0003, p.attack_ms * (struck && k > 0 ? 0.2 : 1.0) * 0.001)));   // the bell of a tine is there before its body
                                double nxt = parts[k].A * ((1.0 - m2) * e1 + m2 * e2) * gate * sp.mix * rise;
                                if (after > 0.0) nxt *= std::exp(-after * k);
                                if (p.buzz_db != 0.0) { const double oct = std::log2(parts[k].f / buzz_fc) * 1.6; nxt *= 1.0 + buzz_lin * std::exp(-oct * oct); }
                                if (!primed) cur[k] = nxt;
                                del[k] = (nxt - cur[k]) / BLK;
                            }
                            primed = true;
                        }
                        double v = 0.0;
                        for (int k = 0; k < Kact; ++k) {
                            v += cur[k] * y[k];
                            const double nx = x[k] * c[k] - y[k] * s[k], ny = x[k] * s[k] + y[k] * c[k]; x[k] = nx; y[k] = ny; cur[k] += del[k];
                        }
                        if ((i & 2047) == 0) for (int k = 0; k < K; ++k) { const double m = std::sqrt(x[k] * x[k] + y[k] * y[k]); if (m > 1e-12) { x[k] /= m; y[k] /= m; } }
                        mono[i] += v * amp;
                    }
                }
                // pick / finger transients (primary string)
                {
                    wauvio::osc::NoiseGenerator n1(seed0), n2(seed0 + 9u);
                    Biquad pbp = Biquad::bandpass(p.pick_hz, 0.9, sr), tbp = Biquad::bandpass(p.thump_hz, 1.2, sr);
                    const double pc = bp_noise_calib(pbp, seed0), tc = bp_noise_calib(tbp, seed0 + 9u);
                    const double pl = std::pow(10.0, p.pick_db / 20.0), tl = std::pow(10.0, p.thump_db / 20.0) * thump_mult;
                    const double ptau = std::max(0.0005, p.pick_ms * 0.001 / 2.5), ttau = std::max(0.002, p.thump_ms * 0.001 / 2.5);
                    const double ref_rms = 1.0;   // transients are relative to a unit-rms tone, as in the other engines
                    for (size_t i = 0; i < n; ++i) {
                        const double t = static_cast<double>(i) / sr; if (t > 12.0 * std::max(ptau, ttau)) break;
                        mono[i] += (pbp.tick(n1.tick_white()) * pc * pl * std::exp(-t / ptau) + tbp.tick(n2.tick_white()) * tc * tl * std::exp(-t / ttau)) * velocity * p.level * ref_rms * 2.5;
                    }
                }
                if (p.pickup_asym != 0.0) {                                           // pickup nonlinearity (even harmonics, fades with the note), then DC block
                    const double lvl = std::max(1e-6, p.level); double dc_x = 0.0, dc_y = 0.0;
                    for (size_t i = 0; i < n; ++i) {
                        const double xu = mono[i] / lvl, d = xu + p.pickup_asym * xu * xu * 0.5;
                        const double hp = d - dc_x + 0.9985 * dc_y; dc_x = d; dc_y = hp; mono[i] = hp * lvl;
                    }
                }
                if (p.pickup_bark > 0.0) {                                            // field of the magnet at the tine: a bell curve, read off-centre
                    const double lvl = std::max(1e-6, p.level), reach = p.pickup_bark * std::pow(2.0, -p.pickup_bark_oct * (note.midi_note - 60) / 12.0), o = p.pickup_offset;
                    const double rest = 1.0 / (1.0 + o * o), slope = 2.0 * o * rest * rest; double dc_x = 0.0, dc_y = 0.0;
                    for (size_t i = 0; i < n; ++i) {
                        const double u = reach * mono[i] / lvl + o, d = (rest - 1.0 / (1.0 + u * u)) / (slope * reach);
                        const double hp = d - dc_x + (p.struck ? 0.997 : 0.9985) * dc_y; dc_x = d; dc_y = hp; mono[i] = hp * lvl;
                    }
                }
                // amp chain: drive then cabinet. The tone is brought to unit rms before the saturator, so `drive` means the same for every instrument.
                if (p.drive > 0.0) {
                    const double makeup = 1.0 / std::tanh(0.8 * p.drive + 0.05), lvl = std::max(1e-6, p.level);
                    Biquad lp = Biquad::lowpass(p.cab_lp_hz > 0.0 ? p.cab_lp_hz : 6000.0, 0.7, sr), mid = Biquad::bandpass(p.cab_mid_hz > 0.0 ? p.cab_mid_hz : 800.0, 1.0, sr);
                    const double midg = std::pow(10.0, p.cab_mid_db / 20.0) - 1.0;
                    double dc_x = 0.0, dc_y = 0.0;
                    for (size_t i = 0; i < n; ++i) {
                        const double d = std::tanh(p.drive * mono[i] / lvl) * makeup * lvl;
                        const double hp = d - dc_x + 0.9985 * dc_y; dc_x = d; dc_y = hp;          // coupling capacitor: no DC out of the amp
                        double o = lp.tick(hp); if (p.cab_mid_db != 0.0) o += midg * mid.tick(o);
                        mono[i] = o;
                    }
                }
                Buffer m(n);
                for (size_t i = 0; i < n; ++i) m[i] = static_cast<float>(std::tanh(mono[i] * r.gain * (1.0 + eval_mod_sum(ModTarget::Volume, static_cast<double>(i) / sr))));
                StereoBuffer out = pan_mono(m, 0.0f, sample_rate);
                if (r.stereo_width > 0.0) {
                    StereoBuffer widened = haas_widen(m, r.stereo_width * 18.0, sample_rate);
                    for (size_t i = 0; i < out.size(); ++i) out.R[i] = out.R[i] * static_cast<float>(1.0 - r.stereo_width) + widened.R[i] * static_cast<float>(r.stereo_width);
                }
                const size_t fd = std::min(out.L.size() / 4, static_cast<size_t>(0.006 * sample_rate));
                for (size_t i = 0; i < fd; ++i) {
                    const float g = static_cast<float>(0.5 - 0.5 * std::cos(wauvio::PI * static_cast<double>(i) / static_cast<double>(std::max<size_t>(1, fd))));
                    out.L[out.L.size() - 1 - i] *= g; out.R[out.R.size() - 1 - i] *= g;
                }
                detail_nuance::trim(out, static_cast<size_t>(duration * sample_rate));
                return out;
            }
        }

        namespace detail_organ {
            inline StereoBuffer render(const TimbreRecipe& r, const Note& note, int sample_rate) {
                using detail_wind::Biquad; using detail_wind::smooth01; using detail_wind::res_mag; using detail_wind::bp_noise_calib;
                const TimbreRecipe::Organ& o = r.organ;
                const double duration = std::max(0.02, note.duration);
                const double sr = static_cast<double>(sample_rate);
                const detail_nuance::Take take(r.nuance, note);

                const Articulation art = note.articulation;
                auto get = [](const std::map<Articulation, double>& m, Articulation a, double def) { auto it = m.find(a); return it != m.end() ? it->second : def; };
                double filter_scale = get(r.art_filter_scale, art, 1.0);
                const double pitch_shift_semi = get(r.art_pitch_shift, art, 0.0) + (art == Articulation::Harmonic ? 12.0 : 0.0);
                if (art == Articulation::Hard) filter_scale *= 1.3;
                if (art == Articulation::Soft) filter_scale *= 0.7;
                double gate_len = duration, att_mult = 1.0;
                if (art == Articulation::Staccato) { gate_len = std::min(duration, 0.25); att_mult = 0.7; }
                if (art == Articulation::Legato) att_mult = 1.5;

                const double base_freq = wauvio::theory::midi_to_freq(note.midi_note) * std::pow(2.0, pitch_shift_semi / 12.0);
                const double velocity = dynamics_to_velocity(note.dynamics) * std::max(0.0, std::min(1.0, note.expression));
                const bool has_glide = (note.glide_from_midi >= 0);
                const double glide_start_cents = has_glide ? 1200.0 * std::log2(wauvio::theory::midi_to_freq(note.glide_from_midi) / std::max(1.0, base_freq)) : 0.0;
                const double glide_time = std::max(0.001, note.glide_time);
                auto eval_mod_sum = [&](ModTarget target, double t) -> double {
                    double sum = 0.0;
                    for (auto& route : r.modulation) {
                        if (route.target != target) continue;
                        double v = 0.0;
                        switch (route.source) {
                            case ModSource::Velocity:    v = velocity; break;
                            case ModSource::ModWheel:    v = note.mod_wheel; break;
                            case ModSource::Aftertouch:  v = note.aftertouch; break;
                            case ModSource::Expression:  v = note.expression; break;
                            case ModSource::KeyPosition: v = note.midi_note / 127.0; break;
                            case ModSource::LFO1:        v = std::sin(TWO_PI * 5.0 * t); break;
                            case ModSource::LFO2:        v = std::sin(TWO_PI * 0.5 * t); break;
                            case ModSource::Envelope1:   v = std::max(0.0, 1.0 - t / duration); break;
                        }
                        sum += v * route.amount;
                    }
                    return sum;
                };

                // ---- build the partial list from the stops (drawbars / ranks / reeds) --------------------------------------
                struct Partial { double ratio, A, delay_s, tau_s; };            // tau_s > 0: decaying (percussion)
                std::vector<Partial> parts;
                const double global_fc = std::max(60.0, r.filter_cutoff * filter_scale);
                for (int si = 0; si < 10; ++si) {
                    const auto& st = o.stops[si]; if (st.ratio <= 0.0 || st.level <= 0.0) continue;
                    const double det = std::pow(2.0, st.detune_cents / 1200.0);
                    for (int k = 1; k <= std::max(1, st.partials); ++k) {
                        const double fr = st.ratio * k * det, f = fr * base_freq;
                        if (f > 0.45 * sr) break;
                        double a = st.level * std::pow(static_cast<double>(k), -st.tilt);
                        if ((k & 1) == 0) a *= (1.0 - st.odd_only);
                        if (a < 1e-6) continue;
                        a *= detail_nuance::ripple(r.nuance, static_cast<uint32_t>(si), f);
                        a /= std::sqrt(1.0 + std::pow(f / std::max(100.0, o.cutoff_hz), 2.0 * o.cutoff_order));
                        a /= std::sqrt(1.0 + std::pow(f / global_fc, 4.0));
                        for (int j = 0; j < 4; ++j) a *= res_mag(f, o.res[j]);
                        parts.push_back({ fr, a, o.onset_ms * 0.001 * (1.0 - 1.0 / k), 0.0 });
                    }
                }
                if (o.perc_ratio > 0.0 && o.perc_level > 0.0 && o.perc_ratio * base_freq < 0.45 * sr)
                    parts.push_back({ o.perc_ratio, o.perc_level, 0.0, std::max(0.01, o.perc_ms * 0.001) });
                if (parts.empty()) return StereoBuffer();
                const int K = static_cast<int>(parts.size());
                double P = 0.0; for (auto& q : parts) if (q.tau_s <= 0.0) P += q.A * q.A;
                const double norm = 1.0 / std::sqrt(std::max(1e-12, 0.5 * P));
                const double amp = norm * ((o.vel_sens == 0.0) ? 1.0 : std::pow(std::max(1e-6, velocity / 0.66), o.vel_sens)) * o.level;

                const bool carry = r.nuance.carry;
                const double rel_s = std::max(0.004, carry ? o.release_ms * 0.001 : std::min(0.45 * duration, o.release_ms * 0.001));
                const double gate_end = std::min(gate_len, carry ? duration - 0.35 * std::min(rel_s, duration) : duration - rel_s);
                const size_t n = static_cast<size_t>((carry ? std::max(duration, gate_end + rel_s) : duration) * sample_rate);
                if (n == 0) return StereoBuffer();
                const double attack_s = std::max(0.002, std::min(0.6 * std::max(0.01, gate_end), o.attack_ms * 0.001 * att_mult));
                wauvio::osc::NoiseGenerator nz(static_cast<uint32_t>(note.midi_note * 3571u + 7u) ^ take.seed), nz2(static_cast<uint32_t>(note.midi_note * 3571u + 19u) ^ take.seed), nz3(static_cast<uint32_t>(note.midi_note * 3571u + 41u) ^ take.seed), drift_rng(static_cast<uint32_t>(note.midi_note * 3571u + 53u) ^ take.seed);
                Biquad click_bp = Biquad::bandpass(o.click_hz, 0.9, sr), chiff_bp = Biquad::bandpass(o.chiff_hz, 0.9, sr), wind_bp = Biquad::bandpass(o.wind_hz, o.wind_q, sr);
                const uint32_t cs = static_cast<uint32_t>(note.midi_note * 3571u + 7u) ^ take.seed;
                const double click_cal = bp_noise_calib(click_bp, cs), chiff_cal = bp_noise_calib(chiff_bp, cs + 12u), wind_cal = bp_noise_calib(wind_bp, cs + 34u);
                const double click_l = std::pow(10.0, o.click_db / 20.0), chiff_l = std::pow(10.0, o.chiff_db / 20.0), wind_l = std::pow(10.0, o.wind_db / 20.0) + r.noise_mix * 0.35;
                const double click_tau = std::max(0.0005, o.click_ms * 0.001 / 2.5), chiff_tau = std::max(0.002, o.chiff_ms * 0.001 / 2.5);

                std::vector<double> xs(K, 0.0), ys(K, 1.0), c(K, 1.0), s(K, 0.0), cur(K, 0.0), del(K, 0.0);
                std::vector<double> L(n, 0.0), R(n, 0.0);
                detail_nuance::Motion motion(r.nuance, static_cast<size_t>(K) + 1, cs + 101u, sr / 32.0);
                const int BLK = 32; bool primed = false; double drift = 0.0, rwalk = 0.0;
                for (size_t i = 0; i < n; ++i) {
                    const double t = static_cast<double>(i) / sr;
                    double a = (t < attack_s) ? std::pow(t / attack_s, o.attack_shape) : 1.0;
                    if (t > gate_end) { const double rel = (t - gate_end) / rel_s; a *= (rel >= 1.0) ? 0.0 : 0.5 + 0.5 * std::cos(wauvio::PI * rel); }
                    if (!primed || static_cast<int>(i % BLK) == 0) {
                        double cents = 0.0;
                        if (o.vib_depth_cents > 0.0 && t > o.vib_delay_s) cents += o.vib_depth_cents * smooth01((t - o.vib_delay_s) / std::max(0.01, o.vib_onset_s)) * std::sin(TWO_PI * o.vib_rate_hz * t);
                        cents += o.leslie_cents * std::sin(TWO_PI * o.leslie_rate_hz * t);
                        cents += o.wow_cents * std::sin(TWO_PI * 0.7 * t + 1.3) + o.flutter_cents * std::sin(TWO_PI * 9.3 * t + 0.4);
                        if (o.drift_cents > 0.0) { rwalk += (drift_rng.tick_white() - rwalk) * 0.02; drift += (rwalk - drift) * 0.002; cents += o.drift_cents * drift * 18.0; }
                        if (note.bend_at(t) != 0.0) cents += 100.0 * note.bend_at(t);
                        if (has_glide && t < glide_time) cents += glide_start_cents * (1.0 - t / glide_time);
                        cents += eval_mod_sum(ModTarget::Pitch, t) * 100.0;
                        const double fs = std::pow(2.0, cents / 1200.0);
                        motion.step();
                        for (int k = 0; k < K; ++k) {
                            const double w = TWO_PI * base_freq * parts[k].ratio * fs / sr; c[k] = std::cos(w); s[k] = std::sin(w);
                            double env = parts[k].A * motion.gain(k + 1);
                            if (parts[k].delay_s > 0.0) env *= smooth01((t - parts[k].delay_s) / std::max(0.004, attack_s));
                            if (parts[k].tau_s > 0.0) env *= std::exp(-t / parts[k].tau_s);
                            if (!primed) cur[k] = env;
                            del[k] = (env - cur[k]) / BLK;
                        }
                        primed = true;
                    }
                    double v = 0.0;
                    for (int k = 0; k < K; ++k) {
                        v += cur[k] * ys[k];
                        const double nx = xs[k] * c[k] - ys[k] * s[k], ny = xs[k] * s[k] + ys[k] * c[k]; xs[k] = nx; ys[k] = ny; cur[k] += del[k];
                    }
                    if ((i & 2047) == 0) for (int k = 0; k < K; ++k) { const double m = std::sqrt(xs[k] * xs[k] + ys[k] * ys[k]); if (m > 1e-12) { xs[k] /= m; ys[k] /= m; } }
                    const double trem = 1.0 + o.am_depth * std::sin(TWO_PI * o.vib_rate_hz * t + 0.6);
                    double nzs = 0.0;
                    if (wind_l > 0.0) nzs += wind_bp.tick(nz.tick_white()) * wind_cal * wind_l * a;
                    if (chiff_l > 0.0) nzs += chiff_bp.tick(nz2.tick_white()) * chiff_cal * chiff_l * std::exp(-t / chiff_tau);
                    double clk = 0.0;
                    if (click_l > 0.0) clk = click_bp.tick(nz3.tick_white()) * click_cal * click_l * std::exp(-t / click_tau);
                    const double mod_volume = std::max(0.0, 1.0 + eval_mod_sum(ModTarget::Volume, t));
                    const double body = (v * a * trem + nzs) * mod_volume + clk;
                    const double ph = TWO_PI * o.leslie_rate_hz * t;
                    L[i] = body * (1.0 + o.leslie_am * std::sin(ph)); R[i] = body * (1.0 + o.leslie_am * std::sin(ph + 1.5707963));
                }
                const double G = amp * r.gain;
                StereoBuffer out; out.L.resize(n); out.R.resize(n);
                for (size_t i = 0; i < n; ++i) { out.L[i] = static_cast<float>(std::tanh(L[i] * G)); out.R[i] = static_cast<float>(std::tanh(R[i] * G)); }
                if (r.stereo_width > 0.0) {
                    Buffer m(n); for (size_t i = 0; i < n; ++i) m[i] = 0.5f * (out.L[i] + out.R[i]);
                    StereoBuffer widened = haas_widen(m, r.stereo_width * 18.0, sample_rate);
                    for (size_t i = 0; i < n; ++i) out.R[i] = out.R[i] * static_cast<float>(1.0 - r.stereo_width) + widened.R[i] * static_cast<float>(r.stereo_width);
                }
                const size_t fd = std::min(out.L.size() / 4, static_cast<size_t>(0.006 * sample_rate));
                for (size_t i = 0; i < fd; ++i) {
                    const float g = static_cast<float>(0.5 - 0.5 * std::cos(wauvio::PI * static_cast<double>(i) / static_cast<double>(std::max<size_t>(1, fd))));
                    out.L[out.L.size() - 1 - i] *= g; out.R[out.R.size() - 1 - i] *= g;
                }
                detail_nuance::trim(out, static_cast<size_t>(duration * sample_rate));
                return out;
            }
        }

        namespace detail_perc {
            struct Lcg { uint32_t s; explicit Lcg(uint32_t seed) : s(seed * 2654435761u + 12345u) {} double next() { s = s * 1664525u + 1013904223u; return static_cast<double>(s >> 8) * (1.0 / 16777216.0); } };

            inline StereoBuffer render(const TimbreRecipe& r, const Note& note, int sample_rate) {
                using detail_wind::Biquad; using detail_wind::smooth01; using detail_wind::res_mag; using detail_wind::bp_noise_calib;
                const TimbreRecipe::Perc& p = r.perc;
                const double duration = std::max(0.02, note.duration);
                const detail_nuance::Take take(r.nuance, note);
                const double sr = static_cast<double>(sample_rate);

                const Articulation art = note.articulation;
                const bool rim = (art == Articulation::Rimshot), accent = (art == Articulation::Accent);
                double filter_scale = 1.0;
                { auto it = r.art_filter_scale.find(art); if (it != r.art_filter_scale.end()) filter_scale = it->second; }
                const double velocity = dynamics_to_velocity(note.dynamics) * std::max(0.0, std::min(1.0, note.expression)) * (accent ? 1.12 : 1.0);
                const double f_ref = p.f_ref * std::pow(2.0, (note.midi_note - 60) / 12.0 * p.pitch_follow) * std::exp2(take.cents * 2.0 / 1200.0);
                const double vrel = std::max(0.2, velocity / 0.66);
                const double global_fc = std::max(60.0, r.filter_cutoff * filter_scale);
                auto shape = [&](double f, double a) {
                    for (int j = 0; j < 4; ++j) a *= res_mag(f, p.res[j]);
                    a /= std::sqrt(1.0 + std::pow(f / std::max(100.0, p.cutoff_hz * (1.0 + p.cutoff_vel_gain * (velocity - 0.66))), 2.0 * p.cutoff_order));
                    a /= std::sqrt(1.0 + std::pow(f / global_fc, 4.0));
                    return a;
                };
                auto eval_mod_sum = [&](ModTarget target, double t) -> double {
                    double sum = 0.0;
                    for (auto& route : r.modulation) {
                        if (route.target != target) continue;
                        double v = 0.0;
                        switch (route.source) {
                            case ModSource::Velocity:    v = velocity; break;
                            case ModSource::ModWheel:    v = note.mod_wheel; break;
                            case ModSource::Aftertouch:  v = note.aftertouch; break;
                            case ModSource::Expression:  v = note.expression; break;
                            case ModSource::KeyPosition: v = note.midi_note / 127.0; break;
                            case ModSource::LFO1:        v = std::sin(TWO_PI * 5.0 * t); break;
                            case ModSource::LFO2:        v = std::sin(TWO_PI * 0.5 * t); break;
                            case ModSource::Envelope1:   v = std::max(0.0, 1.0 - t / duration); break;
                        }
                        sum += v * route.amount;
                    }
                    return sum;
                };

                // ---- mode list: explicit modes plus dense inharmonic modes ---------------------------------------------------
                struct Mode { double ratio, A, tau, delay; };
                std::vector<Mode> modes;
                for (int j = 0; j < 16; ++j) {
                    const auto& m = p.modes[j]; if (m.ratio <= 0.0) break;
                    const double f = f_ref * m.ratio; if (f > 0.45 * sr) continue;
                    double A = m.level * std::pow(vrel, p.mode_vel * std::log2(std::max(1.0, m.ratio)));
                    double tau = m.tau_ms * 0.001;
                    if (rim && m.ratio > 2.5) { A *= 1.4; tau *= 0.7; }
                    modes.push_back({ m.ratio, shape(f, A), std::max(0.002, tau), 0.0 });
                }
                const int n_explicit = static_cast<int>(modes.size());
                const bool washed = p.wash_db > -90.0;
                // wash curve at frequency f, straight lines between the octaves
                auto wash_at = [&](double f) {
                    const double x = std::max(0.0, std::min(7.999, std::log2(f / 62.5))); const int i = static_cast<int>(x); const double u = x - i;
                    const auto& a = p.wash[i]; const auto& b = p.wash[i + 1];
                    TimbreRecipe::Perc::Wash w;
                    w.db = a.db + (b.db - a.db) * u + p.wash_db; w.tail_db = a.tail_db + (b.tail_db - a.tail_db) * u + p.wash_db;
                    w.tau_ms = std::max(0.5, a.tau_ms * std::pow(b.tau_ms / a.tau_ms, u)); w.tail_ms = std::max(0.5, a.tail_ms * std::pow(b.tail_ms / a.tail_ms, u));
                    const double hit = 20.0 * p.wash_vel * std::log2(std::max(125.0, f) / 1000.0) * std::log10(vrel * take.bright);
                    w.db += hit; w.tail_db += hit;
                    if (rim) { const double edge = std::max(0.0, std::min(8.0, 3.0 * std::log2(f / 500.0))); w.db += edge; w.tail_db += 0.5 * edge; }   // stick on the hoop: more crack
                    return w;
                };
                if (washed && p.wash_tone_db > -90.0 && p.dense_n > 0) {
                    Lcg g(static_cast<uint32_t>(p.dense_seed + 17));
                    const double lo = std::log2(std::max(50.0, p.dense_lo_hz)), hi = std::log2(std::max(100.0, p.dense_hi_hz)), per_octave = p.dense_n / std::max(0.1, hi - lo);
                    for (int i = 0; i < p.dense_n; ++i) {
                        const double f = std::exp2(lo + (hi - lo) * std::max(0.0, std::min(1.0, (i + 0.5 + p.dense_jitter * (g.next() - 0.5)) / p.dense_n)));
                        const double spread = 0.3 + 1.4 * g.next(), life = 0.7 + 0.8 * g.next();
                        if (f > 0.45 * sr) continue;
                        const auto w = wash_at(f);
                        modes.push_back({ f / std::max(1.0, f_ref), shape(f, std::pow(10.0, (w.tail_db + p.wash_tone_db) / 20.0) * spread * std::sqrt(2.0 / per_octave)),
                                          std::max(0.004, w.tail_ms * 0.001 * life), 0.0 });
                    }
                } else if (p.dense_n > 0) {
                    Lcg g(static_cast<uint32_t>(p.dense_seed + 17));
                    const double dlo = std::max(50.0, p.dense_lo_hz);
                    const double llo = std::log(dlo), lhi = std::log(std::max(dlo * 1.1, p.dense_hi_hz));
                    for (int i = 0; i < p.dense_n; ++i) {
                        const double u = (i + 0.5) / p.dense_n + p.dense_jitter * (g.next() - 0.5) / p.dense_n;
                        double lf = llo + (lhi - llo) * std::max(0.0, std::min(1.0, u));
                        lf += 0.06 * take.amount * detail_nuance::hash11(take.seed, 57u, static_cast<uint32_t>(i));   // no two hits share the same partials, so repeats never add up to a tone
                        const double f = std::exp(lf);
                        if (f > 0.45 * sr) continue;
                        const double rel = f / dlo, ratio = f / std::max(1.0, f_ref);
                        double A = p.dense_level * std::pow(rel, -p.dense_tilt) * (0.4 + 1.2 * g.next());
                        A *= std::pow(vrel, p.mode_vel * std::log2(std::max(1.0, rel)));
                        const double tau = std::max(0.004, p.dense_tau_ms * 0.001 * std::pow(rel, -p.dense_tau_hf) * (0.7 + 0.6 * g.next()));
                        modes.push_back({ ratio, shape(f, A), tau, p.bloom_ms * 0.001 * (lf - llo) / std::max(1e-6, lhi - llo) });
                    }
                }
                const int K = static_cast<int>(modes.size());
                if (take.amount > 0.0)                                               // the stick never lands on quite the same spot
                    for (int k = 0; k < K; ++k) modes[k].A *= std::exp(0.16 * take.amount * detail_nuance::hash11(take.seed, 31u, static_cast<uint32_t>(k)));
                // the hit rings on after the written length for as long as its slowest part can be heard
                double slowest = 0.0;
                for (const auto& m : modes) slowest = std::max(slowest, m.delay + 7.0 * m.tau);
                for (const auto& nb : p.noise) if (nb.hz > 0.0 && nb.db > -90.0) slowest = std::max(slowest, (nb.rise_ms + 7.0 * nb.tau_ms) * 0.001);
                auto fades = [&](double db, double tau_ms) { return 0.001 * tau_ms * std::max(0.0, std::min(7.0, (db + p.wash_db + 65.0) / 8.686)); };   // until it is 65 dB down
                if (washed) for (const auto& w : p.wash) slowest = std::max({ slowest, fades(w.db, w.tau_ms), fades(w.tail_db, w.tail_ms) });
                if (p.grain_n > 0) slowest = std::max(slowest, (p.grain_span_ms + std::max(4.0 * p.grain_ms, p.grain_ring_hz > 0.0 ? 7.0 * p.grain_ring_tau_ms : 0.0)) * 0.001);
                const detail_nuance::Tail tail(r.nuance, duration, 1.0, std::max(0.0, p.bow_ms > 0.0 ? slowest : slowest - duration));
                const size_t n = static_cast<size_t>((duration + tail.length) * sample_rate);
                if (n == 0) return StereoBuffer();
                const bool two = (p.dense_n > 0 && r.stereo_width > 0.25) || (washed && r.stereo_width > 0.0);
                const int nch = two ? 2 : 1;

                // ---- event trains: grains (shakers, jingles, scrapers, chimes) ----------------------------------------------
                struct Event { double t, a, ring_hz; };
                std::vector<Event> events;
                if (p.grain_n > 0) {
                    Lcg g(static_cast<uint32_t>(p.grain_seed + 91 + note.midi_note) ^ take.seed);
                    const double span = p.grain_span_ms * 0.001;
                    for (int i = 0; i < p.grain_n; ++i) {
                        const double u = (i + g.next() * (p.grain_shape == 3 ? 0.0 : 1.0)) / p.grain_n;
                        double t = 0.0, a = 0.5 + g.next();
                        switch (p.grain_shape) {
                            case 0: t = span * u; break;                                              // uniform
                            case 1: t = span * (1.0 - std::pow(1.0 - u, 2.2)); a *= (1.0 - 0.7 * u); break;   // front-loaded, decaying density
                            case 2: t = span * u; a *= std::sin(wauvio::PI * std::min(1.0, u + 0.02)); break;       // swell (shake stroke, rain stick)
                            default: t = span * u; a = 0.8 + 0.4 * g.next(); break;   // periodic (ratchet, guiro)
                        }
                        double rhz = 0.0;
                        if (p.grain_ring_hz > 0.0) {
                            const double v = (p.grain_ring_rand > 0.0) ? g.next() : (static_cast<double>(i) / std::max(1, p.grain_n - 1));
                            const double hz2 = (p.grain_ring_hz2 > 0.0) ? p.grain_ring_hz2 : p.grain_ring_hz;
                            rhz = p.grain_ring_hz * std::pow(hz2 / p.grain_ring_hz, v);
                        }
                        events.push_back({ t, a, rhz });
                    }
                }

                const double gone = washed ? 1e-3 : 1e-6;   // the wash covers a tone long before it is silent
                double loudest = 0.0; for (const auto& m : modes) loudest = std::max(loudest, m.A);
                const uint32_t seed0 = static_cast<uint32_t>(note.midi_note * 2131u + 5u) ^ take.seed;
                auto synth = [&](int ch) -> std::vector<double> {
                    std::vector<double> out(n, 0.0);
                    Lcg ph(static_cast<uint32_t>(p.dense_seed + 3 + ch * 7919) ^ take.seed);
                    // modes
                    if (K > 0) {
                        std::vector<double> xs(K), ys(K), c(K, 1.0), s(K, 0.0), cur(K, 0.0), del(K, 0.0);
                        for (int k = 0; k < K; ++k) { const double phi = (k >= n_explicit) ? TWO_PI * ph.next() : 0.0; xs[k] = std::sin(phi); ys[k] = std::cos(phi); }
                        std::vector<int> live(K); for (int k = 0; k < K; ++k) live[k] = k;   // modes that can still be heard
                        const int BLK = 32; bool primed = false;
                        for (size_t i = 0; i < n; ++i) {
                            const double t = static_cast<double>(i) / sr;
                            if (!primed || static_cast<int>(i % BLK) == 0) {
                                double fs = 1.0;
                                if (p.pitch_drop != 0.0) fs *= 1.0 + p.pitch_drop * std::exp(-t / std::max(0.002, p.drop_ms * 0.001));
                                fs *= std::pow(2.0, (p.pitch_wobble_cents * std::sin(TWO_PI * 5.3 * t + ch) + eval_mod_sum(ModTarget::Pitch, t) * 100.0 + (note.bend_at(t) != 0.0 ? 100.0 * note.bend_at(t) : 0.0)) / 1200.0);
                                const double roll = p.roll ? (1.0 - std::exp(-t / 0.25)) * (1.0 + 0.25 * std::sin(TWO_PI * 14.0 * t)) : 1.0;
                                const double bowed = p.bow_ms > 0.0 ? smooth01(t / (p.bow_ms * 0.001)) : 1.0, free_t = p.bow_ms > 0.0 ? std::max(0.0, t - duration) : t;
                                for (int k : live) {
                                    const double w = TWO_PI * f_ref * modes[k].ratio * fs / sr; c[k] = std::cos(w); s[k] = std::sin(w);
                                    double env = modes[k].A * std::exp(-free_t / modes[k].tau) * roll;
                                    if (p.bow_ms > 0.0) env *= bowed * (0.65 + 0.35 * std::sin(TWO_PI * (0.4 + 0.37 * (k % 7)) * t + 2.4 * k));   // the bow keeps finding other modes
                                    if (modes[k].delay > 0.0) env *= smooth01((t - modes[k].delay) / std::max(0.01, 0.5 * p.bloom_ms * 0.001));
                                    if (!primed) cur[k] = env;
                                    del[k] = (env - cur[k]) / BLK;
                                }
                                if ((washed && p.bow_ms <= 0.0) || t > duration) live.erase(std::remove_if(live.begin(), live.end(), [&](int k) { return modes[k].delay < t && std::fabs(cur[k]) < gone * loudest; }), live.end());
                                primed = true;
                            }
                            double v = 0.0;
                            for (int k : live) {
                                v += cur[k] * ys[k];
                                const double nx = xs[k] * c[k] - ys[k] * s[k], ny = xs[k] * s[k] + ys[k] * c[k]; xs[k] = nx; ys[k] = ny; cur[k] += del[k];
                            }
                            if ((i & 2047) == 0) for (int k = 0; k < K; ++k) { const double m = std::sqrt(xs[k] * xs[k] + ys[k] * ys[k]); if (m > 1e-12) { xs[k] /= m; ys[k] /= m; } }
                            out[i] = v;
                        }
                    }
                    // wash: half-octave noise bands, each with its own level and fade
                    if (washed) {
                        wauvio::osc::NoiseGenerator ng(seed0 + 333u + 7919u * ch), shared(seed0 + 333u);
                        const double own = ch == 0 ? 0.0 : std::min(1.0, 2.0 * r.stereo_width), same = std::sqrt(1.0 - own * own);   // the room arrives a little differently at each ear
                        std::vector<float> noise(n);
                        for (size_t i = 0; i < n; ++i) { const double a = shared.tick_white(), b = ch == 0 ? a : ng.tick_white(); noise[i] = static_cast<float>(a * same + b * own); }
                        const double att = std::max(0.00005, p.wash_attack_ms * 0.001), rise = p.wash_rise_ms * 0.001;
                        for (double f = 62.5; f < std::min(18000.0, 0.42 * sr); f *= std::sqrt(2.0)) {
                            const auto w = wash_at(f); double env[2] = { std::pow(10.0, w.db / 20.0), std::pow(10.0, w.tail_db / 20.0) };
                            const double gain = shape(f, 1.0);
                            const double quiet = 4e-4;
                            if (gain * std::max(env[0], env[1]) < quiet) continue;
                            // two band-passes in a row; the constant brings white noise in the band to rms 1
                            Biquad a = Biquad::bandpass(f, 2.0, sr), b = a; const double cal = gain * std::sqrt(0.5 * sr / f) * 2.0;
                            const double fall0 = std::exp(-1.0 / (w.tau_ms * 0.001 * sr)), fall1 = std::exp(-1.0 / (w.tail_ms * 0.001 * sr));
                            double e0 = env[0] * cal, e1 = env[1] * cal;
                            for (size_t i = 0; i < n; ++i) {
                                const double t = static_cast<double>(i) / sr;
                                const double open = p.roll ? (1.0 - std::exp(-t / 0.25)) * (1.0 + 0.25 * std::sin(TWO_PI * 14.0 * t)) : p.bow_ms > 0.0 ? smooth01(t / (p.bow_ms * 0.001)) : std::min(1.0, t / att);
                                out[i] += b.tick(a.tick(noise[i])) * open * (e0 + (rise > 0.0 ? e1 * smooth01(t / rise) : e1));
                                if (p.bow_ms > 0.0 && t < duration) continue;
                                e0 *= fall0; e1 *= fall1;
                                if ((i & 255) == 255 && e0 + e1 < quiet * cal) break;
                            }
                        }
                    }
                    // noise bands (snare wires, brush, friction, rumble)
                    for (int b = 0; b < 3; ++b) {
                        const auto& nb = p.noise[b]; if (nb.hz <= 0.0 || nb.db <= -90.0) continue;
                        wauvio::osc::NoiseGenerator ng(seed0 + 101u * (b + 1) + 7919u * ch);
                        Biquad bp = Biquad::bandpass(nb.hz, nb.q, sr); const double cal = bp_noise_calib(bp, seed0 + 13u * b);
                        const double lin = std::pow(10.0, nb.db / 20.0) * (rim && b == 0 ? p.rim_noise_gain : 1.0) * (0.6 + 0.4 * vrel);
                        const double tau = std::max(0.002, nb.tau_ms * 0.001), att = std::max(0.0002, nb.attack_ms * 0.001), rise = nb.rise_ms * 0.001;
                        for (size_t i = 0; i < n; ++i) {
                            const double t = static_cast<double>(i) / sr;
                            double e = std::exp(-t / tau) * std::min(1.0, t / att);
                            if (rise > 0.0) e *= smooth01(t / rise);
                            if (e < 1e-5 && t > 6.0 * tau) break;
                            out[i] += bp.tick(ng.tick_white()) * cal * lin * e;
                        }
                    }
                    // grains
                    if (!events.empty()) {
                        wauvio::osc::NoiseGenerator ng(seed0 + 777u + 7919u * ch);
                        Biquad bp = Biquad::bandpass(p.grain_hz, p.grain_q, sr); const double cal = bp_noise_calib(bp, seed0 + 31u);
                        std::vector<double> env(n, 0.0);
                        const double gtau = std::max(0.0005, p.grain_ms * 0.001 / 2.5), glin = std::pow(10.0, p.grain_db / 20.0) * (0.6 + 0.4 * vrel);
                        for (const auto& e : events) {
                            const size_t i0 = static_cast<size_t>(e.t * sr), len = static_cast<size_t>(8.0 * gtau * sr);
                            for (size_t i = i0; i < std::min(n, i0 + len); ++i) env[i] += e.a * std::exp(-static_cast<double>(i - i0) / (gtau * sr));
                        }
                        for (size_t i = 0; i < n; ++i) if (env[i] > 1e-6) out[i] += bp.tick(ng.tick_white()) * cal * glin * env[i]; else bp.tick(0.0);
                        if (p.grain_ring_hz > 0.0) {
                            const double rtau = std::max(0.005, p.grain_ring_tau_ms * 0.001), rlin = std::pow(10.0, p.grain_ring_db / 20.0) * (0.6 + 0.4 * vrel);
                            for (const auto& e : events) {
                                const size_t i0 = static_cast<size_t>(e.t * sr), len = static_cast<size_t>(7.0 * rtau * sr); const double w = TWO_PI * e.ring_hz / sr;
                                for (size_t i = i0; i < std::min(n, i0 + len); ++i) { const double d = static_cast<double>(i - i0); out[i] += e.a * rlin * std::exp(-d / (rtau * sr)) * std::sin(w * d + 0.7 * ch); }
                            }
                        }
                    }
                    // stick / beater click (and a second impact for castanets / flams)
                    if (p.click_db > -90.0) {
                        wauvio::osc::NoiseGenerator ng(seed0 + 555u + 7919u * ch);
                        Biquad bp = Biquad::bandpass(p.click_hz, 0.9, sr); const double cal = bp_noise_calib(bp, seed0 + 71u);
                        const double lin = std::pow(10.0, p.click_db / 20.0) * (rim ? p.rim_click_gain : 1.0) * (accent ? 1.3 : 1.0) * (0.5 + 0.5 * vrel), tau = std::max(0.0003, p.click_ms * 0.001 / 2.5);
                        const double t2 = p.click_double_ms * 0.001;
                        for (size_t i = 0; i < n; ++i) {
                            const double t = static_cast<double>(i) / sr; if (t > 14.0 * tau + t2) break;
                            double e = std::exp(-t / tau); if (t2 > 0.0 && t > t2) e += 0.8 * std::exp(-(t - t2) / tau);
                            out[i] += bp.tick(ng.tick_white()) * cal * lin * e;
                        }
                    }
                    return out;
                };

                std::vector<std::vector<double>> chans;
                for (int ch = 0; ch < nch; ++ch) chans.push_back(synth(ch));
                // loudness: two-pass. Measure the first 1.5 s (what the audit uses), then scale to `level` so decay shape and mode count do not move C4 level.
                const size_t nm = std::min({ n, static_cast<size_t>(duration * sr), static_cast<size_t>(1.5 * sr) }); double ss = 0.0;
                for (size_t i = 0; i < nm; ++i) ss += chans[0][i] * chans[0][i];
                double rms = std::sqrt(std::max(1e-18, ss / std::max<size_t>(1, nm)));
                if (washed) {                                                        // loudness of the hit itself, whatever length the note is written with
                    const size_t hit = static_cast<size_t>(0.4 * sr); ss = 0.0;
                    for (size_t i = 0; i < std::min(n, hit); ++i) ss += chans[0][i] * chans[0][i];
                    rms = std::sqrt(std::max(1e-18, ss / static_cast<double>(hit)));
                }
                const double scale = p.level * std::pow(vrel, p.vel_sens) / rms * r.gain * take.gain * (rim ? p.rim_level : 1.0);

                StereoBuffer out; out.L.resize(n); out.R.resize(n);
                for (size_t i = 0; i < n; ++i) {
                    const double mv = std::max(0.0, 1.0 + eval_mod_sum(ModTarget::Volume, static_cast<double>(i) / sr)) * tail.gain(static_cast<double>(i) / sr);
                    out.L[i] = static_cast<float>(std::tanh(chans[0][i] * scale * mv));
                    out.R[i] = static_cast<float>(std::tanh((nch == 2 ? chans[1][i] : chans[0][i]) * scale * mv));
                }
                if (nch == 1 && r.stereo_width > 0.0) {
                    Buffer m(n); for (size_t i = 0; i < n; ++i) m[i] = out.L[i];
                    StereoBuffer widened = haas_widen(m, r.stereo_width * 18.0, sample_rate);
                    for (size_t i = 0; i < n; ++i) out.R[i] = out.R[i] * static_cast<float>(1.0 - r.stereo_width) + widened.R[i] * static_cast<float>(r.stereo_width);
                }
                const size_t fd = std::min(out.L.size() / 4, static_cast<size_t>(0.006 * sample_rate));
                for (size_t i = 0; i < fd; ++i) {
                    const float g = static_cast<float>(0.5 - 0.5 * std::cos(wauvio::PI * static_cast<double>(i) / static_cast<double>(std::max<size_t>(1, fd))));
                    out.L[out.L.size() - 1 - i] *= g; out.R[out.R.size() - 1 - i] *= g;
                }
                // the many steady tones of a machine hat or cymbal begin mid-swing; struck drums keep the snap of their first sample
                const size_t fi = (p.dense_n > 0 && !washed) ? std::min(out.L.size() / 4, static_cast<size_t>(0.0005 * sample_rate)) : 0;
                for (size_t i = 0; i < fi; ++i) {
                    const float g = static_cast<float>(0.5 - 0.5 * std::cos(wauvio::PI * static_cast<double>(i) / static_cast<double>(fi)));
                    out.L[i] *= g; out.R[i] *= g;
                }
                detail_nuance::trim(out, static_cast<size_t>(duration * sample_rate));
                return out;
            }
        }

        namespace detail_vocal {
            inline StereoBuffer render(const TimbreRecipe& r, const Note& note, int sample_rate) {
                using detail_wind::Biquad; using detail_wind::smooth01; using detail_wind::lerp; using detail_wind::res_mag; using detail_wind::bp_noise_calib;
                const TimbreRecipe::Vocal& v = r.vocal;
                const double duration = std::max(0.02, note.duration);
                const double sr = static_cast<double>(sample_rate);
                const detail_nuance::Take take(r.nuance, note);

                const Articulation art = note.articulation;
                auto get = [](const std::map<Articulation, double>& m, Articulation a, double def) { auto it = m.find(a); return it != m.end() ? it->second : def; };
                double filter_scale = get(r.art_filter_scale, art, 1.0);
                const double pitch_shift_semi = get(r.art_pitch_shift, art, 0.0) + (art == Articulation::Harmonic ? 12.0 : 0.0);
                double att_mult = 1.0, gate_len = duration, ring_s = 0.0, voicing = v.voicing, breath_mult = 1.0, bw_mult = 1.0;
                bool hum = false;
                switch (art) {
                    case Articulation::Legato:    att_mult = 1.5; break;
                    case Articulation::Staccato:  att_mult = 0.6; gate_len = std::min(duration, 0.24); ring_s = 0.05; break;
                    case Articulation::Whisper:   voicing = std::min(voicing, 0.04); breath_mult = 2.0; break;
                    case Articulation::Breath:    voicing = std::min(voicing, 0.15); breath_mult = 2.5; bw_mult = 1.8; break;
                    case Articulation::Humming:   hum = true; break;
                    default: break;
                }
                hum = hum || v.nasal;
                const double base_freq = wauvio::theory::midi_to_freq(note.midi_note) * std::pow(2.0, pitch_shift_semi / 12.0);
                const double velocity = dynamics_to_velocity(note.dynamics) * std::max(0.0, std::min(1.0, note.expression));
                const bool has_glide = (note.glide_from_midi >= 0);
                const double glide_start_cents = has_glide ? 1200.0 * std::log2(wauvio::theory::midi_to_freq(note.glide_from_midi) / std::max(1.0, base_freq)) : 0.0;
                const double glide_time = std::max(0.001, note.glide_time);
                auto eval_mod_sum = [&](ModTarget target, double t) -> double {
                    double sum = 0.0;
                    for (auto& route : r.modulation) {
                        if (route.target != target) continue;
                        double val = 0.0;
                        switch (route.source) {
                            case ModSource::Velocity:    val = velocity; break;
                            case ModSource::ModWheel:    val = note.mod_wheel; break;
                            case ModSource::Aftertouch:  val = note.aftertouch; break;
                            case ModSource::Expression:  val = note.expression; break;
                            case ModSource::KeyPosition: val = note.midi_note / 127.0; break;
                            case ModSource::LFO1:        val = std::sin(TWO_PI * 5.0 * t); break;
                            case ModSource::LFO2:        val = std::sin(TWO_PI * 0.5 * t); break;
                            case ModSource::Envelope1:   val = std::max(0.0, 1.0 - t / duration); break;
                        }
                        sum += val * route.amount;
                    }
                    return sum;
                };

                static const int KMAX = 96;
                double logk[KMAX + 2]; for (int k = 1; k <= KMAX + 1; ++k) logk[k] = std::log(static_cast<double>(k));
                const double global_fc = std::max(60.0, r.filter_cutoff * filter_scale);
                const double cutoff = hum ? std::min(v.cutoff_hz, 1800.0) : v.cutoff_hz;
                // vocal-tract spectrum at harmonic frequency f: product of all-pole resonances (F_i^2 / |F_i^2 - f^2 + j B_i f|), singer's formant, nasal zero
                double Fh[5], Bh[5];
                auto set_formants = [&](double scale, double q, double f0) {
                    static const double humF[5] = { 250.0, 1300.0, 2300.0, 3500.0, 4500.0 }, humB[5] = { 80.0, 200.0, 200.0, 250.0, 300.0 };
                    for (int i = 0; i < 5; ++i) { Fh[i] = (hum ? humF[i] : v.F[i]) * scale; Bh[i] = (hum ? humB[i] : v.B[i]) * scale * bw_mult; }
                    Fh[0] *= 1.0 + v.f1_effort * (q - 0.66);
                    if (v.f1_track > 0.0) Fh[0] += v.f1_track * std::max(0.0, 1.02 * f0 - Fh[0]);       // sopranos tune F1 up to the pitch
                };
                auto tract = [&](double f) {
                    // parallel formants: each is a band-pass peak (height 1 at F_i) weighted by its own amplitude; skirts do not compound as in a cascade
                    static const double humA[5] = { 0.0, -20.0, -26.0, -32.0, -38.0 };
                    double a = 0.004;
                    for (int i = 0; i < 5; ++i) {
                        const double fi = std::max(20.0, Fh[i]), ff = std::max(1.0, f);
                        const double x = ff / fi - fi / ff, Q = fi / std::max(20.0, Bh[i]);
                        a += std::pow(10.0, (hum ? humA[i] : v.A[i]) / 20.0) / std::sqrt(1.0 + Q * Q * x * x);
                    }
                    if (v.singer_db != 0.0 && !hum) a *= res_mag(f, { v.singer_hz, v.singer_db, v.singer_q });
                    if (hum) a *= res_mag(f, { v.nasal_zero_hz, v.nasal_zero_db, v.nasal_q });
                    a /= std::sqrt(1.0 + std::pow(f / std::max(300.0, cutoff), 2.0 * v.cutoff_order));
                    a /= std::sqrt(1.0 + std::pow(f / global_fc, 4.0));
                    return a;
                };
                auto spectrum = [&](double f0, double qb, double scale, double* A) -> double {
                    const double qs = std::max(0.0, std::min(1.0, qb));
                    set_formants(scale, qs, f0);
                    const double tilt = lerp(v.tilt_soft, v.tilt_loud, qs);
                    const int K = std::max(1, std::min(KMAX, static_cast<int>(0.45 * sr / std::max(20.0, f0))));
                    double power = 0.0;
                    for (int k = 1; k <= KMAX; ++k) {
                        if (k > K) { A[k] = 0.0; continue; }
                        const double a = std::exp(-tilt * logk[k]) * tract(k * f0);
                        A[k] = a; power += a * a;
                    }
                    return power;
                };
                double Aref[KMAX + 2];
                const double P_ref = std::max(1e-12, spectrum(base_freq, 0.66, v.formant_scale, Aref));
                const double norm = 1.0 / std::sqrt(0.5 * P_ref);

                const bool carry = r.nuance.carry;
                const double rel_s = std::max(0.004, carry ? v.release_ms * 0.001 : std::min(0.45 * duration, v.release_ms * 0.001));
                const double gate_end = std::min(gate_len, carry ? duration - 0.35 * std::min(rel_s, duration) : duration - rel_s);
                const size_t n = static_cast<size_t>((carry ? std::max(duration, gate_end + rel_s + 5.0 * ring_s + (v.ensemble_voices > 1 ? v.ensemble_stagger_ms * 0.001 : 0.0)) : duration) * sample_rate);
                if (n == 0) return StereoBuffer();
                const double attack_s = std::max(0.003, std::min(0.6 * std::max(0.01, gate_end), v.attack_ms * 0.001 * att_mult * take.time * std::pow(0.66 / std::max(0.1, velocity), v.attack_vel_exp)));
                const double scoop_s = std::max(0.005, v.scoop_ms * 0.001);

                const int nv = std::max(1, v.ensemble_voices);
                std::vector<double> Lacc(n, 0.0), Racc(n, 0.0), voice(n);
                for (int vi = 0; vi < nv; ++vi) {
                    const double vpos = (nv == 1) ? 0.0 : (static_cast<double>(vi) / (nv - 1) - 0.5);
                    const uint32_t seed = static_cast<uint32_t>(note.midi_note * 5171u + 23u + static_cast<uint32_t>(vi) * 1999u) ^ take.seed;
                    const double hv = 0.5 + 0.5 * std::sin(2.9 * vi + 0.4), hv2 = 0.5 + 0.5 * std::sin(5.3 * vi + 1.1), hv3 = 0.5 + 0.5 * std::sin(1.7 * vi + 2.6);
                    detail_nuance::Motion motion(r.nuance, 96, seed + 101u, sr / 32.0);
                    const double v_detune = vpos * v.ensemble_cents + take.cents, stagger = (nv == 1) ? 0.0 : v.ensemble_stagger_ms * 0.001 * hv;
                    const double scale_v = v.formant_scale * (1.0 + v.ensemble_formant_scatter * (2.0 * hv3 - 1.0));
                    const double rate_v = v.vib_rate_hz * (1.0 + v.ensemble_vib_spread * (2.0 * hv2 - 1.0));
                    const double drift_rate = 0.25 + 0.5 * hv2, drift_ph = 6.2831853 * hv;
                    wauvio::osc::NoiseGenerator noise(seed), jit(seed + 3u), rnd(seed + 13u);

                    // aspiration noise is shaped by the same tract: three band-passes at F1..F3
                    set_formants(scale_v, 0.66, base_freq);
                    Biquad bp[3]; double cal[3], wgt[3] = { 1.0, 0.8, 0.5 };
                    for (int j = 0; j < 3; ++j) { bp[j] = Biquad::bandpass(Fh[j], std::max(1.0, Fh[j] / std::max(40.0, Bh[j])), sr); cal[j] = bp_noise_calib(bp[j], seed + 31u * j); }
                    const double noise_lin = std::max(std::pow(10.0, v.breath_db / 20.0) * breath_mult, (1.0 - voicing) * std::pow(10.0, v.whisper_db / 20.0)) + r.noise_mix * 0.35;

                    double phase = 0.0, lfo_ph = 6.2831853 * hv2, rate_walk = 0.0, jn = 0.0, an = 0.0;
                    double Acur[KMAX + 2], Adel[KMAX + 2], Atgt[KMAX + 2];
                    for (int k = 0; k <= KMAX + 1; ++k) { Acur[k] = 0.0; Adel[k] = 0.0; Atgt[k] = 0.0; }
                    const int BLK = 32; bool primed = false;
                    for (size_t i = 0; i < n; ++i) {
                        const double t = static_cast<double>(i) / sr, ton = t - stagger;
                        double a = 0.0;
                        if (ton > 0.0) {
                            a = (ton < attack_s) ? std::pow(ton / attack_s, v.attack_shape) * (1.0 + v.overshoot) : 1.0 + v.overshoot * std::exp(-(ton - attack_s) / 0.12);
                            if (t > gate_end) { const double rel = t - gate_end; a *= (ring_s > 0.0) ? std::exp(-rel / ring_s) : ((rel / rel_s >= 1.0) ? 0.0 : 0.5 + 0.5 * std::cos(wauvio::PI * rel / rel_s)); }
                        }
                        const double qb = velocity * a;

                        double cents = v_detune;
                        if (note.bend_at(t) != 0.0) cents += 100.0 * note.bend_at(t);
                        if (has_glide && t < glide_time) cents += glide_start_cents * (1.0 - t / glide_time);
                        if (ton > 0.0 && ton < scoop_s) cents -= v.scoop_cents * (1.0 - smooth01(ton / scoop_s));
                        double vib_wave = 0.0, vib_ramp = 0.0;
                        if (v.vib_depth_cents > 0.0 && t > v.vib_delay_s) {
                            rate_walk += (rnd.tick_white() - rate_walk) * 0.0002;
                            lfo_ph += TWO_PI * rate_v * (1.0 + v.vib_wander * 3.0 * rate_walk) / sr;
                            vib_ramp = smooth01((t - v.vib_delay_s) / std::max(0.01, v.vib_onset_s)); vib_wave = std::sin(lfo_ph);
                            cents += vib_wave * v.vib_depth_cents * vib_ramp * (1.0 + eval_mod_sum(ModTarget::VibratoDepth, t));
                        }
                        if (nv > 1 && v.ensemble_drift_cents > 0.0) cents += v.ensemble_drift_cents * std::sin(TWO_PI * drift_rate * t + drift_ph);
                        if (v.jitter_cents > 0.0) { jn += (jit.tick_white() - jn) * 0.002; cents += v.jitter_cents * jn * 55.0; }
                        cents += eval_mod_sum(ModTarget::Pitch, t) * 100.0;
                        const double f = base_freq * std::pow(2.0, cents / 1200.0);
                        phase += TWO_PI * f / sr; if (phase > TWO_PI) phase -= TWO_PI;

                        if (!primed || static_cast<int>(i % BLK) == 0) {
                            motion.step();
                            const double P = spectrum(f, std::max(qb, 0.0) * take.bright, scale_v, Atgt);
                            const double scale = norm * std::pow(P_ref / std::max(P, 1e-12), 0.5 * v.power_comp) * voicing;
                            if (!primed) { for (int k = 1; k <= KMAX; ++k) Acur[k] = Atgt[k] * scale; primed = true; }
                            int kmax_active = 1;
                            const int Kpart = std::min(KMAX, static_cast<int>(0.45 * sr / std::max(20.0, f)));
                            for (int k = 1; k <= KMAX; ++k) {
                                const double nxt = Atgt[k] * scale * (motion.on() && k <= Kpart ? motion.gain(k) : 1.0);
                                Adel[k] = (nxt - Acur[k]) / BLK;
                                Atgt[k] = nxt;
                                if (std::fabs(Acur[k]) > 1e-4 || std::fabs(nxt) > 1e-4) kmax_active = k;
                            }
                            Acur[0] = static_cast<double>(kmax_active);
                            Adel[0] = (noise_lin > 0.0 && v.breath_follow != 0.0)
                                ? std::pow(std::max(qb, 0.02) / 0.66, v.breath_follow) : 1.0;
                        }
                        const int Kact_v = std::clamp(static_cast<int>(Acur[0]), 1, KMAX);
                        const double c1 = std::cos(phase), s1 = std::sin(phase);
                        double sk_prev = 0.0, sk = s1, tone = 0.0;
                        for (int k = 1; k <= Kact_v; ++k) { tone += Acur[k] * sk; const double sn = 2.0 * c1 * sk - sk_prev; sk_prev = sk; sk = sn; Acur[k] += Adel[k]; }
                        double am = 1.0 + v.vib_am * vib_wave * vib_ramp;
                        if (v.shimmer > 0.0) { an += (jit.tick_white() - an) * 0.004; am *= 1.0 + v.shimmer * an * 40.0; }
                        double nz = 0.0;
                        if (noise_lin > 0.0 && ton > 0.0) {
                            const double w = noise.tick_white();
                            const double nsum = wgt[0] * bp[0].tick(w) * cal[0] + wgt[1] * bp[1].tick(w) * cal[1] + wgt[2] * bp[2].tick(w) * cal[2];
                            nz = nsum * noise_lin * Adel[0] * (1.0 + v.breath_tone_mod * voicing * c1);
                        }
                        const double mod_volume = std::max(0.0, 1.0 + eval_mod_sum(ModTarget::Volume, t));
                        voice[i] = (tone * am + nz) * velocity * a * mod_volume;
                    }
                    const double pan = (nv == 1) ? 0.0 : std::max(-0.95, std::min(0.95, vpos * 2.0 * std::min(1.0, r.stereo_width * 1.6)));
                    const double gl = std::cos((pan + 1.0) * wauvio::PI / 4.0), gr = std::sin((pan + 1.0) * wauvio::PI / 4.0), vs = 1.0 / std::sqrt(static_cast<double>(nv));
                    for (size_t i = 0; i < n; ++i) { Lacc[i] += voice[i] * gl * vs * 1.4142135; Racc[i] += voice[i] * gr * vs * 1.4142135; }
                }
                const double G = r.gain * v.level * take.gain;
                StereoBuffer out; out.L.resize(n); out.R.resize(n);
                for (size_t i = 0; i < n; ++i) { out.L[i] = static_cast<float>(std::tanh(Lacc[i] * G)); out.R[i] = static_cast<float>(std::tanh(Racc[i] * G)); }
                if (nv == 1 && r.stereo_width > 0.0) {
                    Buffer m(n); for (size_t i = 0; i < n; ++i) m[i] = out.L[i];
                    StereoBuffer widened = haas_widen(m, r.stereo_width * 18.0, sample_rate);
                    for (size_t i = 0; i < n; ++i) out.R[i] = out.R[i] * static_cast<float>(1.0 - r.stereo_width) + widened.R[i] * static_cast<float>(r.stereo_width);
                }
                const size_t fd = std::min(out.L.size() / 4, static_cast<size_t>(0.006 * sample_rate));
                for (size_t i = 0; i < fd; ++i) {
                    const float g = static_cast<float>(0.5 - 0.5 * std::cos(wauvio::PI * static_cast<double>(i) / static_cast<double>(std::max<size_t>(1, fd))));
                    out.L[out.L.size() - 1 - i] *= g; out.R[out.R.size() - 1 - i] *= g;
                }
                detail_nuance::trim(out, static_cast<size_t>(duration * sample_rate));
                return out;
            }
        }

        inline StereoBuffer render_timbre(const TimbreRecipe& r, const Note& note, int sample_rate) {
            if (sample_rate <= 0) sample_rate = global_config().sample_rate;
            if (r.wind.kind != TimbreRecipe::Wind::Kind::None) return detail_wind::render(r, note, sample_rate);
            if (r.bowed.kind != TimbreRecipe::Bowed::Kind::None) return detail_bowed::render(r, note, sample_rate);
            if (r.plucked.kind != TimbreRecipe::Plucked::Kind::None) return detail_plucked::render(r, note, sample_rate);
            if (r.organ.kind != TimbreRecipe::Organ::Kind::None) return detail_organ::render(r, note, sample_rate);
            if (r.perc.kind != TimbreRecipe::Perc::Kind::None) return detail_perc::render(r, note, sample_rate);
            if (r.vocal.kind != TimbreRecipe::Vocal::Kind::None) return detail_vocal::render(r, note, sample_rate);
            const double duration = std::max(0.02, note.duration);
            const detail_nuance::Take take(r.nuance, note);

            Articulation art = note.articulation;
            double decay_scale  = 1.0, noise_boost = 0.0, pitch_shift_semi = 0.0, filter_scale = 1.0;
            auto get = [](const std::map<Articulation,double>& m, Articulation a, double def) {
                auto it = m.find(a); return it != m.end() ? it->second : def;
            };
            decay_scale      = get(r.art_decay_scale, art, 1.0);
            noise_boost      = get(r.art_noise_boost, art, 0.0);
            pitch_shift_semi = get(r.art_pitch_shift, art, 0.0);
            filter_scale     = get(r.art_filter_scale, art, 1.0);

            bool percussive = r.percussive;
            if (art == Articulation::Pizzicato) { percussive = true; decay_scale = std::min(decay_scale, 0.28); noise_boost += 0.12; }
            if (art == Articulation::Staccato)  { decay_scale = std::min(decay_scale, 0.4); }
            if (art == Articulation::Muted || art == Articulation::PalmMute) { filter_scale *= 0.45; decay_scale = std::min(decay_scale, 0.55); }
            if (art == Articulation::Harmonic)  { pitch_shift_semi += 12.0; filter_scale *= 1.6; }
            if (art == Articulation::Hard)      { filter_scale *= 1.3; }
            if (art == Articulation::Soft)      { filter_scale *= 0.7; }
            double art_extra_noise = 0.0;
            bool art_click_only = false;
            if (art == Articulation::Spiccato)  { percussive = true; decay_scale = std::min(decay_scale, 0.18); art_extra_noise += 0.1; }
            if (art == Articulation::SulPonticello) { filter_scale *= 2.1; art_extra_noise += 0.08; }
            if (art == Articulation::ColLegno)  { percussive = true; decay_scale = std::min(decay_scale, 0.08); art_extra_noise += 0.55; art_click_only = true; }
            if (art == Articulation::ShortStab) { percussive = true; decay_scale = std::min(decay_scale, 0.15); }
            if (art == Articulation::Whisper)   { art_extra_noise += 0.7; filter_scale *= 0.8; }
            if (art == Articulation::Breath)    { art_extra_noise += 0.85; }
            if (art == Articulation::Humming)   { filter_scale *= 0.6; }

            double base_freq = (r.fixed_pitch_hz >= 0.0)
                ? r.fixed_pitch_hz
                : wauvio::theory::midi_to_freq(note.midi_note) * std::pow(2.0, pitch_shift_semi / 12.0);

            const double velocity = dynamics_to_velocity(note.dynamics) * std::max(0.0, std::min(1.0, note.expression));

            const bool modal = !r.modes.empty();
            double slowest = 0.0;
            for (const auto& md : r.modes) slowest = std::max(slowest, 1.1 * md.t60);
            slowest *= decay_scale * std::max(0.25, std::min(4.0, std::pow(261.6256 / std::max(20.0, base_freq), r.mode_decay_pitch_exp)));
            const detail_nuance::Tail tail(r.nuance, duration, 1.0, modal ? std::max(0.0, slowest - duration) : 0.0);
            // A release that does not fit in the note rings on after it instead of being cut off
            const double release_s = r.envelope.release * decay_scale;
            const double release_at = std::max(duration - release_s, 0.5 * duration);
            const double ring = (percussive || modal || tail.length > 0.0) ? 0.0 : std::max(0.0, release_at + release_s - duration);
            const size_t n = static_cast<size_t>((duration + tail.length + ring) * sample_rate);
            if (n == 0) return StereoBuffer();

            const bool has_glide = (note.glide_from_midi >= 0 && r.fixed_pitch_hz < 0.0);
            const double glide_start_cents = has_glide
                ? 1200.0 * std::log2(wauvio::theory::midi_to_freq(note.glide_from_midi) / std::max(1.0, base_freq))
                : 0.0;
            const double glide_time = std::max(0.001, note.glide_time);

            const bool has_continuous_bend = r.fixed_pitch_hz < 0.0;
            const bool has_tremolo = (art == Articulation::Tremolo);

            auto eval_mod_sum = [&](ModTarget target, double t) -> double {
                double sum = 0.0;
                for (auto& route : r.modulation) {
                    if (route.target != target) continue;
                    double src_val = 0.0;
                    switch (route.source) {
                        case ModSource::Velocity:    src_val = velocity; break;
                        case ModSource::ModWheel:    src_val = note.mod_wheel; break;
                        case ModSource::Aftertouch:  src_val = note.aftertouch; break;
                        case ModSource::Expression:  src_val = note.expression; break;
                        case ModSource::KeyPosition: src_val = note.midi_note / 127.0; break;
                        case ModSource::LFO1:        src_val = std::sin(TWO_PI * 5.0 * t); break;
                        case ModSource::LFO2:        src_val = std::sin(TWO_PI * 0.5 * t); break;
                        case ModSource::Envelope1:   src_val = (duration > 0.0) ? std::max(0.0, 1.0 - t / duration) : 0.0; break;
                    }
                    sum += src_val * route.amount;
                }
                return sum;
            };

            std::vector<double> m_ph, m_inc, m_amp, m_lvl, m_g;
            double m_norm = 1.0;
            if (modal) {
                const double pitch_k = std::max(0.25, std::min(4.0, std::pow(261.6256 / std::max(20.0, base_freq), r.mode_decay_pitch_exp)));
                double amp_sum = 0.0; int k = 0;
                for (const auto& md : r.modes) {
                    const double f = base_freq * md.ratio;
                    if (f < 0.45 * sample_rate) {
                        const double t60 = std::max(0.02, md.t60 * pitch_k * decay_scale);
                        const double amp = md.amp * std::pow(std::max(0.05, velocity), r.mode_vel_brightness * k)
                                         * std::exp(0.14 * take.amount * (k > 0 ? detail_nuance::hash11(take.seed, 31u, static_cast<uint32_t>(k)) : 0.0));
                        amp_sum += amp;
                        const double split = r.nuance.split_cents * (0.6 + 0.4 * detail_nuance::hash11(r.nuance.seed, 5u, static_cast<uint32_t>(k)));
                        for (int half = 0; half < (split > 0.0 ? 2 : 1); ++half) {
                            m_ph.push_back(0.0); m_inc.push_back(TWO_PI * f * std::exp2((half == 0 ? 0.0 : split) / 1200.0) / sample_rate);
                            m_amp.push_back(split > 0.0 ? amp * (half == 0 ? 0.68 : 0.32) : amp);
                            m_lvl.push_back(1.0); m_g.push_back(std::pow(10.0, -3.0 / (t60 * (half == 0 ? 1.0 : 0.85) * sample_rate)));
                        }
                    }
                    ++k;
                }
                m_norm = 1.0 / std::max(1.0, amp_sum);
            }

            wauvio::osc::Oscillator osc1(r.osc1_shape, base_freq, 1.0);
            wauvio::osc::Oscillator osc2(r.osc2_shape, base_freq * r.osc2_ratio * std::pow(2.0, r.detune_cents / 1200.0), 1.0);
            osc1.duty = 0.5; osc2.duty = 0.5;

            wauvio::osc::NoiseGenerator noise(static_cast<uint32_t>(note.midi_note * 7919u + 17u) ^ take.seed);
            wauvio::osc::NoiseGenerator drift_noise(static_cast<uint32_t>(note.midi_note * 104729u + 3u));
            double drift = 0.0;

            wauvio::filter::SVFilter filt(wauvio::filter::SVFilter::Mode::LowPass, std::max(80.0, r.filter_cutoff * filter_scale), r.filter_q);

            Buffer mono(n);

            const double fm_c_ratio = 1.0;
            double fm_cp = 0.0, fm_mp = 0.0;
            const double fm_c_inc = TWO_PI * base_freq * fm_c_ratio / sample_rate;
            const double fm_m_inc = TWO_PI * base_freq * r.fm_ratio / sample_rate;

            for (size_t i = 0; i < n; ++i) {
                double t = static_cast<double>(i) / sample_rate;

                double pitch_mult = 1.0;
                if (has_continuous_bend) {
                    double bend_semi = note.bend_at(t);
                    if (bend_semi != 0.0) pitch_mult *= std::pow(2.0, bend_semi / 12.0);
                }
                if (has_glide && t < glide_time) {
                    double f = 1.0 - (t / glide_time);
                    pitch_mult *= std::pow(2.0, (glide_start_cents * f) / 1200.0);
                }
                if (r.pitch_attack_cents != 0.0 && t < r.pitch_attack_time) {
                    double f = 1.0 - (t / r.pitch_attack_time);
                    pitch_mult *= std::pow(2.0, (r.pitch_attack_cents * f) / 1200.0);
                }
                double vibrato_depth_scale = 1.0 + eval_mod_sum(ModTarget::VibratoDepth, t);
                if (r.vibrato_depth_cents > 0.0 && t > r.vibrato_delay_sec) {
                    double vt = (t - r.vibrato_delay_sec);
                    double lfo = std::sin(TWO_PI * r.vibrato_rate_hz * vt);
                    pitch_mult *= std::pow(2.0, (lfo * r.vibrato_depth_cents * vibrato_depth_scale) / 1200.0);
                }
                if (r.pitch_instability > 0.0) {
                    double target = drift_noise.tick_pink();
                    drift += (target - drift) * 0.0004;
                    pitch_mult *= std::pow(2.0, (drift * r.pitch_instability) / 1200.0);
                }
                double mod_pitch_semi = eval_mod_sum(ModTarget::Pitch, t);
                if (mod_pitch_semi != 0.0) pitch_mult *= std::pow(2.0, mod_pitch_semi / 12.0);

                const double detune_mult = (r.detune_cents == 0.0) ? 1.0 : std::exp2(r.detune_cents / 1200.0);
                // two oscillators on the same note spread around it, weighted by loudness, so the pair stays in tune
                const double centre = (r.osc2_ratio == 1.0 && r.detune_cents != 0.0 && !r.use_fm) ? std::exp2(-r.detune_cents * r.osc_mix / 1200.0) : 1.0;
                osc1.frequency = base_freq * pitch_mult * centre;
                osc2.frequency = base_freq * r.osc2_ratio * detune_mult * pitch_mult * centre;

                float sample;
                if (art_click_only) {
                    sample = 0.0f;
                } else if (modal) {
                    double acc = 0.0;
                    for (size_t k = 0; k < m_ph.size(); ++k) {
                        acc += m_amp[k] * m_lvl[k] * std::sin(m_ph[k]);
                        m_ph[k] += m_inc[k] * pitch_mult; if (m_ph[k] >= TWO_PI) m_ph[k] -= TWO_PI;
                        m_lvl[k] *= m_g[k];
                    }
                    sample = static_cast<float>(acc * m_norm);
                } else if (r.use_fm) {
                    float fm_val = static_cast<float>(std::sin(fm_cp + r.fm_index * std::sin(fm_mp)));
                    fm_cp += fm_c_inc * pitch_mult; fm_mp += fm_m_inc * pitch_mult;
                    if (fm_cp >= TWO_PI) fm_cp -= TWO_PI;
                    if (fm_mp >= TWO_PI) fm_mp -= TWO_PI;
                    float osc1v = osc1.tick(sample_rate);
                    sample = osc1v * static_cast<float>(1.0 - r.osc_mix) + fm_val * static_cast<float>(r.osc_mix);
                } else {
                    float osc1v = osc1.tick(sample_rate);
                    float osc2v = osc2.tick(sample_rate);
                    sample = osc1v * static_cast<float>(1.0 - r.osc_mix) + osc2v * static_cast<float>(r.osc_mix);
                }

                double n_amt = r.noise_mix + noise_boost + art_extra_noise;
                if (r.noise_attack_burst > 0.0 && t < 0.02) n_amt += r.noise_attack_burst * (1.0 - t / 0.02);
                if (n_amt > 0.0) {
                    float nz = r.pink_noise ? noise.tick_pink() : noise.tick_white();
                    sample = static_cast<float>(sample * (1.0 - std::min(1.0, n_amt)) + nz * std::min(1.0, n_amt));
                }

                if (has_tremolo) {
                    double tremolo_depth = std::max(0.0, 0.5 + eval_mod_sum(ModTarget::TremoloDepth, t));
                    double tlfo = std::sin(TWO_PI * 8.0 * t);
                    sample = static_cast<float>(sample * (1.0 - tremolo_depth * 0.5 + tremolo_depth * 0.5 * tlfo));
                }

                if ((i & 15u) == 0u) {
                    double mod_filter_hz = eval_mod_sum(ModTarget::FilterCutoff, t);
                    if (r.filter_env_amount != 0.0 || mod_filter_hz != 0.0) {
                        double sweep = r.filter_env_amount * std::max(0.0, 1.0 - t / duration) + mod_filter_hz;
                        filt.cutoff = std::clamp(r.filter_cutoff * filter_scale + sweep, 60.0, 0.45 * static_cast<double>(sample_rate));
                        filt.update_coeffs(sample_rate);
                    }
                }
                sample = filt.tick(sample, sample_rate);

                double mod_volume = 1.0 + eval_mod_sum(ModTarget::Volume, t);
                sample = static_cast<float>(sample * std::max(0.0, mod_volume));

                if (tail.length > 0.0) sample *= static_cast<float>(tail.gain(t));
                if (r.nuance.trem_depth > 0.0) sample *= static_cast<float>(1.0 - r.nuance.trem_depth * (0.5 - 0.5 * std::cos(TWO_PI * r.nuance.trem_hz * t)));
                mono[i] = sample * static_cast<float>(velocity * take.gain);
            }

            wauvio::env::DAHDSR env = r.envelope;
            env.decay   *= decay_scale;
            env.release *= decay_scale;
            if (percussive) {
                env.attack  = std::min(env.attack, 0.006);
                env.hold    = 0.0;
                env.decay   = duration * 0.72 * decay_scale;
                env.sustain = 0.04;
                env.release = duration * 0.28 * decay_scale;
            }
            env.apply(mono, duration + tail.length, ring > 0.0 ? release_at : -1.0, sample_rate);

            if (r.formant1_gain_db != 0.0) {
                wauvio::filter::BiquadEQ f1(wauvio::filter::BiquadEQ::Type::Peak, r.formant1_hz, r.formant1_gain_db, r.formant1_q);
                f1.process(mono, sample_rate);
            }
            if (r.formant2_gain_db != 0.0) {
                wauvio::filter::BiquadEQ f2(wauvio::filter::BiquadEQ::Type::Peak, r.formant2_hz, r.formant2_gain_db, r.formant2_q);
                f2.process(mono, sample_rate);
            }

            apply_gain(mono, static_cast<float>(r.gain));
            for (auto& v : mono) {                                   // round off what would go over full scale instead of cutting it flat; quieter sounds are untouched
                const float over = std::fabs(v) - 0.8f;
                if (over > 0.0f) v = std::copysign(0.8f + 0.2f * std::tanh(over / 0.2f), v);
            }
            clamp_buffer(mono);

            StereoBuffer out = pan_mono(mono, 0.0f, sample_rate);
            if (r.stereo_width > 0.0) {
                StereoBuffer widened = haas_widen(mono, r.stereo_width * 18.0, sample_rate);
                for (size_t i = 0; i < out.size(); ++i) {
                    out.R[i] = out.R[i] * static_cast<float>(1.0 - r.stereo_width) +
                            widened.R[i] * static_cast<float>(r.stereo_width);
                }
            }
            {
                const size_t f = std::min(out.L.size() / 4, static_cast<size_t>(0.006 * sample_rate));
                for (size_t i = 0; i < f; ++i) {
                    const float g = static_cast<float>(0.5 - 0.5 * std::cos(wauvio::PI * static_cast<double>(i) / static_cast<double>(std::max<size_t>(1, f))));
                    out.L[out.L.size() - 1 - i] *= g; out.R[out.R.size() - 1 - i] *= g;
                }
            }
            detail_nuance::trim(out, static_cast<size_t>(duration * sample_rate));
            return out;
        }

        class ModeledInstrument : public SampledInstrument {
        public:
            TimbreRecipe recipe;

            explicit ModeledInstrument(std::string instrument_name = "") {
                name = std::move(instrument_name);
                uint32_t h = 2166136261u;                                            // every instrument gets a body of its own
                for (const char c : name) h = (h ^ static_cast<unsigned char>(c)) * 16777619u;
                recipe.nuance.seed = h;
            }

        protected:
            StereoBuffer render_fallback(const Note& note, int sample_rate) const override {
                return render_timbre(recipe, note, sample_rate);
            }
        };

        class KeyboardInstrument : public ModeledInstrument {
        public:
            explicit KeyboardInstrument(std::string n) : ModeledInstrument(std::move(n)) {
                articulations = { Articulation::Sustain, Articulation::Soft, Articulation::Hard };
                recipe.osc1_shape = wauvio::osc::WaveShape::Triangle;
                recipe.osc2_shape = wauvio::osc::WaveShape::Sine;
                recipe.osc2_ratio = 2.0; recipe.osc_mix = 0.25; recipe.detune_cents = 3.0;
                recipe.noise_attack_burst = 0.05;
                recipe.envelope = wauvio::env::DAHDSR{0.0, 0.004, 0.0, 0.9, 0.0, 0.35};
                recipe.filter_cutoff = 6500.0; recipe.filter_q = 0.7;
                recipe.stereo_width = 0.15;
            }
        };

        // Keyboards with the physical models.
        class StringKeyboardInstrument : public KeyboardInstrument {          // pianos, harpsichords, clavinet, electric-piano tines and bars
        public:
            explicit StringKeyboardInstrument(std::string n) : KeyboardInstrument(std::move(n)) {
                recipe.plucked.kind = TimbreRecipe::Plucked::Kind::Plucked;
                recipe.filter_cutoff = 16000.0; recipe.noise_mix = 0.0; recipe.noise_attack_burst = 0.0; recipe.stereo_width = 0.15;
                auto& u = recipe.nuance; u.ripple_db = 3.5; u.ripple_hz = 110.0; u.vary = 0.5; u.ring_s = 3.0; u.damp_s = 0.09;
            }
        };
        class OrganKeyboardInstrument : public KeyboardInstrument {           // pipe / reed / drawbar / transistor organs, accordions
        public:
            explicit OrganKeyboardInstrument(std::string n) : KeyboardInstrument(std::move(n)) {
                recipe.organ.kind = TimbreRecipe::Organ::Kind::Organ;
                recipe.filter_cutoff = 16000.0; recipe.noise_mix = 0.0; recipe.noise_attack_burst = 0.0;
                auto& u = recipe.nuance; u.ripple_db = 2.0; u.ripple_hz = 120.0; u.motion_db = 0.35; u.motion_hz = 2.0; u.carry = true;
            }
        };

        class BowedStringInstrument : public ModeledInstrument {
        public:
            explicit BowedStringInstrument(std::string n) : ModeledInstrument(std::move(n)) {
                articulations = { Articulation::Sustain, Articulation::Pizzicato,
                                Articulation::Staccato, Articulation::Tremolo, Articulation::Harmonic,
                                Articulation::Spiccato, Articulation::SulPonticello, Articulation::ColLegno };
                recipe.osc1_shape = wauvio::osc::WaveShape::BL_Sawtooth;
                recipe.osc2_shape = wauvio::osc::WaveShape::BL_Sawtooth;
                recipe.osc2_ratio = 1.0; recipe.osc_mix = 0.4; recipe.detune_cents = 6.0;
                recipe.noise_mix = 0.03; recipe.noise_attack_burst = 0.05; recipe.pink_noise = true;
                recipe.envelope = wauvio::env::DAHDSR{0.0, 0.06, 0.0, 0.15, 0.82, 0.25};
                recipe.vibrato_rate_hz = 5.5; recipe.vibrato_depth_cents = 18.0; recipe.vibrato_delay_sec = 0.2;
                recipe.filter_cutoff = 5200.0; recipe.filter_q = 0.9;
                recipe.formant1_hz = 800.0; recipe.formant1_gain_db = 3.0; recipe.formant1_q = 2.0;
                recipe.stereo_width = 0.22;
                recipe.art_decay_scale[Articulation::Pizzicato] = 0.22;
                recipe.art_decay_scale[Articulation::Staccato]  = 0.35;
            }
        };

        // Bowed strings with the physical model (Helmholtz source, body resonances, bow noise, scrape, section ensemble).
        class BowedModelInstrument : public BowedStringInstrument {
        public:
            explicit BowedModelInstrument(std::string n) : BowedStringInstrument(std::move(n)) {
                using K = TimbreRecipe::Bowed::Kind; recipe.bowed.kind = K::Bowed;
                recipe.filter_cutoff = 16000.0; recipe.noise_mix = 0.0; recipe.art_decay_scale.clear();
                auto& u = recipe.nuance; u.ripple_db = 3.5; u.ripple_hz = 75.0; u.motion_db = 2.4; u.motion_hz = 5.0; u.noise_lp = 1.5; u.vary = 1.0; u.carry = true;
            }
        };

        class PluckedStringInstrument : public ModeledInstrument {
        public:
            explicit PluckedStringInstrument(std::string n) : ModeledInstrument(std::move(n)) {
                articulations = { Articulation::Sustain, Articulation::PalmMute,
                                Articulation::Harmonic, Articulation::Muted, Articulation::Staccato };
                recipe.percussive = true;
                recipe.osc1_shape = wauvio::osc::WaveShape::BL_Sawtooth;
                recipe.osc2_shape = wauvio::osc::WaveShape::Triangle;
                recipe.osc2_ratio = 2.0; recipe.osc_mix = 0.2; recipe.detune_cents = 2.0;
                recipe.noise_attack_burst = 0.22;
                recipe.envelope = wauvio::env::DAHDSR{0.0, 0.002, 0.0, 0.6, 0.02, 0.25};
                recipe.filter_cutoff = 4200.0; recipe.filter_q = 0.7; recipe.filter_env_amount = -1800.0;
                recipe.stereo_width = 0.2;
                recipe.art_filter_scale[Articulation::PalmMute] = 0.35;
                recipe.art_filter_scale[Articulation::Muted]     = 0.3;
            }
        };

        class WoodwindInstrument : public ModeledInstrument {
        public:
            explicit WoodwindInstrument(std::string n) : ModeledInstrument(std::move(n)) {
                articulations = { Articulation::Sustain, Articulation::Staccato,
                                Articulation::FlutterTongue, Articulation::Legato };
                recipe.osc1_shape = wauvio::osc::WaveShape::Sine;
                recipe.osc2_shape = wauvio::osc::WaveShape::Triangle;
                recipe.osc2_ratio = 2.0; recipe.osc_mix = 0.3; recipe.detune_cents = 1.5;
                recipe.noise_mix = 0.05; recipe.noise_attack_burst = 0.08; recipe.pink_noise = false;
                recipe.envelope = wauvio::env::DAHDSR{0.0, 0.045, 0.0, 0.08, 0.85, 0.16};
                recipe.vibrato_rate_hz = 5.0; recipe.vibrato_depth_cents = 12.0; recipe.vibrato_delay_sec = 0.25;
                recipe.filter_cutoff = 4500.0; recipe.filter_q = 0.75;
                recipe.stereo_width = 0.14;
            }
        };

        class BrassInstrument : public ModeledInstrument {
        public:
            explicit BrassInstrument(std::string n) : ModeledInstrument(std::move(n)) {
                articulations = { Articulation::Sustain, Articulation::Staccato,
                                Articulation::Fall, Articulation::Doit, Articulation::Muted, Articulation::Marcato,
                                Articulation::ShortStab };
                recipe.osc1_shape = wauvio::osc::WaveShape::BL_Square;
                recipe.osc2_shape = wauvio::osc::WaveShape::BL_Sawtooth;
                recipe.osc2_ratio = 1.0; recipe.osc_mix = 0.35; recipe.detune_cents = 5.0;
                recipe.noise_mix = 0.015; recipe.noise_attack_burst = 0.1;
                recipe.envelope = wauvio::env::DAHDSR{0.0, 0.03, 0.0, 0.1, 0.85, 0.14};
                recipe.pitch_attack_cents = 35.0; recipe.pitch_attack_time = 0.045;
                recipe.vibrato_rate_hz = 5.5; recipe.vibrato_depth_cents = 8.0; recipe.vibrato_delay_sec = 0.3;
                recipe.filter_cutoff = 5800.0; recipe.filter_q = 1.1;
                recipe.formant1_hz = 1200.0; recipe.formant1_gain_db = 4.0; recipe.formant1_q = 2.5;
                recipe.stereo_width = 0.16;
                recipe.art_filter_scale[Articulation::Muted] = 0.4;
            }
        };

        // ---- wind families (opt-in wind model; WoodwindInstrument / BrassInstrument above stay as they were) ----------------------
        // Air jet: flute, piccolo, recorder, whistle, pan flute, ocarina. Near-sinusoidal source, jet noise, slow soft attack.
        class AirJetInstrument : public WoodwindInstrument {
        public:
            explicit AirJetInstrument(std::string n) : WoodwindInstrument(std::move(n)) {
                using K = TimbreRecipe::Wind::Kind; auto& w = recipe.wind;
                w.kind = K::AirJet;
                w.tilt_soft = 0.6; w.tilt_loud = 0.5; w.g_soft = 0.48; w.g_loud = 0.82; w.tilt_per_octave = 0.4;
                w.cutoff_hz = 2900.0; w.cutoff_loud_gain = 0.5;
                w.breath_db = -32.0; w.breath_center_hz = 2800.0; w.breath_center_mult = 6.0; w.breath_q = 0.5; w.breath_follow = 0.4; w.breath_tone_mod = 0.35;
                w.chiff_db = -22.0; w.chiff_ms = 28.0; w.chiff_center_hz = 2600.0;
                w.attack_ms = 66.0; w.attack_shape = 1.3; w.attack_vel_exp = 0.35; w.release_ms = 90.0;
                w.scoop_cents = 10.0; w.scoop_ms = 45.0; w.pressure_pitch_cents = 15.0;
                w.vib_rate_hz = 5.3; w.vib_depth_cents = 17.0; w.vib_delay_s = 0.30; w.vib_onset_s = 0.40; w.vib_am = 0.18; w.vib_wander = 0.15;
                w.jitter_cents = 1.5; w.amp_jitter = 0.01; w.power_comp = 0.3; w.level = 0.48;
                w.cutoff_order = 2.5;
                recipe.filter_cutoff = 16000.0; recipe.noise_mix = 0.0;
                auto& u = recipe.nuance; u.ripple_db = 2.0; u.ripple_hz = 160.0; u.motion_db = 2.6; u.motion_hz = 5.0; u.noise_lp = 1.6; u.vary = 1.0; u.carry = true;
            }
        };

        // Single reed: clarinet family and saxophones. Odd-harmonic cylinder (clarinet) or full conical series (sax), tone-hole cutoff.
        class SingleReedInstrument : public WoodwindInstrument {
        public:
            explicit SingleReedInstrument(std::string n) : WoodwindInstrument(std::move(n)) {
                using K = TimbreRecipe::Wind::Kind; auto& w = recipe.wind;
                w.kind = K::SingleReed;
                w.tilt_soft = 1.7; w.tilt_loud = 0.65; w.g_soft = 0.70; w.g_loud = 0.97; w.fund_drop_db = 4.0;
                w.even_low = 0.12; w.even_open_hz = 1800.0;
                w.cutoff_hz = 2000.0; w.cutoff_loud_gain = 0.6;
                w.breath_db = -42.0; w.breath_center_hz = 2200.0; w.breath_q = 0.8; w.breath_follow = 0.8;
                w.chiff_db = -34.0; w.chiff_ms = 15.0; w.chiff_center_hz = 900.0;
                w.attack_ms = 38.0; w.attack_shape = 0.9; w.attack_vel_exp = 0.55; w.overshoot = 0.06; w.overshoot_ms = 120.0; w.release_ms = 60.0;
                w.pressure_pitch_cents = 6.0;
                w.vib_rate_hz = 5.0; w.vib_depth_cents = 6.0; w.vib_delay_s = 0.5; w.vib_onset_s = 0.5; w.vib_am = 0.03; w.vib_wander = 0.15;
                w.jitter_cents = 0.8; w.amp_jitter = 0.01; w.power_comp = 0.5; w.level = 0.48;
                w.tilt_per_octave = 0.2;
                w.cutoff_order = 1.5;
                recipe.filter_cutoff = 16000.0; recipe.noise_mix = 0.0;
                auto& u = recipe.nuance; u.ripple_db = 3.0; u.ripple_hz = 140.0; u.motion_db = 1.8; u.motion_hz = 4.0; u.noise_lp = 1.6; u.vary = 1.0; u.carry = true;
            }
        };

        // Double reed: oboe, English horn, bassoon families, shawm. Pulse-like reed source with strong bore formants.
        class DoubleReedInstrument : public WoodwindInstrument {
        public:
            explicit DoubleReedInstrument(std::string n) : WoodwindInstrument(std::move(n)) {
                using K = TimbreRecipe::Wind::Kind; auto& w = recipe.wind;
                w.kind = K::DoubleReed;
                w.tilt_soft = 0.8; w.tilt_loud = 0.4; w.g_soft = 0.86; w.g_loud = 0.97; w.fund_drop_db = 1.0;
                w.cutoff_hz = 3200.0; w.cutoff_order = 1.5; w.cutoff_loud_gain = 0.5;
                w.res[0] = { 1150.0, 7.0, 1.4 }; w.res[1] = { 3000.0, 3.0, 2.0 };
                w.breath_db = -38.0; w.breath_center_hz = 3000.0; w.breath_q = 0.8; w.breath_follow = 0.6;
                w.chiff_db = -30.0; w.chiff_ms = 12.0; w.chiff_center_hz = 1500.0;
                w.attack_ms = 24.0; w.attack_shape = 0.9; w.attack_vel_exp = 0.3; w.overshoot = 0.08; w.overshoot_ms = 100.0; w.release_ms = 70.0;
                w.vib_rate_hz = 5.8; w.vib_depth_cents = 12.0; w.vib_delay_s = 0.35; w.vib_onset_s = 0.40; w.vib_am = 0.10; w.vib_wander = 0.20;
                w.jitter_cents = 1.0; w.amp_jitter = 0.015; w.power_comp = 0.5; w.level = 0.48;
                recipe.filter_cutoff = 16000.0; recipe.noise_mix = 0.0;
                auto& u = recipe.nuance; u.ripple_db = 3.0; u.ripple_hz = 140.0; u.motion_db = 1.7; u.motion_hz = 4.5; u.noise_lp = 1.6; u.vary = 1.0; u.carry = true;
            }
        };

        // Lip reed: trumpets, horns, trombones, tubas. Harmonic k grows roughly as pressure^k, so high partials enter later in the
        // attack and with loudness (brassy at ff); bell radiation tilts the spectrum up.
        class LipReedInstrument : public BrassInstrument {
        public:
            explicit LipReedInstrument(std::string n) : BrassInstrument(std::move(n)) {
                using K = TimbreRecipe::Wind::Kind; auto& w = recipe.wind;
                w.kind = K::LipReed;
                w.tilt_soft = 0.65; w.tilt_loud = 0.45; w.g_soft = 0.28; w.g_loud = 0.995; w.g_pow = 1.6;
                w.cutoff_hz = 5500.0; w.cutoff_loud_gain = 0.6; w.bell_hz = 900.0; w.bell_depth = 1.0;
                w.res[0] = { 1300.0, 3.0, 1.0 };
                w.mute_res = { 1500.0, 6.0, 2.5 };
                w.breath_db = -40.0; w.breath_center_hz = 2500.0; w.breath_q = 0.8; w.breath_follow = 0.5;
                w.chiff_db = -30.0; w.chiff_ms = 18.0; w.chiff_center_hz = 1800.0;
                w.attack_ms = 35.0; w.attack_shape = 1.4; w.attack_vel_exp = 0.35; w.overshoot = 0.06; w.overshoot_ms = 150.0; w.release_ms = 70.0;
                w.scoop_cents = 14.0; w.scoop_ms = 45.0; w.pressure_pitch_cents = 8.0;
                w.vib_rate_hz = 5.0; w.vib_depth_cents = 7.0; w.vib_delay_s = 0.45; w.vib_onset_s = 0.5; w.vib_am = 0.04; w.vib_wander = 0.15;
                w.jitter_cents = 2.5; w.amp_jitter = 0.02; w.power_comp = 0.7; w.level = 0.62;
                w.tilt_per_octave = 0.3;
                recipe.filter_cutoff = 16000.0; recipe.noise_mix = 0.0;
                recipe.art_filter_scale.clear();
                auto& u = recipe.nuance; u.ripple_db = 3.0; u.ripple_hz = 140.0; u.motion_db = 2.6; u.motion_hz = 4.5; u.noise_lp = 1.5; u.vary = 1.0; u.carry = true;
            }
        };

        // Saxophones: single reed on a conical bore, so the full harmonic series (no odd-only suppression); sizes set the cutoff and formant.
        class SaxophoneInstrument : public SingleReedInstrument {
        public:
            explicit SaxophoneInstrument(std::string n) : SingleReedInstrument(std::move(n)) {
                auto& w = recipe.wind;
                w.tilt_soft = 0.75; w.tilt_loud = 0.05; w.g_soft = 0.78; w.g_loud = 0.984; w.fund_drop_db = 2.0;
                w.even_low = 1.0; w.tilt_per_octave = 0.05; w.cutoff_order = 1.5;
                w.cutoff_hz = 1300.0; w.cutoff_loud_gain = 0.8;
                w.res[0] = { 1300.0, 5.0, 1.2 }; w.res[1] = { 3000.0, 2.0, 1.8 };
                w.breath_db = -33.0; w.breath_center_hz = 2000.0;
                w.chiff_db = -30.0; w.chiff_ms = 14.0; w.chiff_center_hz = 1200.0;
                w.attack_ms = 32.0; w.overshoot = 0.10;
                w.vib_rate_hz = 5.5; w.vib_depth_cents = 16.0; w.vib_delay_s = 0.40; w.vib_onset_s = 0.5; w.vib_am = 0.08;
                w.jitter_cents = 1.2;
            }
        };

        class MalletInstrument : public ModeledInstrument {
        public:
            explicit MalletInstrument(std::string n) : ModeledInstrument(std::move(n)) {
                articulations = { Articulation::Sustain, Articulation::Tremolo, Articulation::Muted };
                recipe.percussive = true;
                recipe.use_fm = true; recipe.fm_ratio = 3.01; recipe.fm_index = 1.4; recipe.osc_mix = 0.85;
                recipe.osc1_shape = wauvio::osc::WaveShape::Sine;
                recipe.envelope = wauvio::env::DAHDSR{0.0, 0.001, 0.0, 1.4, 0.0, 0.4};
                recipe.filter_cutoff = 9000.0; recipe.filter_q = 0.6;
                recipe.stereo_width = 0.25;
                recipe.art_decay_scale[Articulation::Muted] = 0.2;
                recipe.nuance.vary = 1.0; recipe.nuance.ring_s = 4.0;
            }
        };

        class WorldInstrument : public ModeledInstrument {
        public:
            explicit WorldInstrument(std::string n) : ModeledInstrument(std::move(n)) {
                articulations = { Articulation::Sustain, Articulation::Staccato, Articulation::Tremolo };
                recipe.osc1_shape = wauvio::osc::WaveShape::BL_Sawtooth;
                recipe.osc2_shape = wauvio::osc::WaveShape::Sine;
                recipe.osc_mix = 0.3; recipe.detune_cents = 4.0;
                recipe.noise_mix = 0.04;
                recipe.envelope = wauvio::env::DAHDSR{0.0, 0.02, 0.0, 0.2, 0.65, 0.2};
                recipe.filter_cutoff = 5000.0; recipe.filter_q = 0.85;
                recipe.stereo_width = 0.2;
            }
        };

        class PercussionInstrument : public ModeledInstrument {
        public:
            explicit PercussionInstrument(std::string n) : ModeledInstrument(std::move(n)) {
                articulations = { Articulation::Sustain, Articulation::Rimshot, Articulation::Accent };
                recipe.percussive = true;
                recipe.osc1_shape = wauvio::osc::WaveShape::Sine;
                recipe.noise_mix = 0.5; recipe.pink_noise = false;
                recipe.envelope = wauvio::env::DAHDSR{0.0, 0.001, 0.0, 0.12, 0.0, 0.06};
                recipe.filter_cutoff = 3000.0; recipe.filter_q = 0.7;
                recipe.stereo_width = 0.1;
            }

            PlayedNote hit(Dynamics dyn = Dynamics::mf, double duration = 0.4,
                        Articulation art = Articulation::Sustain, int sample_rate = 0) const
            {
                return play(60, duration, dyn, art, sample_rate);
            }
        };

        // Percussion with the physical model. PercussionInstrument above is unchanged; MalletInstrument (tuned bars) keeps its own modal path.
        class PercussionModelInstrument : public PercussionInstrument {
        public:
            explicit PercussionModelInstrument(std::string n) : PercussionInstrument(std::move(n)) {
                recipe.perc.kind = TimbreRecipe::Perc::Kind::Perc;
                recipe.filter_cutoff = 16000.0; recipe.noise_mix = 0.0; recipe.noise_attack_burst = 0.0;
                recipe.nuance.vary = 1.0; recipe.nuance.ring_s = 3.0;
            }
        };

        class VocalInstrument : public ModeledInstrument {
        public:
            explicit VocalInstrument(std::string n) : ModeledInstrument(std::move(n)) {
                articulations = { Articulation::Sustain, Articulation::Legato, Articulation::Whisper,
                                Articulation::Breath, Articulation::Humming, Articulation::Staccato };
                recipe.osc1_shape = wauvio::osc::WaveShape::Sine;
                recipe.osc2_shape = wauvio::osc::WaveShape::Triangle;
                recipe.osc_mix = 0.25; recipe.detune_cents = 6.0;
                recipe.noise_mix = 0.025;
                recipe.envelope = wauvio::env::DAHDSR{0.0, 0.09, 0.0, 0.12, 0.8, 0.3};
                recipe.vibrato_rate_hz = 5.4; recipe.vibrato_depth_cents = 14.0; recipe.vibrato_delay_sec = 0.35;
                recipe.filter_cutoff = 3800.0; recipe.filter_q = 0.8;
                recipe.formant1_hz = 700.0;  recipe.formant1_gain_db = 6.0; recipe.formant1_q = 3.0;
                recipe.formant2_hz = 1200.0; recipe.formant2_gain_db = 4.0; recipe.formant2_q = 3.0;
                recipe.stereo_width = 0.3;
            }
        };

        // Vocal instruments with the voice model. VocalInstrument above is unchanged.
        class VocalModelInstrument : public VocalInstrument {
        public:
            explicit VocalModelInstrument(std::string n) : VocalInstrument(std::move(n)) {
                recipe.vocal.kind = TimbreRecipe::Vocal::Kind::Vocal;
                recipe.filter_cutoff = 16000.0; recipe.noise_mix = 0.0; recipe.noise_attack_burst = 0.0;
                auto& u = recipe.nuance; u.motion_db = 1.0; u.motion_hz = 4.0; u.vary = 0.8; u.carry = true;
            }
        };

        class SynthInstrument : public ModeledInstrument {
        public:
            explicit SynthInstrument(std::string n) : ModeledInstrument(std::move(n)) {
                articulations = { Articulation::Sustain, Articulation::Staccato };
                recipe.osc1_shape = wauvio::osc::WaveShape::BL_Sawtooth;
                recipe.osc2_shape = wauvio::osc::WaveShape::BL_Square;
                recipe.osc_mix = 0.45; recipe.detune_cents = 7.0;
                recipe.envelope = wauvio::env::DAHDSR{0.0, 0.01, 0.0, 0.15, 0.7, 0.2};
                recipe.filter_cutoff = 4000.0; recipe.filter_q = 1.0; recipe.filter_env_amount = 1500.0;
                recipe.stereo_width = 0.28;
            }
        };

        class GuitarInstrument : public PluckedStringInstrument {
        public:
            explicit GuitarInstrument(std::string n) : PluckedStringInstrument(std::move(n)) {}
        };

        // Plucked strings with the physical model (stiff-string partials, per-partial decay, pickup/body, amp chain).
        class PluckedModelInstrument : public GuitarInstrument {
        public:
            explicit PluckedModelInstrument(std::string n) : GuitarInstrument(std::move(n)) {
                recipe.plucked.kind = TimbreRecipe::Plucked::Kind::Plucked;
                recipe.filter_cutoff = 16000.0; recipe.noise_mix = 0.0; recipe.stereo_width = 0.2;
                recipe.art_filter_scale.clear(); recipe.noise_attack_burst = 0.0;
                auto& u = recipe.nuance; u.ripple_db = 3.0; u.ripple_hz = 85.0; u.vary = 1.0; u.ring_s = 1.2; u.damp_s = 0.12;
            }
        };

        class ExperimentalInstrument : public ModeledInstrument {
        public:
            explicit ExperimentalInstrument(std::string n) : ModeledInstrument(std::move(n)) {
                articulations = { Articulation::Sustain, Articulation::Tremolo, Articulation::Whisper };
                recipe.osc1_shape = wauvio::osc::WaveShape::Sine;
                recipe.osc2_shape = wauvio::osc::WaveShape::Triangle;
                recipe.osc_mix = 0.3;
                recipe.noise_mix = 0.06;
                recipe.envelope = wauvio::env::DAHDSR{0.0, 0.3, 0.0, 0.3, 0.6, 0.8};
                recipe.pitch_instability = 18.0;
                recipe.vibrato_rate_hz = 4.0; recipe.vibrato_depth_cents = 10.0; recipe.vibrato_delay_sec = 0.1;
                recipe.filter_cutoff = 3500.0; recipe.stereo_width = 0.35;
            }
        };

        class DrumKit {
        public:
            std::string name;

            explicit DrumKit(std::string kit_name) : name(std::move(kit_name)) {}
            virtual ~DrumKit() = default;

            void map(int midi_note, std::shared_ptr<Instrument> instr) {
                mapping_[midi_note] = std::move(instr);
            }

            bool has(int midi_note) const { return mapping_.find(midi_note) != mapping_.end(); }

            std::shared_ptr<Instrument> get(int midi_note) const {
                auto it = mapping_.find(midi_note);
                return it != mapping_.end() ? it->second : nullptr;
            }

            std::vector<int> mapped_notes() const {
                std::vector<int> out;
                out.reserve(mapping_.size());
                for (auto& kv : mapping_) out.push_back(kv.first);
                return out;
            }

            PlayedNote play(int midi_note, Dynamics dyn = Dynamics::mf, double duration = 0.4,
                            int sample_rate = 0, uint32_t take = 0, double expression = 1.0) const
            {
                auto it = mapping_.find(midi_note);
                if (it == mapping_.end() || !it->second)
                    return PlayedNote{ StereoBuffer(), sample_rate > 0 ? sample_rate : global_config().sample_rate };
                Note n(midi_note, duration, dyn, Articulation::Sustain);
                n.take = take;
                n.expression = expression;
                return it->second->play(n, sample_rate);
            }

            StereoBuffer render_pattern(const std::vector<std::pair<double,int>>& hits,
                                        double total_duration, Dynamics dyn = Dynamics::mf,
                                        int sample_rate = 0) const
            {
                if (sample_rate <= 0) sample_rate = global_config().sample_rate;
                StereoBuffer out = make_stereo(total_duration, sample_rate);
                uint32_t take = 0;
                for (auto& h : hits) {
                    PlayedNote pn = play(h.second, dyn, 0.4, sample_rate, ++take);
                    const size_t off = static_cast<size_t>(h.first * sample_rate);
                    for (size_t i = 0; i < pn.audio.size() && off + i < out.size(); ++i) {
                        out.L[off + i] += pn.audio.L[i];
                        out.R[off + i] += pn.audio.R[i];
                    }
                }
                return out;
            }

        protected:
            std::unordered_map<int, std::shared_ptr<Instrument>> mapping_;
        };

        /// Create an instrument or a drum kit as a pointer to its base class. Much lighter to compile than
        /// std::make_shared<T>(), which builds its own shared_ptr machinery for each of the 400+ classes.
        template <class T> InstrumentPtr new_instrument() { return InstrumentPtr(static_cast<Instrument*>(new T())); }
        template <class T> std::shared_ptr<DrumKit> new_drum_kit() { return std::shared_ptr<DrumKit>(static_cast<DrumKit*>(new T())); }
    }
}