#pragma once

#include "instrument_registry.hpp"

namespace wauvio {
    namespace instruments {

        /// Populates the global InstrumentRegistry with all compiled built-in instrument
        /// and drum kit classes from WAUVIO_CLASS_CATALOG (idempotent, runs once).
        inline InstrumentRegistry& ensure_builtin_instruments_registered() {
            static const bool initialized = []() {
                auto& reg = registry();
#define WAUVIO_REG_BUILTIN(family, cls, base) reg.register_builtin_class<wauvio::instruments::cls>(#family, #cls, #base);
                WAUVIO_CLASS_CATALOG(WAUVIO_REG_BUILTIN)
#undef WAUVIO_REG_BUILTIN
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

    } // namespace instruments
} // namespace wauvio
