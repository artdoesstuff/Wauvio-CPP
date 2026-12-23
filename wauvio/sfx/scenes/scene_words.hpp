#pragma once

#include "scene_pack.hpp"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

// Reads scenes such as "rainy street at night". Every word adds a part (.wscene), and the parts know about each other:
// cars hiss on a wet road, and owls only call after dark. This header holds text only, so the score parser can use it
// without the synthesis engine.
namespace wauvio {
    namespace sfx {
        namespace scenes {
            inline constexpr const char* WSCENE_EXT = ".wscene";

            struct Range { double lo = 0.0, hi = 0.0; };

            /// One line of a part: a `bed` that is always there, or an `event` that comes and goes.
            struct Element {
                std::string name;
                std::vector<std::string> sounds;         ///< ids or .wsfx paths; events pick one each time
                std::vector<std::string> needs, avoids;  ///< `if=` all of these parts, `not=` none of them
                bool   event = false;
                double level = -30.0;                    ///< LUFS: a bed's average, an event's loudest moment when nearest
                double swell = 0.0, slow = 14.0;         ///< dB of drift, and about how many seconds it takes
                double gust  = 0.0;                      ///< dB of movement with the wind, which all elements share
                double width = 1.0;
                // events
                double rate  = 2.0;                      ///< visits per minute, all voices together
                int    voices = 1;                       ///< different birds, dogs, people, each with a place of its own
                Range  count { 1.0, 1.0 };               ///< how many sounds in a row per visit
                Range  gap { 0.5, 0.5 };                 ///< seconds from one to the next; each voice keeps its own pace
                Range  dist { 4.0, 12.0 };               ///< metres away
                Range  pan { -0.9, 0.9 };                ///< where a voice may be, left to right
                Range  dur { 0.0, 0.0 };                 ///< seconds, 0 = as the sound is
                double loose = 0.0;                      ///< 0 an even pace, like steps .. 1 no pace at all, like a crackling fire
                double pitch = 0.0;                      ///< semitones a voice may be higher or lower
                double walk  = 0.0;                      ///< metres per second: the sounds cross from one side to the other
                bool   moves = false;                    ///< the sound moves by itself (a `pass` line); only its side is chosen
                bool   outside = false;                  ///< heard through the walls; set when a scene is put together
            };

            struct Part {
                std::string id, kind = "thing";          ///< place, weather, time, thing or amount
                std::vector<std::string> words, implies;
                std::vector<Element> elements;
                bool   indoors = false;
                std::set<int> versions { 1 };            ///< 1, and every version its options mention, as in `level:2=-40`
                double rate = 1.0;                       ///< multiplies how often events come
                double space_size = 0.0, space_t60 = 0.8, space_damp = 0.6;
            };

            struct Scene {
                std::string text;
                std::set<std::string> tags;
                std::vector<Element> elements;           ///< only the ones that belong here
                std::vector<std::string> unknown;        ///< words no part knows
                std::set<int> versions { 1 };            ///< the versions this scene comes in
                double rate = 1.0, space_size = 40.0, space_t60 = 0.8, space_damp = 0.6;
            };

            namespace detail {
                inline std::vector<std::string> split(const std::string& s, char by) {
                    std::vector<std::string> out; std::string item; std::istringstream in(s);
                    while (std::getline(in, item, by)) if (!item.empty()) out.push_back(item);
                    return out;
                }
                [[noreturn]] inline void fail(const std::string& where, int line, const std::string& what) {
                    throw std::runtime_error(where + " line " + std::to_string(line) + ": " + what);
                }
                inline double number(const std::string& s, const std::string& where, int line) {
                    char* end = nullptr;
                    const double v = std::strtod(s.c_str(), &end);
                    if (s.empty() || *end || !(v > -1e6 && v < 1e6)) fail(where, line, "'" + s + "' is not a number");
                    return v;
                }
                inline Range range(const std::string& s, const std::string& where, int line) {
                    const size_t dots = s.find("..");
                    const double a = number(s.substr(0, dots), where, line);
                    const double b = dots == std::string::npos ? a : number(s.substr(dots + 2), where, line);
                    return { std::min(a, b), std::max(a, b) };
                }
                inline bool is_scene_file(const std::string& s) {
                    const std::string ext = WSCENE_EXT;
                    return s.size() > ext.size() && s.compare(s.size() - ext.size(), ext.size(), ext) == 0;
                }
            }

            /// Reads the text of a .wscene file. Throws std::runtime_error with the line at fault.
            /// An option such as `level:2=-40` counts in version 2 only, and takes the place of the plain `level=` before it.
            inline Part parse_part(const std::string& text, const std::string& id, int version = 1) {
                using namespace detail;
                Part p; p.id = id;
                std::istringstream in(text); std::string raw; int ln = 0;
                while (std::getline(in, raw)) {
                    ++ln;
                    if (const size_t hash = raw.find('#'); hash != std::string::npos) raw.erase(hash);
                    std::istringstream is(raw); std::string cmd, tok; std::vector<std::string> t;
                    if (!(is >> cmd)) continue;
                    while (is >> tok) t.push_back(tok);
                    if (cmd == "words")        p.words = t;
                    else if (cmd == "implies") p.implies = t;
                    else if (cmd == "indoors") p.indoors = true;
                    else if (cmd == "kind" && t.size() == 1) p.kind = t[0];
                    else if (cmd == "rate" && t.size() == 1) p.rate = std::max(0.0, number(t[0], id, ln));
                    else if (cmd == "space") {
                        for (const auto& o : t) {
                            const size_t eq = o.find('='); const std::string k = o.substr(0, eq);
                            const double v = eq == std::string::npos ? 0.0 : number(o.substr(eq + 1), id, ln);
                            if (k == "size") p.space_size = v; else if (k == "t60") p.space_t60 = v; else if (k == "damp") p.space_damp = v;
                            else fail(id, ln, "unknown setting '" + o + "'");
                        }
                    } else if (cmd == "bed" || cmd == "event") {
                        if (t.size() < 3 || t[1] != ":") fail(id, ln, "expected: " + cmd + " <name> : <sound>[|<sound>...] [options]");
                        Element e; e.event = cmd == "event"; e.name = t[0]; e.sounds = split(t[2], '|');
                        if (e.sounds.empty()) fail(id, ln, "no sound given");
                        for (size_t i = 3; i < t.size(); ++i) {
                            if (t[i] == "moves") { e.moves = true; continue; }
                            const size_t eq = t[i].find('=');
                            if (eq == std::string::npos) fail(id, ln, "unknown option '" + t[i] + "'");
                            std::string k = t[i].substr(0, eq); const std::string v = t[i].substr(eq + 1);
                            if (const size_t colon = k.find(':'); colon != std::string::npos) {
                                const double only = number(k.substr(colon + 1), id, ln);
                                if (only < 1.0 || only != static_cast<int>(only)) fail(id, ln, "bad version in '" + t[i] + "'");
                                p.versions.insert(static_cast<int>(only));
                                if (static_cast<int>(only) != version) continue;
                                k.erase(colon);
                            }
                            if (k == "if") { e.needs = split(v, ','); continue; }
                            if (k == "not") { e.avoids = split(v, ','); continue; }
                            const Range r = range(v, id, ln);
                            if (k == "level")       e.level = r.lo;
                            else if (k == "swell")  e.swell = r.lo;
                            else if (k == "slow")   e.slow = std::max(0.5, r.lo);
                            else if (k == "gust")   e.gust = r.lo;
                            else if (k == "width")  e.width = std::clamp(r.lo, 0.0, 1.0);
                            else if (k == "rate")   e.rate = std::clamp(r.lo, 0.0, 600.0);
                            else if (k == "voices") e.voices = std::clamp(static_cast<int>(r.lo), 1, 24);
                            else if (k == "count")  e.count = { std::max(1.0, r.lo), std::clamp(r.hi, 1.0, 400.0) };
                            else if (k == "gap")    e.gap = { std::max(0.02, r.lo), std::max(0.02, r.hi) };
                            else if (k == "dist")   e.dist = { std::max(0.5, r.lo), std::max(0.5, r.hi) };
                            else if (k == "pan")    e.pan = { std::clamp(r.lo, -1.0, 1.0), std::clamp(r.hi, -1.0, 1.0) };
                            else if (k == "dur")    e.dur = r;
                            else if (k == "loose")  e.loose = std::clamp(r.lo, 0.0, 1.0);
                            else if (k == "pitch")  e.pitch = std::clamp(r.lo, 0.0, 24.0);
                            else if (k == "walk")   e.walk = std::max(0.0, r.lo);
                            else fail(id, ln, "unknown option '" + t[i] + "'");
                        }
                        p.elements.push_back(std::move(e));
                    } else fail(id, ln, "unknown line '" + cmd + "'");
                }
                return p;
            }

            /// The built-in parts.
            inline std::vector<Part> parts(int version) {
                std::vector<Part> v;
                for (const PackPart& p : kParts) v.push_back(parse_part(p.text, p.id, version));
                return v;
            }
            inline const std::vector<Part>& parts() {
                static const std::vector<Part> all = parts(1);
                return all;
            }

            /// Every word a scene can use, for help texts and error messages.
            inline std::string known_words() {
                std::string s;
                for (const Part& p : parts()) if (!p.words.empty()) s += (s.empty() ? "" : ", ") + p.words[0];
                return s;
            }

            /// Puts a scene together from its words. A word may also be a .wscene file, looked up in `base_dir`.
            /// A version the scene does not come in sounds like the first.
            inline Scene read(const std::string& text, const std::string& base_dir = {}, int version = 1) {
                Scene sc; sc.text = text;
                const std::vector<Part> all = version == 1 ? parts() : parts(version);
                std::vector<Part> used;
                const auto add = [&](const auto& self, const Part& p) -> void {
                    if (!sc.tags.insert(p.id).second) return;
                    used.push_back(p);
                    for (const auto& other : p.implies)
                        for (const Part& q : all) if (q.id == other) self(self, q);
                };
                static const std::set<std::string> small = { "a", "an", "the", "at", "in", "on", "by", "with", "and", "of", "near", "during", "under", "from", "my", "some", "while", "it", "is", "s" };
                std::istringstream in(text); std::string chunk;
                while (in >> chunk) {
                    if (detail::is_scene_file(chunk)) {
                        std::ifstream f(chunk);
                        const std::string beside = base_dir.empty() ? chunk : base_dir + "/" + chunk;
                        const bool here = static_cast<bool>(f);
                        if (!here) { f.clear(); f.open(beside); }
                        if (!f) throw std::runtime_error("cannot open '" + chunk + "'");
                        std::ostringstream ss; ss << f.rdbuf();
                        const std::string path = here ? chunk : beside;
                        const size_t slash = path.find_last_of("/\\"), from = slash == std::string::npos ? 0 : slash + 1;
                        Part p = parse_part(ss.str(), path.substr(from, path.rfind('.') - from), version);
                        for (Element& e : p.elements) for (std::string& s : e.sounds)       // its .wsfx files are next to it
                            if (s.find(".wsfx") != std::string::npos && s[0] != '/' && slash != std::string::npos) s = path.substr(0, from) + s;
                        add(add, p);
                        continue;
                    }
                    std::string word;
                    for (size_t i = 0; i <= chunk.size(); ++i) {
                        const unsigned char c = i < chunk.size() ? static_cast<unsigned char>(chunk[i]) : ' ';
                        if (std::isalnum(c) || c >= 128) { word.push_back(static_cast<char>(c < 128 ? std::tolower(c) : c)); continue; }
                        if (!word.empty() && !small.count(word)) {
                            bool found = false;
                            for (const Part& p : all)
                                if (std::find(p.words.begin(), p.words.end(), word) != p.words.end()) { add(add, p); found = true; }
                            if (!found) sc.unknown.push_back(word);
                        }
                        word.clear();
                    }
                }
                if (used.empty()) return sc;
                const auto has_kind = [&](const char* k) { return std::any_of(used.begin(), used.end(), [&](const Part& p) { return p.kind == k; }); };
                if (!has_kind("time")) sc.tags.insert("day");
                if (!has_kind("place")) sc.tags.insert("anywhere");
                const bool indoors = std::any_of(used.begin(), used.end(), [](const Part& p) { return p.indoors; });
                if (indoors) sc.tags.insert("indoors");
                for (const Part& p : used) {
                    sc.rate *= p.rate;
                    sc.versions.insert(p.versions.begin(), p.versions.end());
                    if (p.space_size > 0.0 && (!indoors || p.indoors)) { sc.space_size = p.space_size; sc.space_t60 = p.space_t60; sc.space_damp = p.space_damp; }
                    for (Element e : p.elements) {
                        const auto here = [&](const std::string& t) { return sc.tags.count(t) != 0; };
                        if (!std::all_of(e.needs.begin(), e.needs.end(), here) || std::any_of(e.avoids.begin(), e.avoids.end(), here)) continue;
                        e.outside = indoors && !p.indoors && p.kind != "thing";
                        sc.elements.push_back(std::move(e));
                    }
                }
                return sc;
            }
        }
    }
}
