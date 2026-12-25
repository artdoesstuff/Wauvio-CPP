#pragma once

#include "types.hpp"
#include "../sfx/emoji/emoji_sounds.hpp"
#include "../sfx/scenes/scene_words.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <sstream>
#include <set>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace wauvio {
    namespace score {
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

            /// Number at the start of `s`, or a ScoreError that names the line.
            inline double to_double(const std::string& s, int line_no) {
                try {
                    const double v = std::stod(s);
                    if (std::isfinite(v)) return v;
                } catch (const std::exception&) {}
                throw ScoreError("wscore line " + std::to_string(line_no) + ": expected a number, got '" + s + "'");
            }
            inline float to_float(const std::string& s, int line_no) { return static_cast<float>(to_double(s, line_no)); }
            inline int to_int(const std::string& s, int line_no) {
                try { return std::stoi(s); } catch (const std::exception&) {}
                throw ScoreError("wscore line " + std::to_string(line_no) + ": expected a whole number, got '" + s + "'");
            }
            inline uint64_t to_seed(const std::string& s, int line_no) {
                try { return std::stoull(s); } catch (const std::exception&) {}
                throw ScoreError("wscore line " + std::to_string(line_no) + ": expected a seed number, got '" + s + "'");
            }

            /// How often something repeats. Limited, so that a typo cannot fill the memory.
            inline int to_repeat_count(const std::string& s, int line_no) {
                const int n = to_int(s, line_no);
                if (n < 0 || n > 256)
                    throw ScoreError("wscore line " + std::to_string(line_no) + ": repeat count out of range (0..256)");
                return n;
            }

            /// Bar length in quarter-note beats: 4/4 = 4, 3/4 = 3, 6/8 = 3.
            inline double bar_length_beats(int num, int den) noexcept {
                return 4.0 * std::max(1, num) / std::max(1, den);
            }

            inline std::string unquote(const std::string& s) {
                std::string t = trim(s);
                if (t.size() >= 2 && ((t.front() == '"' && t.back() == '"') || (t.front() == '\'' && t.back() == '\'')))
                    return t.substr(1, t.size() - 2);
                return t;
            }

            /// Strip '#' or '//' comments without breaking sharp notes (C#4, F#m7) or quoted strings.
            inline std::string strip_comment(const std::string& line) {
                bool in_sq = false, in_dq = false;
                for (size_t i = 0; i < line.size(); ++i) {
                    const char c = line[i];
                    if (c == '"' && !in_sq) { in_dq = !in_dq; continue; }
                    if (c == '\'' && !in_dq) { in_sq = !in_sq; continue; }
                    if (in_sq || in_dq) continue;
                    if (c == '/' && i + 1 < line.size() && line[i + 1] == '/') {
                        return line.substr(0, i);
                    }
                    if (c == '#') {
                        const bool at_start = (i == 0);
                        const bool after_ws = (!at_start && std::isspace(static_cast<unsigned char>(line[i - 1])));
                        if (at_start || after_ws) {
                            return line.substr(0, i);
                        }
                    }
                }
                return line;
            }

            /// Tokenize a line respecting quotes, parentheses (...), curly braces {...}, and brackets [...].
            inline std::vector<std::string> tokenize_expr(const std::string& s) {
                std::vector<std::string> out;
                size_t i = 0, n = s.size();
                while (i < n) {
                    while (i < n && std::isspace(static_cast<unsigned char>(s[i]))) ++i;
                    if (i >= n) break;
                    if (s[i] == '|') { ++i; continue; } // barline visual separator
                    if (s[i] == '[' || s[i] == ']') {
                        if (s[i] == ']' && i + 1 < n && s[i + 1] == '*') {
                            size_t j = i + 2;
                            while (j < n && std::isdigit(static_cast<unsigned char>(s[j]))) ++j;
                            out.push_back(s.substr(i, j - i));
                            i = j;
                        } else if (s[i] == ']' && i + 1 < n && std::isdigit(static_cast<unsigned char>(s[i + 1]))) {   // ]3:2 or ]5:4*2
                            size_t j = i + 1;
                            while (j < n && (std::isdigit(static_cast<unsigned char>(s[j])) || s[j] == ':' || s[j] == '*')) ++j;
                            out.push_back(s.substr(i, j - i));
                            i = j;
                        } else {
                            out.push_back(std::string(1, s[i]));
                            ++i;
                        }
                        continue;
                    }
                    if (s[i] == '"' || s[i] == '\'') {
                        const char q = s[i];
                        size_t j = i + 1;
                        while (j < n && s[j] != q) ++j;
                        if (j < n) ++j;
                        out.push_back(s.substr(i, j - i));
                        i = j;
                        continue;
                    }
                    size_t start = i;
                    int paren = 0, brace = 0;
                    while (i < n) {
                        const char c = s[i];
                        if (c == '(') ++paren;
                        else if (c == ')' && paren > 0) --paren;
                        else if (c == '{') ++brace;
                        else if (c == '}' && brace > 0) --brace;
                        else if (c == '"' && s.find('"', i + 1) != std::string::npos) i = s.find('"', i + 1);   // key="two words"
                        else if (paren == 0 && brace == 0 && (std::isspace(static_cast<unsigned char>(c)) || c == '[' || c == ']' || c == '|'))
                            break;
                        ++i;
                    }
                    if (i > start) out.push_back(s.substr(start, i - start));
                }
                return out;
            }

            /// Around the notes of a tuplet in the output of expand_repeats(): `\x01` and its ratio, then `\x02`.
            inline constexpr char kTupletBegin = '\x01', kTupletEnd = '\x02';

            /// Speed of a tuplet written `3:2` (three in the time of two): 2/3 of the length.
            inline double tuplet_scale(const std::string& ratio, int line_no) {
                int notes = 0, time = 0;
                char more = 0;
                if (std::sscanf(ratio.c_str(), "%d:%d%c", &notes, &time, &more) != 2 || notes < 1 || time < 1 || notes > 64 || time > 64)
                    throw ScoreError("wscore line " + std::to_string(line_no) + ": expected a tuplet such as [C4/8 D4 E4]3:2, got ']" + ratio + "'");
                return static_cast<double>(time) / notes;
            }

            /// Expand `[ ... ]*N` repeat groups and `[ ... ]3:2` tuplets (supports nesting).
            inline std::vector<std::string> expand_repeats(const std::vector<std::string>& toks, int line_no) {
                struct Frame { std::vector<std::string> items; };
                std::vector<Frame> stack;
                stack.push_back(Frame{});
                for (const auto& t : toks) {
                    if (t == "[") {
                        stack.push_back(Frame{});
                    } else if (!t.empty() && t[0] == ']') {
                        if (stack.size() <= 1)
                            throw ScoreError("wscore line " + std::to_string(line_no) + ": unmatched ']'");
                        int rep = 1;
                        const size_t star = t.find('*');
                        const std::string ratio = t.substr(1, star == std::string::npos ? star : star - 1);
                        if (!ratio.empty()) {
                            tuplet_scale(ratio, line_no);
                            auto& items = stack.back().items;
                            items.insert(items.begin(), kTupletBegin + ratio);
                            items.push_back(std::string(1, kTupletEnd));
                        }
                        if (star != std::string::npos && star + 1 < t.size()) {
                            try { rep = std::stoi(t.substr(star + 1)); }
                            catch (...) { throw ScoreError("wscore line " + std::to_string(line_no) + ": bad repeat count in '" + t + "'"); }
                            if (rep < 0 || rep > 256)
                                throw ScoreError("wscore line " + std::to_string(line_no) + ": repeat count out of range (0..256)");
                        }
                        auto group = std::move(stack.back().items);
                        stack.pop_back();
                        if (stack.back().items.size() + group.size() * static_cast<size_t>(rep) > 1000000)
                            throw ScoreError("wscore line " + std::to_string(line_no) + ": repeats expand to more than a million items");
                        for (int r = 0; r < rep; ++r) {
                            stack.back().items.insert(stack.back().items.end(), group.begin(), group.end());
                        }
                    } else {
                        stack.back().items.push_back(t);
                    }
                }
                if (stack.size() != 1)
                    throw ScoreError("wscore line " + std::to_string(line_no) + ": unclosed '['");
                return stack.back().items;
            }

            inline bool parse_dynamics(const std::string& raw, wauvio::music::Dynamics& out) {
                using D = wauvio::music::Dynamics;
                std::string s = lower_ascii(raw);
                if (!s.empty() && s[0] == '@') s.erase(0, 1);
                if (s == "ppp") { out = D::ppp; return true; }
                if (s == "pp")  { out = D::pp;  return true; }
                if (s == "p")   { out = D::p;   return true; }
                if (s == "mp")  { out = D::mp;  return true; }
                if (s == "mf")  { out = D::mf;  return true; }
                if (s == "f")   { out = D::f;   return true; }
                if (s == "ff")  { out = D::ff;  return true; }
                if (s == "fff") { out = D::fff; return true; }
                return false;
            }

            inline bool parse_articulation(const std::string& raw, wauvio::music::Articulation& out) {
                using A = wauvio::music::Articulation;
                std::string s = lower_ascii(raw);
                if (!s.empty() && s[0] == '!') s.erase(0, 1);
                if (s == "sustain" || s == "norm" || s == "normal") { out = A::Sustain; return true; }
                if (s == "legato" || s == "leg")    { out = A::Legato; return true; }
                if (s == "staccato" || s == "stac") { out = A::Staccato; return true; }
                if (s == "marcato" || s == "marc")  { out = A::Marcato; return true; }
                if (s == "accent" || s == "acc")    { out = A::Accent; return true; }
                if (s == "soft")                    { out = A::Soft; return true; }
                if (s == "hard")                    { out = A::Hard; return true; }
                if (s == "pizz" || s == "pizzicato"){ out = A::Pizzicato; return true; }
                if (s == "trem" || s == "tremolo")  { out = A::Tremolo; return true; }
                if (s == "pm" || s == "palmmute")   { out = A::PalmMute; return true; }
                if (s == "harm" || s == "harmonic") { out = A::Harmonic; return true; }
                if (s == "mute" || s == "muted")    { out = A::Muted; return true; }
                if (s == "fall")                    { out = A::Fall; return true; }
                if (s == "doit")                    { out = A::Doit; return true; }
                if (s == "flutter")                 { out = A::FlutterTongue; return true; }
                if (s == "rim" || s == "rimshot")   { out = A::Rimshot; return true; }
                if (s == "spicc" || s == "spiccato"){ out = A::Spiccato; return true; }
                if (s == "sulpont" || s == "sulponticello") { out = A::SulPonticello; return true; }
                if (s == "collegno")                { out = A::ColLegno; return true; }
                if (s == "stab" || s == "shortstab"){ out = A::ShortStab; return true; }
                if (s == "whisper")                 { out = A::Whisper; return true; }
                if (s == "breath")                  { out = A::Breath; return true; }
                if (s == "hum" || s == "humming")   { out = A::Humming; return true; }
                return false;
            }

            /// Parse a duration string like "/4", "/8.", "/8t", "/2", "/16", or "/1.5b" (explicit beats).
            inline bool parse_duration_spec(const std::string& raw, double& out_beats) {
                if (raw.empty()) return false;
                std::string s = raw;
                if (s[0] == '/') s.erase(0, 1);
                if (s.empty()) return false;

                // Explicit beats: e.g. 1.5b or 3b
                if (s.back() == 'b' || s.back() == 'B') {
                    try {
                        const double b = std::stod(s.substr(0, s.size() - 1));
                        if (!std::isfinite(b) || b <= 0.0) return false;
                        out_beats = b;
                        return true;
                    } catch (...) { return false; }
                }

                int dots = 0;
                bool triplet = false;
                while (!s.empty() && (s.back() == '.' || s.back() == 't' || s.back() == 'T')) {
                    if (s.back() == '.') ++dots;
                    else triplet = true;
                    s.pop_back();
                }
                if (s.empty()) return false;
                double denom = 0.0;
                try {
                    size_t pos = 0;
                    denom = std::stod(s, &pos);
                    if (pos != s.size() || !std::isfinite(denom) || denom <= 0.0) return false;
                } catch (...) { return false; }

                double beats = 4.0 / denom;
                double add = beats * 0.5;
                for (int d = 0; d < dots; ++d) { beats += add; add *= 0.5; }
                if (triplet) beats *= (2.0 / 3.0);
                out_beats = beats;
                return true;
            }

            /// Parse pitch class from start of string (e.g. "C#", "Bb", "F"). Returns consumed chars.
            inline size_t parse_pitch_class_prefix(const std::string& s, int& pc) {
                if (s.empty()) return 0;
                const char ch = static_cast<char>(std::toupper(static_cast<unsigned char>(s[0])));
                int base = -1;
                switch (ch) {
                    case 'C': base = 0; break;
                    case 'D': base = 2; break;
                    case 'E': base = 4; break;
                    case 'F': base = 5; break;
                    case 'G': base = 7; break;
                    case 'A': base = 9; break;
                    case 'B': base = 11; break;
                    default: return 0;
                }
                size_t used = 1;
                if (used < s.size()) {
                    if (s[used] == '#') { base = (base + 1) % 12; ++used; }
                    else if (s[used] == 'b') { base = (base + 11) % 12; ++used; }
                }
                pc = base;
                return used;
            }

            /// Parse a single pitch like "C4", "F#5", "Bb3", "m60".
            inline bool parse_single_pitch(const std::string& s, int& midi_out) {
                if (s.empty()) return false;
                if ((s[0] == 'm' || s[0] == 'M') && s.size() >= 2 && (std::isdigit(static_cast<unsigned char>(s[1])) || s[1] == '-')) {
                    try {
                        size_t pos = 0;
                        int m = std::stoi(s.substr(1), &pos);
                        if (pos + 1 != s.size() || m < 0 || m > 127) return false;
                        midi_out = m;
                        return true;
                    } catch (...) { return false; }
                }
                int pc = 0;
                const size_t used = parse_pitch_class_prefix(s, pc);
                if (used == 0 || used >= s.size()) return false;
                try {
                    size_t pos = 0;
                    int oct = std::stoi(s.substr(used), &pos);
                    if (used + pos != s.size() || oct < -1 || oct > 9) return false;
                    const int m = (oct + 1) * 12 + pc;
                    if (m < 0 || m > 127) return false;
                    midi_out = m;
                    return true;
                } catch (...) { return false; }
            }

            /// Parse a chord symbol like "Cmaj7", "Am7", "F#m", "Bbadd9", "Gsus4", "Ddim", "C/E".
            inline bool parse_chord_symbol(const std::string& raw, int default_octave, std::vector<int>& out_notes) {
                if (raw.empty() || !std::isupper(static_cast<unsigned char>(raw[0]))) return false;
                int root_pc = 0;
                const size_t used = parse_pitch_class_prefix(raw, root_pc);
                if (used == 0) return false;

                std::string qual = raw.substr(used);
                // Must NOT look like a pitched note (e.g. C4, F#-1)
                int pitch = 0;
                if (!qual.empty() && (parse_single_pitch(raw, pitch) || qual[0] == '-')) return false;

                int bass_pc = -1;
                const size_t slash = qual.find('/');
                if (slash != std::string::npos) {
                    int bpc = 0;
                    const std::string bstr = qual.substr(slash + 1);
                    const size_t bused = parse_pitch_class_prefix(bstr, bpc);
                    if (bused != 0 && bused == bstr.size()) {
                        bass_pc = bpc;
                        qual = qual.substr(0, slash);
                    } else {
                        return false;
                    }
                }

                std::vector<int> iv;
                if (qual.empty() || qual == "maj" || qual == "M")        iv = {0, 4, 7};
                else if (qual == "m" || qual == "min")                   iv = {0, 3, 7};
                else if (qual == "5" || qual == "pow")                   iv = {0, 7, 12};
                else if (qual == "dim")                                  iv = {0, 3, 6};
                else if (qual == "aug" || qual == "+")                   iv = {0, 4, 8};
                else if (qual == "sus2")                                 iv = {0, 2, 7};
                else if (qual == "sus4" || qual == "sus")                iv = {0, 5, 7};
                else if (qual == "6")                                    iv = {0, 4, 7, 9};
                else if (qual == "m6")                                   iv = {0, 3, 7, 9};
                else if (qual == "7" || qual == "dom7")                  iv = {0, 4, 7, 10};
                else if (qual == "7b9")                                  iv = {0, 4, 7, 10, 13};
                else if (qual == "7#9")                                  iv = {0, 4, 7, 10, 15};
                else if (qual == "maj7" || qual == "M7")                 iv = {0, 4, 7, 11};
                else if (qual == "m7" || qual == "min7")                 iv = {0, 3, 7, 10};
                else if (qual == "mMaj7")                                iv = {0, 3, 7, 11};
                else if (qual == "dim7")                                 iv = {0, 3, 6, 9};
                else if (qual == "m7b5" || qual == "halfdim")            iv = {0, 3, 6, 10};
                else if (qual == "add9")                                 iv = {0, 4, 7, 14};
                else if (qual == "madd9")                                iv = {0, 3, 7, 14};
                else if (qual == "9" || qual == "dom9")                  iv = {0, 4, 7, 10, 14};
                else if (qual == "maj9" || qual == "M9")                 iv = {0, 4, 7, 11, 14};
                else if (qual == "m9")                                   iv = {0, 3, 7, 10, 14};
                else if (qual == "7sus4")                                iv = {0, 5, 7, 10};
                else return false;

                const int root_midi = std::clamp((default_octave + 1) * 12 + root_pc, 24, 96);
                out_notes.clear();
                if (bass_pc >= 0 && bass_pc != root_pc) {
                    int b = (default_octave) * 12 + bass_pc;
                    while (b >= root_midi) b -= 12;
                    if (b >= 24) out_notes.push_back(b);
                }
                for (int semis : iv) {
                    const int m = root_midi + semis;
                    if (m >= 0 && m <= 127) out_notes.push_back(m);
                }
                return !out_notes.empty();
            }

            /// Map friendly drum piece names to General MIDI percussion note numbers.
            inline int resolve_drum_note(const std::string& raw) {
                const std::string s = lower_ascii(raw);
                if (s == "kick" || s == "bd" || s == "bassdrum")         return 36;
                if (s == "kick2")                                        return 35;
                if (s == "rim" || s == "sidestick")                      return 37;
                if (s == "snare" || s == "sd")                           return 38;
                if (s == "clap" || s == "cp" || s == "handclap")         return 39;
                if (s == "snare2" || s == "esnare")                      return 40;
                if (s == "ftom" || s == "lowfloortom")                   return 41;
                if (s == "hat" || s == "ch" || s == "hihat" || s == "hh")return 42;
                if (s == "ftom2" || s == "hifloortom")                   return 43;
                if (s == "pedal" || s == "ph" || s == "pedalhat")        return 44;
                if (s == "ltom" || s == "lowtom")                        return 45;
                if (s == "ohat" || s == "oh" || s == "openhat")          return 46;
                if (s == "mtom" || s == "midtom")                        return 47;
                if (s == "mtom2")                                        return 48;
                if (s == "crash" || s == "cr")                           return 49;
                if (s == "htom" || s == "hitom")                         return 50;
                if (s == "ride" || s == "rd")                            return 51;
                if (s == "china")                                        return 52;
                if (s == "bell" || s == "ridebell")                      return 53;
                if (s == "tamb" || s == "tambourine")                    return 54;
                if (s == "splash")                                       return 55;
                if (s == "cowbell" || s == "cb")                         return 56;
                if (s == "crash2")                                       return 57;
                if (s == "ride2")                                        return 59;
                if (s == "bongo" || s == "hbongo")                       return 60;
                if (s == "lbongo")                                       return 61;
                if (s == "conga" || s == "hconga")                       return 63;
                if (s == "lconga")                                       return 64;
                if (s == "timbale")                                      return 65;
                if (s == "agogo")                                        return 67;
                if (s == "cabasa")                                       return 69;
                if (s == "shaker" || s == "maracas")                     return 70;
                if (s == "clave" || s == "claves")                       return 75;
                if (s == "woodblock" || s == "wb")                       return 76;
                if (s == "triangle")                                     return 81;
                if (s.size() >= 2 && (s[0] == 'n' || s[0] == 'm') && std::isdigit(static_cast<unsigned char>(s[1]))) {
                    try { return std::clamp(std::stoi(s.substr(1)), 0, 127); } catch (...) {}
                }
                if (!s.empty() && std::isdigit(static_cast<unsigned char>(s[0]))) {
                    try { return std::clamp(std::stoi(s), 0, 127); } catch (...) {}
                }
                return -1;
            }

            /// Bjorklund's algorithm for Euclidean rhythms E(k, n, rot).
            inline std::vector<bool> euclidean_rhythm(int k, int n, int rot = 0) {
                if (n <= 0) return {};
                k = std::clamp(k, 0, n);
                if (k == 0) return std::vector<bool>(static_cast<size_t>(n), false);
                if (k == n) return std::vector<bool>(static_cast<size_t>(n), true);

                std::vector<std::vector<bool>> seqs;
                seqs.reserve(static_cast<size_t>(n));
                for (int i = 0; i < k; ++i) seqs.push_back({true});
                for (int i = k; i < n; ++i) seqs.push_back({false});

                int count_ones = k;
                int count_rem  = n - k;
                while (count_rem > 1) {
                    const int pairs = std::min(count_ones, count_rem);
                    for (int i = 0; i < pairs; ++i) {
                        const auto& tail = seqs.back();
                        seqs[static_cast<size_t>(i)].insert(seqs[static_cast<size_t>(i)].end(), tail.begin(), tail.end());
                        seqs.pop_back();
                    }
                    count_ones = pairs;
                    count_rem  = static_cast<int>(seqs.size()) - pairs;
                }

                std::vector<bool> pat;
                pat.reserve(static_cast<size_t>(n));
                for (const auto& s : seqs) pat.insert(pat.end(), s.begin(), s.end());

                if (rot != 0 && !pat.empty()) {
                    const int r = ((rot % n) + n) % n;
                    std::rotate(pat.begin(), pat.begin() + (n - r) % n, pat.end());
                }
                return pat;
            }

            /// Every effect name render.hpp's append_fx_specs() understands. Keep the two in step.
            inline bool is_known_fx(const std::string& name) {
                static const std::set<std::string> names = {
                    "reverb", "rev", "delay", "echo", "syncdelay", "tempo_delay", "duck", "pump", "sidechain_duck",
                    "syncmod", "autofilt", "syncgate", "synctrem", "syncpan", "chorus", "eq", "comp", "compressor",
                    "limiter", "lim", "gate", "sat", "saturator", "drive", "crush", "bitcrusher", "trem", "tremolo",
                    "autopan", "width", "imager", "utility", "gain", "room", "softlimit",
                    "tape", "vinyl", "shimmer", "deess", "deesser", "transient"
                };
                return names.count(name) != 0;
            }

            /// Parse FX spec like `reverb(decay=1.8,mix=0.25)` or `comp(-18,4)` or `reverb`.
            inline bool parse_fx_spec(const std::string& raw, FxSpec& out) {
                std::string s = trim(raw);
                if (s.empty()) return false;
                out = FxSpec{};
                const size_t lp = s.find('(');
                if (lp == std::string::npos) {
                    out.name = lower_ascii(s);
                    return !out.name.empty();
                }
                const size_t rp = s.rfind(')');
                if (rp == std::string::npos || rp < lp) return false;
                out.name = lower_ascii(trim(s.substr(0, lp)));
                const std::string body = s.substr(lp + 1, rp - lp - 1);
                std::istringstream is(body);
                std::string item;
                while (std::getline(is, item, ',')) {
                    item = trim(item);
                    if (item.empty()) continue;
                    const size_t eq = item.find('=');
                    if (eq != std::string::npos) {
                        const std::string k = lower_ascii(trim(item.substr(0, eq)));
                        const std::string v = unquote(item.substr(eq + 1));
                        out.named_str[k] = v;
                        try { out.named[k] = std::stod(v); } catch (...) {}
                    } else {
                        try { out.positional.push_back(std::stod(item)); } catch (...) {}
                    }
                }
                return !out.name.empty();
            }

            /// Parse a single melodic/vocal note token (e.g. `C4/8`, `F#4~A4:き/4.`, `(C4 E4 G4)/2@ff!stac`, `Cmaj7/2`).
            struct ParseCursor {
                double beat           = 0.0;
                double default_dur    = 1.0; // quarter note
                int    default_octave = 4;
                int    transpose      = 0;
                wauvio::music::Dynamics     dyn = wauvio::music::Dynamics::mf;
                wauvio::music::Articulation art = wauvio::music::Articulation::Sustain;
                double expression     = 1.0;
                double gate           = 1.0;
                double drum_step      = 0.25; // 16th note
                std::vector<double> tuplets;  // length factors of the tuplets around the cursor
                std::shared_ptr<const ChordStyle> chord_style;
                std::shared_ptr<const Groove>     groove;
                bool   guitar_shapes  = false;

                double tuplet_factor() const { double f = 1.0; for (double t : tuplets) f *= t; return f; }
            };

            /// `D.DU.UDU 8 20ms`, `40ms up`, `alt 16`. `beat` is where a pattern starts counting.
            inline std::shared_ptr<const ChordStyle> parse_strum(const std::string& text, double beat, double base_beat, int line_no) {
                ChordStyle st;
                st.from_beat = beat;
                for (const std::string& t : tokenize_expr(text)) {
                    const std::string lt = lower_ascii(t);
                    double ms = 0.0;
                    if (lt == "off") return nullptr;
                    if (lt == "down")     st.direction = ChordStyle::Direction::Down;
                    else if (lt == "up")  st.direction = ChordStyle::Direction::Up;
                    else if (lt == "alt") st.direction = ChordStyle::Direction::Alternate;
                    else if (lt.rfind("from=", 0) == 0) st.from_beat = base_beat + to_double(lt.substr(5), line_no);
                    else if (lt.size() > 2 && lt.compare(lt.size() - 2, 2, "ms") == 0 && (ms = to_double(lt, line_no)) >= 0.0 && ms <= 2000.0) st.spread_ms = ms;
                    else if (t.find_first_not_of("DdUuxX.-") == std::string::npos) {
                        for (char c : t) st.pattern += c == 'X' ? 'x' : c == '-' ? '.' : c;
                    }
                    else if (std::isdigit(static_cast<unsigned char>(t[0])) && parse_duration_spec(t, st.step_beats) && st.step_beats >= 1.0 / 32.0) {}
                    else throw ScoreError("wscore line " + std::to_string(line_no) + ": strum expects off, down, up, alt, a time such as 30ms or strokes such as D.DU.UDU, got '" + t + "'");
                }
                if (st.pattern.find_first_not_of('.') == std::string::npos && !st.pattern.empty())
                    throw ScoreError("wscore line " + std::to_string(line_no) + ": the strum pattern has no strokes");
                return std::make_shared<const ChordStyle>(std::move(st));
            }

            /// `up 16`, `updown 8t oct=2 gate=0.6`, `1323 16 ring`
            inline std::shared_ptr<const ChordStyle> parse_arp(const std::string& text, int line_no) {
                static const std::set<std::string> orders = { "up", "down", "updown", "downup", "random", "written" };
                const auto bad = [&](const std::string& t) {
                    return ScoreError("wscore line " + std::to_string(line_no) + ": arp expects off, up, down, updown, downup, random, written or steps such as 1323, "
                                      "then a note length, oct=, gate=, seed= or ring, got '" + t + "'");
                };
                ChordStyle st;
                st.kind = ChordStyle::Kind::Arp;
                bool has_order = false;
                for (const std::string& t : tokenize_expr(text)) {
                    const std::string lt = lower_ascii(t);
                    if (lt == "off") return nullptr;
                    if (orders.count(lt)) { st.order = lt; has_order = true; }
                    else if (lt == "ring") st.ring = true;
                    else if (lt.rfind("oct=", 0) == 0)  st.octaves = std::clamp(to_int(lt.substr(4), line_no), 1, 6);
                    else if (lt.rfind("gate=", 0) == 0) st.gate = std::clamp(to_double(lt.substr(5), line_no), 0.01, 1.0);
                    else if (lt.rfind("seed=", 0) == 0) st.seed = to_seed(lt.substr(5), line_no);
                    else if (!has_order && lt.find_first_not_of("123456789.()") == std::string::npos && lt.find_first_of("123456789") != std::string::npos) {
                        int open = 0;                                // steps: brackets in pairs, one inside the other makes no sense
                        for (char c : lt) { open += c == '(' ? 1 : c == ')' ? -1 : 0; if (open < 0 || open > 1) throw bad(t); }
                        if (open != 0) throw bad(t);
                        st.order = lt;
                        has_order = true;
                    }
                    else if (std::isdigit(static_cast<unsigned char>(t[0])) && parse_duration_spec(t, st.step_beats) && st.step_beats >= 1.0 / 32.0) {}
                    else throw bad(t);
                }
                return std::make_shared<const ChordStyle>(std::move(st));
            }

            using GrooveBook = std::map<std::string, std::shared_ptr<const Groove>>;

            /// `laidback`, `laidback 0.5`, `swing=58 snare=12 loose=4`, `funk late=5`, `off`
            inline std::shared_ptr<const Groove> parse_groove(const std::string& text, const GrooveBook& own, int line_no) {
                const std::string here = "wscore line " + std::to_string(line_no) + ": ";
                Groove g;
                bool named = false;
                const auto numbers = [&](const std::string& list, double lo, double hi) {
                    std::vector<double> out;
                    std::istringstream is(list);
                    std::string item;
                    while (std::getline(is, item, ',')) {
                        const double v = to_double(item, line_no);
                        if (v < lo || v > hi) throw ScoreError(here + "'" + item + "' in the groove is out of range");
                        out.push_back(v);
                    }
                    return out;
                };
                const auto one = [&](const std::string& v, double lo, double hi) {
                    const double x = to_double(v, line_no);
                    if (x < lo || x > hi) throw ScoreError(here + "'" + v + "' in the groove is out of range");
                    return x;
                };
                for (const std::string& t : tokenize_expr(text)) {
                    const std::string lt = lower_ascii(t);
                    const size_t eq = lt.find('=');
                    if (eq == std::string::npos) {
                        if (lt == "off") return std::make_shared<const Groove>();
                        if (std::isdigit(static_cast<unsigned char>(lt[0])) || lt[0] == '.') { g.amount = one(lt, 0.0, 2.0); continue; }
                        if (const auto it = own.find(lt); it != own.end()) g = *it->second;
                        else if (named || !find_groove(lt, g)) {
                            std::string known;
                            for (const auto& n : groove_names()) known += (known.empty() ? "" : ", ") + n;
                            for (const auto& [n, unused] : own) { (void)unused; known += ", " + n; }
                            throw ScoreError(here + "unknown groove '" + t + "'; there are: " + known);
                        }
                        named = true;
                        continue;
                    }
                    const std::string k = lt.substr(0, eq), v = lt.substr(eq + 1);
                    if (k == "amount") { g.amount = one(v, 0.0, 2.0); continue; }
                    g.name.clear();                                  // changed, so no longer the built-in one
                    if (k == "swing" || k == "swing16")  g.swing = one(v, 25.0, 85.0);
                    else if (k == "swing8")              g.swing8 = one(v, 25.0, 85.0);
                    else if (k == "late")                g.late_ms = one(v, -500.0, 500.0);
                    else if (k == "loose")               g.loose_ms = one(v, 0.0, 200.0);
                    else if (k == "loose_level")         g.loose_level = one(v, 0.0, 1.0);
                    else if (k == "timing")              g.timing_ms = numbers(v, -500.0, 500.0);
                    else if (k == "level")               g.level = numbers(v, 0.0, 4.0);
                    else if (k == "step") {
                        if (!parse_duration_spec(v, g.step_beats) || g.step_beats < 1.0 / 32.0) throw ScoreError(here + "bad groove step '" + v + "'");
                    }
                    else if (const int drum = resolve_drum_note(k); drum >= 0) g.drum_ms[drum] = one(v, -500.0, 500.0);
                    else throw ScoreError(here + "unknown groove setting '" + t + "'");
                }
                return std::make_shared<const Groove>(std::move(g));
            }

            inline bool parse_voicing(const std::string& text, int line_no) {
                const std::string v = lower_ascii(unquote(text));
                if (v == "guitar") return true;
                if (v == "close" || v == "off") return false;
                throw ScoreError("wscore line " + std::to_string(line_no) + ": voicing expects guitar or close, got '" + text + "'");
            }

            /// `strum=D.DU.UDU,16` on a track or after a chord: commas stand for spaces.
            inline std::string option_words(std::string v) {
                v = unquote(v);
                std::replace(v.begin(), v.end(), ',', ' ');
                return v;
            }

            /// An emoji met in a track. Where it plays is settled once everything is parsed, because a later
            /// `-` can still lengthen its note and a later line can still change the swing.
            struct EmojiHit {
                std::string key;
                std::string track;
                TrackKind   kind = TrackKind::Instrument;
                int         note = -1;        ///< index of the note it belongs to, or -1 for `beat`
                double      where = 0.0;      ///< position inside that note, 0..1
                double      beat = 0.0;
                double      length_beats = 0.0; ///< written length, or 0
                float       gain = 1.0f;
                bool        swings = true;
                std::shared_ptr<const Groove> groove;
            };

            /// Level of an emoji written with a dynamic (`📸@p`), relative to mf.
            inline float emoji_gain(wauvio::music::Dynamics d) {
                return static_cast<float>(wauvio::music::dynamics_to_velocity(d) / wauvio::music::dynamics_to_velocity(wauvio::music::Dynamics::mf));
            }

            /// `12` = 12 ms late, `-8` = early, `12:-30` = also released 30 ms sooner.
            inline void parse_timing(const std::string& s, NoteEvent& ev, int line_no) {
                const size_t colon = s.find(':');
                const auto ms = [&](const std::string& v) {
                    const double x = to_double(v, line_no);
                    if (!std::isfinite(x) || std::fabs(x) > 10000.0) throw ScoreError("wscore line " + std::to_string(line_no) + ": bad timing '" + s + "'");
                    return x;
                };
                ev.start_shift_ms = ms(s.substr(0, colon));
                ev.end_shift_ms   = colon == std::string::npos ? 0.0 : ms(s.substr(colon + 1));
            }

            inline void parse_melodic_token(const std::string& raw_tok,
                                            TrackDef& track,
                                            ParseCursor& cur,
                                            std::vector<EmojiHit>& emojis,
                                            int line_no)
            {
                if (raw_tok.empty()) return;
                if (raw_tok[0] == kTupletBegin) { cur.tuplets.push_back(tuplet_scale(raw_tok.substr(1), line_no)); return; }
                if (raw_tok[0] == kTupletEnd)   { cur.tuplets.pop_back(); return; }

                // Standalone dynamic or articulation state toggles
                if (raw_tok[0] == '@') {
                    wauvio::music::Dynamics d;
                    if (parse_dynamics(raw_tok, d)) { cur.dyn = d; return; }
                }
                if (raw_tok[0] == '!') {
                    wauvio::music::Articulation a;
                    if (parse_articulation(raw_tok, a)) { cur.art = a; return; }
                }

                // Standalone note-modifier attached to previous event (e.g. `vib=0.5,5.5,0.15`, `novib`, `porta=0.05`, `orn=scoop`, `expr=0.8`)
                auto apply_extra_to = [&](NoteEvent& ev, const std::string& ex) -> bool {
                    const std::string lx = lower_ascii(ex);
                    if (lx == "novib") { ev.vibrato_depth = 0.0f; return true; }
                    if (lx.rfind("vib=", 0) == 0) {
                        float d = 0.35f, rt = -1.f, dl = -1.f;
                        std::sscanf(ex.c_str() + 4, "%f,%f,%f", &d, &rt, &dl);
                        ev.vibrato_depth = d; ev.vibrato_rate = rt; ev.vibrato_delay = dl;
                        return true;
                    }
                    if (lx.rfind("porta=", 0) == 0) { ev.portamento = to_float(ex.substr(6), line_no); return true; }
                    if (lx.rfind("expr=", 0) == 0)  { ev.expression = to_double(ex.substr(5), line_no); return true; }
                    if (lx.rfind("timing=", 0) == 0) { parse_timing(ex.substr(7), ev, line_no); return true; }
                    if (lx.rfind("strum=", 0) == 0 || lx.rfind("arp=", 0) == 0) {
                        if (track.kind != TrackKind::Instrument) throw ScoreError("wscore line " + std::to_string(line_no) + ": '" + ex + "' is for instruments only");
                        const std::string words = option_words(ex.substr(ex.find('=') + 1));
                        ev.chord_style = lx[0] == 's' ? parse_strum(words, ev.start_beat, 0.0, line_no) : parse_arp(words, line_no);
                        return true;
                    }
                    if (lx.rfind("pan=", 0) == 0)   { ev.pan = std::clamp(to_double(ex.substr(4), line_no), -1.0, 1.0); return true; }
                    if (lx.rfind("orn=", 0) == 0) {
                        const std::string v = ex.substr(4);
                        const size_t c = v.find(',');
                        ev.ornament = (c == std::string::npos) ? v : v.substr(0, c);
                        if (c != std::string::npos) ev.ornament_depth = to_float(v.substr(c + 1), line_no);
                        return true;
                    }
                    if (lx.rfind("persona=", 0) == 0) {
                        const std::string v = ex.substr(8);
                        const size_t c = v.find(',');
                        ev.persona = (c == std::string::npos) ? v : v.substr(0, c);
                        if (c != std::string::npos) ev.persona_amount = to_float(v.substr(c + 1), line_no);
                        return true;
                    }
                    if (lx.rfind("phrasing=", 0) == 0) {
                        const std::string v = ex.substr(9);
                        const size_t c = v.find(',');
                        ev.phrasing = (c == std::string::npos) ? v : v.substr(0, c);
                        if (c != std::string::npos) ev.phrasing_amount = to_float(v.substr(c + 1), line_no);
                        return true;
                    }
                    return false;
                };

                if (!track.events.empty()) {
                    if (raw_tok == "novib" || raw_tok.find('=') != std::string::npos) {
                        if (apply_extra_to(track.events.back(), raw_tok)) return;
                    }
                }

                // Split out inline modifiers (@dyn, !art) and :lyric and /duration
                // Respect (...) and {...} so we don't split inside them.
                std::string tok = raw_tok;
                wauvio::music::Dynamics note_dyn = cur.dyn;
                wauvio::music::Articulation note_art = cur.art;
                std::string lyric;
                double dur_beats = cur.default_dur;
                bool has_explicit_dur = false;
                bool has_explicit_dyn = false;

                // Extract trailing @dyn or !art outside () and {}
                auto strip_suffix = [&](char marker, std::string& extracted) -> bool {
                    int par = 0, br = 0;
                    for (size_t i = 0; i < tok.size(); ++i) {
                        if (tok[i] == '(') ++par;
                        else if (tok[i] == ')' && par > 0) --par;
                        else if (tok[i] == '{') ++br;
                        else if (tok[i] == '}' && br > 0) --br;
                        else if (par == 0 && br == 0 && tok[i] == marker && i > 0) {
                            size_t end = i + 1;
                            while (end < tok.size() && tok[end] != '@' && tok[end] != '!' && tok[end] != '/' && tok[end] != ':') ++end;
                            extracted = tok.substr(i, end - i);
                            tok.erase(i, end - i);
                            return true;
                        }
                    }
                    return false;
                };

                std::string ex;
                while (strip_suffix('@', ex)) {
                    if (!parse_dynamics(ex, note_dyn))
                        throw ScoreError("wscore line " + std::to_string(line_no) + ": unknown dynamic '" + ex + "'");
                    has_explicit_dyn = true;
                }
                while (strip_suffix('!', ex)) {
                    if (!parse_articulation(ex, note_art))
                        throw ScoreError("wscore line " + std::to_string(line_no) + ": unknown articulation '" + ex + "'");
                }

                // Extract :lyric (supports C4:あ/8 and C4/8:あ and C4:{k a}/8)
                {
                    int par = 0, br = 0;
                    for (size_t i = 0; i < tok.size(); ++i) {
                        if (tok[i] == '(') ++par;
                        else if (tok[i] == ')' && par > 0) --par;
                        else if (tok[i] == '{') ++br;
                        else if (tok[i] == '}' && br > 0) --br;
                        else if (par == 0 && br == 0 && tok[i] == ':') {
                            size_t end = i + 1;
                            int lbr = 0;
                            while (end < tok.size()) {
                                if (tok[end] == '{') ++lbr;
                                else if (tok[end] == '}' && lbr > 0) --lbr;
                                else if (lbr == 0 && tok[end] == '/') break;
                                ++end;
                            }
                            lyric = unquote(tok.substr(i + 1, end - (i + 1)));
                            tok.erase(i, end - i);
                            break;
                        }
                    }
                }

                // Extract /duration (from the LAST '/' outside (), provided it parses as a duration — so slash chords like C/G/2 work!)
                {
                    int par = 0;
                    size_t last_slash = std::string::npos;
                    for (size_t i = 0; i < tok.size(); ++i) {
                        if (tok[i] == '(') ++par;
                        else if (tok[i] == ')' && par > 0) --par;
                        else if (par == 0 && tok[i] == '/') last_slash = i;
                    }
                    if (last_slash != std::string::npos) {
                        double d = 0.0;
                        if (parse_duration_spec(tok.substr(last_slash), d)) {
                            dur_beats = d;
                            has_explicit_dur = true;
                            tok.erase(last_slash);
                        }
                    }
                }
                if (has_explicit_dur) cur.default_dur = dur_beats;
                dur_beats *= cur.tuplet_factor();

                const auto play_emoji = [&](const wauvio::emoji::Found& e, int note, double where, double length) {
                    EmojiHit hit;
                    hit.key = e.key;
                    hit.track = track.name;
                    hit.kind = track.kind;
                    hit.note = note;
                    hit.where = where;
                    hit.beat = cur.beat;
                    hit.length_beats = length;
                    hit.swings = cur.tuplets.empty();
                    hit.groove = cur.groove;
                    if (note < 0 && has_explicit_dyn) hit.gain = emoji_gain(note_dyn);
                    emojis.push_back(std::move(hit));
                };

                // An emoji of its own: `📸` plays here and takes no time, `📸/4` takes a quarter note.
                if (wauvio::emoji::starts_with_emoji(tok)) {
                    std::string rest = tok;
                    const auto found = wauvio::emoji::extract(rest);
                    if (!trim(rest).empty() || !lyric.empty())
                        throw ScoreError("wscore line " + std::to_string(line_no) + ": put a space between '" + tok.substr(0, wauvio::emoji::match(tok, 0)) + "' and the note in '" + raw_tok + "'");
                    for (const auto& e : found) play_emoji(e, -1, 0.0, has_explicit_dur ? dur_beats : 0.0);
                    if (has_explicit_dur) cur.beat += dur_beats;
                    return;
                }

                // Emojis in the lyric play where they stand in it: `C4:た📸` at the end of the note.
                const auto lyric_emojis = wauvio::emoji::extract(lyric);
                if (!lyric_emojis.empty() && trim(lyric).empty() && track.kind == TrackKind::Vocal) {   // nothing left to sing
                    for (const auto& e : lyric_emojis) play_emoji(e, -1, 0.0, dur_beats);
                    cur.beat += dur_beats;
                    return;
                }

                // Tie/extend previous note (`-` or `-/8`)
                if (tok == "-") {
                    if (!track.events.empty()) {
                        track.events.back().duration_beats += dur_beats;
                    }
                    cur.beat += dur_beats;
                    return;
                }

                // Rest (`r`, `R`, `_`, `.`)
                if (tok == "r" || tok == "R" || tok == "_" || tok == ".") {
                    cur.beat += dur_beats;
                    return;
                }

                NoteEvent ev;
                ev.start_beat     = cur.beat;
                ev.duration_beats = dur_beats;
                ev.dynamics       = note_dyn;
                ev.articulation   = note_art;
                ev.expression     = cur.expression;
                ev.gate           = cur.gate;
                ev.chord_style    = cur.chord_style;
                ev.groove         = cur.groove;
                ev.straight       = !cur.tuplets.empty();
                ev.lyric          = lyric;

                // Explicit chord `(C4 E4 G4)`
                if (tok.size() >= 2 && tok.front() == '(' && tok.back() == ')') {
                    std::istringstream cis(tok.substr(1, tok.size() - 2));
                    std::string p;
                    while (cis >> p) {
                        int m = 0;
                        if (!parse_single_pitch(p, m))
                            throw ScoreError("wscore line " + std::to_string(line_no) + ": invalid pitch '" + p + "' inside chord '" + raw_tok + "'");
                        ev.midi_notes.push_back(std::clamp(m + cur.transpose, 0, 127));
                    }
                }
                // Glide `C4~E4`
                else if (const size_t tilde = tok.find('~'); tilde != std::string::npos) {
                    int m0 = 0, m1 = 0;
                    if (!parse_single_pitch(tok.substr(0, tilde), m0) ||
                        !parse_single_pitch(tok.substr(tilde + 1), m1))
                        throw ScoreError("wscore line " + std::to_string(line_no) + ": invalid glide '" + raw_tok + "'");
                    ev.glide_from_midi = std::clamp(m0 + cur.transpose, 0, 127);
                    ev.midi_notes.push_back(std::clamp(m1 + cur.transpose, 0, 127));
                }
                // Single pitch `C4`, `F#5`, `m60`
                else {
                    int m = 0;
                    if (cur.guitar_shapes && (tok.back() == '7' || tok.back() == '9') && parse_single_pitch(tok, m) && tok[0] != 'm') {
                        tok.insert(tok.size() - 1, "dom");       // above the last fret, so `G7` can only be the chord
                    }
                    if (parse_single_pitch(tok, m)) {
                        ev.midi_notes.push_back(std::clamp(m + cur.transpose, 0, 127));
                    } else {
                        // Try chord symbol `Cmaj7`, `Am7`, `F#m`, `C/G`
                        std::vector<int> cnotes;
                        if (parse_chord_symbol(tok, cur.default_octave, cnotes)) {
                            if (cur.guitar_shapes) cnotes = guitar_voicing(cnotes);
                            for (int cn : cnotes) ev.midi_notes.push_back(std::clamp(cn + cur.transpose, 0, 127));
                        } else {
                            throw ScoreError("wscore line " + std::to_string(line_no) + ": unrecognized token '" + raw_tok + "'");
                        }
                    }
                }

                track.events.push_back(std::move(ev));
                for (const auto& e : lyric_emojis) play_emoji(e, static_cast<int>(track.events.size()) - 1, e.where, 0.0);
                cur.beat += dur_beats;
            }

            /// Parse a drum grid / Euclidean line into a Drums track, returning the total beats spanned by this lane.
            inline double parse_drum_lane(int drum_midi,
                                          const std::string& pattern_str,
                                          TrackDef& track,
                                          double lane_start_beat,
                                          double step_beats,
                                          int line_no)
            {
                std::string s = trim(pattern_str);
                if (s.empty()) return 0.0;

                // Optional trailing dynamic override `@ff`
                wauvio::music::Dynamics default_dyn = wauvio::music::Dynamics::mf;
                double offset = 0.0;

                std::vector<double> tuplets;   // length factors
                const double written_step = step_beats;

                // Tokenize so we can support combinations like `E(5,16) E(3,16)` or `x... x...` or `E(4,16)*2`
                auto toks = expand_repeats(tokenize_expr(s), line_no);
                for (const auto& t : toks) {
                    if (t.empty()) continue;
                    if (t[0] == kTupletBegin || t[0] == kTupletEnd) {
                        if (t[0] == kTupletBegin) tuplets.push_back(tuplet_scale(t.substr(1), line_no));
                        else tuplets.pop_back();
                        step_beats = written_step;
                        for (double f : tuplets) step_beats *= f;
                        continue;
                    }
                    if (t[0] == '@') {
                        parse_dynamics(t, default_dyn);
                        continue;
                    }
                    // Euclidean rhythm E(k,n) or E(k,n,rot) with optional *rep
                    if ((t[0] == 'E' || t[0] == 'e') && t.size() >= 5 && t[1] == '(') {
                        const size_t rp = t.find(')');
                        if (rp == std::string::npos)
                            throw ScoreError("wscore line " + std::to_string(line_no) + ": malformed Euclidean rhythm '" + t + "'");
                        int k = 0, n = 0, rot = 0;
                        const std::string args = t.substr(2, rp - 2);
                        const int cnt = std::sscanf(args.c_str(), "%d,%d,%d", &k, &n, &rot);
                        if (cnt < 2 || n <= 0 || n > 1024)
                            throw ScoreError("wscore line " + std::to_string(line_no) + ": Euclidean rhythm needs E(k,n[,rot]) with n up to 1024 in '" + t + "'");
                        int rep = 1;
                        if (rp + 1 < t.size() && t[rp + 1] == '*') {
                            rep = to_repeat_count(t.substr(rp + 2), line_no);
                        }
                        auto pat = euclidean_rhythm(k, n, rot);
                        for (int r = 0; r < rep; ++r) {
                            for (size_t i = 0; i < pat.size(); ++i) {
                                if (pat[i]) {
                                    NoteEvent ev;
                                    ev.start_beat     = lane_start_beat + offset;
                                    ev.duration_beats = step_beats;
                                    ev.midi_notes     = { drum_midi };
                                    ev.dynamics       = default_dyn;
                                    ev.straight       = !tuplets.empty();
                                    track.events.push_back(std::move(ev));
                                }
                                offset += step_beats;
                            }
                        }
                        continue;
                    }

                    // Step-grid string: X (ff), x (mf), o (p), g (pp), . / _ / - (rest)
                    for (char c : t) {
                        if (c == '|' || c == ' ' || c == '\t') continue;
                        if (c == '.' || c == '_' || c == '-') {
                            offset += step_beats;
                        } else if (c == 'X' || c == 'x' || c == 'o' || c == 'O' || c == 'g' || c == 'G' || c == '1') {
                            NoteEvent ev;
                            ev.start_beat     = lane_start_beat + offset;
                            ev.duration_beats = step_beats;
                            ev.midi_notes     = { drum_midi };
                            ev.straight       = !tuplets.empty();
                            if (c == 'X') ev.dynamics = wauvio::music::Dynamics::ff;
                            else if (c == 'o' || c == 'O') ev.dynamics = wauvio::music::Dynamics::p;
                            else if (c == 'g' || c == 'G') ev.dynamics = wauvio::music::Dynamics::pp;
                            else ev.dynamics = default_dyn;
                            track.events.push_back(std::move(ev));
                            offset += step_beats;
                        } else if (c == '0') {
                            offset += step_beats;
                        } else {
                            throw ScoreError("wscore line " + std::to_string(line_no) + ": unexpected drum grid char '" + std::string(1, c) + "'");
                        }
                    }
                }
                return offset;
            }

            struct PatternBlock {
                std::vector<std::pair<int, std::string>> lines;
            };

            struct SectionBlock {
                std::string name;
                double explicit_bars = -1.0;
                std::vector<std::pair<int, std::string>> lines;
            };

            inline double parse_beat_token(const std::string& raw, double bar_beats, int line_no) {
                std::string s = lower_ascii(trim(raw));
                if (s.size() > 4 && s.substr(s.size() - 4) == "bars") return to_double(s.substr(0, s.size() - 4), line_no) * bar_beats;
                if (s.size() > 3 && s.substr(s.size() - 3) == "bar")  return to_double(s.substr(0, s.size() - 3), line_no) * bar_beats;
                if (s.size() > 1 && s.back() == 'b')                  return to_double(s.substr(0, s.size() - 1), line_no);
                return to_double(s, line_no);
            }

            inline TempoEvent parse_tempo_directive(const std::string& lcmd, const std::string& rest,
                                                    double cur_beat, double bar_beats, int line_no) {
                auto toks = tokenize_expr(rest);
                if (toks.empty())
                    throw ScoreError("wscore line " + std::to_string(line_no) + ": '" + lcmd + "' expects target BPM");
                TempoEvent te;
                te.beat = cur_beat;
                // Accept `tempo 120 -> 96 over 4b` or `tempo 96 over 4b` or `rit 96 over 4b`
                size_t idx = 0;
                if (toks.size() >= 3 && toks[1] == "->") {
                    te.bpm = to_double(toks[2], line_no);
                    idx = 3;
                } else {
                    te.bpm = to_double(toks[0], line_no);
                    idx = 1;
                }
                if (!std::isfinite(te.bpm) || te.bpm < 10.0 || te.bpm > 400.0)
                    throw ScoreError("wscore line " + std::to_string(line_no) + ": tempo out of range (10..400)");
                while (idx < toks.size()) {
                    const std::string lk = lower_ascii(toks[idx]);
                    if ((lk == "over" || lk == "in") && idx + 1 < toks.size()) {
                        te.ramp_beats = std::max(0.0, parse_beat_token(toks[idx + 1], bar_beats, line_no));
                        idx += 2;
                    } else if (lk.rfind("over=", 0) == 0) {
                        te.ramp_beats = std::max(0.0, parse_beat_token(lk.substr(5), bar_beats, line_no));
                        ++idx;
                    } else if (lk == "at" && idx + 1 < toks.size()) {
                        te.beat = parse_beat_token(toks[idx + 1], bar_beats, line_no);
                        idx += 2;
                    } else {
                        ++idx;
                    }
                }
                return te;
            }

            inline AutomationLane parse_automation_line(const std::string& rest, double base_beat, double bar_beats, int line_no) {
                auto toks = tokenize_expr(rest);
                if (toks.size() < 2)
                    throw ScoreError("wscore line " + std::to_string(line_no) + ": automate expects `<target> <beat:val> ...`");
                AutomationLane lane;
                lane.target = lower_ascii(unquote(toks[0]));
                AutoCurve default_curve = AutoCurve::Linear;
                std::vector<size_t> own_curve;   // points written as beat:value:curve keep theirs
                const auto parse_curve = [](const std::string& name, AutoCurve& out) {
                    if (name == "linear") { out = AutoCurve::Linear; return true; }
                    if (name == "smooth" || name == "exp" || name == "ease") { out = AutoCurve::Smooth; return true; }
                    if (name == "step" || name == "hold") { out = AutoCurve::Step; return true; }
                    return false;
                };

                for (size_t k = 1; k < toks.size(); ++k) {
                    const std::string lt = lower_ascii(toks[k]);
                    if (lt == "->") continue;
                    if (parse_curve(lt, default_curve)) continue;
                    const size_t colon = toks[k].find(':');
                    if (colon == std::string::npos)
                        throw ScoreError("wscore line " + std::to_string(line_no) + ": automate point must be beat:value, got '" + toks[k] + "'");
                    AutoPoint pt;
                    pt.beat  = base_beat + parse_beat_token(toks[k].substr(0, colon), bar_beats, line_no);
                    pt.value = to_double(toks[k].substr(colon + 1), line_no);
                    pt.curve = default_curve;
                    const size_t colon2 = toks[k].find(':', colon + 1);
                    if (colon2 != std::string::npos) {
                        if (!parse_curve(lt.substr(colon2 + 1), pt.curve))
                            throw ScoreError("wscore line " + std::to_string(line_no) + ": unknown automation curve in '" + toks[k] + "'");
                        own_curve.push_back(lane.points.size());
                    }
                    lane.points.push_back(pt);
                }
                if (default_curve != AutoCurve::Linear) {
                    for (size_t k = 0; k < lane.points.size(); ++k)
                        if (std::find(own_curve.begin(), own_curve.end(), k) == own_curve.end()) lane.points[k].curve = default_curve;
                }
                std::stable_sort(lane.points.begin(), lane.points.end(),
                          [](const AutoPoint& a, const AutoPoint& b) { return a.beat < b.beat; });
                return lane;
            }

            inline void parse_key_root_and_mode(const std::string& key_name, int& root_pc, bool& is_minor) noexcept {
                root_pc = 0; is_minor = false;
                std::string s = trim(key_name);
                if (s.empty()) return;
                char letter = static_cast<char>(std::toupper(static_cast<unsigned char>(s[0])));
                switch (letter) {
                    case 'C': root_pc = 0; break;
                    case 'D': root_pc = 2; break;
                    case 'E': root_pc = 4; break;
                    case 'F': root_pc = 5; break;
                    case 'G': root_pc = 7; break;
                    case 'A': root_pc = 9; break;
                    case 'B': root_pc = 11; break;
                    default:  root_pc = 0; break;
                }
                size_t p = 1;
                if (p < s.size() && (s[p] == '#' || s[p] == 's')) { root_pc = (root_pc + 1) % 12; ++p; }
                else if (p < s.size() && s[p] == 'b') { root_pc = (root_pc + 11) % 12; ++p; }
                const std::string rem = lower_ascii(trim(s.substr(p)));
                if (rem == "m" || rem == "min" || rem.rfind("minor", 0) == 0) is_minor = true;
            }

            /// Parse a Roman numeral chord symbol (e.g. "I", "V7", "vi", "ii7", "bVII", "IVmaj7") in the active key.
            inline std::vector<int> roman_to_chord_midis(const std::string& sym_raw, int key_root, bool key_minor, int octave) {
                std::string s = trim(sym_raw);
                if (s.empty()) return {};
                int acc = 0;
                size_t p = 0;
                while (p < s.size() && (s[p] == 'b' || s[p] == '#')) {
                    acc += (s[p] == '#') ? 1 : -1;
                    ++p;
                }
                size_t r_end = p;
                while (r_end < s.size() && std::string("ivIV").find(s[r_end]) != std::string::npos) ++r_end;
                const std::string rn = s.substr(p, r_end - p);
                const std::string rlo = lower_ascii(rn);
                const std::string suf = lower_ascii(s.substr(r_end));

                int deg = 0;
                if (rlo == "i") deg = 0;
                else if (rlo == "ii") deg = 1;
                else if (rlo == "iii") deg = 2;
                else if (rlo == "iv") deg = 3;
                else if (rlo == "v") deg = 4;
                else if (rlo == "vi") deg = 5;
                else if (rlo == "vii") deg = 6;
                else return {};

                static constexpr int kMajScale[7] = {0, 2, 4, 5, 7, 9, 11};
                static constexpr int kMinScale[7] = {0, 2, 3, 5, 7, 8, 10};
                const int scale_semi = key_minor ? kMinScale[deg] : kMajScale[deg];
                const int root_pc = ((key_root + scale_semi + acc) % 12 + 12) % 12;
                const int root_midi = (octave + 1) * 12 + root_pc;

                const bool is_lower = !rn.empty() && std::islower(static_cast<unsigned char>(rn[0]));
                const bool is_dim   = (suf.find("dim") != std::string::npos || suf.find('o') != std::string::npos);
                const bool is_aug   = (suf.find("aug") != std::string::npos || suf.find('+') != std::string::npos);
                const bool is_sus2  = (suf.find("sus2") != std::string::npos);
                const bool is_sus4  = (suf.find("sus4") != std::string::npos);

                int third = is_sus2 ? 2 : (is_sus4 ? 5 : ((is_lower || is_dim) ? 3 : 4));
                int fifth = is_dim ? 6 : (is_aug ? 8 : 7);
                std::vector<int> notes = { root_midi, root_midi + third, root_midi + fifth };
                if (suf.find("maj7") != std::string::npos) notes.push_back(root_midi + 11);
                else if (suf.find('7') != std::string::npos) notes.push_back(root_midi + (is_dim ? 9 : 10));
                if (suf.find("add9") != std::string::npos || suf.find('9') != std::string::npos) notes.push_back(root_midi + 14);
                return notes;
            }

            /// Procedural `compose` directive inside a `.wscore` track body:
            ///   compose progression "I-V-vi-IV" [bars=4] [oct=3]
            ///   compose bass "I-V-vi-IV" [bars=4] [oct=2] [pattern=pulse|eighth|root5]
            ///   compose melody [bars=4] [seed=42] [oct=4] [step=8]
            /// The value an automation target has while nothing automates it.
            inline double neutral_automation_value(const std::string& target) {
                if (target == "pan") return 0.0;
                if (target == "highpass" || target == "hp" || target == "filter.hp") return 20.0;
                if (target == "cutoff" || target == "lowpass" || target == "lp" || target == "filter.cutoff" || target == "master.cutoff") return 20000.0;
                return 1.0;
            }

            inline bool is_known_automation_target(const std::string& target) {
                return target == "gain" || target == "vol" || target == "volume" || target == "master.gain" ||
                       target == "pan" || neutral_automation_value(target) > 1.0;
            }

            /// What parsing has to remember across sections, repeats and patterns.
            struct ParseContext {
                std::unordered_map<std::string, PatternBlock> patterns;
                std::set<std::pair<std::string, int>> applied_lines;          ///< track name, line number
                std::map<std::pair<std::string, double>, size_t> lanes_in_block; ///< "track/target", section start
                size_t pattern_uses = 0;
                std::vector<EmojiHit> emojis;
                GrooveBook grooves;                                           ///< the score's own, by name

                /// True only the first time this line applies to this track. A repeated section or pattern
                /// must not stack another copy of its effects and harmonies on the track.
                bool first_time(const TrackDef& tr, int line_no) { return applied_lines.insert({tr.name, line_no}).second; }

                /// Add the lane of the section that starts at `base_beat`. A later section takes over the
                /// lane an earlier one left on the same target, so each only controls its own time.
                void add_lane(std::vector<AutomationLane>& lanes, const std::string& owner, AutomationLane lane, double base_beat) {
                    if (lane.points.empty()) return;
                    const size_t nth = lanes_in_block[{owner + "/" + lane.target, base_beat}]++;
                    AutomationLane* earlier = nullptr;
                    size_t seen = 0;
                    for (auto& l : lanes)
                        if (l.target == lane.target && seen++ == nth) { earlier = &l; break; }

                    const auto hold_then_start = [&](double value_before) {
                        const double first = lane.points.front().value;
                        lane.points.insert(lane.points.begin(), { {base_beat, value_before, AutoCurve::Step}, {base_beat, first, AutoCurve::Step} });
                    };
                    if (!earlier) {
                        if (base_beat > 0.0) hold_then_start(neutral_automation_value(lane.target));
                        lanes.push_back(std::move(lane));
                        return;
                    }
                    auto& points = earlier->points;
                    hold_then_start(earlier->evaluate(base_beat));
                    while (!points.empty() && points.back().beat >= base_beat) points.pop_back();
                    points.insert(points.end(), lane.points.begin(), lane.points.end());
                }
            };

            inline void apply_compose_directive(TrackDef& tr, const std::string& rest,
                                                ParseCursor& cur, const std::string& key_name,
                                                double bar_beats, int line_no) {
                auto toks = tokenize_expr(rest);
                if (toks.empty())
                    throw ScoreError("wscore line " + std::to_string(line_no) + ": compose expects progression|bass|melody");
                const std::string mode = lower_ascii(toks[0]);

                std::string prog_str = "I-V-vi-IV";
                int bars = 4;
                int oct  = (mode == "bass") ? 2 : (mode == "progression" ? 3 : cur.default_octave);
                uint64_t seed = 42;
                std::string pattern = "pulse";
                double step_beats = 0.5;

                for (size_t k = 1; k < toks.size(); ++k) {
                    const size_t eq = toks[k].find('=');
                    if (eq == std::string::npos) {
                        if (k == 1) prog_str = unquote(toks[k]);
                        continue;
                    }
                    const std::string kk = lower_ascii(toks[k].substr(0, eq));
                    const std::string vv = unquote(toks[k].substr(eq + 1));
                    if (kk == "bars")         bars = std::max(1, to_repeat_count(vv, line_no));
                    else if (kk == "oct" || kk == "octave") oct = std::clamp(to_int(vv, line_no), 0, 7);
                    else if (kk == "seed")    seed = to_seed(vv, line_no);
                    else if (kk == "pattern") pattern = lower_ascii(vv);
                    else if (kk == "step") {
                        if (!parse_duration_spec(vv, step_beats) || step_beats < 1.0 / 64.0)
                            throw ScoreError("wscore line " + std::to_string(line_no) + ": bad compose step '" + vv + "'");
                    }
                    else if (kk == "chords" || kk == "prog") prog_str = vv;
                }

                int key_root = 0; bool key_minor = false;
                parse_key_root_and_mode(key_name, key_root, key_minor);

                auto split_prog = [](const std::string& s) {
                    std::vector<std::string> out;
                    std::string cur_s;
                    for (char c : s) {
                        if (c == '-' || c == '|' || c == ',' || c == ' ') {
                            if (!cur_s.empty()) { out.push_back(cur_s); cur_s.clear(); }
                        } else cur_s.push_back(c);
                    }
                    if (!cur_s.empty()) out.push_back(cur_s);
                    return out;
                };

                if (mode == "progression" || mode == "chords") {
                    auto syms = split_prog(prog_str);
                    if (syms.empty()) syms = {"I", "V", "vi", "IV"};
                    const double total_b = bars * bar_beats;
                    const double chord_dur = total_b / static_cast<double>(syms.size());
                    for (const auto& sym : syms) {
                        auto midis = roman_to_chord_midis(sym, key_root, key_minor, oct);
                        for (int& m : midis) m = std::clamp(m + cur.transpose, 0, 127);
                        NoteEvent ev;
                        ev.start_beat     = cur.beat;
                        ev.duration_beats = chord_dur;
                        ev.midi_notes     = std::move(midis);
                        ev.dynamics       = cur.dyn;
                        ev.articulation   = cur.art;
                        tr.events.push_back(std::move(ev));
                        cur.beat += chord_dur;
                    }
                } else if (mode == "bass") {
                    auto syms = split_prog(prog_str);
                    if (syms.empty()) syms = {"I", "V", "vi", "IV"};
                    const double total_b = bars * bar_beats;
                    const double chord_dur = total_b / static_cast<double>(syms.size());
                    const double hit_dur = (pattern == "eighth") ? 0.5 : 1.0;
                    for (const auto& sym : syms) {
                        auto midis = roman_to_chord_midis(sym, key_root, key_minor, oct);
                        const int root_m = midis.empty() ? ((oct + 1) * 12 + key_root) : midis[0];
                        const int fifth_m = root_m + 7;
                        double local = 0.0;
                        int step_i = 0;
                        while (local + 1e-6 < chord_dur) {
                            const double d = std::min(hit_dur, chord_dur - local);
                            int m = root_m;
                            if (pattern == "root5" && (step_i % 2 == 1)) m = fifth_m;
                            NoteEvent ev;
                            ev.start_beat     = cur.beat + local;
                            ev.duration_beats = d * 0.9;
                            ev.midi_notes     = { std::clamp(m + cur.transpose, 0, 127) };
                            ev.dynamics       = cur.dyn;
                            ev.articulation   = cur.art;
                            tr.events.push_back(std::move(ev));
                            local += hit_dur;
                            ++step_i;
                        }
                        cur.beat += chord_dur;
                    }
                } else if (mode == "melody") {
                    static constexpr int kMajScale[7] = {0, 2, 4, 5, 7, 9, 11};
                    static constexpr int kMinScale[7] = {0, 2, 3, 5, 7, 8, 10};
                    uint64_t rng = seed ? seed : 0x9E3779B97F4A7C15ull;
                    auto next_u64 = [&]() -> uint64_t {
                        rng ^= rng >> 12; rng ^= rng << 25; rng ^= rng >> 27;
                        return rng * 0x2545F4914F6CDD1Dull;
                    };
                    const double total_b = bars * bar_beats;
                    double local = 0.0;
                    int deg = 0; // 0..10 scale degree across ~1.5 octaves
                    while (local + 1e-6 < total_b) {
                        const uint64_t r = next_u64();
                        double d = step_beats * ((r % 5 == 0) ? 2.0 : 1.0);
                        d = std::min(d, total_b - local);
                        const bool is_rest = ((r >> 8) % 9 == 0) && local > 0.0;
                        if (!is_rest) {
                            const int step_choice = static_cast<int>((r >> 16) % 5) - 2; // -2..+2
                            deg = std::clamp(deg + step_choice, 0, 10);
                            if (total_b - (local + d) < step_beats * 1.1) deg = 0; // resolve to tonic
                            const int semi = (deg / 7) * 12 + (key_minor ? kMinScale[deg % 7] : kMajScale[deg % 7]);
                            const int m = std::clamp((oct + 1) * 12 + key_root + semi + cur.transpose, 0, 127);
                            NoteEvent ev;
                            ev.start_beat     = cur.beat + local;
                            ev.duration_beats = d;
                            ev.midi_notes     = { m };
                            ev.dynamics       = cur.dyn;
                            ev.articulation   = cur.art;
                            tr.events.push_back(std::move(ev));
                        }
                        local += d;
                    }
                    cur.beat += total_b;
                } else {
                    throw ScoreError("wscore line " + std::to_string(line_no) + ": unknown compose mode '" + mode + "'");
                }
            }

            inline void resolve_track_source_prefixes(TrackDef& tr) {
                const std::string lsrc = lower_ascii(tr.source);
                if (lsrc.rfind("sf2:", 0) == 0) {
                    tr.sf2_path = unquote(tr.source.substr(4));
                } else if (lsrc.size() > 4 && lsrc.substr(lsrc.size() - 4) == ".sf2") {
                    tr.sf2_path = tr.source;
                } else if (lsrc.rfind("sampler:", 0) == 0) {
                    tr.sampler_path = unquote(tr.source.substr(8));
                } else if (lsrc.size() > 4 && lsrc.substr(lsrc.size() - 4) == ".wav") {
                    tr.sampler_path = tr.source;
                }
            }

            /// `groove=laidback,0.5` on a track: a comma between a name and its amount. Quoted text is read as a `groove` line.
            inline std::string split_groove_option(const std::string& v) {
                return v.find('=') == std::string::npos ? option_words(v) : v;
            }

            inline void parse_track_options(ParseContext& ctx, TrackDef& tr, const std::vector<std::string>& opts, int line_no) {
                const bool first_time = ctx.first_time(tr, line_no);
                bool after_fx = false;
                for (const auto& o : opts) {
                    const std::string lo = lower_ascii(o);
                    if (lo == "mute")     { tr.mute = true; continue; }
                    if (lo == "solo")     { tr.solo = true; continue; }
                    if (lo == "humanize") { tr.vocal_humanize = true; continue; }
                    if (lo == "reverse")  { tr.sampler_reverse = true; continue; }
                    const size_t eq = o.find('=');
                    // `fx=eq(hp=90) reverb(mix=0.2)`: the effects after the first one have no `fx=` of their own
                    if (after_fx && (o.find('(') < eq || (eq == std::string::npos && is_known_fx(lo)))) {
                        FxSpec fx;
                        if (parse_fx_spec(o, fx) && first_time) tr.fx.push_back(std::move(fx));
                        continue;
                    }
                    if (eq == std::string::npos) continue;
                    const std::string k = lower_ascii(o.substr(0, eq));
                    const std::string v = unquote(o.substr(eq + 1));
                    try {
                        if (k == "gain" || k == "vol")          tr.gain = std::stof(v);
                        else if (k == "pan")                    tr.pan = std::clamp(std::stof(v), -1.0f, 1.0f);
                        else if (k == "oct" || k == "octave")   tr.default_octave = std::stoi(v);
                        else if (k == "transpose" || k == "tr") tr.transpose = std::stoi(v);
                        else if (k == "gate")                   tr.gate = std::clamp(std::stod(v), 0.01, 1.0);
                        else if (k == "voicing")                tr.guitar_shapes = parse_voicing(v, line_no);
                        else if (k == "groove")                 tr.groove = parse_groove(split_groove_option(v), ctx.grooves, line_no);
                        else if (k == "strum" || k == "arp") {
                            if (tr.kind != TrackKind::Instrument) throw ScoreError("wscore line " + std::to_string(line_no) + ": '" + k + "' is for instruments only");
                            tr.chord_style = k == "strum" ? parse_strum(option_words(v), 0.0, 0.0, line_no) : parse_arp(option_words(v), line_no);
                        }
                        else if (k == "genre")                  tr.genre_style = (lower_ascii(v) != "off");
                        else if (k == "swing")                  tr.swing = std::clamp(std::stod(v), 0.0, 1.0);
                        else if (k == "bank")                   tr.sf2_bank = std::stoi(v);
                        else if (k == "program" || k == "prog") tr.sf2_program = std::clamp(std::stoi(v), 0, 127);
                        else if (k == "sf2")                    tr.sf2_path = v;
                        else if (k == "sampler" || k == "wav")  tr.sampler_path = v;
                        else if (k == "root" || k == "root_midi") tr.sampler_root_midi = std::clamp(std::stoi(v), 0, 127);
                        else if (k == "slice_base")             tr.sampler_slice_base_midi = std::clamp(std::stoi(v), 0, 127);
                        else if (k == "slice" || k == "slices") {
                            const std::string lv = lower_ascii(v);
                            if (lv == "onsets" || lv == "auto") {
                                tr.sampler_slice_mode = "onsets";
                            } else {
                                tr.sampler_slice_mode = "equal";
                                tr.sampler_slices = std::max(1, std::stoi(lv));
                            }
                        }
                        else if (k == "sidechain" || k == "sc") tr.sidechain_source = v;
                        else if (k == "sc_th")                  tr.sidechain_threshold_db = std::stod(v);
                        else if (k == "sc_ratio")               tr.sidechain_ratio = std::max(1.0, std::stod(v));
                        else if (k == "sc_attack")              tr.sidechain_attack_ms = std::max(0.5, std::stod(v));
                        else if (k == "sc_release")             tr.sidechain_release_ms = std::max(10.0, std::stod(v));
                        else if (k == "natural")                tr.vocal_natural = std::stof(v);
                        else if (k == "double" || k == "doubles") tr.vocal_doubles = std::stoi(v);
                        else if (k == "chain")                  tr.vocal_chain = v;
                        else if (k == "seed")                   tr.vocal_seed = static_cast<unsigned>(std::stoul(v));
                        else if (k == "auto_expression")        tr.vocal_auto_expression = (lower_ascii(v) != "off" && v != "0" && lower_ascii(v) != "false");
                        else if (k == "persona") {
                            const size_t c = v.find(',');
                            tr.vocal_persona = (c == std::string::npos) ? v : v.substr(0, c);
                            if (c != std::string::npos) tr.vocal_persona_amount = std::stof(v.substr(c + 1));
                        } else if (k == "phrasing") {
                            const size_t c = v.find(',');
                            tr.vocal_phrasing = (c == std::string::npos) ? v : v.substr(0, c);
                            if (c != std::string::npos) tr.vocal_phrasing_amount = std::stof(v.substr(c + 1));
                        } else if (k == "harmony") {
                            HarmonySpec h;
                            std::sscanf(v.c_str(), "%d,%f,%f", &h.semitones, &h.pan, &h.gain);
                            if (first_time) tr.vocal_harmonies.push_back(h);
                        } else if (k == "fx") {
                            FxSpec fx;
                            if (parse_fx_spec(v, fx) && first_time) tr.fx.push_back(std::move(fx));
                            after_fx = true;
                        }
                    } catch (const ScoreError&) {
                        throw;
                    } catch (...) {
                        throw ScoreError("wscore line " + std::to_string(line_no) + ": bad track option '" + o + "'");
                    }
                }
            }

            /// Where the cursor is after something that lasts `seconds`, such as a spoken line.
            inline double beat_after_seconds(const Score& sc, double beat, double seconds) {
                return sc.seconds_to_beat(sc.beat_to_seconds(beat) + std::max(0.0, seconds));
            }

            inline void parse_track_body_lines(Score& sc,
                                               TrackDef& tr,
                                               const std::vector<std::pair<int, std::string>>& lines,
                                               ParseContext& ctx,
                                               ParseCursor& cur,
                                               double base_beat_offset,
                                               double bar_beats,
                                               int depth = 0)
            {
                if (depth > 12) throw ScoreError("wscore: pattern recursion limit exceeded");
                double drum_lane_base = cur.beat;
                double drum_lane_max  = 0.0;
                size_t line_from = tr.events.size();   // the notes of the line above, for `expr` and `timing`
                auto flush_drum_lanes = [&]() {
                    if (drum_lane_max > 0.0) {
                        cur.beat = drum_lane_base + drum_lane_max;
                        drum_lane_base = cur.beat;
                        drum_lane_max = 0.0;
                    }
                };

                for (const auto& [ln, raw_line] : lines) {
                    const std::string line = trim(strip_comment(raw_line));
                    if (line.empty()) {
                        if (tr.kind == TrackKind::Drums) flush_drum_lanes();
                        continue;
                    }
                    if (line == "---") {
                        if (tr.kind == TrackKind::Drums) flush_drum_lanes();
                        continue;
                    }

                    std::istringstream is(line);
                    std::string head;
                    is >> head;
                    const std::string lhead = lower_ascii(head);
                    std::string rest;
                    std::getline(is, rest);
                    rest = trim(rest);

                    // Shared track directives
                    if (lhead == "gain" || lhead == "vol") { tr.gain = to_float(rest, ln); continue; }
                    if (lhead == "pan")       { tr.pan = std::clamp(to_float(rest, ln), -1.0f, 1.0f); continue; }
                    if (lhead == "oct" || lhead == "octave") { cur.default_octave = to_int(rest, ln); tr.default_octave = cur.default_octave; continue; }
                    if (lhead == "gate")      { cur.gate = std::clamp(to_double(rest, ln), 0.01, 1.0); continue; }
                    if (lhead == "groove")    { cur.groove = parse_groove(rest, ctx.grooves, ln); continue; }
                    if ((lhead == "strum" || lhead == "arp" || lhead == "voicing") && tr.kind != TrackKind::Instrument)
                        throw ScoreError("wscore line " + std::to_string(ln) + ": '" + lhead + "' is for instruments only");
                    if (lhead == "strum")     { cur.chord_style = parse_strum(rest, cur.beat, base_beat_offset, ln); continue; }
                    if (lhead == "arp")       { cur.chord_style = parse_arp(rest, ln); continue; }
                    if (lhead == "voicing")   { cur.guitar_shapes = parse_voicing(rest, ln); continue; }
                    if ((lhead == "expr" || lhead == "timing") && tr.kind != TrackKind::Drums) {
                        const auto values = tokenize_expr(rest);
                        const size_t notes = tr.events.size() - line_from;
                        if (values.size() != notes)
                            sc.warnings.push_back("line " + std::to_string(ln) + ": '" + lhead + "' has " + std::to_string(values.size()) + " values for the " +
                                                  std::to_string(notes) + " notes above it");
                        for (size_t k = 0; k < std::min(values.size(), notes); ++k) {
                            NoteEvent& ev = tr.events[line_from + k];
                            if (lhead == "expr") ev.expression = to_double(values[k], ln);
                            else parse_timing(values[k], ev, ln);
                        }
                        continue;
                    }
                    if (lhead == "levels" && tr.kind == TrackKind::Drums) {
                        for (const auto& t : tokenize_expr(rest)) {
                            const size_t eq = t.find('=');
                            const int piece = eq == std::string::npos ? -1 : resolve_drum_note(t.substr(0, eq));
                            if (piece < 0) throw ScoreError("wscore line " + std::to_string(ln) + ": levels expects drum=level, such as: levels snare=0.8 hat=0.4");
                            tr.drum_levels[piece] = to_float(t.substr(eq + 1), ln);
                        }
                        continue;
                    }
                    if (lhead == "transpose") { cur.transpose = to_int(rest, ln); continue; }
                    if (lhead == "swing")     { tr.swing = std::clamp(to_double(rest, ln), 0.0, 1.0); continue; }
                    if (lhead == "len" || lhead == "length") {
                        double d = 0.0;
                        if (!parse_duration_spec(rest, d))
                            throw ScoreError("wscore line " + std::to_string(ln) + ": bad len '" + rest + "'");
                        cur.default_dur = d;
                        continue;
                    }
                    if (lhead == "step") {
                        double d = 0.0;
                        if (!parse_duration_spec(rest, d))
                            throw ScoreError("wscore line " + std::to_string(ln) + ": bad step '" + rest + "'");
                        cur.drum_step = d;
                        continue;
                    }
                    if (lhead == "at") {
                        flush_drum_lanes();
                        cur.beat = base_beat_offset + parse_beat_token(rest, bar_beats, ln);
                        drum_lane_base = cur.beat;
                        continue;
                    }
                    if (lhead == "bar") {
                        flush_drum_lanes();
                        const double b = to_double(rest, ln);
                        cur.beat = base_beat_offset + std::max(0.0, b - 1.0) * bar_beats;
                        drum_lane_base = cur.beat;
                        continue;
                    }
                    if (lhead == "fx") {
                        if (!ctx.first_time(tr, ln)) continue;
                        for (const auto& t : tokenize_expr(rest)) {
                            FxSpec fx;
                            if (parse_fx_spec(t, fx)) tr.fx.push_back(std::move(fx));
                        }
                        continue;
                    }
                    if (lhead == "sidechain") {
                        auto st = tokenize_expr(rest);
                        if (!st.empty()) tr.sidechain_source = unquote(st[0]);
                        for (size_t k = 1; k < st.size(); ++k) {
                            const size_t eq = st[k].find('=');
                            if (eq == std::string::npos) continue;
                            const std::string kk = lower_ascii(st[k].substr(0, eq));
                            const double vv = to_double(st[k].substr(eq + 1), ln);
                            if (kk == "th" || kk == "threshold") tr.sidechain_threshold_db = vv;
                            else if (kk == "ratio") tr.sidechain_ratio = std::max(1.0, vv);
                            else if (kk == "attack") tr.sidechain_attack_ms = std::max(0.5, vv);
                            else if (kk == "rel" || kk == "release") tr.sidechain_release_ms = std::max(10.0, vv);
                        }
                        continue;
                    }
                    if (lhead == "automate" || lhead == "auto") {
                        ctx.add_lane(tr.automation, tr.name, parse_automation_line(rest, base_beat_offset, bar_beats, ln), base_beat_offset);
                        continue;
                    }
                    if (lhead == "tempo" || lhead == "bpm" || lhead == "rit" || lhead == "rit." || lhead == "accel" || lhead == "accel.") {
                        sc.tempo_events.push_back(parse_tempo_directive(lhead, rest, cur.beat, bar_beats, ln));
                        continue;
                    }
                    if (lhead == "meter") {
                        int n = 4, d = 4;
                        if (std::sscanf(rest.c_str(), "%d/%d", &n, &d) != 2 || n <= 0 || d <= 0)
                            throw ScoreError("wscore line " + std::to_string(ln) + ": meter must be N/D");
                        sc.meter_events.push_back({cur.beat, n, d});
                        bar_beats = bar_length_beats(n, d);
                        continue;
                    }
                    if (lhead == "key") {
                        sc.key_events.push_back({cur.beat, unquote(rest)});
                        continue;
                    }
                    if (lhead == "compose") {
                        flush_drum_lanes();
                        std::string active_key = sc.key_name;
                        for (const auto& ke : sc.key_events) if (ke.beat <= cur.beat) active_key = ke.key_name;
                        const size_t composed = tr.events.size();
                        apply_compose_directive(tr, rest, cur, active_key, bar_beats, ln);
                        for (size_t k = composed; k < tr.events.size(); ++k) {
                            NoteEvent& ev = tr.events[k];
                            ev.gate = cur.gate;
                            ev.groove = cur.groove;
                            ev.chord_style = cur.chord_style;
                            if (cur.guitar_shapes && ev.is_chord()) ev.midi_notes = guitar_voicing(ev.midi_notes);
                        }
                        drum_lane_base = cur.beat;
                        continue;
                    }
                    if (lhead == "use") {
                        flush_drum_lanes();
                        auto utoks = tokenize_expr(rest);
                        if (utoks.empty()) throw ScoreError("wscore line " + std::to_string(ln) + ": 'use' expects a pattern name");
                        std::string pname = utoks[0];
                        int rep = 1;
                        int tr_delta = 0;
                        const size_t star = pname.find('*');
                        if (star != std::string::npos) {
                            rep = to_repeat_count(pname.substr(star + 1), ln);
                            pname = pname.substr(0, star);
                        }
                        for (size_t i = 1; i < utoks.size(); ++i) {
                            if (utoks[i][0] == '*') rep = to_repeat_count(utoks[i].substr(1), ln);
                            else if (utoks[i].rfind("transpose=", 0) == 0) tr_delta = to_int(utoks[i].substr(10), ln);
                            else if (utoks[i].rfind("tr=", 0) == 0) tr_delta = to_int(utoks[i].substr(3), ln);
                        }
                        auto pit = ctx.patterns.find(pname);
                        if (pit == ctx.patterns.end())
                            throw ScoreError("wscore line " + std::to_string(ln) + ": unknown pattern '" + pname + "'");
                        const int saved_tr = cur.transpose;
                        cur.transpose += tr_delta;
                        for (int r = 0; r < rep; ++r) {
                            if (++ctx.pattern_uses > 100000)
                                throw ScoreError("wscore line " + std::to_string(ln) + ": patterns are used more than 100000 times");
                            parse_track_body_lines(sc, tr, pit->second.lines, ctx, cur, cur.beat, bar_beats, depth + 1);
                        }
                        cur.transpose = saved_tr;
                        drum_lane_base = cur.beat;
                        continue;
                    }

                    // Vocal track directives
                    if (tr.kind == TrackKind::Vocal) {
                        if (lhead == "persona") {
                            auto t = tokenize_expr(rest);
                            if (!t.empty()) tr.vocal_persona = unquote(t[0]);
                            if (t.size() >= 2) tr.vocal_persona_amount = to_float(t[1], ln);
                            continue;
                        }
                        if (lhead == "phrasing") {
                            auto t = tokenize_expr(rest);
                            if (!t.empty()) tr.vocal_phrasing = unquote(t[0]);
                            if (t.size() >= 2) tr.vocal_phrasing_amount = to_float(t[1], ln);
                            continue;
                        }
                        if (lhead == "natural") { tr.vocal_natural = to_float(rest, ln); continue; }
                        if (lhead == "auto_expression") { tr.vocal_auto_expression = (lower_ascii(rest) != "off" && rest != "0" && lower_ascii(rest) != "false"); continue; }
                        if (lhead == "humanize") { tr.vocal_humanize = true; continue; }
                        if (lhead == "double")   { tr.vocal_doubles = to_int(rest, ln); continue; }
                        if (lhead == "chain")    { tr.vocal_chain = unquote(rest); continue; }
                        if (lhead == "seed")     { tr.vocal_seed = static_cast<unsigned>(to_seed(rest, ln)); continue; }
                        if (lhead == "harmony") {
                            if (!ctx.first_time(tr, ln)) continue;
                            auto t = tokenize_expr(rest);
                            HarmonySpec h;
                            if (!t.empty()) h.semitones = to_int(t[0], ln);
                            if (t.size() >= 2) h.pan = to_float(t[1], ln);
                            if (t.size() >= 3) h.gain = to_float(t[2], ln);
                            tr.vocal_harmonies.push_back(h);
                            continue;
                        }
                        if (lhead == "style") {
                            auto t = tokenize_expr(rest);
                            if (t.size() >= 2) tr.vocal_style[t[0]] = to_float(t[1], ln);
                            continue;
                        }
                        if (lhead == "say") {
                            const auto t = tokenize_expr(rest);
                            if (t.size() < 2)
                                throw ScoreError("wscore line " + std::to_string(ln) + ": say expects \"text\" and a length in seconds");
                            VocalSayEvent se;
                            se.start_beat = cur.beat;
                            se.text = unquote(t[0]);
                            for (size_t i = 1; i < t.size(); ++i) {
                                const size_t eq = t[i].find('=');
                                const std::string k = (eq == std::string::npos) ? "" : lower_ascii(t[i].substr(0, eq));
                                const std::string v = unquote(eq == std::string::npos ? t[i] : t[i].substr(eq + 1));
                                const bool number = !v.empty() && (std::isdigit(static_cast<unsigned char>(v[0])) || v[0] == '-' || v[0] == '.');
                                if (k == "dur" || (k.empty() && i == 1))      se.duration_sec = std::max(0.02, to_double(v, ln));
                                else if (k == "accent")                       se.accent = to_int(v, ln);
                                else if (k == "vel")                          se.velocity = std::clamp(to_float(v, ln), 0.0f, 1.0f);
                                else if (k == "kind" || (k.empty() && !number)) se.kind = v;
                                else if (k == "note" || k.empty()) {
                                    if (number) se.midi_note = to_int(v, ln);
                                    else if (!parse_single_pitch(v, se.midi_note))
                                        throw ScoreError("wscore line " + std::to_string(ln) + ": bad say pitch '" + v + "'");
                                }
                                else throw ScoreError("wscore line " + std::to_string(ln) + ": unknown say option '" + t[i] + "'");
                            }
                            for (const auto& e : wauvio::emoji::extract(se.text)) {
                                EmojiHit hit;
                                hit.key = e.key;
                                hit.track = tr.name;
                                hit.kind = tr.kind;
                                hit.beat = beat_after_seconds(sc, cur.beat, e.where * se.duration_sec);
                                hit.swings = false;
                                ctx.emojis.push_back(std::move(hit));
                            }
                            cur.beat = beat_after_seconds(sc, cur.beat, se.duration_sec);
                            if (trim(se.text).empty()) continue;   // only emojis: a pause with sound effects
                            tr.say_events.push_back(std::move(se));
                            continue;
                        }
                        if (lhead == "event") {
                            auto t = tokenize_expr(rest);
                            if (t.size() >= 3) {
                                VocalSpecialEvent ve;
                                ve.start_beat = cur.beat;
                                ve.kind = t[0];
                                ve.midi_note = to_int(t[1], ln);
                                ve.duration_sec = to_double(t[2], ln);
                                if (t.size() >= 4) ve.intensity = to_float(t[3], ln);
                                if (t.size() >= 5) ve.variant = t[4];
                                cur.beat = beat_after_seconds(sc, cur.beat, ve.duration_sec);
                                tr.special_events.push_back(std::move(ve));
                            }
                            continue;
                        }
                    }

                    // Drum lane
                    if (tr.kind == TrackKind::Drums && wauvio::emoji::starts_with_emoji(head)) {   // an emoji as a drum: 📸 E(3,8)
                        TrackDef lane;
                        const double span = parse_drum_lane(0, rest, lane, drum_lane_base, cur.drum_step, ln);
                        drum_lane_max = std::max(drum_lane_max, span);
                        for (const auto& e : wauvio::emoji::extract(head))
                            for (const auto& ev : lane.events) {
                                EmojiHit hit;
                                hit.key = e.key;
                                hit.track = tr.name;
                                hit.kind = tr.kind;
                                hit.beat = ev.start_beat;
                                hit.length_beats = ev.duration_beats;   // sounds that can last stay as short as the hit
                                hit.gain = emoji_gain(ev.dynamics);
                                hit.swings = !ev.straight;
                                hit.groove = cur.groove;
                                ctx.emojis.push_back(std::move(hit));
                            }
                        continue;
                    }
                    if (tr.kind == TrackKind::Drums) {
                        const int dm = resolve_drum_note(head);
                        if (dm < 0)
                            throw ScoreError("wscore line " + std::to_string(ln) + ": unknown drum piece '" + head + "'");
                        const size_t before = tr.events.size();
                        const double span = parse_drum_lane(dm, rest, tr, drum_lane_base, cur.drum_step, ln);
                        for (size_t k = before; k < tr.events.size(); ++k) tr.events[k].groove = cur.groove;
                        drum_lane_max = std::max(drum_lane_max, span);
                        continue;
                    }

                    // Melodic / vocal note sequence line
                    auto toks = expand_repeats(tokenize_expr(line), ln);
                    line_from = tr.events.size();
                    for (const auto& t : toks) {
                        parse_melodic_token(t, tr, cur, ctx.emojis, ln);
                    }
                }
                if (tr.kind == TrackKind::Drums) flush_drum_lanes();
            }

            inline SfxEvent parse_sfx_line(const std::string& rest, double base_beat_offset, int line_no) {
                SfxEvent ev;
                auto toks = tokenize_expr(rest);
                size_t idx = 0;
                if (toks.size() >= 3 && toks[1] == ":") {
                    ev.name = toks[0];
                    ev.preset = unquote(toks[2]);
                    idx = 3;
                } else if (!toks.empty()) {
                    ev.preset = unquote(toks[0]);
                    ev.name = ev.preset;
                    idx = 1;
                } else {
                    throw ScoreError("wscore line " + std::to_string(line_no) + ": 'sfx' expects a preset name or .wsfx path");
                }

                ev.start_beat = base_beat_offset;
                for (; idx < toks.size(); ++idx) {
                    const std::string& t = toks[idx];
                    if (lower_ascii(t) == "sec") { ev.start_in_seconds = true; continue; }
                    const size_t eq = t.find('=');
                    if (eq == std::string::npos) continue;
                    const std::string k = lower_ascii(t.substr(0, eq));
                    const std::string v = unquote(t.substr(eq + 1));
                    try {
                        if (k == "at") {
                            if (!v.empty() && (v.back() == 's' || v.back() == 'S')) {
                                ev.start_in_seconds = true;
                                ev.start_sec = std::stod(v.substr(0, v.size() - 1));
                            } else {
                                ev.start_beat = base_beat_offset + std::stod(v);
                            }
                        } else if (k == "at_sec") {
                            ev.start_in_seconds = true;
                            ev.start_sec = std::stod(v);
                        } else if (k == "dur" || k == "duration") ev.duration = std::stod(v);
                        else if (k == "gain" || k == "vol")       ev.gain = std::stof(v);
                        else if (k == "pan")                      ev.pan = std::clamp(std::stof(v), -1.0f, 1.0f);
                        else if (k == "seed")                     ev.seed = std::stoull(v);
                        else if (k == "track")                    ev.track = v;
                        else                                      ev.params[k] = std::stod(v);
                    } catch (...) {
                        throw ScoreError("wscore line " + std::to_string(line_no) + ": bad sfx option '" + t + "'");
                    }
                }
                return ev;
            }

            /// `scene "rainy street at night":2 gain=0.8 at=16 fade=4 dur=20 seed=3`, `scene off`
            inline SceneEvent parse_scene_line(Score& sc, const std::string& rest, double base_beat_offset, int line_no) {
                const std::string here = "wscore line " + std::to_string(line_no) + ": ";
                SceneEvent ev;
                ev.start_beat = base_beat_offset;
                for (const std::string& t : tokenize_expr(rest)) {
                    const size_t eq = t.find('=');
                    if (eq == std::string::npos || t[0] == '"' || t[0] == '\'') { ev.text += (ev.text.empty() ? "" : " ") + unquote(t); continue; }
                    const std::string k = lower_ascii(t.substr(0, eq)), v = unquote(t.substr(eq + 1));
                    const bool in_sec = k == "at_sec" || (k == "at" && !v.empty() && (v.back() == 's' || v.back() == 'S'));
                    const double x = to_double(k == "at" && in_sec ? v.substr(0, v.size() - 1) : v, line_no);
                    if (!std::isfinite(x) || x < 0.0) throw ScoreError(here + "bad scene option '" + t + "'");
                    if (in_sec)                               { ev.start_in_seconds = true; ev.start_sec = x; }
                    else if (k == "at")                       ev.start_beat = base_beat_offset + x;
                    else if (k == "dur" || k == "duration")   ev.duration = x;
                    else if (k == "gain" || k == "vol")       ev.gain = static_cast<float>(x);
                    else if (k == "fade")                     ev.fade = x;
                    else if (k == "seed")                     ev.seed = static_cast<uint64_t>(x);
                    else throw ScoreError(here + "unknown scene option '" + t + "'");
                }
                if (const size_t colon = ev.text.rfind(':'); colon != std::string::npos) {   // "...":2
                    const std::string v = trim(ev.text.substr(colon + 1));
                    if (v.empty() || v.size() > 3 || v.find_first_not_of("0123456789") != std::string::npos || std::stoi(v) < 1)
                        throw ScoreError(here + "expected a version number after ':', such as: scene \"rainy street at night\":2");
                    ev.version = std::stoi(v);
                    ev.text = trim(ev.text.substr(0, colon));
                }
                if (ev.text.empty()) throw ScoreError(here + "'scene' expects a place, weather or time, such as: scene \"rainy street at night\"");
                if (lower_ascii(ev.text) == "off") { ev.text.clear(); return ev; }
                wauvio::sfx::scenes::Scene known;
                try { known = wauvio::sfx::scenes::read(ev.text, sc.base_dir, ev.version); }
                catch (const std::exception& ex) { throw ScoreError(here + ex.what()); }
                if (known.elements.empty())
                    throw ScoreError(here + "no scene for '" + ev.text + "'; words to use: " + wauvio::sfx::scenes::known_words());
                if (!known.versions.count(ev.version))
                    sc.warnings.push_back("scene \"" + ev.text + "\" has no version " + std::to_string(ev.version) + " and plays the first");
                for (const auto& w : known.unknown)
                    sc.warnings.push_back("scene \"" + ev.text + "\" does not know the word '" + w + "' and plays without it");
                return ev;
            }

            inline TrackDef* find_or_create_track(Score& sc, const std::string& name, TrackKind kind, const std::string& source) {
                for (auto& t : sc.tracks) {
                    if (t.name == name && t.kind == kind) {
                        if (t.source.empty()) t.source = source;
                        return &t;
                    }
                }
                TrackDef tr;
                tr.name = name;
                tr.kind = kind;
                tr.source = source;
                sc.tracks.push_back(std::move(tr));
                return &sc.tracks.back();
            }

            /// Bar length in force at `beat`.
            inline double bar_beats_at(const Score& sc, double beat) {
                double bar = bar_length_beats(sc.meter_num, sc.meter_den);
                double from = -1.0;
                for (const auto& me : sc.meter_events)
                    if (me.beat <= beat && me.beat >= from) { bar = bar_length_beats(me.num, me.den); from = me.beat; }
                return bar;
            }

            /// Parse a sequence of top-level or section-level track/sfx definitions at `base_beat_offset`.
            /// Returns the maximum beat length contributed by this scope.
            inline double parse_scope_blocks(Score& sc,
                                             const std::vector<std::pair<int, std::string>>& lines,
                                             ParseContext& ctx,
                                             double base_beat_offset)
            {
                double max_end = base_beat_offset;
                size_t i = 0;
                while (i < lines.size()) {
                    const int ln = lines[i].first;
                    std::string line = trim(strip_comment(lines[i].second));
                    ++i;
                    if (line.empty()) continue;

                    std::istringstream is(line);
                    std::string cmd;
                    is >> cmd;
                    const std::string lcmd = lower_ascii(cmd);
                    std::string rest;
                    std::getline(is, rest);
                    rest = trim(rest);

                    if (lcmd == "sfx") {
                        sc.sfx_events.push_back(parse_sfx_line(rest, base_beat_offset, ln));
                        continue;
                    }
                    if (lcmd == "scene") {
                        sc.scene_events.push_back(parse_scene_line(sc, rest, base_beat_offset, ln));
                        continue;
                    }
                    if (lcmd == "tempo" || lcmd == "bpm" || lcmd == "rit" || lcmd == "rit." || lcmd == "accel" || lcmd == "accel.") {
                        sc.tempo_events.push_back(parse_tempo_directive(lcmd, rest, base_beat_offset, bar_beats_at(sc, base_beat_offset), ln));
                        continue;
                    }
                    if (lcmd == "meter" || lcmd == "time") {
                        int n = 4, d = 4;
                        if (std::sscanf(rest.c_str(), "%d/%d", &n, &d) != 2 || n <= 0 || d <= 0)
                            throw ScoreError("wscore line " + std::to_string(ln) + ": meter must be N/D");
                        sc.meter_events.push_back({base_beat_offset, n, d});
                        continue;
                    }
                    if (lcmd == "key") {
                        sc.key_events.push_back({base_beat_offset, unquote(rest)});
                        continue;
                    }
                    if (lcmd == "automate" || lcmd == "auto") {
                        ctx.add_lane(sc.master_automation, "", parse_automation_line(rest, base_beat_offset, bar_beats_at(sc, base_beat_offset), ln), base_beat_offset);
                        continue;
                    }

                    if (lcmd == "track" || lcmd == "drums" || lcmd == "vocal") {
                        TrackKind kind = TrackKind::Instrument;
                        if (lcmd == "drums") kind = TrackKind::Drums;
                        else if (lcmd == "vocal") kind = TrackKind::Vocal;

                        bool has_open_brace = false;
                        if (!rest.empty() && rest.back() == '{') {
                            has_open_brace = true;
                            rest.pop_back();
                            rest = trim(rest);
                        }

                        // Parse `<name> : <source> [opts...]`
                        auto toks = tokenize_expr(rest);
                        if (toks.empty())
                            throw ScoreError("wscore line " + std::to_string(ln) + ": expected track name");
                        std::string tname = toks[0];
                        std::string tsrc;
                        size_t opt_start = 1;
                        if (toks.size() >= 3 && toks[1] == ":") {
                            tsrc = unquote(toks[2]);
                            opt_start = 3;
                        } else if (toks.size() >= 2 && toks[1].find('=') == std::string::npos) {
                            tsrc = unquote(toks[1]);
                            opt_start = 2;
                        } else {
                            tsrc = (kind == TrackKind::Drums) ? "RockKit" : (kind == TrackKind::Vocal ? "yune" : "AcousticGrandPiano");
                        }

                        TrackDef* tr = find_or_create_track(sc, tname, kind, tsrc);
                        resolve_track_source_prefixes(*tr);
                        std::vector<std::string> opts(toks.begin() + static_cast<std::ptrdiff_t>(opt_start), toks.end());
                        parse_track_options(ctx, *tr, opts, ln);

                        // Consume '{' if it's on the next non-empty line
                        while (!has_open_brace && i < lines.size()) {
                            std::string nxt = trim(strip_comment(lines[i].second));
                            if (nxt.empty()) { ++i; continue; }
                            if (nxt == "{") { has_open_brace = true; ++i; break; }
                            throw ScoreError("wscore line " + std::to_string(lines[i].first) + ": expected '{' to open track '" + tname + "'");
                        }
                        if (!has_open_brace)
                            throw ScoreError("wscore line " + std::to_string(ln) + ": missing '{' for track '" + tname + "'");

                        std::vector<std::pair<int, std::string>> body;
                        int brace_depth = 1;
                        while (i < lines.size() && brace_depth > 0) {
                            const int bln = lines[i].first;
                            const std::string raw = lines[i].second;
                            ++i;
                            const std::string stripped = trim(strip_comment(raw));
                            if (stripped == "}") { --brace_depth; continue; }
                            body.push_back({bln, raw});
                        }
                        if (brace_depth != 0)
                            throw ScoreError("wscore line " + std::to_string(ln) + ": unclosed '{' in track '" + tname + "'");

                        ParseCursor cur;
                        cur.beat           = base_beat_offset;
                        cur.default_octave = tr->default_octave;
                        cur.transpose      = tr->transpose;
                        cur.gate           = tr->gate;
                        cur.groove         = tr->groove;
                        cur.guitar_shapes  = tr->guitar_shapes;
                        if (tr->chord_style) {
                            ChordStyle style = *tr->chord_style;
                            style.from_beat = base_beat_offset;
                            cur.chord_style = std::make_shared<const ChordStyle>(std::move(style));
                        }
                        parse_track_body_lines(sc, *tr, body, ctx, cur, base_beat_offset, bar_beats_at(sc, base_beat_offset));
                        max_end = std::max(max_end, std::max(cur.beat, tr->end_beat()));
                        continue;
                    }

                    throw ScoreError("wscore line " + std::to_string(ln) + ": unexpected directive '" + cmd + "'");
                }
                return max_end - base_beat_offset;
            }

            /// Position of the " at " that turns a header into a change later in the piece
            /// (`tempo 90 at 16`, `meter 3/4 at 4bars`, `key D minor at 32`), or npos.
            inline size_t find_at(const std::string& s) { return lower_ascii(s).find(" at "); }
            inline bool is_timed_directive(const std::string& s) { return find_at(s) != std::string::npos; }

            /// Every name render.hpp's parse_master_preset() understands. Keep the two in step.
            inline bool is_known_master_preset(const std::string& name) {
                static const std::set<std::string> names = { "none", "clean", "streaming", "warm", "club", "loud", "gentle", "lofi", "lo-fi" };
                return names.count(lower_ascii(name)) != 0;
            }

            /// `emoji off`, `emoji 🔔 gain=0.5`, `emoji 🥑 : "splat" pan=0.3`, `emoji 🎉 off`
            inline void parse_emoji_line(Score& sc, const std::string& rest, int line_no) {
                const std::string word = lower_ascii(rest);
                if (word == "off" || word == "on") { sc.emoji_sounds = (word == "on"); return; }
                std::string left = rest;
                std::vector<std::string> keys;
                std::string key;
                while (const size_t n = wauvio::emoji::match(left, 0, &key)) {
                    keys.push_back(key);
                    left = trim(left.substr(n));
                }
                if (keys.empty())
                    throw ScoreError("wscore line " + std::to_string(line_no) + ": 'emoji' expects on, off, or an emoji and its sound, such as: emoji 🥑 : \"splat\" gain=0.8");
                const bool silent = lower_ascii(left) == "off";
                for (const std::string& k : keys) {
                    SfxEvent rule;
                    if (!silent) rule = parse_sfx_line(!left.empty() && left[0] == ':' ? k + " " + left : k + " : \"" + k + "\" " + left, 0.0, line_no);
                    sc.emoji_rules[k] = std::move(rule);
                }
            }

            /// Turn the emojis found in tracks and lyrics into SFX events.
            inline void place_emojis(Score& sc, const std::vector<EmojiHit>& hits) {
                if (!sc.emoji_sounds) return;
                std::set<std::string> unknown;
                for (const EmojiHit& h : hits) {
                    std::string key = h.key;
                    auto rule = sc.emoji_rules.find(key);
                    if (rule == sc.emoji_rules.end()) {
                        key = wauvio::emoji::base_of(h.key);
                        rule = sc.emoji_rules.find(key);
                    }
                    if (rule != sc.emoji_rules.end()) {
                        if (rule->second.preset.empty()) continue;      // switched off
                    } else {
                        key = wauvio::sfx::emoji_sounds::resolve(h.key);
                        if (key.empty()) {
                            if (unknown.insert(h.key).second)
                                sc.warnings.push_back("emoji " + h.key + " has no sound and stays silent; give it one with: emoji " + h.key + " : \"preset or file.wsfx\"");
                            continue;
                        }
                    }

                    double swing = sc.swing;
                    const TrackDef* tr = nullptr;
                    for (const auto& t : sc.tracks) if (t.name == h.track && t.kind == h.kind) { tr = &t; break; }
                    if (tr && tr->swing >= 0.0) swing = tr->swing;
                    const auto swung = [&](double b) { return h.swings ? apply_swing_beat(b, swing) : b; };

                    SfxEvent ev;
                    ev.name   = "emoji";
                    ev.preset = key;
                    ev.track  = h.track;
                    ev.gain   = h.gain;
                    ev.start_beat = swung(h.beat);
                    if (h.note >= 0 && tr && static_cast<size_t>(h.note) < tr->events.size()) {
                        const NoteEvent& n = tr->events[static_cast<size_t>(h.note)];
                        const double from = swung(n.start_beat), to = swung(n.start_beat + n.duration_beats);
                        ev.start_beat = from + h.where * (to - from);
                    }
                    if (const Groove* g = h.groove ? h.groove.get() : sc.groove.get(); g && tr) {   // moves with the notes around it
                        const auto moved = [&](double b) {
                            return sc.seconds_to_beat(std::max(0.0, sc.beat_to_seconds(sc.swung_beat(*tr, b, g, !h.swings)) + sc.groove_shift(*tr, b, g)));
                        };
                        ev.start_beat = moved(h.beat);
                        if (h.note >= 0 && static_cast<size_t>(h.note) < tr->events.size()) {
                            const NoteEvent& n = tr->events[static_cast<size_t>(h.note)];
                            const double from = moved(n.start_beat);
                            ev.start_beat = from + h.where * (moved(n.start_beat + n.duration_beats) - from);
                        }
                    }
                    if (h.length_beats > 0.0)
                        ev.duration = sc.beat_to_seconds(ev.start_beat + h.length_beats) - sc.beat_to_seconds(ev.start_beat);
                    sc.sfx_events.push_back(std::move(ev));
                }
            }

            inline void collect_warnings(Score& sc) {
                const auto check_fx = [&sc](const std::vector<FxSpec>& specs, const std::string& where) {
                    for (const auto& fx : specs)
                        if (!is_known_fx(fx.name)) sc.warnings.push_back("unknown effect '" + fx.name + "' " + where + " is ignored");
                };
                const auto check_lanes = [&sc](const std::vector<AutomationLane>& lanes, const std::string& where) {
                    for (const auto& lane : lanes)
                        if (!is_known_automation_target(lane.target))
                            sc.warnings.push_back("unknown automation target '" + lane.target + "' " + where + " is ignored");
                };
                check_fx(sc.master_fx, "in master_fx");
                check_lanes(sc.master_automation, "on the master");
                if (!sc.master_preset.empty() && !is_known_master_preset(sc.master_preset))
                    sc.warnings.push_back("unknown master preset '" + sc.master_preset + "' is ignored");
                if (sc.smart_duck > 0.0 && std::none_of(sc.tracks.begin(), sc.tracks.end(), [](const TrackDef& t) { return t.kind == TrackKind::Vocal; }))
                    sc.warnings.push_back("smart_duck has no vocal track to make room for");
                for (const auto& tr : sc.tracks) {
                    // `G7` is the note G in octave 7. Far above the chords around it, the chord was probably meant.
                    std::set<int> reported;
                    for (size_t i = 0; tr.kind == TrackKind::Instrument && i < tr.events.size(); ++i) {
                        const auto& notes = tr.events[i].midi_notes;
                        if (notes.size() != 1 || notes[0] < 96 || notes[0] > 107) continue;
                        const auto far_below = [&](size_t k) { return k < tr.events.size() && tr.events[k].is_chord() && notes[0] - *std::max_element(tr.events[k].midi_notes.begin(), tr.events[k].midi_notes.end()) > 19; };
                        if (!(far_below(i + 1) || (i > 0 && far_below(i - 1))) || !reported.insert(notes[0]).second) continue;
                        static constexpr const char* kNames[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
                        const std::string name = kNames[notes[0] % 12];
                        sc.warnings.push_back("track '" + tr.name + "' plays the single note " + name + "7 next to chords; the chord is written " + name + "dom7");
                    }
                    check_fx(tr.fx, "on track '" + tr.name + "'");
                    check_lanes(tr.automation, "on track '" + tr.name + "'");
                    if (tr.sidechain_source.empty()) continue;
                    const std::string key = lower_ascii(tr.sidechain_source);
                    const bool found = std::any_of(sc.tracks.begin(), sc.tracks.end(),
                        [&](const TrackDef& t) { return &t != &tr && lower_ascii(t.name) == key; });
                    if (!found) sc.warnings.push_back("track '" + tr.name + "' has a sidechain from '" + tr.sidechain_source + "', which is not another track");
                }
            }

        } // namespace detail

        /// Parse a `.wscore` text document into a Score AST.
        inline Score parse(const std::string& text, const std::string& base_dir = {}) {
            using namespace detail;
            Score sc;
            sc.base_dir = base_dir;

            std::vector<std::pair<int, std::string>> all_lines;
            {
                std::istringstream in(text);
                std::string line;
                int ln = 0;
                while (std::getline(in, line)) {
                    ++ln;
                    if (ln == 1 && line.compare(0, 3, "\xEF\xBB\xBF") == 0) line.erase(0, 3);
                    all_lines.push_back({ln, line});
                }
            }

            ParseContext ctx;
            std::unordered_map<std::string, SectionBlock> sections;
            std::vector<std::string> section_order;
            std::vector<std::string> arrange_order;
            bool has_arrange = false;
            std::vector<std::pair<int, std::string>> top_scope_lines;

            size_t i = 0;
            while (i < all_lines.size()) {
                const int ln = all_lines[i].first;
                std::string line = trim(strip_comment(all_lines[i].second));
                ++i;
                if (line.empty()) continue;

                std::istringstream is(line);
                std::string cmd;
                is >> cmd;
                const std::string lcmd = lower_ascii(cmd);
                std::string rest;
                std::getline(is, rest);
                rest = trim(rest);

                if (lcmd == "title" || lcmd == "name") { sc.title = unquote(rest); continue; }
                if (lcmd == "author") { sc.author = unquote(rest); continue; }
                if (lcmd == "tempo" || lcmd == "bpm") {
                    if (is_timed_directive(rest)) {
                        sc.tempo_events.push_back(parse_tempo_directive(lcmd, rest, 0.0, bar_length_beats(sc.meter_num, sc.meter_den), ln));
                        continue;
                    }
                    sc.tempo = to_double(rest, ln);
                    if (!std::isfinite(sc.tempo) || sc.tempo <= 10.0 || sc.tempo > 400.0)
                        throw ScoreError("wscore line " + std::to_string(ln) + ": tempo out of range (10..400)");
                    continue;
                }
                if (lcmd == "meter" || lcmd == "time") {
                    int n = 4, d = 4;
                    if (std::sscanf(rest.c_str(), "%d/%d", &n, &d) != 2 || n <= 0 || d <= 0)
                        throw ScoreError("wscore line " + std::to_string(ln) + ": meter must be N/D (e.g. 4/4)");
                    if (const size_t at = find_at(rest); at != std::string::npos) {
                        sc.meter_events.push_back({parse_beat_token(rest.substr(at + 4), bar_length_beats(sc.meter_num, sc.meter_den), ln), n, d});
                        continue;
                    }
                    sc.meter_num = n; sc.meter_den = d;
                    continue;
                }
                if (lcmd == "key") {
                    if (const size_t at = find_at(rest); at != std::string::npos) {
                        sc.key_events.push_back({parse_beat_token(rest.substr(at + 4), bar_length_beats(sc.meter_num, sc.meter_den), ln), unquote(rest.substr(0, at))});
                        continue;
                    }
                    sc.key_name = unquote(rest);
                    continue;
                }
                if (lcmd == "swing")       { sc.swing = std::clamp(to_double(rest, ln), 0.0, 1.0); continue; }
                if (lcmd == "groove") {                                  // groove laidback 0.7, groove pocket : swing=58 snare=12
                    const size_t colon = rest.find(':');
                    if (colon == std::string::npos) { sc.groove = parse_groove(rest, ctx.grooves, ln); continue; }
                    const std::string name = lower_ascii(trim(rest.substr(0, colon)));
                    if (name.empty() || name == "off" || !std::isalpha(static_cast<unsigned char>(name[0])) || name.find_first_of(" \t=,") != std::string::npos)
                        throw ScoreError("wscore line " + std::to_string(ln) + ": a groove of your own needs a name of one word, such as: groove pocket : swing=58 snare=12");
                    Groove own = *parse_groove(rest.substr(colon + 1), ctx.grooves, ln);
                    own.name.clear();
                    ctx.grooves[name] = std::make_shared<const Groove>(std::move(own));
                    continue;
                }
                if (lcmd == "genre") {                                   // genre Lo-Fi Hip Hop strength=0.7
                    const size_t at = lower_ascii(rest).rfind("strength=");
                    if (at != std::string::npos && (at == 0 || rest[at - 1] == ' ' || rest[at - 1] == '\t')) {
                        sc.genre_strength = std::clamp(to_double(rest.substr(at + 9), ln), 0.0, 1.0);
                        rest = trim(rest.substr(0, at));
                    }
                    sc.genre = unquote(rest);
                    continue;
                }
                if (lcmd == "emoji")       { parse_emoji_line(sc, rest, ln); continue; }
                if (lcmd == "master_gain") { sc.master_gain = to_float(rest, ln); continue; }
                if (lcmd == "smart_duck") {                              // smart_duck on | off | 0..1
                    const std::string how = lower_ascii(rest);
                    sc.smart_duck = how.empty() || how == "on" ? 0.5 : how == "off" ? 0.0 : std::clamp(to_double(rest, ln), 0.0, 1.0);
                    continue;
                }
                if (lcmd == "master") {
                    auto t = tokenize_expr(rest);
                    if (!t.empty()) sc.master_preset = lower_ascii(unquote(t[0]));
                    for (size_t k = 1; k < t.size(); ++k) {
                        if (t[k].rfind("lufs=", 0) == 0) {
                            sc.master_lufs = to_double(t[k].substr(5), ln);
                            sc.has_master_lufs = true;
                        }
                    }
                    continue;
                }
                if (lcmd == "master_fx") {
                    for (const auto& t : tokenize_expr(rest)) {
                        FxSpec fx;
                        if (parse_fx_spec(t, fx)) sc.master_fx.push_back(std::move(fx));
                    }
                    continue;
                }
                if (lcmd == "arrange" || lcmd == "order") {
                    has_arrange = true;
                    for (const auto& t : expand_repeats(tokenize_expr(rest), ln)) {
                        const size_t star = t.find('*');
                        if (star != std::string::npos) {
                            const std::string sn = t.substr(0, star);
                            const int rep = to_repeat_count(t.substr(star + 1), ln);
                            for (int r = 0; r < rep; ++r) arrange_order.push_back(sn);
                        } else {
                            arrange_order.push_back(t);
                        }
                    }
                    continue;
                }

                // Collect `pattern <name> { ... }`
                if (lcmd == "pattern") {
                    bool opened = false;
                    if (!rest.empty() && rest.back() == '{') { opened = true; rest.pop_back(); rest = trim(rest); }
                    const std::string pname = rest;
                    if (pname.empty()) throw ScoreError("wscore line " + std::to_string(ln) + ": pattern needs a name");
                    while (!opened && i < all_lines.size()) {
                        std::string nxt = trim(strip_comment(all_lines[i].second));
                        if (nxt.empty()) { ++i; continue; }
                        if (nxt == "{") { opened = true; ++i; break; }
                        throw ScoreError("wscore line " + std::to_string(all_lines[i].first) + ": expected '{' for pattern '" + pname + "'");
                    }
                    PatternBlock pb;
                    int depth = 1;
                    while (i < all_lines.size() && depth > 0) {
                        const int bln = all_lines[i].first;
                        const std::string raw = all_lines[i].second;
                        ++i;
                        if (trim(strip_comment(raw)) == "}") { --depth; continue; }
                        pb.lines.push_back({bln, raw});
                    }
                    if (depth != 0) throw ScoreError("wscore line " + std::to_string(ln) + ": unclosed pattern '" + pname + "'");
                    ctx.patterns[pname] = std::move(pb);
                    continue;
                }

                // Collect `section <name> [bars=N] { ... }`
                if (lcmd == "section") {
                    bool opened = false;
                    if (!rest.empty() && rest.back() == '{') { opened = true; rest.pop_back(); rest = trim(rest); }
                    auto toks = tokenize_expr(rest);
                    if (toks.empty()) throw ScoreError("wscore line " + std::to_string(ln) + ": section needs a name");
                    SectionBlock sb;
                    sb.name = toks[0];
                    for (size_t k = 1; k < toks.size(); ++k) {
                        if (toks[k].rfind("bars=", 0) == 0) sb.explicit_bars = to_double(toks[k].substr(5), ln);
                    }
                    while (!opened && i < all_lines.size()) {
                        std::string nxt = trim(strip_comment(all_lines[i].second));
                        if (nxt.empty()) { ++i; continue; }
                        if (nxt == "{") { opened = true; ++i; break; }
                        throw ScoreError("wscore line " + std::to_string(all_lines[i].first) + ": expected '{' for section '" + sb.name + "'");
                    }
                    int depth = 1;
                    while (i < all_lines.size() && depth > 0) {
                        const int bln = all_lines[i].first;
                        const std::string raw = all_lines[i].second;
                        ++i;
                        const std::string stripped = trim(strip_comment(raw));
                        if (!stripped.empty() && stripped.back() == '{') ++depth;
                        if (stripped == "}") {
                            --depth;
                            if (depth == 0) continue;
                        }
                        sb.lines.push_back({bln, raw});
                    }
                    if (depth != 0) throw ScoreError("wscore line " + std::to_string(ln) + ": unclosed section '" + sb.name + "'");
                    if (sections.find(sb.name) == sections.end()) section_order.push_back(sb.name);
                    const std::string sname = sb.name;
                    sections[sname] = std::move(sb);
                    continue;
                }

                // Otherwise it belongs to the top-level scope (track / drums / vocal / sfx / scene / automate)
                top_scope_lines.push_back({ln, all_lines[i - 1].second});
                if (lcmd == "track" || lcmd == "drums" || lcmd == "vocal") {
                    bool opened = (!rest.empty() && rest.back() == '{');
                    int depth = opened ? 1 : 0;
                    while (!opened && i < all_lines.size()) {
                        top_scope_lines.push_back(all_lines[i]);
                        if (trim(strip_comment(all_lines[i].second)) == "{") { opened = true; depth = 1; ++i; break; }
                        ++i;
                    }
                    while (i < all_lines.size() && depth > 0) {
                        top_scope_lines.push_back(all_lines[i]);
                        if (trim(strip_comment(all_lines[i].second)) == "}") --depth;
                        ++i;
                    }
                }
            }

            // Parse top-level inline tracks/sfx at beat 0
            if (!top_scope_lines.empty()) {
                parse_scope_blocks(sc, top_scope_lines, ctx, 0.0);
            }

            // Assemble sections according to `arrange`
            if (!has_arrange && !section_order.empty()) {
                arrange_order = section_order;
                sc.warnings.push_back("no 'arrange' line: playing the sections once, in the order they are written");
            }
            double cursor_beat = 0.0;
            for (const auto& sname : arrange_order) {
                auto it = sections.find(sname);
                if (it == sections.end())
                    throw ScoreError("wscore: 'arrange' references unknown section '" + sname + "'");
                const double dur = parse_scope_blocks(sc, it->second.lines, ctx, cursor_beat);
                if (it->second.explicit_bars > 0.0) {
                    cursor_beat += it->second.explicit_bars * bar_beats_at(sc, cursor_beat);
                } else {
                    cursor_beat += dur;
                }
            }

            std::stable_sort(sc.tempo_events.begin(), sc.tempo_events.end(),
                             [](const TempoEvent& a, const TempoEvent& b) { return a.beat < b.beat; });
            std::stable_sort(sc.meter_events.begin(), sc.meter_events.end(),
                             [](const MeterEvent& a, const MeterEvent& b) { return a.beat < b.beat; });
            std::stable_sort(sc.key_events.begin(), sc.key_events.end(),
                             [](const KeyEvent& a, const KeyEvent& b) { return a.beat < b.beat; });

            place_emojis(sc, ctx.emojis);
            collect_warnings(sc);
            return sc;
        }

        /// Load and parse a `.wscore` file from disk.
        inline Score load(const std::string& path) {
            std::ifstream f(path);
            if (!f) throw ScoreError("wscore: cannot open '" + path + "'");
            std::ostringstream ss;
            ss << f.rdbuf();
            std::string dir;
            try { dir = std::filesystem::path(path).parent_path().string(); } catch (...) {}
            return parse(ss.str(), dir);
        }

    } // namespace score
} // namespace wauvio
