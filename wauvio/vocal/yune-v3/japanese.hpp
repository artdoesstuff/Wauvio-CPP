#pragma once

#include <cctype>
#include <cstdint>
#include <initializer_list>
#include <map>
#include <string>
#include <vector>

#include "kanji.hpp"

namespace wauvio {
    namespace vocal {
        namespace v3 {
            enum class Vowel : uint8_t { A = 0, I = 1, U = 2, E = 3, O = 4 };

            // Underlying (phonological) consonant of a mora: the kana row.
            enum class Cons : uint8_t {
                None, K, G, S, Z, T, D, N, H, P, B, M, R, Y, W
            };

            struct Mora {
                Cons  c        = Cons::None;
                Vowel v        = Vowel::A;
                bool  palatal  = false;   // yo-on: きゃ しゅ ちょ ...
                bool  geminate = false;   // っ
                bool  nasal    = false;   // ん (moraic nasal)
                bool  longv    = false;   // ー or merged long vowel: continue previous vowel
                // Foreign-sound overrides (ふぁ てぃ つぁ ...): force a particular surface
                // consonant in place of the one implied by (c, v).
                enum class Force : uint8_t { None, F, TI, DI, TS, J, CH, SH, S, Z, V } force = Force::None;
                bool  labial   = false;   // V2: w-glide between consonant and vowel (くぁ ぐぁ ...)
                bool  ng       = false;   // V2: velar nasal [ŋ] (phoneme input "ng" / ガ行 nasalisation)
                float weight   = 1.f;     // V2: relative share of the note's time (lyric syntax さ[0.7]ん[0.3], phoneme "@0.7")
                float cons_scale = 1.f;   // V2: consonant strength multiplier (phoneme "*1.5")
                std::string text;         // source text of the mora (UTF-8), for diagnostics
            };

            // Realised consonant classes (what the synthesizer actually builds).
            enum class Surf : uint8_t {
                None,
                K, G,            // velar stops (palatalised before i / yo-on)
                T, D,            // alveolar stops
                P, B,            // labial stops
                TS, CH, J,       // affricates: ts, tɕ, dʑ
                S, SH, Z,        // fricatives: s, ɕ, z
                H, HY, FU,       // h, ç, ɸ
                N, NY, M,        // nasals
                R,               // alveolar tap ɾ
                Y, W,            // glides j, ɰᵝ
                GEM,             // sokuon
                MORAIC_N,        // ん
                NG,              // [ŋ] velar nasal (V2: ガ行 nasalisation, phoneme input)
                V                // V3: [v] voiced labiodental fricative (ヴ, "v" in romaji/phonemes)
            };

            inline bool is_voiced(Surf s) {
                switch (s) {
                    case Surf::G: case Surf::D: case Surf::B: case Surf::J: case Surf::Z:
                    case Surf::N: case Surf::NY: case Surf::M: case Surf::R:
                    case Surf::Y: case Surf::W: case Surf::MORAIC_N: case Surf::NG: case Surf::V: return true;
                    default: return false;
                }
            }
            inline bool is_obstruent_unvoiced(Surf s) {
                switch (s) {
                    case Surf::K: case Surf::T: case Surf::P: case Surf::TS: case Surf::CH:
                    case Surf::S: case Surf::SH: case Surf::H: case Surf::HY: case Surf::FU: return true;
                    default: return false;
                }
            }

            struct SurfaceMora {
                Surf surf    = Surf::None;
                bool palatal = false;   // palatalised release / j-glide between C and V
                bool labial  = false;   // w-glide between C and V (V2)
            };

            // Resolve the allophone of a mora (independent of neighbours).
            inline SurfaceMora surface(const Mora& m) {
                SurfaceMora s;
                if (m.geminate) { s.surf = Surf::GEM; return s; }
                if (m.nasal)    { s.surf = Surf::MORAIC_N; return s; }
                if (m.longv)    { s.surf = Surf::None; return s; }
                const bool pal = m.palatal || m.v == Vowel::I;
                s.palatal = m.palatal; s.labial = m.labial;
                if (m.ng) { s.surf = Surf::NG; return s; }
                switch (m.force) {
                    case Mora::Force::F:  s.surf = Surf::FU; return s;
                    case Mora::Force::TI: s.surf = Surf::T;  return s;     // plain t (てぃ とぅ); a written yo-on (てゅ) stays palatal
                    case Mora::Force::DI: s.surf = Surf::D;  return s;
                    case Mora::Force::S:  s.surf = Surf::S;  s.palatal = false; return s;     // すぃ
                    case Mora::Force::Z:  s.surf = Surf::Z;  s.palatal = false; return s;     // ずぃ
                    case Mora::Force::TS: s.surf = Surf::TS; return s;
                    case Mora::Force::J:  s.surf = Surf::J;  return s;
                    case Mora::Force::CH: s.surf = Surf::CH; return s;
                    case Mora::Force::SH: s.surf = Surf::SH; return s;
                    case Mora::Force::V:  s.surf = Surf::V;  return s;
                    default: break;
                }
                switch (m.c) {
                    case Cons::None: s.surf = Surf::None; break;
                    case Cons::K: s.surf = Surf::K; break;
                    case Cons::G: s.surf = Surf::G; break;
                    case Cons::S: s.surf = pal ? Surf::SH : Surf::S; break;
                    case Cons::Z: s.surf = pal ? Surf::J  : Surf::Z; break;
                    case Cons::T:
                        if (pal) s.surf = Surf::CH;
                        else if (m.v == Vowel::U) s.surf = Surf::TS;
                        else s.surf = Surf::T;
                        break;
                    case Cons::D:
                        if (m.palatal || m.v == Vowel::I) s.surf = Surf::J;      // ぢ, ぢゃ = ji
                        else if (m.v == Vowel::U) s.surf = Surf::Z;              // づ = zu
                        else s.surf = Surf::D;
                        break;
                    case Cons::N: s.surf = pal ? Surf::NY : Surf::N; break;
                    case Cons::H:
                        if (pal) s.surf = Surf::HY;
                        else if (m.v == Vowel::U) s.surf = Surf::FU;
                        else s.surf = Surf::H;
                        break;
                    case Cons::P: s.surf = Surf::P; break;
                    case Cons::B: s.surf = Surf::B; break;
                    case Cons::M: s.surf = Surf::M; break;
                    case Cons::R: s.surf = Surf::R; break;
                    case Cons::Y: s.surf = Surf::Y; break;
                    case Cons::W: s.surf = Surf::W; break;
                }
                // Inherently palatal affricates/fricatives need no extra j-glide of their own
                // unless a yo-on was actually written.
                return s;
            }

            namespace jp_detail {

                inline bool next_cp(const std::string& s, size_t& i, uint32_t& cp) {
                    if (i >= s.size()) return false;
                    const unsigned char c = static_cast<unsigned char>(s[i]);
                    if (c < 0x80) { cp = c; i += 1; return true; }
                    int n = (c >= 0xF0) ? 3 : (c >= 0xE0) ? 2 : (c >= 0xC0) ? 1 : 0;
                    if (n == 0 || i + static_cast<size_t>(n) >= s.size()) {
                        cp = 0xFFFD; i += 1; return true;
                    }
                    cp = (n == 1) ? (c & 0x1Fu) : (n == 2) ? (c & 0x0Fu) : (c & 0x07u);
                    for (int k = 1; k <= n; ++k) {
                        const unsigned char cc = static_cast<unsigned char>(s[i + static_cast<size_t>(k)]);
                        if ((cc & 0xC0) != 0x80) { cp = 0xFFFD; i += 1; return true; }
                        cp = (cp << 6) | (cc & 0x3Fu);
                    }
                    i += static_cast<size_t>(n) + 1;
                    return true;
                }

                inline std::string cp_to_utf8(uint32_t cp) {
                    std::string o;
                    if (cp < 0x80) o += static_cast<char>(cp);
                    else if (cp < 0x800) { o += static_cast<char>(0xC0 | (cp >> 6)); o += static_cast<char>(0x80 | (cp & 0x3F)); }
                    else if (cp < 0x10000) { o += static_cast<char>(0xE0 | (cp >> 12)); o += static_cast<char>(0x80 | ((cp >> 6) & 0x3F)); o += static_cast<char>(0x80 | (cp & 0x3F)); }
                    else if (cp <= 0x10FFFF) { o += static_cast<char>(0xF0 | (cp >> 18)); o += static_cast<char>(0x80 | ((cp >> 12) & 0x3F)); o += static_cast<char>(0x80 | ((cp >> 6) & 0x3F)); o += static_cast<char>(0x80 | (cp & 0x3F)); }
                    return o;
                }

                inline bool valid_utf8(const std::string& s) {
                    size_t i = 0; uint32_t cp;
                    while (i < s.size()) { next_cp(s, i, cp); if (cp == 0xFFFD) return false; }
                    return true;
                }

                // Katakana -> hiragana (ァ..ヶ -> ぁ..ゖ); ー stays.
                inline uint32_t to_hira(uint32_t cp) {
                    if (cp >= 0x30A1 && cp <= 0x30F6) return cp - 0x60;
                    return cp;
                }

                struct Row { Cons c; bool pal; };

                // Basic consonant-vowel table keyed by hiragana code point -> (consonant, vowel).
                struct Cv { Cons c; Vowel v; };

                inline const std::map<uint32_t, Cv>& cv_table() {
                    static const std::map<uint32_t, Cv> t = [] {
                        std::map<uint32_t, Cv> m;
                        auto row = [&](Cons c, std::initializer_list<uint32_t> cps) {
                            // order: a i u e o
                            Vowel vs[5] = { Vowel::A, Vowel::I, Vowel::U, Vowel::E, Vowel::O };
                            int k = 0;
                            for (uint32_t cp : cps) { if (cp) m[cp] = Cv{ c, vs[k] }; ++k; }
                        };
                        row(Cons::None, { U'あ', U'い', U'う', U'え', U'お' });
                        row(Cons::K, { U'か', U'き', U'く', U'け', U'こ' });
                        row(Cons::G, { U'が', U'ぎ', U'ぐ', U'げ', U'ご' });
                        row(Cons::S, { U'さ', U'し', U'す', U'せ', U'そ' });
                        row(Cons::Z, { U'ざ', U'じ', U'ず', U'ぜ', U'ぞ' });
                        row(Cons::T, { U'た', U'ち', U'つ', U'て', U'と' });
                        row(Cons::D, { U'だ', U'ぢ', U'づ', U'で', U'ど' });
                        row(Cons::N, { U'な', U'に', U'ぬ', U'ね', U'の' });
                        row(Cons::H, { U'は', U'ひ', U'ふ', U'へ', U'ほ' });
                        row(Cons::B, { U'ば', U'び', U'ぶ', U'べ', U'ぼ' });
                        row(Cons::P, { U'ぱ', U'ぴ', U'ぷ', U'ぺ', U'ぽ' });
                        row(Cons::M, { U'ま', U'み', U'む', U'め', U'も' });
                        row(Cons::Y, { U'や', 0, U'ゆ', 0, U'よ' });
                        row(Cons::R, { U'ら', U'り', U'る', U'れ', U'ろ' });
                        row(Cons::W, { U'わ', 0, 0, 0, 0 });
                        m[U'を'] = Cv{ Cons::None, Vowel::O };   // を is /o/ in singing
                        // Small vowel kana used alone behave as plain vowels.
                        m[U'ぁ'] = Cv{ Cons::None, Vowel::A }; m[U'ぃ'] = Cv{ Cons::None, Vowel::I };
                        m[U'ぅ'] = Cv{ Cons::None, Vowel::U }; m[U'ぇ'] = Cv{ Cons::None, Vowel::E };
                        m[U'ぉ'] = Cv{ Cons::None, Vowel::O };
                        m[U'ゎ'] = Cv{ Cons::W, Vowel::A };
                        m[U'ゔ'] = Cv{ Cons::B, Vowel::U };      // ヴ -> Force::V
                        m[U'ゐ'] = Cv{ Cons::None, Vowel::I };   // archaic wi -> i
                        m[U'ゑ'] = Cv{ Cons::None, Vowel::E };   // archaic we -> e
                        m[U'ヵ'] = Cv{ Cons::K, Vowel::A };      // small ka
                        m[U'ヶ'] = Cv{ Cons::K, Vowel::E };      // small ke
                        m[U'ゕ'] = Cv{ Cons::K, Vowel::A };
                        m[U'ゖ'] = Cv{ Cons::K, Vowel::E };
                        return m;
                    }();
                    return t;
                }

                inline bool is_small_ya(uint32_t cp, Vowel& v) {
                    if (cp == U'ゃ') { v = Vowel::A; return true; }
                    if (cp == U'ゅ') { v = Vowel::U; return true; }
                    if (cp == U'ょ') { v = Vowel::O; return true; }
                    return false;
                }
                inline bool is_small_vowel(uint32_t cp, Vowel& v) {
                    switch (cp) {
                        case U'ぁ': v = Vowel::A; return true; case U'ぃ': v = Vowel::I; return true;
                        case U'ぅ': v = Vowel::U; return true; case U'ぇ': v = Vowel::E; return true;
                        case U'ぉ': v = Vowel::O; return true;
                    }
                    return false;
                }

            }

            struct ParseOptions {
                // "おう" / "えい" / "ああ" ... inside ONE lyric string become a single long
                // vowel (ō, ē, aa) instead of two separate morae.
                bool merge_long_vowels = true;
                // V2: "cute speech" (baby-talk style) softening: s/z/t/d/n/r palatalise (さ -> しゃ-like).
                bool cute = false;
                // V3: grammatical particles. When true, は / へ at the END of a lyric string are read as わ / え
                // ("わたしは" -> wa-ta-shi-wa). Independent of this flag, a trailing '^' marks a single は / へ as a
                // particle anywhere ("は^", "へ^"), and "は" stays /ha/ otherwise.
                bool particles = false;
                // V3: kanji in a lyric are converted to hiragana first (see kanji.hpp): ruby 漢字《かんじ》, then the
                // dictionary. Not stored in .wvc banks. Off = kanji are ignored like any other unknown symbol.
                bool kanji = true;
                const KanjiDictionary* kanji_dictionary = nullptr;     // null = the built-in list
                std::vector<std::string>* kanji_notes = nullptr;       // optional sink for "no reading" / "read piece by piece"
            };

            // Kana (hiragana or katakana) -> morae. Whitespace, '|', ',' and '/' are ignored.
            inline std::vector<Mora> parse_kana(const std::string& text, const ParseOptions& opt = {}) {
                using namespace jp_detail;
                std::vector<uint32_t> cps;
                for (size_t i = 0; i < text.size();) {
                    uint32_t cp; next_cp(text, i, cp);
                    if (cp == ' ' || cp == '\t' || cp == '\n' || cp == '\r' || cp == '|' || cp == ',' ||
                        cp == '/' || cp == 0x3000 || cp == 0x3001 || cp == 0x3002) continue;
                    cps.push_back(cp == 0x30FC ? cp : to_hira(cp));
                }
                std::vector<Mora> out;
                for (size_t i = 0; i < cps.size(); ++i) {
                    uint32_t cp = cps[i];
                    Mora m;
                    m.text = cp_to_utf8(cp);
                    if (cp == 0x30FC || cp == U'〜' || cp == U'~' || cp == U'-') {
                        m.longv = true;
                        if (!out.empty()) m.v = out.back().v;
                        out.push_back(m); continue;
                    }
                    if (cp == U'っ') { m.geminate = true; out.push_back(m); continue; }
                    if (cp == U'ん') { m.nasal = true; out.push_back(m); continue; }
                    if (cp == U'ゝ' || cp == U'ヽ' || cp == U'ゞ' || cp == U'ヾ') {
                        if (!out.empty()) {
                            Mora rep = out.back();
                            rep.text = cp_to_utf8(cp);
                            if (cp == U'ゞ' || cp == U'ヾ') {
                                if (rep.c == Cons::K) rep.c = Cons::G;
                                else if (rep.c == Cons::S) rep.c = Cons::Z;
                                else if (rep.c == Cons::T) rep.c = Cons::D;
                                else if (rep.c == Cons::H) rep.c = Cons::B;
                            }
                            out.push_back(rep);
                        }
                        continue;
                    }
                    auto it = cv_table().find(cp);
                    if (it == cv_table().end()) continue;           // unknown symbol: skip
                    m.c = it->second.c; m.v = it->second.v;
                    if (cp == U'は' || cp == U'へ') {
                        const bool marked = i + 1 < cps.size() && cps[i + 1] == '^';
                        bool at_end = true;
                        for (size_t j = i + 1; j < cps.size(); ++j) if (cps[j] != '^') { at_end = false; break; }
                        if (marked || (opt.particles && at_end)) {
                            if (cp == U'は') { m.c = Cons::W; m.v = Vowel::A; }
                            else             { m.c = Cons::None; m.v = Vowel::E; }
                        }
                    }
                    if (cp == U'ゔ') m.force = Mora::Force::V;

                    // Look ahead for small kana
                    if (i + 1 < cps.size()) {
                        Vowel sv;
                        if (is_small_ya(cps[i + 1], sv)) {
                            // Preserve foreign palatalised digraphs: てゅ/でゅ (/tju/, /dju/), ふゅ (/ɸju/)
                            if (cp == U'て') m.force = Mora::Force::TI;
                            else if (cp == U'で') m.force = Mora::Force::DI;
                            else if (cp == U'ふ') m.force = Mora::Force::F;
                            m.v = sv; m.palatal = true; m.text += cp_to_utf8(cps[i + 1]);
                            if (m.c == Cons::None || m.c == Cons::Y) { m.c = Cons::Y; m.palatal = false; }
                            ++i;
                        } else if (is_small_vowel(cps[i + 1], sv)) {
                            // Foreign sounds: ふぁ ふぃ ふぇ ふぉ / てぃ でぃ とぅ どぅ / うぃ うぇ うぉ / しぇ じぇ ちぇ /
                            // つぁ つぃ つぇ つぉ / すぃ ずぃ / ヴぁ… / いぇ / くぁ ぐぁ… / きぇ ひぇ にぇ みぇ りぇ …
                            bool handled = true, lab = false;
                            Mora::Force f = Mora::Force::None;
                            const bool irow = (cp == U'き' || cp == U'ぎ' || cp == U'ひ' || cp == U'び' || cp == U'ぴ' ||
                                               cp == U'に' || cp == U'み' || cp == U'り');
                            if (cp == U'ふ') f = Mora::Force::F;
                            else if (cp == U'て' && sv == Vowel::I) f = Mora::Force::TI;
                            else if (cp == U'で' && sv == Vowel::I) f = Mora::Force::DI;
                            else if (cp == U'と' && sv == Vowel::U) f = Mora::Force::TI;
                            else if (cp == U'ど' && sv == Vowel::U) f = Mora::Force::DI;
                            else if (cp == U'つ') f = Mora::Force::TS;
                            else if (cp == U'し' && sv == Vowel::E) f = Mora::Force::SH;
                            else if (cp == U'じ' && sv == Vowel::E) f = Mora::Force::J;
                            else if (cp == U'ち' && sv == Vowel::E) f = Mora::Force::CH;
                            else if (cp == U'す' && sv == Vowel::I) f = Mora::Force::S;
                            else if (cp == U'ず' && sv == Vowel::I) f = Mora::Force::Z;
                            else if (cp == U'う') { m.c = Cons::W; }
                            else if (cp == U'ゔ') { f = Mora::Force::V; }
                            else if (cp == U'い' && sv == Vowel::E) { m.c = Cons::Y; }
                            else if ((cp == U'く' || cp == U'ぐ') && sv != Vowel::U) lab = true;
                            else if (irow && sv == Vowel::E) { m.palatal = true; }
                            else handled = false;
                            if (handled) {
                                m.v = sv; m.force = f; m.labial = lab; m.text += cp_to_utf8(cps[i + 1]);
                                ++i;
                            }
                        }
                    }
                    // Long-vowel merging inside one string
                    if (opt.merge_long_vowels && !out.empty() && m.c == Cons::None && !m.palatal) {
                        const Mora& p = out.back();
                        if (!p.geminate && !p.nasal) {
                            bool merge = (m.v == p.v) ||
                                         (p.v == Vowel::O && m.v == Vowel::U && cp == U'う') ||
                                         (p.v == Vowel::E && m.v == Vowel::I && cp == U'い') ||
                                         (p.v == Vowel::U && m.v == Vowel::U);
                            if (merge && (cp == U'う' || cp == U'い' || cp == U'あ' || cp == U'え' || cp == U'お')) {
                                Mora lm; lm.longv = true; lm.v = p.v; lm.text = m.text;
                                out.push_back(lm); continue;
                            }
                        }
                    }
                    out.push_back(m);
                }
                return out;
            }

            // Hepburn/Kunrei-style romaji -> morae.  "ka ki kya shi chi tsu fu n xtu(=っ) -"
            // Doubled consonants (kka, ssa, tta) produce a geminate; "n" before a vowel/y
            // must be written "n'" or "nn".
            inline std::vector<Mora> parse_romaji(const std::string& text, const ParseOptions& opt = {}) {
                using namespace jp_detail;
                std::string s;
                for (char ch : text) s += static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
                std::vector<Mora> out;
                auto vowel_of = [](char ch, Vowel& v) {
                    switch (ch) { case 'a': v = Vowel::A; return true; case 'i': v = Vowel::I; return true;
                        case 'u': v = Vowel::U; return true; case 'e': v = Vowel::E; return true;
                        case 'o': v = Vowel::O; return true; }
                    return false;
                };
                size_t i = 0;
                while (i < s.size()) {
                    char ch = s[i];
                    if (ch == ' ' || ch == '|' || ch == ',' || ch == '/' || ch == '\t' || ch == '\'') { ++i; continue; }
                    Mora m;
                    if (ch == '-' || ch == '~') { m.longv = true; if (!out.empty()) m.v = out.back().v; m.text = "-"; out.push_back(m); ++i; continue; }
                    if (s.compare(i, 3, "xtu") == 0 || s.compare(i, 3, "ltu") == 0) { m.geminate = true; m.text = "xtu"; out.push_back(m); i += 3; continue; }
                    if (ch == 'q' ) { m.geminate = true; m.text = "q"; out.push_back(m); ++i; continue; }
                    Vowel v;
                    if (vowel_of(ch, v)) {
                        m.v = v; m.text = std::string(1, ch);
                        // long vowel merge
                        if (opt.merge_long_vowels && !out.empty() && !out.back().geminate && !out.back().nasal) {
                            const Mora& p = out.back();
                            if (p.v == v) { Mora lm; lm.longv = true; lm.v = v; lm.text = m.text; out.push_back(lm); ++i; continue; }
                        }
                        out.push_back(m); ++i; continue;
                    }
                    // n handling
                    if (ch == 'n') {
                        Vowel nv;
                        bool next_vowel = (i + 1 < s.size()) && (vowel_of(s[i + 1], nv) || s[i + 1] == 'y');
                        if (!next_vowel) {
                            if (i + 1 < s.size() && s[i + 1] == 'n' ) { m.nasal = true; m.text = "nn"; out.push_back(m); i += 2; continue; }
                            m.nasal = true; m.text = "n"; out.push_back(m); ++i; continue;
                        }
                    }
                    // Gemination by doubled consonant
                    if (i + 1 < s.size() && s[i] == s[i + 1] && std::string("kstpgzdbhfjcr").find(ch) != std::string::npos) {
                        Mora g; g.geminate = true; g.text = std::string(1, ch); out.push_back(g); ++i; continue;
                    }
                    // Consonant clusters
                    struct Ent { const char* rom; Cons c; bool pal; Mora::Force f; bool lab; };
                    static const Ent ents[] = {
                        {"sh", Cons::S, true, Mora::Force::SH, false}, {"ch", Cons::T, true, Mora::Force::CH, false},
                        {"ts", Cons::T, false, Mora::Force::TS, false}, {"fy", Cons::H, true, Mora::Force::F, false},
                        {"kw", Cons::K, false, Mora::Force::None, true}, {"gw", Cons::G, false, Mora::Force::None, true},
                        {"ky", Cons::K, true, Mora::Force::None, false}, {"gy", Cons::G, true, Mora::Force::None, false},
                        {"ny", Cons::N, true, Mora::Force::None, false}, {"hy", Cons::H, true, Mora::Force::None, false},
                        {"by", Cons::B, true, Mora::Force::None, false}, {"py", Cons::P, true, Mora::Force::None, false},
                        {"my", Cons::M, true, Mora::Force::None, false}, {"ry", Cons::R, true, Mora::Force::None, false},
                        {"sy", Cons::S, true, Mora::Force::SH, false}, {"zy", Cons::Z, true, Mora::Force::J, false},
                        {"jy", Cons::Z, true, Mora::Force::J, false}, {"ty", Cons::T, true, Mora::Force::TI, false},
                        {"dy", Cons::D, true, Mora::Force::DI, false}, {"vy", Cons::B, true, Mora::Force::V, false},
                        {"j", Cons::Z, true, Mora::Force::J, false},
                        {"k", Cons::K, false, Mora::Force::None, false}, {"g", Cons::G, false, Mora::Force::None, false},
                        {"s", Cons::S, false, Mora::Force::None, false}, {"z", Cons::Z, false, Mora::Force::None, false},
                        {"t", Cons::T, false, Mora::Force::None, false}, {"d", Cons::D, false, Mora::Force::None, false},
                        {"n", Cons::N, false, Mora::Force::None, false}, {"h", Cons::H, false, Mora::Force::None, false},
                        {"f", Cons::H, false, Mora::Force::F, false},    {"b", Cons::B, false, Mora::Force::None, false},
                        {"v", Cons::B, false, Mora::Force::V, false},
                        {"p", Cons::P, false, Mora::Force::None, false}, {"m", Cons::M, false, Mora::Force::None, false},
                        {"r", Cons::R, false, Mora::Force::None, false}, {"y", Cons::Y, false, Mora::Force::None, false},
                        {"w", Cons::W, false, Mora::Force::None, false},
                    };
                    bool done = false;
                    for (const Ent& e : ents) {
                        size_t L = std::char_traits<char>::length(e.rom);
                        if (s.compare(i, L, e.rom) != 0) continue;
                        size_t j = i + L;
                        Vowel ev;
                        if (j < s.size() && vowel_of(s[j], ev)) {
                            m.c = e.c; m.palatal = e.pal && L == 2 && e.rom[1] == 'y';
                            m.labial = e.lab;
                            m.v = ev; m.force = e.f; m.text = s.substr(i, L + 1);
                            const std::string rs(e.rom);
                            if (rs == "sh" || rs == "ch" || rs == "j") {
                                m.palatal = (ev != Vowel::I && ev != Vowel::E);
                            }
                            if (rs == "ts" || rs == "f" || m.c == Cons::Y) m.palatal = false;
                            // Foreign Hepburn syllables: ti/tu -> てぃ/とぅ, di/du -> でぃ/どぅ, si/zi -> すぃ/ずぃ
                            if (rs == "t" && (ev == Vowel::I || ev == Vowel::U)) m.force = Mora::Force::TI;
                            if (rs == "d" && (ev == Vowel::I || ev == Vowel::U)) m.force = Mora::Force::DI;
                            if (rs == "s" && ev == Vowel::I) m.force = Mora::Force::S;
                            if (rs == "z" && ev == Vowel::I) m.force = Mora::Force::Z;
                            // "shi" "chi" "ji": palatal handled by surface()
                            if (m.c == Cons::S && m.force == Mora::Force::SH && !m.palatal) m.force = Mora::Force::None;
                            if (m.c == Cons::T && m.force == Mora::Force::CH && !m.palatal && ev == Vowel::I) m.force = Mora::Force::None;
                            out.push_back(m); i = j + 1; done = true; break;
                        }
                    }
                    // Bare or trailing consonant (e.g. "t" in "ma" "wa" "t" "te", or "wat" before "te") -> sokuon っ
                    if (!done && std::string("tkpscgdbzfhj").find(ch) != std::string::npos) {
                        const bool at_end = (i + 1 >= s.size()) || (s[i + 1] == ' ' || s[i + 1] == '|' || s[i + 1] == ',' || s[i + 1] == '/' || s[i + 1] == '	');
                        if (at_end) {
                            Mora g; g.geminate = true; g.text = std::string(1, ch);
                            out.push_back(g); ++i; done = true;
                        }
                    }
                    if (!done) ++i;      // skip unknown
                }
                return out;
            }

            // ---- V2: phoneme input ------------------------------------------------------------------
            // Space-separated phonemes in a romaji/IPA-like notation, written between braces in a lyric:
            //   {k a n a}  {ky a}  {sh i}  {ts u}  {N}  {Q}  {-}  {ng a}  {v a}
            // A consonant token followed by a vowel token is joined (k + a = ka, n + a = na). Write the
            // moraic nasal ん as capital N, and the sokuon っ as Q. IPA symbols are accepted:
            // ɕ ʃ tɕ dʑ ʑ ɸ ɾ ɯ ŋ ɲ ç ɴ ː. Per-phoneme overrides follow the token:
            //   *1.5  consonant strength x1.5     @0.7  share of the note's time (relative weight)
            //   e.g. {k*1.6 a@2 n@0.5}
            inline std::vector<Mora> parse_phonemes(const std::string& text, const ParseOptions& opt = {}) {
                auto replace_all = [](std::string s, const std::string& a, const std::string& b) {
                    for (size_t p = 0; (p = s.find(a, p)) != std::string::npos; p += b.size()) s.replace(p, a.size(), b);
                    return s;
                };
                std::string t = text;
                static const char* ipa[][2] = { {"tɕ", "ch"}, {"dʑ", "j"}, {"ɕ", "sh"}, {"ʃ", "sh"}, {"ʑ", "j"}, {"ʒ", "j"}, {"ɸ", "f"},
                                                {"ɾ", "r"}, {"ɯ", "u"}, {"ŋ", "ng"}, {"ɲ", "ny"}, {"ç", "hy"}, {"ɴ", "N"}, {"ː", "-"} };
                for (auto& r : ipa) t = replace_all(t, r[0], r[1]);
                std::vector<std::string> tok; { std::string cur; for (char c : t) { if (c == ' ' || c == '\t' || c == '\n') { if (!cur.empty()) tok.push_back(cur), cur.clear(); } else cur += c; } if (!cur.empty()) tok.push_back(cur); }
                auto split_mods = [](const std::string& tk, std::string& core, float& cs, float& w) {
                    core = tk; cs = 1.f; w = 1.f;
                    for (;;) {
                        size_t pos = core.find_last_of("*@"); if (pos == std::string::npos) break;
                        float v = 1.f; try { v = std::stof(core.substr(pos + 1)); } catch (...) {}
                        if (core[pos] == '*') cs = v; else w = v;
                        core.resize(pos);
                    }
                };
                auto is_vowel_start = [](const std::string& s) { return !s.empty() && std::string("aiueoAIUEO").find(s[0]) != std::string::npos; };
                auto vowel_only = [](const std::string& s) { return !s.empty() && std::string("aiueoAIUEO").find(s[0]) != std::string::npos; };
                (void)vowel_only;
                std::vector<Mora> out;
                for (size_t i = 0; i < tok.size(); ++i) {
                    std::string core; float cs, w; split_mods(tok[i], core, cs, w);
                    if (core.empty()) continue;
                    // consonant-only token joins the next vowel token
                    static const char* cons_only[] = { "k","g","s","z","t","d","n","h","f","b","p","m","r","y","w","v","l","sh","ch","ts","j","ky","gy","ny","hy","by","py","my","ry","ng" };
                    bool cons = false; for (const char* c : cons_only) if (core == c) { cons = true; break; }
                    if (cons && i + 1 < tok.size()) {
                        std::string c2; float cs2, w2; split_mods(tok[i + 1], c2, cs2, w2);
                        if (is_vowel_start(c2)) { core += c2; if (cs2 != 1.f) cs = cs2; w *= w2; ++i; }
                    }
                    bool ng = false;
                    if (core.compare(0, 2, "ng") == 0) { ng = true; core = "g" + core.substr(2); }
                    else if (core[0] == 'l') core[0] = 'r';
                    std::vector<Mora> ms = parse_romaji(core, opt);
                    for (Mora& m : ms) { m.cons_scale = cs; m.weight = w / static_cast<float>(ms.size()); if (ng && !m.nasal && !m.geminate) m.ng = true; }
                    out.insert(out.end(), ms.begin(), ms.end());
                }
                return out;
            }

            inline std::vector<Mora> parse_lyric_plain(const std::string& text, const ParseOptions& opt) {
                bool ascii = true;
                for (unsigned char c : text) if (c >= 0x80) { ascii = false; break; }
                return ascii ? parse_romaji(text, opt) : parse_kana(text, opt);
            }

            // Parse a lyric string: UTF-8 kana first; if it is plain ASCII, treat as romaji.
            // V2 syntax: `{k a n a}` phoneme mode, and `さ[0.7]ん[0.3]` relative time weights per segment.
            inline std::vector<Mora> parse_lyric(const std::string& text, const ParseOptions& opt = {}) {
                if (opt.kanji && needs_kanji_pass(text)) {
                    ParseOptions o2 = opt; o2.kanji = false;
                    return parse_lyric(kanji_to_kana(text, opt.kanji_dictionary ? *opt.kanji_dictionary : KanjiDictionary::builtin(), opt.kanji_notes), o2);
                }
                std::vector<Mora> out;
                const size_t a = text.find_first_not_of(" \t");
                const size_t b = text.rfind('}');
                if (a != std::string::npos && text[a] == '{' && b != std::string::npos && b > a) out = parse_phonemes(text.substr(a + 1, b - a - 1), opt);
                else if (text.find('[') == std::string::npos) out = parse_lyric_plain(text, opt);
                else {
                    size_t pos = 0;
                    while (pos < text.size()) {
                        const size_t lb = text.find('[', pos);
                        const std::string seg = text.substr(pos, lb == std::string::npos ? std::string::npos : lb - pos);
                        float w = 1.f; size_t next = text.size(); bool has_w = false;
                        if (lb != std::string::npos) {
                            const size_t rb = text.find(']', lb);
                            if (rb != std::string::npos) { try { w = std::stof(text.substr(lb + 1, rb - lb - 1)); has_w = true; } catch (...) {} next = rb + 1; }
                        }
                        std::vector<Mora> ms = parse_lyric_plain(seg, opt);
                        if (has_w && !ms.empty()) for (Mora& m : ms) m.weight *= w / static_cast<float>(ms.size());
                        out.insert(out.end(), ms.begin(), ms.end());
                        pos = next;
                    }
                }
                if (opt.cute)
                    for (Mora& m : out) {
                        if (m.geminate || m.nasal || m.longv) continue;
                        if (m.c == Cons::S || m.c == Cons::Z || m.c == Cons::T || m.c == Cons::D || m.c == Cons::N || m.c == Cons::R) m.palatal = true;
                    }
                return out;
            }

            // Minimal Shift-JIS kana decoder for MIDI karaoke files (kana, ー, ASCII only).
            // Returns UTF-8, or empty if the bytes are not decodable as UTF-8/ASCII/SJIS-kana.
            inline std::string decode_lyric_bytes(const std::vector<uint8_t>& b) {
                std::string raw(b.begin(), b.end());
                if (jp_detail::valid_utf8(raw)) return raw;
                std::string out;
                for (size_t i = 0; i < b.size(); ++i) {
                    uint8_t c = b[i];
                    if (c < 0x80) { out += static_cast<char>(c); continue; }
                    if (i + 1 >= b.size()) return std::string();
                    uint8_t d = b[++i];
                    uint32_t cp = 0;
                    if (c == 0x82 && d >= 0x9F && d <= 0xF1) cp = 0x3041 + (d - 0x9F);
                    else if (c == 0x83 && d >= 0x40 && d <= 0x96 && d != 0x7F) cp = 0x30A1 + (d - 0x40) - (d > 0x7F ? 1 : 0);
                    else if (c == 0x81 && d == 0x5B) cp = 0x30FC;
                    else if (c == 0x81 && (d == 0x41 || d == 0x42 || d == 0x40)) cp = ' ';
                    else return std::string();
                    out += jp_detail::cp_to_utf8(cp);
                }
                return out;
            }

        } 
    }
}