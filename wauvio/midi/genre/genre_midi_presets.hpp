#pragma once

#include "genre_midi.hpp"
#include "../../ext/genre/genre_presets.hpp"
#include "../../ext/instruments/percussion/kits.hpp"
#include "../../ext/instruments/synthesized/synths.hpp"
#include "../../ext/instruments/guitars/guitars.hpp"

namespace wauvio {
    namespace midi {
        namespace genre {
            namespace presets {

                inline MidiGenrePresetPtr classical() {
                    auto p = std::make_shared<MidiGenrePreset>(wauvio::music::genre::presets::classical());
                    p->percussion_kit = wauvio::music::new_drum_kit<instruments::OrchestralPercussionKit>;
                    return p;
                }

                inline MidiGenrePresetPtr jazz() {
                    auto p = std::make_shared<MidiGenrePreset>(wauvio::music::genre::presets::jazz());
                    p->percussion_kit = wauvio::music::new_drum_kit<instruments::JazzKit>;
                    return p;
                }

                inline MidiGenrePresetPtr rock() {
                    auto p = std::make_shared<MidiGenrePreset>(wauvio::music::genre::presets::rock());
                    p->percussion_kit = wauvio::music::new_drum_kit<instruments::RockKit>;
                    p->melodic_program_overrides[26] = wauvio::music::new_instrument<instruments::OverdrivenElectricGuitar>;
                    p->melodic_program_overrides[27] = wauvio::music::new_instrument<instruments::OverdrivenElectricGuitar>;
                    p->melodic_program_overrides[81] = wauvio::music::new_instrument<instruments::SynthLead>;
                    return p;
                }

                inline MidiGenrePresetPtr metal() {
                    auto p = std::make_shared<MidiGenrePreset>(wauvio::music::genre::presets::metal());
                    p->percussion_kit = wauvio::music::new_drum_kit<instruments::IndustrialKit>;
                    p->melodic_program_overrides[26] = wauvio::music::new_instrument<instruments::DistortedElectricGuitar>;
                    p->melodic_program_overrides[27] = wauvio::music::new_instrument<instruments::DistortedElectricGuitar>;
                    p->melodic_program_overrides[29] = wauvio::music::new_instrument<instruments::DistortedElectricGuitar>;
                    return p;
                }

                inline MidiGenrePresetPtr house() {
                    auto p = std::make_shared<MidiGenrePreset>(wauvio::music::genre::presets::house());
                    p->percussion_kit = wauvio::music::new_drum_kit<instruments::Kit909>;
                    p->melodic_program_overrides[38] = wauvio::music::new_instrument<instruments::SynthBass>;
                    p->melodic_program_overrides[39] = wauvio::music::new_instrument<instruments::SynthBass>;
                    p->melodic_program_overrides[80] = wauvio::music::new_instrument<instruments::SynthLead>;
                    p->melodic_program_overrides[89] = wauvio::music::new_instrument<instruments::SynthPad>;
                    return p;
                }

                inline MidiGenrePresetPtr techno() {
                    auto p = std::make_shared<MidiGenrePreset>(wauvio::music::genre::presets::techno());
                    p->percussion_kit = wauvio::music::new_drum_kit<instruments::Kit808>;
                    p->melodic_program_overrides[38] = wauvio::music::new_instrument<instruments::SynthBass>;
                    p->melodic_program_overrides[39] = wauvio::music::new_instrument<instruments::SynthBass>;
                    p->melodic_program_overrides[80] = wauvio::music::new_instrument<instruments::SynthLead>;
                    p->melodic_program_overrides[89] = wauvio::music::new_instrument<instruments::AtmosphericSynth>;
                    return p;
                }

                inline MidiGenrePresetPtr drum_and_bass() {
                    auto p = std::make_shared<MidiGenrePreset>(wauvio::music::genre::presets::drum_and_bass());
                    p->percussion_kit = wauvio::music::new_drum_kit<instruments::ElectronicKit>;
                    p->melodic_program_overrides[33] = wauvio::music::new_instrument<instruments::SynthBass>;
                    p->melodic_program_overrides[38] = wauvio::music::new_instrument<instruments::SynthBass>;
                    p->melodic_program_overrides[39] = wauvio::music::new_instrument<instruments::SynthBass>;
                    return p;
                }

                inline MidiGenrePresetPtr chiptune() {
                    auto p = std::make_shared<MidiGenrePreset>(wauvio::music::genre::presets::chiptune());
                    p->percussion_kit = wauvio::music::new_drum_kit<instruments::LoFiKit>;
                    for (int prog : {0, 1, 2, 40, 41, 56, 65, 73, 80, 81, 84, 86})
                        p->melodic_program_overrides[prog] = wauvio::music::new_instrument<instruments::ChiptuneLead>;
                    for (int prog : {32, 33, 34, 35, 36, 37, 38, 39})
                        p->melodic_program_overrides[prog] = wauvio::music::new_instrument<instruments::ChiptuneBass>;
                    return p;
                }

                inline MidiGenrePresetPtr ambient() {
                    auto p = std::make_shared<MidiGenrePreset>(wauvio::music::genre::presets::ambient());
                    p->melodic_program_overrides[89] = wauvio::music::new_instrument<instruments::AtmosphericSynth>;
                    p->melodic_program_overrides[88] = wauvio::music::new_instrument<instruments::AtmosphericSynth>;
                    p->melodic_program_overrides[95] = wauvio::music::new_instrument<instruments::Drone>;
                    return p;
                }

                inline MidiGenrePresetPtr touhou() {
                    auto p = std::make_shared<MidiGenrePreset>(wauvio::music::genre::presets::touhou());
                    p->percussion_kit = wauvio::music::new_drum_kit<instruments::RockKit>;
                    p->melodic_program_overrides[26] = wauvio::music::new_instrument<instruments::OverdrivenElectricGuitar>;
                    p->melodic_program_overrides[81] = wauvio::music::new_instrument<instruments::SynthLead>;
                    return p;
                }

                inline std::shared_ptr<wauvio::music::DrumKit> bossa_nova_kit() {
                    auto kit = std::make_shared<wauvio::music::DrumKit>("Bossa Nova Kit");
                    kit->map(36, std::make_shared<instruments::Surdo>());
                    kit->map(38, std::make_shared<instruments::Claves>());
                    kit->map(40, std::make_shared<instruments::Rimshot>());
                    kit->map(42, instruments::kit_piece::mixed<instruments::ClosedHiHat>(-6.0));
                    kit->map(46, instruments::kit_piece::mixed<instruments::OpenHiHat>(-6.0));
                    kit->map(56, std::make_shared<instruments::Cowbell>());
                    kit->map(60, instruments::kit_piece::tuned<instruments::Bongo>(1.1));
                    kit->map(61, instruments::kit_piece::tuned<instruments::Bongo>(0.82));
                    kit->map(62, instruments::kit_piece::muted<instruments::Conga>(1.05));
                    kit->map(63, std::make_shared<instruments::Conga>());
                    kit->map(64, instruments::kit_piece::tuned<instruments::Conga>(0.76));
                    kit->map(65, instruments::kit_piece::tuned<instruments::Timbales>(1.1));
                    kit->map(66, instruments::kit_piece::tuned<instruments::Timbales>(0.82));
                    kit->map(69, std::make_shared<instruments::Cabasa>());
                    kit->map(70, std::make_shared<instruments::Maracas>());
                    kit->map(73, std::make_shared<instruments::Guiro>());
                    kit->map(74, std::make_shared<instruments::Guiro>());
                    return kit;
                }

                inline MidiGenrePresetPtr funk() {
                    auto p = std::make_shared<MidiGenrePreset>(wauvio::music::genre::presets::funk());
                    p->percussion_kit = wauvio::music::new_drum_kit<instruments::StudioKit>;
                    return p;
                }

                inline MidiGenrePresetPtr blues() {
                    auto p = std::make_shared<MidiGenrePreset>(wauvio::music::genre::presets::blues());
                    p->percussion_kit = wauvio::music::new_drum_kit<instruments::StudioKit>;
                    p->melodic_program_overrides[26] = wauvio::music::new_instrument<instruments::OverdrivenElectricGuitar>;
                    p->melodic_program_overrides[27] = wauvio::music::new_instrument<instruments::OverdrivenElectricGuitar>;
                    return p;
                }

                inline MidiGenrePresetPtr reggae() {
                    auto p = std::make_shared<MidiGenrePreset>(wauvio::music::genre::presets::reggae());
                    p->percussion_kit = wauvio::music::new_drum_kit<instruments::JazzKit>;
                    p->melodic_program_overrides[27] = wauvio::music::new_instrument<instruments::CleanElectricGuitar>;
                    return p;
                }

                inline MidiGenrePresetPtr trance() {
                    auto p = std::make_shared<MidiGenrePreset>(wauvio::music::genre::presets::trance());
                    p->percussion_kit = wauvio::music::new_drum_kit<instruments::Kit909>;
                    p->melodic_program_overrides[38] = wauvio::music::new_instrument<instruments::SynthBass>;
                    p->melodic_program_overrides[39] = wauvio::music::new_instrument<instruments::SynthBass>;
                    p->melodic_program_overrides[80] = wauvio::music::new_instrument<instruments::SynthLead>;
                    p->melodic_program_overrides[89] = wauvio::music::new_instrument<instruments::AtmosphericSynth>;
                    return p;
                }

                inline MidiGenrePresetPtr dubstep() {
                    auto p = std::make_shared<MidiGenrePreset>(wauvio::music::genre::presets::dubstep());
                    p->percussion_kit = wauvio::music::new_drum_kit<instruments::ElectronicKit>;
                    p->melodic_program_overrides[33] = wauvio::music::new_instrument<instruments::SynthBass>;
                    p->melodic_program_overrides[38] = wauvio::music::new_instrument<instruments::SynthBass>;
                    p->melodic_program_overrides[39] = wauvio::music::new_instrument<instruments::SynthBass>;
                    return p;
                }

                inline MidiGenrePresetPtr bossa_nova() {
                    auto p = std::make_shared<MidiGenrePreset>(wauvio::music::genre::presets::bossa_nova());
                    p->percussion_kit = [] { return bossa_nova_kit(); };
                    p->melodic_program_overrides[24] = wauvio::music::new_instrument<instruments::NylonGuitar>;
                    p->melodic_program_overrides[25] = wauvio::music::new_instrument<instruments::NylonGuitar>;
                    p->melodic_program_overrides[26] = wauvio::music::new_instrument<instruments::NylonGuitar>;
                    p->melodic_program_overrides[27] = wauvio::music::new_instrument<instruments::NylonGuitar>;
                    return p;
                }

                inline MidiGenrePresetPtr hardcore() {
                    auto p = std::make_shared<MidiGenrePreset>(wauvio::music::genre::presets::hardcore());
                    p->percussion_kit = wauvio::music::new_drum_kit<instruments::Kit909>;
                    p->melodic_program_overrides[38] = wauvio::music::new_instrument<instruments::SynthBass>;
                    p->melodic_program_overrides[39] = wauvio::music::new_instrument<instruments::SynthBass>;
                    p->melodic_program_overrides[80] = wauvio::music::new_instrument<instruments::SynthLead>;
                    return p;
                }

                inline MidiGenrePresetPtr speedcore() {
                    auto p = std::make_shared<MidiGenrePreset>(wauvio::music::genre::presets::speedcore());
                    p->percussion_kit = wauvio::music::new_drum_kit<instruments::Kit808>;
                    p->melodic_program_overrides[38] = wauvio::music::new_instrument<instruments::SynthBass>;
                    p->melodic_program_overrides[39] = wauvio::music::new_instrument<instruments::SynthBass>;
                    return p;
                }

            }
        }
    }
}