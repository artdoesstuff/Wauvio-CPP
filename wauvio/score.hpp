#pragma once

// =============================================================================
//  W A U V I O   S C O R E  (.wscore compact text-score & pattern DSL)
//
//  Quick start:
//    #include "wauvio/score.hpp"
//    wauvio::score::render_to_wav("song.wscore", "out.wav");
//    wauvio::score::export_mvp_file("song.wscore", "song.mvp");
//    wauvio::score::to_midi_file(wauvio::score::load("song.wscore"), "song.mid");
//
//  Optional compile-time diet switches (define before including):
//    #define WAUVIO_SCORE_NO_VOCAL    // omit Yune V3 vocal headers
//    #define WAUVIO_SCORE_NO_SFX      // omit SFX preset catalog
//    #define WAUVIO_SCORE_NO_SF2      // omit SoundFont (.sf2) headers
//    #define WAUVIO_SCORE_NO_MELOVIO  // omit Melovio (.mvp) interop header
// =============================================================================

#include "score/types.hpp"
#include "score/parser.hpp"
#include "score/render.hpp"
#include "score/serializer.hpp"

#ifndef WAUVIO_SCORE_NO_MELOVIO
#  include "score/mvp_interop.hpp"
#endif
