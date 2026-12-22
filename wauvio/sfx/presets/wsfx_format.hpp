#pragma once

#include "../core/sfx_recipe.hpp"
#include "../render/engine.hpp"
#include "registry.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

namespace wauvio {
    namespace sfx {
        namespace wsfx {

            inline constexpr const char* WSFX_EXT = ".wsfx";

            inline bool is_wsfx_path(const std::string& path) {
                const std::string ext = WSFX_EXT;
                return path.size() > ext.size() &&
                       path.compare(path.size() - ext.size(), ext.size(), ext) == 0;
            }

            /// Parsed representation of a `.wsfx` file.
            /// Supports two modes:
            ///  1) Parameter preset extending an existing SFX preset (`extends cinematic_impact`)
            ///  2) Full declarative multi-layer Recipe (`layer sub { ... }`)
            struct WsfxPreset {
                std::string id;
                std::string name;
                std::string description = "Custom .wsfx preset";
                Category    category    = Category::Experimental;
                Behavior    behavior    = Behavior::OneShot;
                std::vector<std::string> tags = { "custom" };
                uint64_t    seed        = 1;

                // Mode 1: extends an existing preset ID with parameter overrides
                std::string extends_id;
                std::map<std::string, double> param_overrides;

                // Mode 2: standalone declarative recipe
                Recipe recipe;
                bool   has_recipe = false;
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

                inline std::vector<std::string> split_ws_parens(const std::string& s) {
                    std::vector<std::string> out;
                    size_t i = 0, n = s.size();
                    while (i < n) {
                        while (i < n && std::isspace(static_cast<unsigned char>(s[i]))) ++i;
                        if (i >= n) break;
                        if (s[i] == '"') {
                            size_t j = i + 1;
                            while (j < n && s[j] != '"') ++j;
                            if (j < n) ++j;
                            out.push_back(s.substr(i, j - i));
                            i = j;
                            continue;
                        }
                        size_t start = i;
                        int par = 0;
                        while (i < n) {
                            if (s[i] == '(') ++par;
                            else if (s[i] == ')' && par > 0) --par;
                            else if (par == 0 && std::isspace(static_cast<unsigned char>(s[i]))) break;
                            ++i;
                        }
                        out.push_back(s.substr(start, i - start));
                    }
                    return out;
                }

                inline std::vector<double> parse_nums(const std::string& s) {
                    std::string c = s;
                    for (char& ch : c) if (ch == ',' || ch == ';') ch = ' ';
                    std::istringstream is(c);
                    std::vector<double> out;
                    double v = 0;
                    while (is >> v) out.push_back(v);
                    return out;
                }

                inline Interp parse_interp(const std::string& raw) {
                    const std::string s = lower_ascii(trim(raw));
                    if (s == "exp")    return Interp::Exp;
                    if (s == "smooth") return Interp::Smooth;
                    if (s == "step")   return Interp::Step;
                    return Interp::Linear;
                }

                /// Parse a Traj expression:
                ///   constant: 440
                ///   lin(a,b), exp(a,b), smooth(a,b), pitch_hz(a,b[,interp]), ar(att[,peak[,floor]]), decay([floor]), stairs(a,b,n)
                ///   keys(0:1.0, 0.2:0.8:lin, 1.0:0.001:exp)
                inline Traj parse_traj(const std::string& raw) {
                    const std::string s = trim(raw);
                    const size_t lp = s.find('(');
                    if (lp == std::string::npos) {
                        return Traj(std::stod(s));
                    }
                    const size_t rp = s.rfind(')');
                    if (rp == std::string::npos || rp < lp) throw Error("malformed trajectory '" + s + "'");
                    const std::string fn = lower_ascii(trim(s.substr(0, lp)));
                    const std::string body = s.substr(lp + 1, rp - lp - 1);

                    std::vector<std::string> args;
                    {
                        std::istringstream is(body);
                        std::string item;
                        while (std::getline(is, item, ',')) args.push_back(trim(item));
                    }

                    if ((fn == "lin" || fn == "linear") && args.size() >= 2)
                        return Traj::linear(std::stod(args[0]), std::stod(args[1]));
                    if (fn == "exp" && args.size() >= 2)
                        return Traj::exp(std::stod(args[0]), std::stod(args[1]));
                    if (fn == "smooth" && args.size() >= 2)
                        return Traj::smooth(std::stod(args[0]), std::stod(args[1]));
                    if (fn == "pitch_hz" && args.size() >= 2)
                        return Traj::pitch_hz(std::stod(args[0]), std::stod(args[1]), args.size() >= 3 ? parse_interp(args[2]) : Interp::Linear);
                    if (fn == "ar" && !args.empty())
                        return Traj::ar(std::stod(args[0]), args.size() >= 2 ? std::stod(args[1]) : 1.0, args.size() >= 3 ? std::stod(args[2]) : 0.001);
                    if (fn == "decay")
                        return Traj::decay(args.empty() || args[0].empty() ? 0.001 : std::stod(args[0]));
                    if (fn == "stairs" && args.size() >= 3)
                        return Traj::stairs(std::stod(args[0]), std::stod(args[1]), std::stoi(args[2]));
                    if (fn == "keys" && !args.empty()) {
                        Traj tr(0.0);
                        bool first = true;
                        for (const auto& a : args) {
                            double t = 0, v = 0;
                            char howbuf[32] = "lin";
                            const int n = std::sscanf(a.c_str(), "%lf:%lf:%31s", &t, &v, howbuf);
                            if (n < 2) throw Error("bad traj key '" + a + "'");
                            if (first) { tr = Traj(v); first = false; if (t > 0.0) tr.to(t, v, parse_interp(howbuf)); }
                            else { tr.to(t, v, parse_interp(howbuf)); }
                        }
                        return tr;
                    }
                    throw Error("unknown trajectory function '" + fn + "'");
                }

                inline Wave parse_wave(const std::string& raw) {
                    const std::string s = lower_ascii(raw);
                    if (s == "sine")     return Wave::Sine;
                    if (s == "tri" || s == "triangle") return Wave::Triangle;
                    if (s == "square")   return Wave::Square;
                    if (s == "pulse")    return Wave::Pulse;
                    return Wave::Saw;
                }

                inline NoiseColor parse_noise(const std::string& raw) {
                    const std::string s = lower_ascii(raw);
                    if (s == "pink")   return NoiseColor::Pink;
                    if (s == "brown")  return NoiseColor::Brown;
                    if (s == "blue")   return NoiseColor::Blue;
                    if (s == "violet") return NoiseColor::Violet;
                    if (s == "dust")   return NoiseColor::Dust;
                    return NoiseColor::White;
                }

                inline DriveP::Kind parse_drive_kind(const std::string& raw) {
                    const std::string s = lower_ascii(raw);
                    if (s == "hard")    return DriveP::Hard;
                    if (s == "fold")    return DriveP::Fold;
                    if (s == "asym")    return DriveP::Asym;
                    if (s == "rectify") return DriveP::Rectify;
                    return DriveP::Tanh;
                }

                inline GrainSource parse_grain_source(const std::string& raw) {
                    const std::string s = lower_ascii(raw);
                    if (s == "tone")  return GrainSource::Tone;
                    if (s == "chord") return GrainSource::Chord;
                    if (s == "bell")  return GrainSource::Bell;
                    if (s == "vowel") return GrainSource::Vowel;
                    return GrainSource::Noise;
                }

                inline ChaosKind parse_chaos_kind(const std::string& raw) {
                    const std::string s = lower_ascii(raw);
                    if (s == "logistic") return ChaosKind::Logistic;
                    if (s == "henon")    return ChaosKind::Henon;
                    return ChaosKind::Lorenz;
                }

                inline std::map<std::string, std::string> parse_kv(const std::vector<std::string>& toks, size_t start, std::vector<std::string>& pos) {
                    std::map<std::string, std::string> kv;
                    for (size_t i = start; i < toks.size(); ++i) {
                        const size_t eq = toks[i].find('=');
                        if (eq != std::string::npos) {
                            kv[lower_ascii(toks[i].substr(0, eq))] = unquote(toks[i].substr(eq + 1));
                        } else {
                            pos.push_back(unquote(toks[i]));
                        }
                    }
                    return kv;
                }

                inline void parse_layer_line(LayerSpec& L, const std::string& line) {
                    auto toks = split_ws_parens(line);
                    if (toks.empty()) return;
                    const std::string cmd = lower_ascii(toks[0]);
                    std::vector<std::string> pos;
                    auto kv = parse_kv(toks, 1, pos);

                    auto get_str = [&](const std::string& k, size_t idx, const std::string& def) -> std::string {
                        auto it = kv.find(k);
                        if (it != kv.end()) return it->second;
                        if (idx < pos.size()) return pos[idx];
                        return def;
                    };
                    auto get_dbl = [&](const std::string& k, size_t idx, double def) -> double {
                        auto it = kv.find(k);
                        if (it != kv.end()) return std::stod(it->second);
                        if (idx < pos.size()) return std::stod(pos[idx]);
                        return def;
                    };
                    auto get_traj = [&](const std::string& k, size_t idx, const Traj& def) -> Traj {
                        auto it = kv.find(k);
                        if (it != kv.end()) return parse_traj(it->second);
                        if (idx < pos.size()) return parse_traj(pos[idx]);
                        return def;
                    };

                    if (cmd == "source") {
                        const std::string kind = lower_ascii(get_str("kind", 0, "osc"));
                        if (kind == "osc") {
                            L.osc(parse_wave(get_str("wave", 1, "saw")), get_traj("pitch", 2, Traj(60.0)));
                            if (kv.count("sub")) L.sub(std::stod(kv["sub"]));
                            if (kv.count("pw"))  L.pw(parse_traj(kv["pw"]));
                        } else if (kind == "noise") {
                            L.noise(parse_noise(get_str("color", 1, "white")), get_traj("density", 2, Traj(200.0)));
                        } else if (kind == "additive") {
                            auto notes = kv.count("notes") ? parse_nums(kv["notes"]) : std::vector<double>{0.0};
                            L.additive(get_traj("pitch", 1, Traj(60.0)), notes,
                                       static_cast<int>(get_dbl("harmonics", 2, 8.0)),
                                       get_traj("rolloff", 3, Traj(1.0)));
                        } else if (kind == "modal") {
                            const std::string mt = lower_ascii(get_str("modes", 1, "bell"));
                            std::vector<Mode> m = (mt == "glass") ? modes_glass()
                                                : (mt == "metal") ? modes_metal()
                                                : (mt == "gong")  ? modes_gong()
                                                : (mt == "wood")  ? modes_wood() : modes_bell();
                            auto hits = kv.count("hits") ? parse_nums(kv["hits"]) : std::vector<double>{0.0};
                            L.modal(std::move(m), get_traj("pitch", 2, Traj(60.0)), std::move(hits));
                        } else if (kind == "formant") {
                            L.formant(get_traj("vowel", 1, Traj(0.0)), get_traj("pitch", 2, Traj(60.0)), get_dbl("breath", 3, 0.0));
                        } else if (kind == "grain") {
                            L.grain(parse_grain_source(get_str("grain", 1, "noise")),
                                    get_traj("density", 2, Traj(30.0)),
                                    get_traj("size", 3, Traj(60.0)),
                                    get_traj("pitch", 4, Traj(60.0)));
                        } else if (kind == "pluck") {
                            auto hits = kv.count("hits") ? parse_nums(kv["hits"]) : std::vector<double>{0.0};
                            L.pluck(get_traj("pitch", 1, Traj(60.0)), std::move(hits), get_dbl("damping", 2, 0.5));
                        } else if (kind == "chaos") {
                            L.chaos(parse_chaos_kind(get_str("chaos", 1, "lorenz")),
                                    get_traj("rate", 2, Traj(40.0)),
                                    get_traj("pitch", 3, Traj(60.0)));
                        }
                    }
                    else if (cmd == "unison")  L.unison(static_cast<int>(get_dbl("voices", 0, 3)), get_traj("cents", 1, Traj(12.0)));
                    else if (cmd == "fm")      L.fm(get_traj("index", 0, Traj(2.0)), get_dbl("ratio", 1, 2.0));
                    else if (cmd == "sub")     L.sub(get_dbl("gain", 0, 0.5));
                    else if (cmd == "env" || cmd == "shape") L.shape(get_traj("env", 0, Traj(1.0)));
                    else if (cmd == "post" || cmd == "after") L.after(get_traj("post", 0, Traj(1.0)));
                    else if (cmd == "gain")    L.gain(get_dbl("gain", 0, 1.0));
                    else if (cmd == "at")      L.at(get_dbl("sec", 0, 0.0));
                    else if (cmd == "len")     L.len(get_dbl("sec", 0, -1.0));
                    else if (cmd == "ring" || cmd == "tail") L.ring(get_dbl("sec", 0, 0.0));
                    else if (cmd == "place")   L.place(get_dbl("pan", 0, 0.0), get_dbl("width", 1, 0.0));
                    else if (cmd == "fade")    L.fade(get_dbl("in", 0, 0.5), get_dbl("out", 1, 4.0));
                    else if (cmd == "lp")      L.lp(get_traj("cutoff", 0, Traj(2000.0)), get_traj("q", 1, Traj(0.707)), static_cast<int>(get_dbl("poles", 2, 2.0)));
                    else if (cmd == "hp")      L.hp(get_traj("cutoff", 0, Traj(200.0)),  get_traj("q", 1, Traj(0.707)), static_cast<int>(get_dbl("poles", 2, 2.0)));
                    else if (cmd == "bp")      L.bp(get_traj("cutoff", 0, Traj(1000.0)), get_traj("q", 1, Traj(2.0)),   static_cast<int>(get_dbl("poles", 2, 2.0)));
                    else if (cmd == "notch")   L.notch(get_traj("cutoff", 0, Traj(1000.0)), get_traj("q", 1, Traj(2.0)));
                    else if (cmd == "drive")   L.drive(get_traj("amount", 0, Traj(2.0)), parse_drive_kind(get_str("kind", 1, "tanh")), get_dbl("mix", 2, 1.0));
                    else if (cmd == "crush")   L.crush(get_traj("bits", 0, Traj(8.0)), get_traj("down", 1, Traj(1.0)));
                    else if (cmd == "trem")    L.trem(get_traj("rate", 0, Traj(5.0)), get_traj("depth", 1, Traj(0.5)));
                    else if (cmd == "comb")    L.comb(get_traj("freq", 0, Traj(220.0)), get_dbl("fb", 1, 0.7), get_dbl("mix", 2, 0.5));
                    else if (cmd == "ringmod") L.ringmod(get_traj("freq", 0, Traj(300.0)), get_dbl("mix", 1, 1.0));
                    else if (cmd == "reverb")  L.reverb(get_dbl("t60", 0, 2.0), get_dbl("damp", 1, 0.4), get_dbl("mix", 2, 0.3), get_dbl("predelay", 3, 0.0));
                    else if (cmd == "echo")    L.echo(get_dbl("time", 0, 0.25), get_dbl("fb", 1, 0.4), get_dbl("mix", 2, 0.4), get_dbl("damp", 3, 0.3));
                    else if (cmd == "reverse") L.reverse();
                    else if (cmd == "spectral") {
                        const std::string m = lower_ascii(get_str("mode", 0, "scramble"));
                        SpectralP::Mode sm = (m == "disintegrate") ? SpectralP::Disintegrate
                                           : (m == "tiltfade")     ? SpectralP::TiltFade
                                           : (m == "freeze")       ? SpectralP::Freeze : SpectralP::Scramble;
                        L.spectral(sm, get_traj("amount", 1, Traj(0.5)), get_dbl("at", 2, 0.5));
                    }
                }
            } // namespace detail

            /// Parse a `.wsfx` text preset/recipe.
            inline bool parse(const std::string& text, WsfxPreset& out, std::string* err = nullptr) {
                using namespace detail;
                out = WsfxPreset{};
                std::istringstream in(text);
                std::string raw;
                int ln = 0;
                bool in_layer = false;

                auto fail = [&](const std::string& msg) -> bool {
                    if (err) *err = "wsfx line " + std::to_string(ln) + ": " + msg;
                    return false;
                };

                try {
                    while (std::getline(in, raw)) {
                        ++ln;
                        if (ln == 1 && raw.compare(0, 3, "\xEF\xBB\xBF") == 0) raw.erase(0, 3);
                        std::string line = trim(strip_comment(raw));
                        if (line.empty()) continue;

                        if (in_layer) {
                            if (line == "}") { in_layer = false; continue; }
                            parse_layer_line(out.recipe.layers.back(), line);
                            continue;
                        }

                        std::istringstream is(line);
                        std::string cmd;
                        is >> cmd;
                        const std::string lcmd = lower_ascii(cmd);
                        std::string rest;
                        std::getline(is, rest);
                        rest = trim(rest);

                        if (lcmd == "layer") {
                            if (!rest.empty() && rest.back() == '{') { rest.pop_back(); rest = trim(rest); }
                            out.recipe.add(rest.empty() ? ("layer_" + std::to_string(out.recipe.layers.size())) : unquote(rest));
                            out.has_recipe = true;
                            in_layer = true;
                            continue;
                        }
                        if (lcmd == "name")        { out.name = unquote(rest); out.recipe.name = out.name; }
                        else if (lcmd == "id")     out.id = make_id(unquote(rest));
                        else if (lcmd == "description" || lcmd == "desc") out.description = unquote(rest);
                        else if (lcmd == "category" || lcmd == "cat") parse_category(unquote(rest), out.category);
                        else if (lcmd == "behavior") {
                            const std::string b = lower_ascii(unquote(rest));
                            if (b == "evolving") out.behavior = Behavior::Evolving;
                            else if (b == "sustained") out.behavior = Behavior::Sustained;
                            else out.behavior = Behavior::OneShot;
                        } else if (lcmd == "tags") {
                            out.tags.clear();
                            std::istringstream ts(rest);
                            std::string t;
                            while (std::getline(ts, t, ',')) { t = unquote(t); if (!t.empty()) out.tags.push_back(t); }
                            if (out.tags.empty()) out.tags.push_back("custom");
                        } else if (lcmd == "extends" || lcmd == "base") {
                            out.extends_id = make_id(unquote(rest));
                        } else if (lcmd == "duration") {
                            const double d = std::stod(rest);
                            out.recipe.duration = d;
                            out.param_overrides["duration"] = d;
                        } else if (lcmd == "tail") {
                            const double d = std::stod(rest);
                            out.recipe.tail = d;
                            out.param_overrides["tail"] = d;
                        } else if (lcmd == "bpm") {
                            out.recipe.bpm = std::stod(rest);
                        } else if (lcmd == "seed") {
                            out.seed = std::stoull(rest);
                        } else if (lcmd == "reverse_all") {
                            const std::string l = lower_ascii(rest);
                            out.recipe.reverse_all = (l == "1" || l == "true" || l == "on");
                        } else if (lcmd == "param") {
                            auto t = split_ws_parens(rest);
                            if (t.size() >= 2) out.param_overrides[lower_ascii(t[0])] = std::stod(t[1]);
                        } else {
                            // Allow direct `key = value` or `key value` param overrides for `extends` presets
                            std::string k = lcmd, v = rest;
                            const size_t eq = line.find('=');
                            if (eq != std::string::npos) {
                                k = lower_ascii(trim(line.substr(0, eq)));
                                v = trim(line.substr(eq + 1));
                            }
                            if (!v.empty()) out.param_overrides[k] = std::stod(v);
                        }
                    }
                } catch (const std::exception& ex) {
                    return fail(ex.what());
                }

                if (in_layer) return fail("unclosed layer block");
                if (out.name.empty() && !out.id.empty()) out.name = out.id;
                if (out.id.empty() && !out.name.empty()) out.id = make_id(out.name);
                if (out.name.empty()) return fail("wsfx requires a 'name' or 'id'");
                if (!out.has_recipe && out.extends_id.empty())
                    return fail("wsfx must either specify 'extends <preset_id>' or at least one 'layer { ... }'");
                return true;
            }

            inline bool load(const std::string& path, WsfxPreset& out, std::string* err = nullptr) {
                std::ifstream f(path);
                if (!f) { if (err) *err = "cannot open '" + path + "'"; return false; }
                std::ostringstream ss; ss << f.rdbuf();
                return parse(ss.str(), out, err);
            }

            /// Serialize a parameter-override `.wsfx` preset to text.
            inline std::string to_text(const WsfxPreset& p) {
                std::ostringstream o;
                o << "# Wauvio SFX Preset (.wsfx)\n";
                o << "name \"" << p.name << "\"\n";
                if (!p.id.empty()) o << "id " << p.id << "\n";
                o << "category " << category_id(p.category) << "\n";
                o << "behavior " << behavior_name(p.behavior) << "\n";
                if (!p.description.empty()) o << "description \"" << p.description << "\"\n";
                if (!p.tags.empty()) {
                    o << "tags ";
                    for (size_t i = 0; i < p.tags.size(); ++i) o << (i ? ", " : "") << p.tags[i];
                    o << "\n";
                }
                if (!p.extends_id.empty()) o << "extends " << p.extends_id << "\n";
                o << "seed " << p.seed << "\n";
                for (const auto& [k, v] : p.param_overrides) o << "param " << k << " " << v << "\n";
                return o.str();
            }

            inline bool save(const std::string& path, const WsfxPreset& p) {
                std::ofstream f(path);
                if (!f) return false;
                f << to_text(p);
                return static_cast<bool>(f);
            }

            /// Convert a parsed WsfxPreset into a runnable `wauvio::sfx::Preset`.
            /// Pass `base_reg` (e.g. `builtin_registry()`) when resolving `extends`.
            inline Preset to_preset(const WsfxPreset& wp, const Registry* base_reg = nullptr) {
                if (!wp.has_recipe) {
                    const Preset* parent = base_reg ? base_reg->find(wp.extends_id) : nullptr;
                    if (!parent) throw Error("wsfx '" + wp.id + "': unknown parent preset '" + wp.extends_id + "'");
                    Preset p = *parent;
                    p.id           = wp.id;
                    p.name         = wp.name;
                    p.description  = wp.description.empty() ? parent->description : wp.description;
                    p.category     = wp.category;
                    p.behavior     = wp.behavior;
                    p.tags         = wp.tags;
                    p.default_seed = wp.seed;
                    for (const auto& [k, v] : wp.param_overrides) {
                        for (auto& spec : p.params) {
                            if (spec.name == k) spec.def = clampd(v, spec.min, spec.max);
                        }
                    }
                    return p;
                }

                Preset p;
                p.id           = wp.id;
                p.name         = wp.name;
                p.description  = wp.description;
                p.category     = wp.category;
                p.behavior     = wp.behavior;
                p.tags         = wp.tags;
                p.default_seed = wp.seed;
                p.reversed     = wp.recipe.reverse_all;
                p.params.push_back(param("duration", clampd(wp.recipe.duration, 0.02, 120.0)));
                if (wp.recipe.tail > 0.0) p.params.push_back(param("tail", clampd(wp.recipe.tail, 0.0, 30.0)));
                const Recipe base_recipe = wp.recipe;
                p.build = [base_recipe](Recipe& out_r, const BuildCtx& c) {
                    out_r = base_recipe;
                    out_r.duration = c.duration;
                    out_r.bpm      = c.bpm;
                    if (c.params.has("tail")) out_r.tail = c.p("tail");
                };
                return p;
            }

            /// Render a `.wsfx` file directly (resolving `extends` against `base_reg` if provided).
            inline Rendered render_file(const std::string& path,
                                        const RenderSettings& st = RenderSettings(),
                                        const Registry* base_reg = nullptr,
                                        double bpm = 120.0)
            {
                WsfxPreset wp;
                std::string err;
                if (!load(path, wp, &err)) throw Error(err);
                if (wp.has_recipe) {
                    Recipe r = wp.recipe;
                    if (bpm > 0.0) r.bpm = bpm;
                    return sfx::render(r, wp.seed, st);
                }
                Preset p = to_preset(wp, base_reg);
                Effect fx(p);
                fx.tempo(bpm > 0.0 ? bpm : 120.0).seed(wp.seed);
                return fx.render(st);
            }

            /// Mutable user SFX registry (for custom `.wsfx` presets loaded at runtime).
            inline Registry& custom_registry() {
                static Registry reg;
                return reg;
            }

            inline bool register_file(const std::string& path,
                                      const Registry* base_reg = nullptr,
                                      std::string* err = nullptr)
            {
                WsfxPreset wp;
                if (!load(path, wp, err)) return false;
                try {
                    custom_registry().add(to_preset(wp, base_reg));
                    return true;
                } catch (const std::exception& ex) {
                    if (err) *err = ex.what();
                    return false;
                }
            }

            inline size_t register_directory(const std::string& dir_path, const Registry* base_reg = nullptr) {
                namespace fs = std::filesystem;
                if (!fs::exists(dir_path)) return 0;
                size_t n = 0;
                for (const auto& entry : fs::recursive_directory_iterator(dir_path)) {
                    if (entry.is_regular_file() && is_wsfx_path(entry.path().string())) {
                        if (register_file(entry.path().string(), base_reg)) ++n;
                    }
                }
                return n;
            }

        } // namespace wsfx
    } // namespace sfx
} // namespace wauvio
