#pragma once

#include "genre_midi.hpp"
#include "genre_midi_registry.hpp"
#include "../../ext/genre/wgp_format.hpp"
#include "../../ext/core/instrument_registry.hpp"
#ifndef WAUVIO_NO_BUILTIN_INSTRUMENTS
#  include "../../ext/core/builtin_registry.hpp"
#endif

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

namespace wauvio {
    namespace midi {
        namespace genre {
            namespace wmgp {

                // Primary extension is .wmgp (Wauvio MIDI Genre Preset) to avoid Windows Media Player's .wmp clash;
                // .wmp is still accepted by is_wmgp_path() as an optional alias.
                inline constexpr const char* WMGP_EXT = ".wmgp";

                inline bool is_wmgp_path(const std::string& path) {
                    auto ends_with = [&](const std::string& ext) {
                        return path.size() > ext.size() &&
                               path.compare(path.size() - ext.size(), ext.size(), ext) == 0;
                    };
                    return ends_with(".wmgp") || ends_with(".wmp");
                }

                struct WmgpSpec {
                    std::string name;
                    std::string base_genre;            ///< existing genre name or path to .wgp
                    std::string percussion_kit_name;   ///< DrumKit name in wauvio::instruments::registry()
                    std::map<int, std::string> program_overrides; ///< GM program (0..127) -> instrument name/.winst
                    bool has_inline_genre = false;
                    wauvio::music::genre::GenrePreset inline_genre;
                };

                namespace detail {
                    using wauvio::music::genre::wgp::detail::trim;
                    using wauvio::music::genre::wgp::detail::lower_ascii;
                    using wauvio::music::genre::wgp::detail::unquote;
                    using wauvio::music::genre::wgp::detail::strip_comment;

                    /// Parse program spec like `26`, `38-39`, or `0,1,2,40-42`.
                    inline std::vector<int> parse_program_list(const std::string& s) {
                        std::vector<int> out;
                        std::istringstream is(s);
                        std::string item;
                        while (std::getline(is, item, ',')) {
                            item = trim(item);
                            if (item.empty()) continue;
                            const size_t dash = item.find('-');
                            if (dash != std::string::npos) {
                                int a = std::stoi(item.substr(0, dash));
                                int b = std::stoi(item.substr(dash + 1));
                                if (a > b) std::swap(a, b);
                                for (int p = std::max(0, a); p <= std::min(127, b); ++p) out.push_back(p);
                            } else {
                                int p = std::stoi(item);
                                if (p >= 0 && p <= 127) out.push_back(p);
                            }
                        }
                        return out;
                    }
                } // namespace detail

                /// Parse a `.wmgp` (or `.wmp`) text preset into a WmgpSpec.
                inline bool parse_spec(const std::string& text, WmgpSpec& out, std::string* err = nullptr) {
                    using namespace detail;
                    out = WmgpSpec{};

                    // Check whether the file also defines inline genre rules ([default]/[bass]/[percussion])
                    std::istringstream in(text);
                    std::string raw;
                    int ln = 0;
                    bool in_midi = false;
                    bool saw_genre_section = false;

                    auto fail = [&](const std::string& msg) -> bool {
                        if (err) *err = "wmgp line " + std::to_string(ln) + ": " + msg;
                        return false;
                    };

                    try {
                        while (std::getline(in, raw)) {
                            ++ln;
                            if (ln == 1 && raw.compare(0, 3, "\xEF\xBB\xBF") == 0) raw.erase(0, 3);
                            const std::string line = trim(strip_comment(raw));
                            if (line.empty()) continue;

                            if (line.size() >= 3 && line.front() == '[' && line.back() == ']') {
                                const std::string sec = lower_ascii(trim(line.substr(1, line.size() - 2)));
                                in_midi = (sec == "midi");
                                if (sec == "default" || sec == "melodic" || sec == "bass" || sec == "percussion" || sec == "drums")
                                    saw_genre_section = true;
                                continue;
                            }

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

                            if (!in_midi) {
                                if (k == "name") out.name = unquote(v);
                                else if (k == "base" || k == "extends" || k == "genre") out.base_genre = unquote(v);
                                else if (k == "percussion_kit" || k == "kit" || k == "drums") out.percussion_kit_name = unquote(v);
                                else if (k == "program" || k == "override") {
                                    std::istringstream pis(v);
                                    std::string progs, inst;
                                    pis >> progs;
                                    std::getline(pis, inst);
                                    inst = unquote(inst);
                                    if (progs.empty() || inst.empty()) return fail("program expects '<gm_nums> <instrument>'");
                                    for (int p : parse_program_list(progs)) out.program_overrides[p] = inst;
                                }
                            } else {
                                if (k == "percussion_kit" || k == "kit" || k == "drums") out.percussion_kit_name = unquote(v);
                                else if (k == "program" || k == "override") {
                                    std::istringstream pis(v);
                                    std::string progs, inst;
                                    pis >> progs;
                                    std::getline(pis, inst);
                                    inst = unquote(inst);
                                    if (progs.empty() || inst.empty()) return fail("program expects '<gm_nums> <instrument>'");
                                    for (int p : parse_program_list(progs)) out.program_overrides[p] = inst;
                                }
                            }
                        }
                    } catch (const std::exception& ex) {
                        return fail(ex.what());
                    }

                    if (saw_genre_section) {
                        std::string gerr;
                        if (wauvio::music::genre::wgp::parse(text, out.inline_genre, &gerr)) {
                            out.has_inline_genre = true;
                            if (out.name.empty()) out.name = out.inline_genre.name;
                        }
                    }

                    if (out.name.empty() && !out.base_genre.empty()) out.name = out.base_genre;
                    if (out.name.empty()) return fail("wmgp requires 'name' or 'base'");
                    return true;
                }

                /// Resolve a WmgpSpec into a live MidiGenrePresetPtr using InstrumentRegistry & GenreRegistry.
                inline MidiGenrePresetPtr instantiate(const WmgpSpec& spec, const std::string& base_dir = {}, std::string* err = nullptr) {
                    wauvio::music::genre::GenrePresetPtr base_ptr;
                    if (spec.has_inline_genre) {
                        auto p = std::make_shared<wauvio::music::genre::GenrePreset>(spec.inline_genre);
                        if (!spec.name.empty()) p->name = spec.name;
                        base_ptr = p;
                    } else if (!spec.base_genre.empty()) {
                        base_ptr = wauvio::music::genre::find(spec.base_genre);
                        if (!base_ptr && wauvio::music::genre::wgp::is_wgp_path(spec.base_genre)) {
                            std::string path = spec.base_genre;
                            if (!base_dir.empty() && !std::filesystem::exists(path)) {
                                auto rel = std::filesystem::path(base_dir) / path;
                                if (std::filesystem::exists(rel)) path = rel.string();
                            }
                            base_ptr = wauvio::music::genre::wgp::load_ptr(path, err);
                        }
                    }
                    if (!base_ptr) {
                        auto p = std::make_shared<wauvio::music::genre::GenrePreset>();
                        p->name = spec.name;
                        base_ptr = p;
                    } else if (!spec.name.empty() && base_ptr->name != spec.name) {
                        auto copy = std::make_shared<wauvio::music::genre::GenrePreset>(*base_ptr);
                        copy->name = spec.name;
                        base_ptr = copy;
                    }

                    auto mp = std::make_shared<MidiGenrePreset>(base_ptr);
                    if (!spec.percussion_kit_name.empty()) {
                        const std::string kit_name = spec.percussion_kit_name;
                        mp->percussion_kit = [kit_name]() {
                            return wauvio::instruments::create_kit_by_name(kit_name);
                        };
                    }
                    for (const auto& [prog, inst_name] : spec.program_overrides) {
                        const std::string iname = inst_name;
                        mp->melodic_program_overrides[prog] = [iname]() {
                            return wauvio::instruments::create_by_name(iname);
                        };
                    }
                    return mp;
                }

                inline MidiGenrePresetPtr load(const std::string& path, std::string* err = nullptr) {
                    std::ifstream f(path);
                    if (!f) { if (err) *err = "cannot open '" + path + "'"; return nullptr; }
                    std::ostringstream ss; ss << f.rdbuf();
                    WmgpSpec spec;
                    if (!parse_spec(ss.str(), spec, err)) return nullptr;
                    std::string dir;
                    try { dir = std::filesystem::path(path).parent_path().string(); } catch (...) {}
                    return instantiate(spec, dir, err);
                }

                inline std::string to_text(const WmgpSpec& s) {
                    std::ostringstream o;
                    o << "# Wauvio MIDI Genre Preset (.wmgp)\n";
                    o << "name \"" << s.name << "\"\n";
                    if (!s.base_genre.empty()) o << "base \"" << s.base_genre << "\"\n";
                    o << "\n[midi]\n";
                    if (!s.percussion_kit_name.empty()) o << "percussion_kit " << s.percussion_kit_name << "\n";
                    for (const auto& [prog, inst] : s.program_overrides) {
                        o << "program " << prog << " " << inst << "\n";
                    }
                    return o.str();
                }

                inline bool save(const std::string& path, const WmgpSpec& s) {
                    std::ofstream f(path);
                    if (!f) return false;
                    f << to_text(s);
                    return static_cast<bool>(f);
                }

                inline bool register_file(const std::string& path, std::string* err = nullptr) {
                    auto p = load(path, err);
                    if (!p) return false;
                    wauvio::midi::genre::add(p);
                    return true;
                }

                inline size_t register_directory(const std::string& dir_path) {
                    namespace fs = std::filesystem;
                    if (!fs::exists(dir_path)) return 0;
                    size_t n = 0;
                    for (const auto& entry : fs::recursive_directory_iterator(dir_path)) {
                        if (entry.is_regular_file() && is_wmgp_path(entry.path().string())) {
                            if (register_file(entry.path().string())) ++n;
                        }
                    }
                    return n;
                }

            } // namespace wmgp
        } // namespace genre
    } // namespace midi
} // namespace wauvio
