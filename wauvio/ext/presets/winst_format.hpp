#pragma once

#include "../core/core.hpp"
#include "../core/model_instruments.hpp"
#include "../core/instrument_registry.hpp"
#ifndef WAUVIO_NO_BUILTIN_INSTRUMENTS
#  include "../core/builtin_registry.hpp"
#endif
#include "../samples/sampler.hpp"
#include "winst_fields.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <unordered_map>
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
                std::vector<std::string> tags;  ///< words to find it by, e.g. piano, warm, soft
                std::vector<std::string> unknown_keys; ///< lines parse() skipped because no such setting exists (usually a typo)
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

                inline std::vector<std::string> split_list(const std::string& s) {
                    std::vector<std::string> out;
                    std::istringstream in(s);
                    for (std::string item; std::getline(in, item, ',');) if (item = trim(item); !item.empty()) out.push_back(item);
                    return out;
                }

                inline bool parse_articulation(const std::string& raw, Articulation& out) {
                    for (int i = 0; i <= static_cast<int>(Articulation::Humming); ++i)
                        if (lower_ascii(to_string(static_cast<Articulation>(i))) == lower_ascii(raw)) { out = static_cast<Articulation>(i); return true; }
                    return false;
                }

                /// The numbers at the start of a line; yes/no words count as 1 and 0. Throws if there are none.
                inline std::vector<double> parse_numbers(const std::string& val) {
                    std::vector<double> v;
                    std::istringstream in(val);
                    for (std::string w; in >> w;) {
                        const std::string l = lower_ascii(w);
                        if (l == "true" || l == "yes" || l == "on") { v.push_back(1.0); continue; }
                        if (l == "false" || l == "no" || l == "off") { v.push_back(0.0); continue; }
                        try { v.push_back(std::stod(w)); } catch (...) { if (v.empty()) throw; break; }
                        if (!std::isfinite(v.back())) throw std::invalid_argument(w);
                    }
                    if (v.empty()) throw std::invalid_argument(val);
                    return v;
                }

                /// Puts a line's numbers into `now`: op '=' sets, '*' multiplies, '+' adds. Numbers the line leaves out stay as they are.
                inline void apply_numbers(FieldValue& now, const std::string& val, char op) {
                    const auto given = parse_numbers(val);
                    if (op == '=' && given.size() < now.needed) throw std::invalid_argument(val);
                    for (size_t i = 0; i < std::min(given.size(), now.v.size()); ++i) now.v[i] = op == '*' ? now.v[i] * given[i] : op == '+' ? now.v[i] + given[i] : given[i];
                }

                /// Keys of earlier versions, or shorter ones, and the field they stand for.
                inline std::string field_alias(const std::string& key) {
                    for (const auto& [from, to] : { std::pair<const char*, const char*>{ "organ.stop", "organ.stops" }, { "plucked.mode", "plucked.modes" }, { "perc.mode", "perc.modes" } }) {
                        const std::string f = from;
                        if (key.size() > f.size() && key.compare(0, f.size(), f) == 0 && std::isdigit(static_cast<unsigned char>(key[f.size()]))) return to + key.substr(f.size());
                    }
                    return key;
                }

                /// Sets the recipe field called `key`. False if there is none.
                inline bool assign_field(TimbreRecipe& r, const std::string& key, const std::string& val, char op) {
                    static const auto positions = [] {
                        std::unordered_map<std::string, size_t> m;
                        const TimbreRecipe plain;
                        each_field(plain, [&](const char* group, const char* name, int index, const auto&) { m.emplace(field_key(group, name, index), m.size()); });
                        return m;
                    }();
                    const auto wanted = positions.find(field_alias(key));
                    if (wanted == positions.end()) return false;
                    size_t n = 0;
                    each_field(r, [&](const char*, const char*, int, auto& field) {
                        if (n++ != wanted->second) return;
                        FieldValue v = op == '=' ? get_field(std::decay_t<decltype(field)>{}) : get_field(field);
                        apply_numbers(v, val, op);
                        set_field(field, v.v);
                    });
                    return true;
                }

                inline constexpr const char* MOD_SOURCES[] = { "velocity", "mod_wheel", "aftertouch", "expression", "key_position", "lfo1", "lfo2", "envelope1" };
                inline constexpr const char* MOD_TARGETS[] = { "pitch", "filter_cutoff", "volume", "vibrato_depth", "tremolo_depth", "pan" };

                inline bool parse_mod_route(const std::string& val, ModRoute& out) {
                    std::istringstream in(lower_ascii(val));
                    std::string from, to;
                    if (!(in >> from >> to >> out.amount)) return false;
                    int s = -1, t = -1;
                    for (int i = 0; i < 8; ++i) if (from == MOD_SOURCES[i]) s = i;
                    for (int i = 0; i < 6; ++i) if (to == MOD_TARGETS[i]) t = i;
                    if (s < 0 || t < 0) return false;
                    out.source = static_cast<ModSource>(s); out.target = static_cast<ModTarget>(t);
                    return true;
                }

                /// The four per-articulation tables of a recipe and their .winst keys.
                template <class Recipe, class Fn>
                void each_articulation_table(Recipe& r, Fn&& fn) {
                    fn("art_decay_scale", r.art_decay_scale); fn("art_noise_boost", r.art_noise_boost);
                    fn("art_pitch_shift", r.art_pitch_shift); fn("art_filter_scale", r.art_filter_scale);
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
                    // `key *= 1.2` and `key += 3` change what the parent instrument has; `key = 5` is the same as `key 5`
                    char op = '=';
                    if (key.size() > 1 && (key.back() == '*' || key.back() == '+')) { op = key.back(); key = trim(key.substr(0, key.size() - 1)); }
                    else if (val.size() > 1 && (val[0] == '*' || val[0] == '+') && val[1] == '=') { op = val[0]; val = trim(val.substr(2)); }
                    else if (!val.empty() && val[0] == '=') val = trim(val.substr(1));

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
                        else if (key == "tags") out.tags = split_list(lower_ascii(val));
                        else if (key == "gain") {
                            const float g = std::stof(val);
                            out.gain = op == '*' ? out.gain * g : op == '+' ? out.gain + g : g;
                        }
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
                        else if (key == "envelope" || key == "dahdsr") {
                            auto& e = r.envelope;
                            if (op == '=') {
                                const auto v = parse_numbers(val);
                                if (v.size() == 4) e = wauvio::env::DAHDSR{ 0.0, v[0], 0.0, v[1], v[2], v[3] };   // ADSR shorthand
                                else if (v.size() == 6) e = wauvio::env::DAHDSR{ v[0], v[1], v[2], v[3], v[4], v[5] };
                                else return fail("envelope expects 4 (A D S R) or 6 (D A H D S R) numbers");
                            } else {
                                FieldValue v{ { e.pre_delay, e.attack, e.hold, e.decay, e.sustain, e.release } };
                                apply_numbers(v, val, op);
                                e = wauvio::env::DAHDSR{ v.v[0], v.v[1], v.v[2], v.v[3], v.v[4], v.v[5] };
                            }
                        }
                        else if (key == "formant1" || key == "formant2") {
                            const bool first = key == "formant1";
                            FieldValue v{ { first ? r.formant1_hz : r.formant2_hz, first ? r.formant1_gain_db : r.formant2_gain_db, op == '=' ? 3.0 : first ? r.formant1_q : r.formant2_q }, 2 };
                            apply_numbers(v, val, op);
                            (first ? r.formant1_hz : r.formant2_hz) = v.v[0];
                            (first ? r.formant1_gain_db : r.formant2_gain_db) = v.v[1];
                            (first ? r.formant1_q : r.formant2_q) = v.v[2];
                        }
                        else if (key == "modes" && lower_ascii(val) == "none") r.modes.clear();      // drop the parent's before adding others
                        else if (key == "mode") {
                            const auto v = parse_numbers(val);
                            if (v.size() != 3) return fail("mode expects ratio, level and decay time");
                            r.modes.push_back({ v[0], v[1], v[2] });
                        }
                        else if (key == "modulation" && lower_ascii(val) == "none") r.modulation.clear();
                        else if (key == "modulation") {
                            ModRoute route;
                            if (!parse_mod_route(val, route)) return fail("modulation expects a source, a target and an amount, e.g. velocity filter_cutoff 0.5");
                            r.modulation.push_back(route);
                        }
                        else if (key == "articulations") {
                            out.articulations.clear();
                            for (const auto& word : split_list(val)) {
                                Articulation a;
                                if (!parse_articulation(word, a)) return fail("unknown articulation '" + word + "'");
                                out.articulations.push_back(a);
                            }
                        }
                        else if (key.rfind("art_", 0) == 0) {
                            bool known = false;
                            std::string problem;
                            each_articulation_table(r, [&](const char* name, std::map<Articulation, double>& table) {
                                if (key != name) return;
                                known = true;
                                if (lower_ascii(val) == "none") { table.clear(); return; }
                                std::istringstream words(val);
                                std::string word; double x = 0.0; Articulation a;
                                if (!(words >> word >> x) || !parse_articulation(word, a)) problem = key + " expects an articulation and a number";
                                else table[a] = x;
                            });
                            if (!problem.empty()) return fail(problem);
                            if (!known) out.unknown_keys.push_back(key);
                        }
                        else if (key == "wind.kind")          { if (!parse_wind_kind(val, r.wind.kind)) return fail("bad wind.kind"); }
                        else if (key == "bowed.enabled")      r.bowed.kind = parse_bool(val) ? TimbreRecipe::Bowed::Kind::Bowed : TimbreRecipe::Bowed::Kind::None;
                        else if (key == "plucked.enabled")    r.plucked.kind = parse_bool(val) ? TimbreRecipe::Plucked::Kind::Plucked : TimbreRecipe::Plucked::Kind::None;
                        else if (key == "organ.enabled")      r.organ.kind = parse_bool(val) ? TimbreRecipe::Organ::Kind::Organ : TimbreRecipe::Organ::Kind::None;
                        else if (key == "perc.enabled")       r.perc.kind = parse_bool(val) ? TimbreRecipe::Perc::Kind::Perc : TimbreRecipe::Perc::Kind::None;
                        else if (key == "vocal.enabled")      r.vocal.kind = parse_bool(val) ? TimbreRecipe::Vocal::Kind::Vocal : TimbreRecipe::Vocal::Kind::None;
                        else if (!assign_field(r, key, val, op)) out.unknown_keys.push_back(key);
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
                if (!p.tags.empty()) {
                    o << "tags ";
                    for (size_t i = 0; i < p.tags.size(); ++i) o << (i ? ", " : "") << p.tags[i];
                    o << "\n";
                }
                // Only what differs from the parent is written, or from a plain recipe if there is none
                TimbreRecipe base;
                std::vector<Articulation> base_articulations;
                if (!p.extends_name.empty()) {
                    o << "extends " << p.extends_name << "\n";
                    const auto parent = wauvio::instruments::create_by_name(p.extends_name);
                    if (const auto* mi = dynamic_cast<const ModeledInstrument*>(parent.get())) { base = mi->recipe; base_articulations = mi->supported_articulations(); }
                }
                o << "gain " << p.gain << "\n";
                if (p.pan != 0.0f || !p.extends_name.empty()) o << "pan " << p.pan << "\n";
                o << std::setprecision(10);

                const auto& r = p.recipe;
                if (!p.articulations.empty() && p.articulations != base_articulations) {
                    o << "articulations ";
                    for (size_t i = 0; i < p.articulations.size(); ++i) o << (i ? ", " : "") << lower_ascii(to_string(p.articulations[i]));
                    o << "\n";
                }
                const auto& e = r.envelope; const auto& be = base.envelope;
                if (r.osc1_shape != base.osc1_shape) o << "osc1_shape " << wave_name(r.osc1_shape) << "\n";
                if (r.osc2_shape != base.osc2_shape) o << "osc2_shape " << wave_name(r.osc2_shape) << "\n";
                if (e.pre_delay != be.pre_delay || e.attack != be.attack || e.hold != be.hold || e.decay != be.decay || e.sustain != be.sustain || e.release != be.release)
                    o << "envelope " << e.pre_delay << " " << e.attack << " " << e.hold << " " << e.decay << " " << e.sustain << " " << e.release << "\n";
                if (!std::equal(r.modes.begin(), r.modes.end(), base.modes.begin(), base.modes.end(), [](const auto& x, const auto& y) { return x.ratio == y.ratio && x.amp == y.amp && x.t60 == y.t60; })) {
                    if (!base.modes.empty()) o << "modes none\n";
                    for (const auto& m : r.modes) o << "mode " << m.ratio << " " << m.amp << " " << m.t60 << "\n";
                }
                if (!std::equal(r.modulation.begin(), r.modulation.end(), base.modulation.begin(), base.modulation.end(), [](const auto& x, const auto& y) { return x.source == y.source && x.target == y.target && x.amount == y.amount; })) {
                    if (!base.modulation.empty()) o << "modulation none\n";
                    for (const auto& m : r.modulation) o << "modulation " << MOD_SOURCES[static_cast<int>(m.source)] << " " << MOD_TARGETS[static_cast<int>(m.target)] << " " << m.amount << "\n";
                }
                std::vector<std::map<Articulation, double>> base_tables;
                each_articulation_table(base, [&](const char*, const std::map<Articulation, double>& table) { base_tables.push_back(table); });
                size_t at = 0;
                each_articulation_table(r, [&](const char* name, const std::map<Articulation, double>& table) {
                    const auto& before = base_tables[at++];
                    if (table == before) return;
                    if (!before.empty()) o << name << " none\n";
                    for (const auto& [art, x] : table) o << name << " " << lower_ascii(to_string(art)) << " " << x << "\n";
                });

                if (r.wind.kind != base.wind.kind) o << "wind.kind " << wind_kind_name(r.wind.kind) << "\n";
                const auto enabled = [&](const char* key, auto now, auto before) { if (now != before) o << key << ".enabled " << (now != decltype(now)::None ? "true" : "false") << "\n"; };
                enabled("bowed", r.bowed.kind, base.bowed.kind); enabled("plucked", r.plucked.kind, base.plucked.kind);
                enabled("organ", r.organ.kind, base.organ.kind); enabled("perc", r.perc.kind, base.perc.kind); enabled("vocal", r.vocal.kind, base.vocal.kind);

                std::vector<std::vector<double>> before;
                each_field(static_cast<const TimbreRecipe&>(base), [&](const char*, const char*, int, const auto& field) { before.push_back(get_field(field).v); });
                size_t n = 0;
                each_field(r, [&](const char* group, const char* name, int index, const auto& field) {
                    const auto v = get_field(field).v;
                    if (v == before[n++]) return;
                    o << field_key(group, name, index);
                    for (const double x : v) o << " " << x;
                    o << "\n";
                });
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
                e.tags         = p.tags;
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

#ifndef WAUVIO_NO_BUILTIN_INSTRUMENTS
    namespace instruments {
        inline wauvio::music::InstrumentPtr create_variant(const char* winst_text) {
            wauvio::music::winst::WinstPreset p;
            return wauvio::music::winst::parse(winst_text, p) ? wauvio::music::winst::instantiate(p) : nullptr;
        }
    } // namespace instruments
#endif
} // namespace wauvio
