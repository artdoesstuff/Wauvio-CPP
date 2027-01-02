#pragma once

// =============================================================================
//  Wauvio Real-Time Block-Streaming & Stem Export Module (wauvio/stream.hpp)
//
//  Split into focused sub-headers:
//    - wauvio/stream/ring_buffer.hpp : Lock-free SpscQueue & zipper-free SmoothedValue
//    - wauvio/stream/voice_pool.hpp  : Polyphonic StreamingVoicePool (synth, Sampler, cached Instrument)
//    - wauvio/stream/automation.hpp  : AutomationCurve & TrackAutomation (level, pan, filters, effect settings)
//    - wauvio/stream/engine.hpp      : StreamEngine (transport, multi-track mix, FX, live RealTimeMeter)
//    - wauvio/stream/stems.hpp       : One-pass watermarked stem exporter for Arrangement & fx::Mixer
// =============================================================================

#include "stream/ring_buffer.hpp"
#include "stream/voice_pool.hpp"
#include "stream/automation.hpp"
#include "stream/engine.hpp"
#include "stream/stems.hpp"
