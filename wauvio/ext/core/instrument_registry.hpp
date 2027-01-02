#pragma once

#include "core.hpp"
#include "model_instruments.hpp"
#include "../tools/instrument_catalog.hpp"

#include <algorithm>
#include <cctype>
#include <functional>
#include <memory>
#include <string>
#include <type_traits>
#include <unordered_map>
#include <vector>

namespace wauvio {
    namespace instruments {

        using InstrumentFactory = std::function<wauvio::music::InstrumentPtr()>;
        using DrumKitFactory    = std::function<std::shared_ptr<wauvio::music::DrumKit>()>;

        struct InstrumentEntry {
            std::string       id;           ///< canonical snake_case id (e.g. "grand_piano")
            std::string       class_name;   ///< C++ class name or custom key (e.g. "GrandPiano")
            std::string       display_name; ///< human-friendly label (e.g. "Grand Piano")
            std::string       family;       ///< family tag (e.g. "keyboards", "brass", "custom")
            std::string       base_type;    ///< model base (e.g. "PluckedModelInstrument", "Winst")
            bool              is_builtin = true;
            InstrumentFactory factory;
            std::vector<std::string> tags; ///< words to find it by: kind, character, origin (e.g. "piano", "warm", "soft")
        };

        struct DrumKitEntry {
            std::string    id;
            std::string    class_name;
            std::string    display_name;
            bool           is_builtin = true;
            DrumKitFactory factory;
        };

        namespace registry_detail {
            inline std::string normalize_key(const std::string& s) {
                std::string out;
                out.reserve(s.size());
                for (unsigned char c : s) {
                    if (std::isalnum(c))
                        out.push_back(static_cast<char>(std::tolower(c)));
                }
                return out;
            }

            inline std::string camel_to_snake(const std::string& s) {
                std::string out;
                out.reserve(s.size() + 6);
                for (size_t i = 0; i < s.size(); ++i) {
                    const unsigned char c = static_cast<unsigned char>(s[i]);
                    if (std::isupper(c)) {
                        if (i > 0) {
                            const unsigned char prev = static_cast<unsigned char>(s[i - 1]);
                            const bool prev_lower_or_digit = std::islower(prev) || std::isdigit(prev);
                            const bool next_lower = (i + 1 < s.size()) && std::islower(static_cast<unsigned char>(s[i + 1]));
                            if ((prev_lower_or_digit || next_lower) && !out.empty() && out.back() != '_')
                                out.push_back('_');
                        }
                        out.push_back(static_cast<char>(std::tolower(c)));
                    } else if (std::isalnum(c)) {
                        out.push_back(static_cast<char>(std::tolower(c)));
                    } else if (!out.empty() && out.back() != '_') {
                        out.push_back('_');
                    }
                }
                while (!out.empty() && out.back() == '_') out.pop_back();
                return out;
            }

            inline std::string camel_to_display(const std::string& s) {
                std::string out;
                out.reserve(s.size() + 6);
                for (size_t i = 0; i < s.size(); ++i) {
                    const unsigned char c = static_cast<unsigned char>(s[i]);
                    if (i > 0 && std::isupper(c)) {
                        const unsigned char prev = static_cast<unsigned char>(s[i - 1]);
                        const bool prev_lower = std::islower(prev) != 0;
                        const bool next_lower = (i + 1 < s.size()) && std::islower(static_cast<unsigned char>(s[i + 1]));
                        if ((prev_lower || next_lower) && !out.empty() && out.back() != ' ')
                            out.push_back(' ');
                    }
                    out.push_back(static_cast<char>(c));
                }
                return out;
            }
        } // namespace registry_detail

        class InstrumentRegistry {
        public:
            void register_instrument(InstrumentEntry entry) {
                if (entry.id.empty()) entry.id = registry_detail::camel_to_snake(entry.class_name.empty() ? entry.display_name : entry.class_name);
                if (entry.display_name.empty()) entry.display_name = registry_detail::camel_to_display(entry.class_name.empty() ? entry.id : entry.class_name);
                const std::string k_id   = registry_detail::normalize_key(entry.id);
                const std::string k_cls  = registry_detail::normalize_key(entry.class_name);
                const std::string k_disp = registry_detail::normalize_key(entry.display_name);

                auto it = inst_index_.find(k_id);
                if (it != inst_index_.end()) {
                    const size_t idx = it->second;
                    instruments_[idx] = std::move(entry);
                    if (!k_cls.empty())  inst_index_[k_cls]  = idx;
                    if (!k_disp.empty()) inst_index_[k_disp] = idx;
                    return;
                }
                const size_t idx = instruments_.size();
                instruments_.push_back(std::move(entry));
                if (!k_id.empty())   inst_index_[k_id]   = idx;
                if (!k_cls.empty())  inst_index_[k_cls]  = idx;
                if (!k_disp.empty()) inst_index_[k_disp] = idx;
            }

            void register_drum_kit(DrumKitEntry entry) {
                if (entry.id.empty()) entry.id = registry_detail::camel_to_snake(entry.class_name.empty() ? entry.display_name : entry.class_name);
                if (entry.display_name.empty()) entry.display_name = registry_detail::camel_to_display(entry.class_name.empty() ? entry.id : entry.class_name);
                const std::string k_id   = registry_detail::normalize_key(entry.id);
                const std::string k_cls  = registry_detail::normalize_key(entry.class_name);
                const std::string k_disp = registry_detail::normalize_key(entry.display_name);

                auto it = kit_index_.find(k_id);
                if (it != kit_index_.end()) {
                    const size_t idx = it->second;
                    kits_[idx] = std::move(entry);
                    if (!k_cls.empty())  kit_index_[k_cls]  = idx;
                    if (!k_disp.empty()) kit_index_[k_disp] = idx;
                    return;
                }
                const size_t idx = kits_.size();
                kits_.push_back(std::move(entry));
                if (!k_id.empty())   kit_index_[k_id]   = idx;
                if (!k_cls.empty())  kit_index_[k_cls]  = idx;
                if (!k_disp.empty()) kit_index_[k_disp] = idx;
            }

            void register_alias(const std::string& alias, const std::string& target) {
                const std::string kt = registry_detail::normalize_key(target);
                auto it = inst_index_.find(kt);
                if (it != inst_index_.end()) inst_index_[registry_detail::normalize_key(alias)] = it->second;
                auto kt_it = kit_index_.find(kt);
                if (kt_it != kit_index_.end()) kit_index_[registry_detail::normalize_key(alias)] = kt_it->second;
            }

            const InstrumentEntry* find_instrument(const std::string& name_or_id) const {
                const std::string k = registry_detail::normalize_key(name_or_id);
                auto it = inst_index_.find(k);
                return it == inst_index_.end() ? nullptr : &instruments_[it->second];
            }

            const DrumKitEntry* find_drum_kit(const std::string& name_or_id) const {
                const std::string k = registry_detail::normalize_key(name_or_id);
                auto it = kit_index_.find(k);
                return it == kit_index_.end() ? nullptr : &kits_[it->second];
            }

            wauvio::music::InstrumentPtr create_instrument(const std::string& name_or_id) const {
                const auto* e = find_instrument(name_or_id);
                return (e && e->factory) ? e->factory() : nullptr;
            }

            std::shared_ptr<wauvio::music::DrumKit> create_drum_kit(const std::string& name_or_id) const {
                const auto* e = find_drum_kit(name_or_id);
                return (e && e->factory) ? e->factory() : nullptr;
            }

            const std::vector<InstrumentEntry>& all_instruments() const noexcept { return instruments_; }
            const std::vector<DrumKitEntry>&    all_kits()        const noexcept { return kits_; }

            std::vector<const InstrumentEntry*> by_family(const std::string& family) const {
                const std::string kf = registry_detail::normalize_key(family);
                std::vector<const InstrumentEntry*> out;
                for (const auto& e : instruments_) {
                    if (registry_detail::normalize_key(e.family) == kf) out.push_back(&e);
                }
                return out;
            }

            /// Instruments whose id, name, family or tags contain the text. With several words ("warm piano", "strings, soft")
            /// each of them has to be found, in any order.
            std::vector<const InstrumentEntry*> search(const std::string& query) const {
                std::vector<std::string> words;
                std::string word;
                for (const char c : query + " ") {
                    if (c != ' ' && c != ',' && c != '\t') { word.push_back(c); continue; }
                    if (word = registry_detail::normalize_key(word); !word.empty()) words.push_back(word);
                    word.clear();
                }
                const std::string whole = registry_detail::normalize_key(query);
                std::vector<const InstrumentEntry*> out;
                for (const auto& e : instruments_) {
                    std::vector<std::string> texts{ registry_detail::normalize_key(e.id), registry_detail::normalize_key(e.display_name), registry_detail::normalize_key(e.family) };
                    for (const auto& tag : e.tags) texts.push_back(registry_detail::normalize_key(tag));
                    const auto found = [&](const std::string& q) { return std::any_of(texts.begin(), texts.end(), [&](const std::string& s) { return s.find(q) != std::string::npos; }); };
                    if (found(whole) || (words.size() > 1 && std::all_of(words.begin(), words.end(), found))) out.push_back(&e);
                }
                return out;
            }

            /// Instruments that carry this exact tag.
            std::vector<const InstrumentEntry*> by_tag(const std::string& tag) const {
                const std::string wanted = registry_detail::normalize_key(tag);
                std::vector<const InstrumentEntry*> out;
                for (const auto& e : instruments_)
                    if (std::any_of(e.tags.begin(), e.tags.end(), [&](const std::string& s) { return registry_detail::normalize_key(s) == wanted; })) out.push_back(&e);
                return out;
            }

            /// Gives an instrument its tags (replacing any it had). False if there is no such instrument.
            bool set_tags(const std::string& name_or_id, std::vector<std::string> tags) {
                const auto it = inst_index_.find(registry_detail::normalize_key(name_or_id));
                if (it == inst_index_.end()) return false;
                instruments_[it->second].tags = std::move(tags);
                return true;
            }

            template <class T>
            void register_builtin_class(const char* family, const char* cls, const char* base) {
                if constexpr (std::is_base_of<wauvio::music::Instrument, T>::value &&
                              std::is_default_constructible<T>::value &&
                              !std::is_abstract<T>::value) {
                    register_builtin_instrument(family, cls, base, &wauvio::music::new_instrument<T>);
                } else if constexpr (std::is_base_of<wauvio::music::DrumKit, T>::value &&
                                     std::is_default_constructible<T>::value &&
                                     !std::is_abstract<T>::value) {
                    register_builtin_kit(cls, &wauvio::music::new_drum_kit<T>);
                }
            }

        private:
            // Kept out of the template above, which is compiled once per built-in class
            void register_builtin_instrument(const char* family, const char* cls, const char* base, wauvio::music::InstrumentPtr (*create)()) {
                InstrumentEntry e;
                e.class_name   = cls;
                e.id           = registry_detail::camel_to_snake(cls);
                e.display_name = registry_detail::camel_to_display(cls);
                e.family       = family;
                e.base_type    = base;
                e.is_builtin   = true;
                e.factory      = create;
                register_instrument(std::move(e));
            }
            void register_builtin_kit(const char* cls, std::shared_ptr<wauvio::music::DrumKit> (*create)()) {
                DrumKitEntry e;
                e.class_name   = cls;
                e.id           = registry_detail::camel_to_snake(cls);
                e.display_name = registry_detail::camel_to_display(cls);
                e.is_builtin   = true;
                e.factory      = create;
                register_drum_kit(std::move(e));
            }

            std::vector<InstrumentEntry>            instruments_;
            std::unordered_map<std::string, size_t> inst_index_;
            std::vector<DrumKitEntry>               kits_;
            std::unordered_map<std::string, size_t> kit_index_;
        };

        /// Global unified instrument & drum kit registry.
        /// It starts out empty: call ensure_builtin_instruments_registered() (builtin_registry.hpp) to get
        /// it with the built-in classes, or use create_by_name(), which does that for you.
        inline InstrumentRegistry& registry() {
            static InstrumentRegistry reg;
            return reg;
        }

#ifdef WAUVIO_NO_BUILTIN_INSTRUMENTS
        /// Convenience helpers. With built-in instruments these are in builtin_registry.hpp.
        inline wauvio::music::InstrumentPtr create_by_name(const std::string& name_or_id) {
            return registry().create_instrument(name_or_id);
        }

        inline std::shared_ptr<wauvio::music::DrumKit> create_kit_by_name(const std::string& name_or_id) {
            return registry().create_drum_kit(name_or_id);
        }
#endif

    } // namespace instruments
} // namespace wauvio
