#pragma once
// UTF-8 decoding and encoding for lyrics, shared by the kanji dictionary and the kana parser.
#include <cstdint>
#include <string>

namespace wauvio {
    namespace vocal {
        namespace utf8 {

            /// Reads the character at s[i] into cp and moves i past it; returns false at the end of the text. Anything that
            /// isn't valid UTF-8 (cut off, overlong, a surrogate, above U+10FFFF) gives U+FFFD and moves on by one byte.
            inline bool next_cp(const std::string& s, size_t& i, uint32_t& cp) {
                if (i >= s.size()) return false;
                const unsigned char c = static_cast<unsigned char>(s[i]);
                if (c < 0x80) { cp = c; ++i; return true; }
                const int n = (c >= 0xF0) ? 3 : (c >= 0xE0) ? 2 : (c >= 0xC0) ? 1 : 0;
                if (n == 0 || c > 0xF4 || i + static_cast<size_t>(n) >= s.size()) { cp = 0xFFFD; ++i; return true; }
                cp = (n == 1) ? (c & 0x1Fu) : (n == 2) ? (c & 0x0Fu) : (c & 0x07u);
                for (int k = 1; k <= n; ++k) {
                    const unsigned char cc = static_cast<unsigned char>(s[i + static_cast<size_t>(k)]);
                    if ((cc & 0xC0) != 0x80) { cp = 0xFFFD; ++i; return true; }
                    cp = (cp << 6) | (cc & 0x3Fu);
                }
                const uint32_t least = (n == 1) ? 0x80u : (n == 2) ? 0x800u : 0x10000u;
                if (cp < least || cp > 0x10FFFF || (cp >= 0xD800 && cp <= 0xDFFF)) { cp = 0xFFFD; ++i; return true; }
                i += static_cast<size_t>(n) + 1;
                return true;
            }

            inline std::string put_cp(uint32_t cp) {
                std::string o;
                if (cp < 0x80) o += static_cast<char>(cp);
                else if (cp < 0x800) { o += static_cast<char>(0xC0 | (cp >> 6)); o += static_cast<char>(0x80 | (cp & 0x3F)); }
                else if (cp < 0x10000) { o += static_cast<char>(0xE0 | (cp >> 12)); o += static_cast<char>(0x80 | ((cp >> 6) & 0x3F)); o += static_cast<char>(0x80 | (cp & 0x3F)); }
                else if (cp <= 0x10FFFF) { o += static_cast<char>(0xF0 | (cp >> 18)); o += static_cast<char>(0x80 | ((cp >> 12) & 0x3F)); o += static_cast<char>(0x80 | ((cp >> 6) & 0x3F)); o += static_cast<char>(0x80 | (cp & 0x3F)); }
                return o;
            }

        }
    }
}
