#pragma once

#include "../core/core.hpp"
#include "../core/model_instruments.hpp"
#include "../core/instrument_registry.hpp"
#ifndef WAUVIO_NO_BUILTIN_INSTRUMENTS
#  include "../core/builtin_registry.hpp"
#endif
#include "../samples/sampler.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

namespace wauvio {
    namespace music {
        namespace winst {

            inline constexpr const char* WINST_EXT = ".winst";

            inline bool is_winst_path(const std::string& path) {
                const std::string ext = WINST_EXT;
                return path.size() > ext.size() &&
                       path.compare(path.size() - ext.size(), ext.size(), ext) == 0;
            }

            struct WinstPreset {
                std::string  id;
                std::string  name;
                std::string  family = "custom";
                std::string  author;
                std::string  description;
                std::string  extends_name;     ///< optional parent instrument name/id to inherit from
                float        gain = 1.0f;
                float        pan  = 0.0f;
                TimbreRecipe recipe;
                std::vector<Articulation> articulations;

                // Optional WAV sampler / loop slicer configuration (if `sample_path` is non-empty,
                // `instantiate()` creates a `SamplerInstrument` instead of `WinstInstrument`).
                std::string  sample_path;
                int          sample_root_midi       = 60;
                bool         sample_reverse         = false;
                double       sample_loop_start      = 0.0;
                double       sample_loop_end        = 0.0;
                std::string  sample_slice_mode      = "none"; ///< "none", "equal", "onsets"
                int          sample_slices          = 0;
                int          sample_slice_base_midi = 36;
            };

            /// Runtime instrument constructed from a WinstPreset.
            class WinstInstrument : public ModeledInstrument {
            public:
                explicit WinstInstrument(const WinstPreset& p)
                    : ModeledInstrument(p.name.empty() ? "Custom Instrument" : p.name)
                {
                    recipe = p.recipe;
                    gain   = p.gain;
                    pan    = p.pan;
                    if (!p.articulations.empty()) articulations = p.articulations;
                }
            };

            namespace detail {
                inline std::string trim(const std::string& s) {
                    const size_t a = s.find_first_not_of(" \t\r\n");
                    if (a == std::string::npos) return {};
                    const size_t b = s.find_last_not_of(" \t\r\n");
                    return s.substr(a, b - a + 1);
                }

                inline std::string lower_ascii(std::string s) {
                    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
                    return s;
                }

                inline std::string unquote(const std::string& s) {
                    std::string t = trim(s);
                    if (t.size() >= 2 && ((t.front() == '"' && t.back() == '"') || (t.front() == '\'' && t.back() == '\'')))
                        return t.substr(1, t.size() - 2);
                    return t;
                }

                inline std::string strip_comment(const std::string& line) {
                    bool in_q = false;
                    for (size_t i = 0; i < line.size(); ++i) {
                        if (line[i] == '"') { in_q = !in_q; continue; }
                        if (!in_q && (line[i] == '#' || (line[i] == '/' && i + 1 < line.size() && line[i + 1] == '/')))
                            return line.substr(0, i);
                    }
                    return line;
                }

                inline bool parse_bool(const std::string& v) {
                    const std::string l = lower_ascii(trim(v));
                    return l == "1" || l == "true" || l == "yes" || l == "on";
                }

                inline bool parse_wave(const std::string& raw, wauvio::osc::WaveShape& out) {
                    using W = wauvio::osc::WaveShape;
                    const std::string s = lower_ascii(trim(raw));
                    if (s == "sine")        { out = W::Sine; return true; }
                    if (s == "square")      { out = W::Square; return true; }
                    if (s == "saw" || s == "sawtooth") { out = W::Sawtooth; return true; }
                    if (s == "triangle" || s == "tri") { out = W::Triangle; return true; }
                    if (s == "pulse")       { out = W::Pulse; return true; }
                    if (s == "bl_saw" || s == "bl_sawtooth") { out = W::BL_Sawtooth; return true; }
                    if (s == "bl_square")   { out = W::BL_Square; return true; }
                    if (s == "bl_triangle" || s == "bl_tri") { out = W::BL_Triangle; return true; }
                    if (s == "bl_pulse")    { out = W::BL_Pulse; return true; }
                    return false;
                }

                inline const char* wave_name(wauvio::osc::WaveShape w) {
                    using W = wauvio::osc::WaveShape;
                    switch (w) {
                        case W::Sine:        return "sine";
                        case W::Square:      return "square";
                        case W::Sawtooth:    return "sawtooth";
                        case W::Triangle:    return "triangle";
                        case W::Pulse:       return "pulse";
                        case W::BL_Sawtooth: return "bl_sawtooth";
                        case W::BL_Square:   return "bl_square";
                        case W::BL_Triangle: return "bl_triangle";
                        case W::BL_Pulse:    return "bl_pulse";
                    }
                    return "bl_sawtooth";
                }

                inline bool parse_wind_kind(const std::string& raw, TimbreRecipe::Wind::Kind& out) {
                    using K = TimbreRecipe::Wind::Kind;
                    const std::string s = lower_ascii(trim(raw));
                    if (s == "none")       { out = K::None; return true; }
                    if (s == "airjet" || s == "air_jet")       { out = K::AirJet; return true; }
                    if (s == "singlereed" || s == "single_reed") { out = K::SingleReed; return true; }
                    if (s == "doublereed" || s == "double_reed") { out = K::DoubleReed; return true; }
                    if (s == "lipreed" || s == "lip_reed")     { out = K::LipReed; return true; }
                    return false;
                }

                inline const char* wind_kind_name(TimbreRecipe::Wind::Kind k) {
                    using K = TimbreRecipe::Wind::Kind;
                    switch (k) {
                        case K::AirJet:     return "air_jet";
                        case K::SingleReed: return "single_reed";
                        case K::DoubleReed: return "double_reed";
                        case K::LipReed:    return "lip_reed";
                        default:            return "none";
                    }
                }

                inline bool parse_res(const std::string& val, TimbreRecipe::Wind::Res& r) {
                    double hz = 0, db = 0, q = 2.0;
                    const int n = std::sscanf(val.c_str(), "%lf %lf %lf", &hz, &db, &q);
                    if (n < 2) return false;
                    r.hz = hz; r.gain_db = db; r.q = (n >= 3) ? q : 2.0;
                    return true;
                }
            } // namespace detail

            /// Extract a WinstPreset from any existing ModeledInstrument (for saving/tweaking as .winst).
            inline WinstPreset from_instrument(const ModeledInstrument& inst, const std::string& family = "custom") {
                WinstPreset p;
                p.name          = inst.name;
                p.id            = wauvio::instruments::registry_detail::camel_to_snake(inst.name);
                p.family        = family;
                p.gain          = inst.gain;
                p.pan           = inst.pan;
                p.recipe        = inst.recipe;
                p.articulations = inst.supported_articulations();
                return p;
            }

            /// Parse a `.winst` text preset. If `extends <name>` appears, inherits base recipe from `instruments::registry()`.
            inline bool parse(const std::string& text, WinstPreset& out, std::string* err = nullptr) {
                using namespace detail;
                out = WinstPreset{};

                std::istringstream in(text);
                std::string raw_line;
                int ln = 0;

                auto fail = [&](const std::string& msg) -> bool {
                    if (err) *err = "winst line " + std::to_string(ln) + ": " + msg;
                    return false;
                };

                while (std::getline(in, raw_line)) {
                    ++ln;
                    if (ln == 1 && raw_line.compare(0, 3, "\xEF\xBB\xBF") == 0) raw_line.erase(0, 3);
                    const std::string line = trim(strip_comment(raw_line));
                    if (line.empty()) continue;

                    std::string key, val;
                    const size_t eq = line.find('=');
                    const size_t sp = line.find_first_of(" \t");
                    if (eq != std::string::npos && (sp == std::string::npos || eq < sp)) {
                        key = lower_ascii(trim(line.substr(0, eq)));
                        val = trim(line.substr(eq + 1));
                    } else if (sp != std::string::npos) {
                        key = lower_ascii(trim(line.substr(0, sp)));
                        val = trim(line.substr(sp + 1));
                    } else {
                        key = lower_ascii(line);
                    }

                    auto& r = out.recipe;
                    try {
                        if (key == "name")        out.name = unquote(val);
                        else if (key == "id")     out.id = unquote(val);
                        else if (key == "family") out.family = unquote(val);
                        else if (key == "author") out.author = unquote(val);
                        else if (key == "description" || key == "desc") out.description = unquote(val);
                        else if (key == "extends" || key == "base") {
                            out.extends_name = unquote(val);
                            auto parent = wauvio::instruments::create_by_name(out.extends_name);
                            if (auto* mi = dynamic_cast<ModeledInstrument*>(parent.get())) {
                                out.recipe        = mi->recipe;
                                out.gain          = mi->gain;
                                out.pan           = mi->pan;
                                out.articulations = mi->supported_articulations();
                            } else if (!parent) {
                                return fail("unknown parent instrument '" + out.extends_name + "'");
                            }
                        }
                        else if (key == "gain") out.gain = std::stof(val);
                        else if (key == "pan")  out.pan  = std::clamp(std::stof(val), -1.0f, 1.0f);
                        else if (key == "sample" || key == "sample.wav" || key == "sample.path") out.sample_path = unquote(val);
                        else if (key == "sample.root_midi")       out.sample_root_midi       = std::clamp(std::stoi(val), 0, 127);
                        else if (key == "sample.reverse")         out.sample_reverse         = parse_bool(val);
                        else if (key == "sample.loop_start")      out.sample_loop_start      = std::stod(val);
                        else if (key == "sample.loop_end")        out.sample_loop_end        = std::stod(val);
                        else if (key == "sample.slice_mode")      out.sample_slice_mode      = lower_ascii(unquote(val));
                        else if (key == "sample.slices")          out.sample_slices          = std::stoi(val);
                        else if (key == "sample.slice_base_midi") out.sample_slice_base_midi = std::clamp(std::stoi(val), 0, 127);
                        else if (key == "model") {
                            const std::string m = lower_ascii(unquote(val));
                            if (m == "subtractive") {
                                r.wind.kind = TimbreRecipe::Wind::Kind::None;
                                r.bowed.kind = TimbreRecipe::Bowed::Kind::None;
                                r.plucked.kind = TimbreRecipe::Plucked::Kind::None;
                                r.organ.kind = TimbreRecipe::Organ::Kind::None;
                                r.perc.kind = TimbreRecipe::Perc::Kind::None;
                                r.vocal.kind = TimbreRecipe::Vocal::Kind::None;
                            } else if (m == "bowed")   r.bowed.kind   = TimbreRecipe::Bowed::Kind::Bowed;
                            else if (m == "plucked")   r.plucked.kind = TimbreRecipe::Plucked::Kind::Plucked;
                            else if (m == "organ")     r.organ.kind   = TimbreRecipe::Organ::Kind::Organ;
                            else if (m == "perc")      r.perc.kind    = TimbreRecipe::Perc::Kind::Perc;
                            else if (m == "vocal")     r.vocal.kind   = TimbreRecipe::Vocal::Kind::Vocal;
                            else if (!parse_wind_kind(m, r.wind.kind)) return fail("unknown model '" + val + "'");
                        }
                        // Core subtractive/FM/filter/vibrato fields
                        else if (key == "osc1_shape") { if (!parse_wave(val, r.osc1_shape)) return fail("bad osc1_shape"); }
                        else if (key == "osc2_shape") { if (!parse_wave(val, r.osc2_shape)) return fail("bad osc2_shape"); }
                        else if (key == "osc2_ratio") r.osc2_ratio = std::stod(val);
                        else if (key == "osc_mix")    r.osc_mix    = std::stod(val);
                        else if (key == "detune_cents") r.detune_cents = std::stod(val);
                        else if (key == "use_fm")     r.use_fm     = parse_bool(val);
                        else if (key == "fm_ratio")   r.fm_ratio   = std::stod(val);
                        else if (key == "fm_index")   r.fm_index   = std::stod(val);
                        else if (key == "noise_mix")  r.noise_mix  = std::stod(val);
                        else if (key == "noise_attack_burst") r.noise_attack_burst = std::stod(val);
                        else if (key == "pink_noise") r.pink_noise = parse_bool(val);
                        else if (key == "percussive") r.percussive = parse_bool(val);
                        else if (key == "envelope" || key == "dahdsr") {
                            double d=0, a=0.015, h=0, dc=0.12, s=0.72, rel=0.18;
                            const int c = std::sscanf(val.c_str(), "%lf %lf %lf %lf %lf %lf", &d, &a, &h, &dc, &s, &rel);
                            if (c == 4) r.envelope = wauvio::env::DAHDSR{0.0, d, 0.0, a, h, dc}; // ADSR shorthand
                            else if (c == 6) r.envelope = wauvio::env::DAHDSR{d, a, h, dc, s, rel};
                            else return fail("envelope expects 4 (A D S R) or 6 (D A H D S R) numbers");
                        }
                        else if (key == "filter_cutoff")     r.filter_cutoff     = std::stod(val);
                        else if (key == "filter_q")          r.filter_q          = std::stod(val);
                        else if (key == "filter_env")        r.filter_env        = parse_bool(val);
                        else if (key == "filter_env_amount") r.filter_env_amount = std::stod(val);
                        else if (key == "vibrato_rate_hz")     r.vibrato_rate_hz     = std::stod(val);
                        else if (key == "vibrato_depth_cents") r.vibrato_depth_cents = std::stod(val);
                        else if (key == "vibrato_delay_sec")   r.vibrato_delay_sec   = std::stod(val);
                        else if (key == "pitch_attack_cents")  r.pitch_attack_cents  = std::stod(val);
                        else if (key == "pitch_attack_time")   r.pitch_attack_time   = std::stod(val);
                        else if (key == "fixed_pitch_hz")      r.fixed_pitch_hz      = std::stod(val);
                        else if (key == "pitch_instability")   r.pitch_instability   = std::stod(val);
                        else if (key == "formant1") {
                            double hz=0, db=0, q=3.0;
                            if (std::sscanf(val.c_str(), "%lf %lf %lf", &hz, &db, &q) >= 2) { r.formant1_hz=hz; r.formant1_gain_db=db; r.formant1_q=q; }
                        }
                        else if (key == "formant2") {
                            double hz=0, db=0, q=3.0;
                            if (std::sscanf(val.c_str(), "%lf %lf %lf", &hz, &db, &q) >= 2) { r.formant2_hz=hz; r.formant2_gain_db=db; r.formant2_q=q; }
                        }
                        else if (key == "stereo_width") r.stereo_width = std::stod(val);
                        else if (key == "recipe_gain")  r.gain         = std::stod(val);
                        else if (key == "mode") {
                            double ratio=1, amp=1, t60=1;
                            if (std::sscanf(val.c_str(), "%lf %lf %lf", &ratio, &amp, &t60) == 3)
                                r.modes.push_back({ratio, amp, t60});
                        }
                        // Wind physical model
                        else if (key == "wind.kind")          { if (!parse_wind_kind(val, r.wind.kind)) return fail("bad wind.kind"); }
                        else if (key == "wind.tilt_soft")     r.wind.tilt_soft = std::stod(val);
                        else if (key == "wind.tilt_loud")     r.wind.tilt_loud = std::stod(val);
                        else if (key == "wind.g_soft")        r.wind.g_soft = std::stod(val);
                        else if (key == "wind.g_loud")        r.wind.g_loud = std::stod(val);
                        else if (key == "wind.cutoff_hz")     r.wind.cutoff_hz = std::stod(val);
                        else if (key == "wind.bell_hz")       r.wind.bell_hz = std::stod(val);
                        else if (key == "wind.bell_depth")    r.wind.bell_depth = std::stod(val);
                        else if (key == "wind.breath_db")     r.wind.breath_db = std::stod(val);
                        else if (key == "wind.attack_ms")     r.wind.attack_ms = std::stod(val);
                        else if (key == "wind.release_ms")    r.wind.release_ms = std::stod(val);
                        else if (key == "wind.scoop_cents")   r.wind.scoop_cents = std::stod(val);
                        else if (key == "wind.vib_depth_cents") r.wind.vib_depth_cents = std::stod(val);
                        else if (key == "wind.vib_rate_hz")   r.wind.vib_rate_hz = std::stod(val);
                        else if (key == "wind.ensemble_voices") r.wind.ensemble_voices = std::stoi(val);
                        else if (key == "wind.ensemble_cents")  r.wind.ensemble_cents = std::stod(val);
                        else if (key == "wind.level")         r.wind.level = std::stod(val);
                        else if (key.rfind("wind.res", 0) == 0 && key.size() == 9) {
                            const int idx = key[8] - '0';
                            if (idx >= 0 && idx < 4) parse_res(val, r.wind.res[idx]);
                        }
                        // Bowed physical model
                        else if (key == "bowed.enabled")      r.bowed.kind = parse_bool(val) ? TimbreRecipe::Bowed::Kind::Bowed : TimbreRecipe::Bowed::Kind::None;
                        else if (key == "bowed.tilt_soft")    r.bowed.tilt_soft = std::stod(val);
                        else if (key == "bowed.tilt_loud")    r.bowed.tilt_loud = std::stod(val);
                        else if (key == "bowed.bow_pos")      r.bowed.bow_pos = std::stod(val);
                        else if (key == "bowed.cutoff_hz")    r.bowed.cutoff_hz = std::stod(val);
                        else if (key == "bowed.bow_noise_db") r.bowed.bow_noise_db = std::stod(val);
                        else if (key == "bowed.attack_ms")    r.bowed.attack_ms = std::stod(val);
                        else if (key == "bowed.release_ms")   r.bowed.release_ms = std::stod(val);
                        else if (key == "bowed.vib_depth_cents") r.bowed.vib_depth_cents = std::stod(val);
                        else if (key == "bowed.vib_rate_hz")  r.bowed.vib_rate_hz = std::stod(val);
                        else if (key == "bowed.ensemble_voices") r.bowed.ensemble_voices = std::stoi(val);
                        else if (key == "bowed.ensemble_cents")  r.bowed.ensemble_cents = std::stod(val);
                        else if (key == "bowed.level")        r.bowed.level = std::stod(val);
                        // Plucked physical model
                        else if (key == "plucked.enabled")    r.plucked.kind = parse_bool(val) ? TimbreRecipe::Plucked::Kind::Plucked : TimbreRecipe::Plucked::Kind::None;
                        else if (key == "plucked.inharm_b")   r.plucked.inharm_B = std::stod(val);
                        else if (key == "plucked.tau_s")      r.plucked.tau_s = std::stod(val);
                        else if (key == "plucked.hf_damp")    r.plucked.hf_damp = std::stod(val);
                        else if (key == "plucked.pluck_pos")  r.plucked.pluck_pos = std::stod(val);
                        else if (key == "plucked.pickup_pos") r.plucked.pickup_pos = std::stod(val);
                        else if (key == "plucked.pickup_asym")r.plucked.pickup_asym = std::stod(val);
                        else if (key == "plucked.pickup_bark")r.plucked.pickup_bark = std::stod(val);
                        else if (key == "plucked.pickup_offset") r.plucked.pickup_offset = std::stod(val);
                        else if (key == "plucked.pickup_bark_oct") r.plucked.pickup_bark_oct = std::stod(val);
                        else if (key == "plucked.struck")     r.plucked.struck = parse_bool(val);
                        else if (key == "plucked.cutoff_hz")  r.plucked.cutoff_hz = std::stod(val);
                        else if (key == "plucked.drive")      r.plucked.drive = std::stod(val);
                        else if (key == "plucked.attack_ms")  r.plucked.attack_ms = std::stod(val);
                        else if (key == "plucked.level")      r.plucked.level = std::stod(val);
                        // Organ physical model
                        else if (key == "organ.enabled")      r.organ.kind = parse_bool(val) ? TimbreRecipe::Organ::Kind::Organ : TimbreRecipe::Organ::Kind::None;
                        else if (key == "organ.cutoff_hz")    r.organ.cutoff_hz = std::stod(val);
                        else if (key == "organ.attack_ms")    r.organ.attack_ms = std::stod(val);
                        else if (key == "organ.release_ms")   r.organ.release_ms = std::stod(val);
                        else if (key == "organ.leslie_rate_hz") r.organ.leslie_rate_hz = std::stod(val);
                        else if (key == "organ.leslie_cents") r.organ.leslie_cents = std::stod(val);
                        else if (key == "organ.level")        r.organ.level = std::stod(val);
                        // Vocal physical model
                        else if (key == "vocal.enabled")      r.vocal.kind = parse_bool(val) ? TimbreRecipe::Vocal::Kind::Vocal : TimbreRecipe::Vocal::Kind::None;
                        else if (key == "vocal.formant_scale")r.vocal.formant_scale = std::stod(val);
                        else if (key == "vocal.breath_db")    r.vocal.breath_db = std::stod(val);
                        else if (key == "vocal.vib_depth_cents") r.vocal.vib_depth_cents = std::stod(val);
                        else if (key == "vocal.ensemble_voices") r.vocal.ensemble_voices = std::stoi(val);
                        else if (key == "vocal.level")        r.vocal.level = std::stod(val);
                    } catch (...) {
                        return fail("invalid value '" + val + "' for '" + key + "'");
                    }
                }

                if (out.name.empty() && !out.id.empty()) out.name = out.id;
                if (out.id.empty() && !out.name.empty()) out.id = wauvio::instruments::registry_detail::camel_to_snake(out.name);
                if (out.name.empty()) return fail("winst preset requires a 'name' or 'id'");
                return true;
            }

            inline bool load(const std::string& path, WinstPreset& out, std::string* err = nullptr) {
                std::ifstream f(path);
                if (!f) { if (err) *err = "cannot open '" + path + "'"; return false; }
                std::ostringstream ss;
                ss << f.rdbuf();
                return parse(ss.str(), out, err);
            }

            /// Serialize a WinstPreset to human-readable `.winst` text.
            inline std::string to_text(const WinstPreset& p) {
                using namespace detail;
                std::ostringstream o;
                o << "# Wauvio Instrument Preset (.winst)\n";
                o << "name \"" << p.name << "\"\n";
                if (!p.id.empty())          o << "id " << p.id << "\n";
                if (!p.family.empty())      o << "family " << p.family << "\n";
                if (!p.author.empty())      o << "author \"" << p.author << "\"\n";
                if (!p.description.empty()) o << "description \"" << p.description << "\"\n";
                if (!p.extends_name.empty()) o << "extends " << p.extends_name << "\n";
                o << "gain " << p.gain << "\n";
                if (p.pan != 0.0f) o << "pan " << p.pan << "\n";

                const auto& r = p.recipe;
                o << "\n# Core synthesis\n";
                o << "osc1_shape " << wave_name(r.osc1_shape) << "\n";
                o << "osc2_shape " << wave_name(r.osc2_shape) << "\n";
                o << "osc2_ratio " << r.osc2_ratio << "\n";
                o << "osc_mix " << r.osc_mix << "\n";
                o << "detune_cents " << r.detune_cents << "\n";
                if (r.use_fm) {
                    o << "use_fm true\n";
                    o << "fm_ratio " << r.fm_ratio << "\n";
                    o << "fm_index " << r.fm_index << "\n";
                }
                if (r.noise_mix > 0.0) o << "noise_mix " << r.noise_mix << "\n";
                if (r.percussive) o << "percussive true\n";
                o << "envelope " << r.envelope.pre_delay << " " << r.envelope.attack << " " << r.envelope.hold
                  << " " << r.envelope.decay << " " << r.envelope.sustain << " " << r.envelope.release << "\n";
                o << "filter_cutoff " << r.filter_cutoff << "\n";
                o << "filter_q " << r.filter_q << "\n";
                o << "filter_env " << (r.filter_env ? "true" : "false") << "\n";
                if (r.filter_env_amount != 0.0) o << "filter_env_amount " << r.filter_env_amount << "\n";
                if (r.vibrato_depth_cents != 0.0) {
                    o << "vibrato_rate_hz " << r.vibrato_rate_hz << "\n";
                    o << "vibrato_depth_cents " << r.vibrato_depth_cents << "\n";
                    o << "vibrato_delay_sec " << r.vibrato_delay_sec << "\n";
                }
                o << "stereo_width " << r.stereo_width << "\n";
                o << "recipe_gain " << r.gain << "\n";
                for (const auto& m : r.modes) o << "mode " << m.ratio << " " << m.amp << " " << m.t60 << "\n";

                if (r.wind.kind != TimbreRecipe::Wind::Kind::None) {
                    o << "\n# Wind model\n";
                    o << "wind.kind " << wind_kind_name(r.wind.kind) << "\n";
                    o << "wind.tilt_soft " << r.wind.tilt_soft << "\n";
                    o << "wind.tilt_loud " << r.wind.tilt_loud << "\n";
                    o << "wind.g_soft " << r.wind.g_soft << "\n";
                    o << "wind.g_loud " << r.wind.g_loud << "\n";
                    o << "wind.cutoff_hz " << r.wind.cutoff_hz << "\n";
                    o << "wind.bell_hz " << r.wind.bell_hz << "\n";
                    o << "wind.breath_db " << r.wind.breath_db << "\n";
                    o << "wind.attack_ms " << r.wind.attack_ms << "\n";
                    o << "wind.release_ms " << r.wind.release_ms << "\n";
                    o << "wind.level " << r.wind.level << "\n";
                }
                if (r.bowed.kind != TimbreRecipe::Bowed::Kind::None) {
                    o << "\n# Bowed model\n";
                    o << "bowed.enabled true\n";
                    o << "bowed.tilt_soft " << r.bowed.tilt_soft << "\n";
                    o << "bowed.tilt_loud " << r.bowed.tilt_loud << "\n";
                    o << "bowed.bow_pos " << r.bowed.bow_pos << "\n";
                    o << "bowed.cutoff_hz " << r.bowed.cutoff_hz << "\n";
                    o << "bowed.attack_ms " << r.bowed.attack_ms << "\n";
                    o << "bowed.release_ms " << r.bowed.release_ms << "\n";
                    o << "bowed.level " << r.bowed.level << "\n";
                }
                if (r.plucked.kind != TimbreRecipe::Plucked::Kind::None) {
                    o << "\n# Plucked model\n";
                    o << "plucked.enabled true\n";
                    o << "plucked.inharm_b " << r.plucked.inharm_B << "\n";
                    o << "plucked.tau_s " << r.plucked.tau_s << "\n";
                    o << "plucked.hf_damp " << r.plucked.hf_damp << "\n";
                    o << "plucked.pluck_pos " << r.plucked.pluck_pos << "\n";
                    o << "plucked.pickup_pos " << r.plucked.pickup_pos << "\n";
                    o << "plucked.pickup_asym " << r.plucked.pickup_asym << "\n";
                    if (r.plucked.pickup_bark > 0.0) o << "plucked.pickup_bark " << r.plucked.pickup_bark << "\nplucked.pickup_offset " << r.plucked.pickup_offset << "\nplucked.pickup_bark_oct " << r.plucked.pickup_bark_oct << "\n";
                    if (r.plucked.struck) o << "plucked.struck true\n";
                    o << "plucked.cutoff_hz " << r.plucked.cutoff_hz << "\n";
                    o << "plucked.drive " << r.plucked.drive << "\n";
                    o << "plucked.level " << r.plucked.level << "\n";
                }
                if (r.organ.kind != TimbreRecipe::Organ::Kind::None) {
                    o << "\n# Organ model\n";
                    o << "organ.enabled true\n";
                    o << "organ.cutoff_hz " << r.organ.cutoff_hz << "\n";
                    o << "organ.attack_ms " << r.organ.attack_ms << "\n";
                    o << "organ.release_ms " << r.organ.release_ms << "\n";
                    o << "organ.level " << r.organ.level << "\n";
                }
                if (r.vocal.kind != TimbreRecipe::Vocal::Kind::None) {
                    o << "\n# Vocal model\n";
                    o << "vocal.enabled true\n";
                    o << "vocal.formant_scale " << r.vocal.formant_scale << "\n";
                    o << "vocal.breath_db " << r.vocal.breath_db << "\n";
                    o << "vocal.level " << r.vocal.level << "\n";
                }
                if (!p.sample_path.empty()) {
                    o << "\n# WAV Sampler / Loop Slicer\n";
                    o << "sample.wav \"" << p.sample_path << "\"\n";
                    o << "sample.root_midi " << p.sample_root_midi << "\n";
                    if (p.sample_reverse) o << "sample.reverse true\n";
                    if (p.sample_loop_end > p.sample_loop_start) {
                        o << "sample.loop_start " << p.sample_loop_start << "\n";
                        o << "sample.loop_end " << p.sample_loop_end << "\n";
                    }
                    if (p.sample_slice_mode != "none" && !p.sample_slice_mode.empty()) {
                        o << "sample.slice_mode " << p.sample_slice_mode << "\n";
                        if (p.sample_slices > 0) o << "sample.slices " << p.sample_slices << "\n";
                        o << "sample.slice_base_midi " << p.sample_slice_base_midi << "\n";
                    }
                }
                return o.str();
            }

            inline bool save(const std::string& path, const WinstPreset& p) {
                std::ofstream f(path);
                if (!f) return false;
                f << to_text(p);
                return static_cast<bool>(f);
            }

            inline InstrumentPtr instantiate(const WinstPreset& p) {
                if (!p.sample_path.empty()) {
                    auto smp = std::make_shared<SamplerInstrument>(
                        SamplerInstrument::from_wav(p.sample_path, p.sample_root_midi, p.name.empty() ? p.id : p.name));
                    smp->gain = p.gain;
                    smp->pan  = p.pan;
                    smp->set_envelope(p.recipe.envelope.attack, p.recipe.envelope.decay,
                                      p.recipe.envelope.sustain, p.recipe.envelope.release);
                    if (p.recipe.filter_cutoff < 19500.0) {
                        smp->set_filter(p.recipe.filter_cutoff, p.recipe.filter_q);
                    }
                    if (p.sample_loop_end > p.sample_loop_start) {
                        smp->set_loop(p.sample_loop_start, p.sample_loop_end, LoopMode::Forward);
                    }
                    if (p.sample_reverse) smp->reverse();
                    if (p.sample_slice_mode == "equal" && p.sample_slices > 0) {
                        smp->slice_equal(p.sample_slices, p.sample_slice_base_midi);
                    } else if (p.sample_slice_mode == "onsets" || p.sample_slice_mode == "auto") {
                        smp->slice_by_onsets(p.sample_slice_base_midi, {}, p.sample_slices > 0 ? static_cast<size_t>(p.sample_slices) : 64);
                    }
                    return smp;
                }
                return std::make_shared<WinstInstrument>(p);
            }

            /// Load a `.winst` file and register it in the global `wauvio::instruments::registry()`.
            inline bool register_file(const std::string& path, std::string* err = nullptr) {
                WinstPreset p;
                if (!load(path, p, err)) return false;
                wauvio::instruments::InstrumentEntry e;
                e.id           = p.id;
                e.class_name   = p.id;
                e.display_name = p.name;
                e.family       = p.family;
                e.base_type    = p.sample_path.empty() ? "Winst" : "Sampler";
                e.is_builtin   = false;
                e.factory      = [p]() -> InstrumentPtr { return instantiate(p); };
                wauvio::instruments::registry().register_instrument(std::move(e));
                return true;
            }

            /// Recursively scan a folder and register every `.winst` file found.
            inline size_t register_directory(const std::string& dir_path) {
                namespace fs = std::filesystem;
                if (!fs::exists(dir_path)) return 0;
                size_t count = 0;
                for (const auto& entry : fs::recursive_directory_iterator(dir_path)) {
                    if (entry.is_regular_file() && is_winst_path(entry.path().string())) {
                        if (register_file(entry.path().string())) ++count;
                    }
                }
                return count;
            }

        } // namespace winst
    } // namespace music
} // namespace wauvio
