#pragma once

#include "genre_types.hpp"
#include "genre_registry.hpp"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

namespace wauvio {
    namespace music {
        namespace genre {
            namespace wgp {

                inline constexpr const char* WGP_EXT = ".wgp";

                inline bool is_wgp_path(const std::string& path) {
                    const std::string ext = WGP_EXT;
                    return path.size() > ext.size() &&
                           path.compare(path.size() - ext.size(), ext.size(), ext) == 0;
                }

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

                    inline std::vector<double> parse_double_list(const std::string& s) {
                        std::string cleaned = s;
                        for (char& c : cleaned) if (c == ',' || c == ';') c = ' ';
                        std::istringstream is(cleaned);
                        std::vector<double> out;
                        double v = 0.0;
                        while (is >> v) out.push_back(v);
                        return out;
                    }

                    inline std::vector<std::string> parse_csv(const std::string& s) {
                        std::vector<std::string> out;
                        std::istringstream is(s);
                        std::string item;
                        while (std::getline(is, item, ',')) {
                            item = unquote(item);
                            if (!item.empty()) out.push_back(item);
                        }
                        return out;
                    }

                    inline bool parse_family(const std::string& raw, Family& out) {
                        const std::string s = lower_ascii(trim(raw));
                        if (s == "any")    { out = Family::Any; return true; }
                        if (s == "guitar") { out = Family::Guitar; return true; }
                        if (s == "keys")   { out = Family::Keys; return true; }
                        if (s == "strings"){ out = Family::Strings; return true; }
                        if (s == "winds")  { out = Family::Winds; return true; }
                        if (s == "brass")  { out = Family::Brass; return true; }
                        if (s == "synth")  { out = Family::Synth; return true; }
                        if (s == "mallet") { out = Family::Mallet; return true; }
                        if (s == "world")  { out = Family::World; return true; }
                        if (s == "vocal")  { out = Family::Vocal; return true; }
                        return false;
                    }

                    inline const char* family_name(Family f) {
                        switch (f) {
                            case Family::Guitar:  return "guitar";
                            case Family::Keys:    return "keys";
                            case Family::Strings: return "strings";
                            case Family::Winds:   return "winds";
                            case Family::Brass:   return "brass";
                            case Family::Synth:   return "synth";
                            case Family::Mallet:  return "mallet";
                            case Family::World:   return "world";
                            case Family::Vocal:   return "vocal";
                            default:              return "any";
                        }
                    }

                    inline bool parse_articulation(const std::string& raw, wauvio::music::Articulation& out) {
                        using A = wauvio::music::Articulation;
                        const std::string s = lower_ascii(trim(raw));
                        if (s == "sustain")  { out = A::Sustain; return true; }
                        if (s == "legato")   { out = A::Legato; return true; }
                        if (s == "staccato") { out = A::Staccato; return true; }
                        if (s == "marcato")  { out = A::Marcato; return true; }
                        if (s == "accent")   { out = A::Accent; return true; }
                        if (s == "soft")     { out = A::Soft; return true; }
                        if (s == "hard")     { out = A::Hard; return true; }
                        if (s == "pizzicato"){ out = A::Pizzicato; return true; }
                        if (s == "tremolo")  { out = A::Tremolo; return true; }
                        if (s == "palmmute") { out = A::PalmMute; return true; }
                        if (s == "harmonic") { out = A::Harmonic; return true; }
                        if (s == "muted")    { out = A::Muted; return true; }
                        if (s == "spiccato") { out = A::Spiccato; return true; }
                        if (s == "shortstab"){ out = A::ShortStab; return true; }
                        return false;
                    }

                    inline void apply_role_kv(RoleProfile& p, const std::string& k, const std::string& v) {
                        if (k == "velocity_scale")            p.velocity_scale = std::stod(v);
                        else if (k == "velocity_floor")       p.velocity_floor = std::stod(v);
                        else if (k == "velocity_variance")    p.velocity_variance = std::stod(v);
                        else if (k == "velocity_compress")    p.velocity_compress = std::stod(v);
                        else if (k == "accent_pattern")       p.accent_pattern = parse_double_list(v);
                        else if (k == "swing_amount" || k == "swing") p.swing_amount = std::stod(v);
                        else if (k == "swing_subdivision")    p.swing_subdivision = std::stoi(v);
                        else if (k == "groove_timing")        p.groove_timing = parse_double_list(v);
                        else if (k == "groove_velocity")      p.groove_velocity = parse_double_list(v);
                        else if (k == "timing_humanize_sec")  p.timing_humanize_sec = std::stod(v);
                        else if (k == "quantize_grid_fraction") p.quantize_grid_fraction = std::stod(v);
                        else if (k == "timing_offset_sec")    p.timing_offset_sec = std::stod(v);
                        else if (k == "downbeat_deemphasis")  p.downbeat_deemphasis = std::stod(v);
                        else if (k == "thin_probability")     p.thin_probability = std::stod(v);
                        else if (k == "register_shift_semitones") p.register_shift_semitones = std::stoi(v);
                        else if (k == "force_articulation")   p.force_articulation = parse_bool(v);
                        else if (k == "articulation") {
                            wauvio::music::Articulation a;
                            if (parse_articulation(v, a)) { p.articulation = a; p.force_articulation = true; }
                        }
                        else if (k == "fallback_gate_ratio")  p.fallback_gate_ratio = std::stod(v);
                        else if (k == "gate_ratio")           p.gate_ratio = std::stod(v);
                        else if (k == "filter_cutoff_mult")   p.filter_cutoff_mult = std::stod(v);
                        else if (k == "detune_cents_delta")   p.detune_cents_delta = std::stod(v);
                        else if (k == "stereo_width_override")p.stereo_width_override = std::stod(v);
                        else if (k == "noise_mix_delta")      p.noise_mix_delta = std::stod(v);
                        else if (k == "wobble_amount")        p.wobble_amount = std::stod(v);
                        else if (k == "reverb") {
                            if (lower_ascii(trim(v)) == "off" || v == "false" || v == "0") { p.want_reverb = false; }
                            else {
                                float room = 0.5f, wet = 0.25f, damp = 0.5f;
                                if (std::sscanf(v.c_str(), "%f %f %f", &room, &wet, &damp) >= 1) {
                                    p.want_reverb = true; p.reverb_room = room; p.reverb_wet = wet; p.reverb_damping = damp;
                                }
                            }
                        }
                        else if (k == "chorus") {
                            if (lower_ascii(trim(v)) == "off" || v == "false" || v == "0") { p.want_chorus = false; }
                            else {
                                double rate = 0.5, depth = 1.5; float wet = 0.3f;
                                if (std::sscanf(v.c_str(), "%lf %lf %f", &rate, &depth, &wet) >= 1) {
                                    p.want_chorus = true; p.chorus_rate_hz = rate; p.chorus_depth_ms = depth; p.chorus_wet = wet;
                                }
                            }
                        }
                        else if (k == "delay") {
                            if (lower_ascii(trim(v)) == "off" || v == "false" || v == "0") { p.want_delay = false; }
                            else {
                                double ms = 250.0; float fb = 0.3f, wet = 0.25f;
                                if (std::sscanf(v.c_str(), "%lf %f %f", &ms, &fb, &wet) >= 1) {
                                    p.want_delay = true; p.delay_time_ms = ms; p.delay_feedback = fb; p.delay_wet = wet;
                                }
                            }
                        }
                        else if (k == "distortion") {
                            if (lower_ascii(trim(v)) == "off" || v == "false" || v == "0") { p.want_distortion = false; }
                            else { p.want_distortion = true; p.distortion_drive = std::stof(v); }
                        }
                        else if (k == "distortion_family") {
                            Family f; if (parse_family(v, f)) p.distortion_family = f;
                        }
                    }

                    inline void write_role(std::ostringstream& o, const char* header, const RoleProfile& p) {
                        o << "\n[" << header << "]\n";
                        if (p.velocity_scale != 1.0)    o << "velocity_scale " << p.velocity_scale << "\n";
                        if (p.velocity_floor != 0.0)    o << "velocity_floor " << p.velocity_floor << "\n";
                        if (p.velocity_variance != 0.0) o << "velocity_variance " << p.velocity_variance << "\n";
                        if (p.velocity_compress != 0.0) o << "velocity_compress " << p.velocity_compress << "\n";
                        if (!p.accent_pattern.empty()) {
                            o << "accent_pattern";
                            for (double x : p.accent_pattern) o << " " << x;
                            o << "\n";
                        }
                        if (p.swing_amount != 0.0) o << "swing_amount " << p.swing_amount << "\n";
                        if (p.swing_subdivision != 2) o << "swing_subdivision " << p.swing_subdivision << "\n";
                        if (!p.groove_timing.empty()) {
                            o << "groove_timing";
                            for (double x : p.groove_timing) o << " " << x;
                            o << "\n";
                        }
                        if (!p.groove_velocity.empty()) {
                            o << "groove_velocity";
                            for (double x : p.groove_velocity) o << " " << x;
                            o << "\n";
                        }
                        if (p.timing_humanize_sec != 0.0) o << "timing_humanize_sec " << p.timing_humanize_sec << "\n";
                        if (p.quantize_grid_fraction != 0.0) o << "quantize_grid_fraction " << p.quantize_grid_fraction << "\n";
                        if (p.timing_offset_sec != 0.0) o << "timing_offset_sec " << p.timing_offset_sec << "\n";
                        if (p.downbeat_deemphasis != 0.0) o << "downbeat_deemphasis " << p.downbeat_deemphasis << "\n";
                        if (p.thin_probability != 0.0) o << "thin_probability " << p.thin_probability << "\n";
                        if (p.register_shift_semitones != 0) o << "register_shift_semitones " << p.register_shift_semitones << "\n";
                        if (p.force_articulation) o << "articulation " << wauvio::music::to_string(p.articulation) << "\n";
                        if (p.fallback_gate_ratio != 1.0) o << "fallback_gate_ratio " << p.fallback_gate_ratio << "\n";
                        if (p.gate_ratio != 1.0) o << "gate_ratio " << p.gate_ratio << "\n";
                        if (p.filter_cutoff_mult != 1.0) o << "filter_cutoff_mult " << p.filter_cutoff_mult << "\n";
                        if (p.detune_cents_delta != 0.0) o << "detune_cents_delta " << p.detune_cents_delta << "\n";
                        if (p.stereo_width_override >= 0.0) o << "stereo_width_override " << p.stereo_width_override << "\n";
                        if (p.noise_mix_delta != 0.0) o << "noise_mix_delta " << p.noise_mix_delta << "\n";
                        if (p.wobble_amount != 0.0) o << "wobble_amount " << p.wobble_amount << "\n";
                        if (p.want_reverb) o << "reverb " << p.reverb_room << " " << p.reverb_wet << " " << p.reverb_damping << "\n";
                        if (p.want_chorus) o << "chorus " << p.chorus_rate_hz << " " << p.chorus_depth_ms << " " << p.chorus_wet << "\n";
                        if (p.want_delay)  o << "delay " << p.delay_time_ms << " " << p.delay_feedback << " " << p.delay_wet << "\n";
                        if (p.want_distortion) {
                            o << "distortion " << p.distortion_drive << "\n";
                            if (p.distortion_family != Family::Any)
                                o << "distortion_family " << family_name(p.distortion_family) << "\n";
                        }
                    }
                } // namespace detail

                /// Parse a `.wgp` text document into a GenrePreset.
                inline bool parse(const std::string& text, GenrePreset& out, std::string* err = nullptr) {
                    using namespace detail;
                    out = GenrePreset{};
                    enum class Sec { Header, Default, Bass, Percussion, Other };
                    Sec sec = Sec::Header;

                    std::istringstream in(text);
                    std::string raw;
                    int ln = 0;

                    auto fail = [&](const std::string& msg) -> bool {
                        if (err) *err = "wgp line " + std::to_string(ln) + ": " + msg;
                        return false;
                    };

                    while (std::getline(in, raw)) {
                        ++ln;
                        if (ln == 1 && raw.compare(0, 3, "\xEF\xBB\xBF") == 0) raw.erase(0, 3);
                        const std::string line = trim(strip_comment(raw));
                        if (line.empty()) continue;

                        if (line.size() >= 3 && line.front() == '[' && line.back() == ']') {
                            const std::string sname = lower_ascii(trim(line.substr(1, line.size() - 2)));
                            if (sname == "default" || sname == "melodic") sec = Sec::Default;
                            else if (sname == "bass") {
                                if (!out.has_bass_profile) { out.bass_profile = out.default_profile; out.has_bass_profile = true; }
                                sec = Sec::Bass;
                            } else if (sname == "percussion" || sname == "drums") {
                                if (!out.has_percussion_profile) { out.percussion_profile = out.default_profile; out.has_percussion_profile = true; }
                                sec = Sec::Percussion;
                            } else {
                                sec = Sec::Other; // e.g. [midi] section ignored cleanly by ext .wgp reader
                            }
                            continue;
                        }
                        if (sec == Sec::Other) continue;

                        std::string k, v;
                        const size_t eq = line.find('=');
                        const size_t sp = line.find_first_of(" \t");
                        if (eq != std::string::npos && (sp == std::string::npos || eq < sp)) {
                            k = lower_ascii(trim(line.substr(0, eq)));
                            v = trim(line.substr(eq + 1));
                        } else if (sp != std::string::npos) {
                            k = lower_ascii(trim(line.substr(0, sp)));
                            v = trim(line.substr(sp + 1));
                        } else {
                            k = lower_ascii(line);
                        }

                        try {
                            if (sec == Sec::Header) {
                                if (k == "name")             out.name = unquote(v);
                                else if (k == "description" || k == "desc") out.description = unquote(v);
                                else if (k == "family")      out.family = unquote(v);
                                else if (k == "aliases")     out.aliases = parse_csv(v);
                                else if (k == "tempo_scale") out.tempo_scale = std::stod(v);
                                else if (k == "bpm") {
                                    double lo = 0, hi = 0;
                                    if (std::sscanf(v.c_str(), "%lf %lf", &lo, &hi) == 2) { out.bpm_min = lo; out.bpm_max = hi; }
                                } else if (k == "extends" || k == "base") {
                                    auto parent = wauvio::music::genre::find(unquote(v));
                                    if (!parent) return fail("unknown parent genre '" + unquote(v) + "'");
                                    const std::string saved_name = out.name;
                                    out = *parent;
                                    if (!saved_name.empty()) out.name = saved_name;
                                } else {
                                    apply_role_kv(out.default_profile, k, v);
                                }
                            } else if (sec == Sec::Default) {
                                apply_role_kv(out.default_profile, k, v);
                            } else if (sec == Sec::Bass) {
                                apply_role_kv(out.bass_profile, k, v);
                            } else if (sec == Sec::Percussion) {
                                apply_role_kv(out.percussion_profile, k, v);
                            }
                        } catch (...) {
                            return fail("bad value '" + v + "' for '" + k + "'");
                        }
                    }

                    if (out.name.empty()) return fail("wgp preset requires a 'name'");
                    return true;
                }

                inline bool load(const std::string& path, GenrePreset& out, std::string* err = nullptr) {
                    std::ifstream f(path);
                    if (!f) { if (err) *err = "cannot open '" + path + "'"; return false; }
                    std::ostringstream ss; ss << f.rdbuf();
                    return parse(ss.str(), out, err);
                }

                inline std::string to_text(const GenrePreset& p) {
                    std::ostringstream o;
                    o << "# Wauvio Genre Preset (.wgp)\n";
                    o << "name \"" << p.name << "\"\n";
                    if (!p.description.empty()) o << "description \"" << p.description << "\"\n";
                    if (!p.family.empty())      o << "family \"" << p.family << "\"\n";
                    if (!p.aliases.empty()) {
                        o << "aliases ";
                        for (size_t i = 0; i < p.aliases.size(); ++i) o << (i ? ", " : "") << p.aliases[i];
                        o << "\n";
                    }
                    if (p.bpm_max > 0.0) o << "bpm " << p.bpm_min << " " << p.bpm_max << "\n";
                    if (p.tempo_scale != 1.0) o << "tempo_scale " << p.tempo_scale << "\n";
                    detail::write_role(o, "default", p.default_profile);
                    if (p.has_bass_profile) detail::write_role(o, "bass", p.bass_profile);
                    if (p.has_percussion_profile) detail::write_role(o, "percussion", p.percussion_profile);
                    return o.str();
                }

                inline bool save(const std::string& path, const GenrePreset& p) {
                    std::ofstream f(path);
                    if (!f) return false;
                    f << to_text(p);
                    return static_cast<bool>(f);
                }

                inline GenrePresetPtr load_ptr(const std::string& path, std::string* err = nullptr) {
                    auto p = std::make_shared<GenrePreset>();
                    if (!load(path, *p, err)) return nullptr;
                    return p;
                }

                inline bool register_file(const std::string& path, std::string* err = nullptr) {
                    auto p = load_ptr(path, err);
                    if (!p) return false;
                    wauvio::music::genre::add(p);
                    return true;
                }

                inline size_t register_directory(const std::string& dir_path) {
                    namespace fs = std::filesystem;
                    if (!fs::exists(dir_path)) return 0;
                    size_t n = 0;
                    for (const auto& entry : fs::recursive_directory_iterator(dir_path)) {
                        if (entry.is_regular_file() && is_wgp_path(entry.path().string())) {
                            if (register_file(entry.path().string())) ++n;
                        }
                    }
                    return n;
                }

            } // namespace wgp
        } // namespace genre
    } // namespace music
} // namespace wauvio
