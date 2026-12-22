#pragma once

// =============================================================================
//  W A U V I O   S C O R E  (.wscore compact text-score & pattern DSL)
//
//  Quick start:
//    #include "wauvio/score.hpp"
//    wauvio::score::render_to_wav("song.wscore", "out.wav");
//
//  Optional compile-time diet switches (define before including):
//    #define WAUVIO_SCORE_NO_VOCAL   // omit Yune V3 vocal headers
//    #define WAUVIO_SCORE_NO_SFX     // omit SFX preset catalog
// =============================================================================

#include "score/types.hpp"
#include "score/parser.hpp"
#include "score/render.hpp"
