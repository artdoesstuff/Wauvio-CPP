#pragma once

#include "../../core/emoji.hpp"
#include "emoji_pack.hpp"

#include <map>
#include <string>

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

        } // namespace emoji_sounds
    } // namespace sfx
} // namespace wauvio
