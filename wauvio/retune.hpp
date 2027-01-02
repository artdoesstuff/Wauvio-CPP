#pragma once

// =============================================================================
//  W A U V I O   R E T U N E  -  v1.1  (wauvio/retune.hpp)
//
//  Automated voice parameter tuning & voicebank (.wvc / .mvc) seeding engine
//  for Yune V3. Header-only C++17, zero external dependencies.
//
//  Sub-headers:
//    - wauvio/retune/common.hpp      : deterministic RNG, acoustic sanitizer, profile audit
//    - wauvio/retune/traits.hpp      : VoiceTraits sliders, archetypes, seeded .wvc generation,
//                                      reverse trait estimation, persona derivation & mutation
//    - wauvio/retune/morph.hpp       : log-frequency multi-voice morphing & timbre/style transplant
//    - wauvio/retune/fit.hpp         : audio-guided LPC/pYIN voice fitting & closed-loop calibration
//    - wauvio/retune/performance.hpp : melody-aware Singer & Yune 3.11 Realism auto-retuner
//
//  Optional Melovio Studio (.mvc) bridge:
//    #include "wauvio/retune/melovio.hpp"
// =============================================================================

#include "retune/common.hpp"
#include "retune/traits.hpp"
#include "retune/morph.hpp"
#include "retune/fit.hpp"
#include "retune/performance.hpp"
