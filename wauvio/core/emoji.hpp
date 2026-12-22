#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace wauvio {
    /// Finding emojis in UTF-8 text. Text symbols that lyrics use as decoration (♪ ♡ ★ 〜) are not emojis here.
    namespace emoji {

        namespace detail {
            /// Decode the code point at `i` and move `i` past it. Broken bytes come back as U+FFFD, one at a time.
            inline uint32_t next_code_point(const std::string& s, size_t& i) noexcept {
                const auto byte = [&](size_t k) { return static_cast<uint32_t>(static_cast<unsigned char>(s[k])); };
                const uint32_t b = byte(i);
                const size_t len = b < 0x80 ? 1 : (b >> 5) == 0x6 ? 2 : (b >> 4) == 0xE ? 3 : (b >> 3) == 0x1E ? 4 : 0;
                if (len == 0 || i + len > s.size()) { ++i; return 0xFFFD; }
                uint32_t cp = len == 1 ? b : b & (0x7Fu >> len);
                for (size_t k = 1; k < len; ++k) {
                    if ((byte(i + k) & 0xC0) != 0x80) { ++i; return 0xFFFD; }
                    cp = (cp << 6) | (byte(i + k) & 0x3F);
                }
                i += len;
                return cp;
            }

            inline constexpr uint32_t kJoiner = 0x200D, kTextStyle = 0xFE0E, kEmojiStyle = 0xFE0F;
            inline bool is_skin_tone(uint32_t cp) noexcept { return cp >= 0x1F3FB && cp <= 0x1F3FF; }
            inline bool is_region_letter(uint32_t cp) noexcept { return cp >= 0x1F1E6 && cp <= 0x1F1FF; }

            inline bool starts_emoji(uint32_t cp) noexcept {
                if (cp >= 0x1F000) return cp <= 0x1FAFF;
                // The older emojis are scattered among ordinary symbols.
                static constexpr uint32_t ranges[][2] = {
                    {0x203C, 0x203C}, {0x2049, 0x2049}, {0x231A, 0x231B}, {0x2328, 0x2328}, {0x23CF, 0x23CF}, {0x23E9, 0x23F3},
                    {0x23F8, 0x23FA}, {0x2600, 0x2604}, {0x260E, 0x260E}, {0x2611, 0x2611}, {0x2614, 0x2615}, {0x2618, 0x2618},
                    {0x261D, 0x261D}, {0x2620, 0x2620}, {0x2622, 0x2623}, {0x2626, 0x2626}, {0x262A, 0x262A}, {0x262E, 0x262F},
                    {0x2638, 0x263A}, {0x2648, 0x2653}, {0x265F, 0x2660}, {0x2663, 0x2663}, {0x2665, 0x2666}, {0x2668, 0x2668},
                    {0x267B, 0x267B}, {0x267E, 0x267F}, {0x2692, 0x2697}, {0x2699, 0x2699}, {0x269B, 0x269C}, {0x26A0, 0x26A1},
                    {0x26A7, 0x26A7}, {0x26AA, 0x26AB}, {0x26B0, 0x26B1}, {0x26BD, 0x26BE}, {0x26C4, 0x26C5}, {0x26C8, 0x26C8},
                    {0x26CE, 0x26CF}, {0x26D1, 0x26D1}, {0x26D3, 0x26D4}, {0x26E9, 0x26EA}, {0x26F0, 0x26F5}, {0x26F7, 0x26FA},
                    {0x26FD, 0x26FD}, {0x2702, 0x2702}, {0x2705, 0x2705}, {0x2708, 0x270D}, {0x270F, 0x270F}, {0x2712, 0x2712},
                    {0x2714, 0x2714}, {0x2716, 0x2716}, {0x271D, 0x271D}, {0x2721, 0x2721}, {0x2728, 0x2728}, {0x2744, 0x2744},
                    {0x2747, 0x2747}, {0x274C, 0x274C}, {0x274E, 0x274E}, {0x2753, 0x2755}, {0x2757, 0x2757}, {0x2763, 0x2764},
                    {0x2B50, 0x2B50}, {0x2B55, 0x2B55} };
                for (const auto& r : ranges) if (cp >= r[0] && cp <= r[1]) return true;
                return false;
            }
        }

        /// Length in bytes of the emoji at `pos` (with its skin tone, joined parts and style mark), or 0.
        /// `key` receives it without skin tones and style marks, so ❤ and ❤️, or 👏 and 👏🏽, are the same.
        inline size_t match(const std::string& s, size_t pos, std::string* key = nullptr) {
            using namespace detail;
            if (key) key->clear();
            size_t i = pos;
            const auto take = [&](size_t from) { if (key) key->append(s, from, i - from); };
            if (i >= s.size() || static_cast<unsigned char>(s[i]) < 0x80) return 0;
            const uint32_t first = next_code_point(s, i);
            if (!starts_emoji(first)) return 0;
            take(pos);
            if (is_region_letter(first)) {                      // a flag is two letters
                size_t j = i;
                if (j < s.size() && is_region_letter(next_code_point(s, j))) { const size_t from = i; i = j; take(from); }
            }
            while (i < s.size()) {
                size_t j = i;
                const uint32_t cp = next_code_point(s, j);
                if (cp == kTextStyle && i == pos + (first >= 0x10000 ? 4u : 3u)) { if (key) key->clear(); return 0; }
                if (cp == kEmojiStyle || is_skin_tone(cp)) { i = j; continue; }
                if (cp != kJoiner || j >= s.size()) break;
                next_code_point(s, j);
                const size_t from = i;
                i = j;
                take(from);
            }
            return i - pos;
        }

        inline bool starts_with_emoji(const std::string& s) { return match(s, 0) > 0; }

        /// The first part of a joined emoji (🏃 of 🏃‍♂️), or the emoji itself.
        inline std::string base_of(const std::string& key) { return key.substr(0, key.find("\xE2\x80\x8D")); }

        struct Found {
            std::string key;       ///< see match()
            double      where = 0; ///< 0 = before all the other text, 1 = after it
        };

        /// Take the emojis out of `text` and say where each of them stood.
        inline std::vector<Found> extract(std::string& text) {
            std::vector<Found> out;
            std::string rest;
            std::vector<size_t> letters_before;
            size_t letters = 0;
            for (size_t i = 0; i < text.size();) {
                std::string key;
                if (const size_t n = match(text, i, &key)) {
                    out.push_back({ key, 0.0 });
                    letters_before.push_back(letters);
                    i += n;
                    continue;
                }
                const size_t from = i;
                const uint32_t cp = detail::next_code_point(text, i);
                if (cp > 0x20 && cp != '{' && cp != '}' && cp != 0x3000) ++letters;
                rest.append(text, from, i - from);
            }
            for (size_t k = 0; k < out.size(); ++k)
                out[k].where = letters ? static_cast<double>(letters_before[k]) / static_cast<double>(letters) : 0.0;
            if (!out.empty()) text = rest;
            return out;
        }

    } // namespace emoji
} // namespace wauvio
