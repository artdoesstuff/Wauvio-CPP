#pragma once

#include "../../core/emoji.hpp"
#include "emoji_pack.hpp"

#include <map>
#include <sstream>
#include <string>
#include <vector>

namespace wauvio {
    namespace sfx {
        /// Which sound an emoji makes. This header holds text only, so the score parser can use it
        /// without the synthesis engine.
        namespace emoji_sounds {

            /// Presets that asked for an emoji with an `emoji` line when they were registered (see wsfx::register_file),
            /// by emoji. They win over the built-in pack.
            inline std::map<std::string, std::string>& custom() {
                static std::map<std::string, std::string> m;
                return m;
            }

            inline const std::map<std::string, const PackEntry*>& builtin() {
                static const std::map<std::string, const PackEntry*> m = [] {
                    std::map<std::string, const PackEntry*> r;
                    for (const PackEntry& e : kPack) {
                        const std::string all = e.emojis;
                        for (size_t i = 0; i < all.size();) {
                            std::string key;
                            const size_t n = wauvio::emoji::match(all, i, &key);
                            if (n) r[key] = &e;
                            i += n ? n : 1;
                        }
                    }
                    return r;
                }();
                return m;
            }

            /// The key under which `emoji` has a sound (itself, or its first part for a joined emoji), or "".
            inline std::string resolve(const std::string& emoji) {
                std::string key;
                if (!wauvio::emoji::match(emoji, 0, &key)) return {};
                for (const std::string& k : { key, wauvio::emoji::base_of(key) })
                    if (custom().count(k) || builtin().count(k)) return k;
                return {};
            }

            /// Built-in emoji sounds whose name, category or tags contain every word of `query` ("animal", "party loud").
            inline std::vector<const PackEntry*> search(const std::string& query) {
                const auto lower = [](std::string s) {
                    for (char& c : s) if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
                    return s;
                };
                std::vector<std::string> words;
                std::istringstream q(lower(query));
                for (std::string w; q >> w;) words.push_back(w);
                std::vector<const PackEntry*> out;
                for (const PackEntry& e : kPack) {
                    std::string about = e.id, line;
                    std::istringstream text(e.text);
                    while (std::getline(text, line))
                        for (const char* key : { "name ", "category ", "tags " })
                            if (line.rfind(key, 0) == 0) about += "\n" + line.substr(std::string(key).size());
                    about = lower(about);
                    bool all = !words.empty();
                    for (const std::string& w : words) all = all && about.find(w) != std::string::npos;
                    if (all) out.push_back(&e);
                }
                return out;
            }

        } // namespace emoji_sounds
    } // namespace sfx
} // namespace wauvio
