#pragma once

#include "instrument_registry.hpp"
#include "../instruments/all.hpp"
#include "../presets/instrument_pack.hpp"
#include "instrument_tags.hpp"

namespace wauvio {
    namespace instruments {

        /// Builds a variant from the text of its .winst file (defined in ../presets/winst_format.hpp).
        inline wauvio::music::InstrumentPtr create_variant(const char* winst_text);

        namespace registry_detail {
            inline std::vector<std::string> split_tags(const std::string& text) {
                std::vector<std::string> out;
                for (size_t at = 0; at < text.size();) {
                    const size_t end = std::min(text.find(", ", at), text.size());
                    out.push_back(text.substr(at, end - at));
                    at = end + 2;
                }
                return out;
            }
        }

        /// Populates the global InstrumentRegistry with all compiled built-in instrument
        /// and drum kit classes from WAUVIO_CLASS_CATALOG, and the variants of presets/instruments (idempotent, runs once).
        inline InstrumentRegistry& ensure_builtin_instruments_registered() {
            static const bool initialized = []() {
                auto& reg = registry();
#define WAUVIO_REG_BUILTIN(family, cls, base) reg.register_builtin_class<wauvio::instruments::cls>(#family, #cls, #base);
                WAUVIO_CLASS_CATALOG(WAUVIO_REG_BUILTIN)
#undef WAUVIO_REG_BUILTIN
                for (const auto& t : kInstrumentTags) reg.set_tags(t.name, registry_detail::split_tags(t.tags));
                for (const auto& v : variant_pack::kPack) {
                    InstrumentEntry e;
                    e.id = e.class_name = v.id;
                    e.display_name = v.name;
                    e.family       = v.family;
                    e.base_type    = "Winst";
                    e.factory      = [text = v.text] { return create_variant(text); };     // read when it is first asked for
                    e.tags         = registry_detail::split_tags(v.tags);
                    e.tags.push_back("variant");
                    reg.register_instrument(std::move(e));
                }
                // Friendly short aliases for quick scoring and scripting
                reg.register_alias("piano",         "AcousticGrandPiano");
                reg.register_alias("grand_piano",   "AcousticGrandPiano");
                reg.register_alias("epiano",        "ElectricPiano");
                reg.register_alias("rhodes",        "RhodesMarkI");
                reg.register_alias("bass",          "BassGuitar");
                reg.register_alias("electric_bass", "BassGuitar");
                reg.register_alias("guitar",        "AcousticGuitar");
                reg.register_alias("strings", "StringEnsemble");
                reg.register_alias("lead",    "SynthLead");
                reg.register_alias("pad",     "SynthPad");
                reg.register_alias("drums",   "RockKit");
                reg.register_alias("kit",     "RockKit");
                reg.register_alias("808",     "Kit808");
                reg.register_alias("909",     "Kit909");
                return true;
            }();
            (void)initialized;
            return registry();
        }

        /// Convenience helpers. Return nullptr for an unknown name.
        inline wauvio::music::InstrumentPtr create_by_name(const std::string& name_or_id) {
            return ensure_builtin_instruments_registered().create_instrument(name_or_id);
        }

        inline std::shared_ptr<wauvio::music::DrumKit> create_kit_by_name(const std::string& name_or_id) {
            return ensure_builtin_instruments_registered().create_drum_kit(name_or_id);
        }

    } // namespace instruments
} // namespace wauvio

#include "../presets/winst_format.hpp"   // create_variant; it needs create_by_name from above
