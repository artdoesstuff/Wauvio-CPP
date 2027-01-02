#pragma once

// =============================================================================
//  Wauvio Audio Analysis, Metering & MIR Module (wauvio/analyze.hpp)
//
//  Header-only, zero external dependencies (depends only on wauvio/core/common.hpp
//  and wauvio/core/theory.hpp). Split into focused sub-headers:
//    - wauvio/analyze/fft.hpp      : Radix-2 FFT, STFT, spectral features, log-band spectrum
//    - wauvio/analyze/metering.hpp : RealTimeMeter (zero-alloc block tap) & BS.1770 LUFS report
//    - wauvio/analyze/pitch.hpp    : FFT-accelerated YIN & pYIN (Viterbi HMM) pitch + energy tracker
//    - wauvio/analyze/humming.hpp  : Hummed tune -> notes, with its slides, vibrato and dynamics
//    - wauvio/analyze/rhythm.hpp   : SuperFlux/HFC onset detection, BPM tempo & DP beat tracker
//    - wauvio/analyze/harmony.hpp  : Tuning-aware chromagram, Viterbi chord detection & K-S key
//    - wauvio/analyze/take.hpp     : Recorded takes: place in the song, fit to the beat, sound card delay
// =============================================================================

#include "analyze/fft.hpp"
#include "analyze/metering.hpp"
#include "analyze/pitch.hpp"
#include "analyze/humming.hpp"
#include "analyze/rhythm.hpp"
#include "analyze/harmony.hpp"
#include "analyze/take.hpp"

namespace wauvio {
    namespace analyze {

        struct FullAnalysis {
            LoudnessMeterReport       loudness;
            PitchContour              pitch;
            TempoEstimate             tempo;
            Chromagram                chromagram;
            std::vector<ChordSegment> chords;
            KeyEstimate               key;
        };

        /// Convenience one-shot analysis running metering, pYIN pitch/energy, onset/tempo/beats,
        /// chromagram, chord progression, and key estimation on a stereo buffer.
        inline FullAnalysis analyze_audio(const StereoBuffer& buf, int sr = 0,
                                          const PitchConfig& pitch_cfg = {},
                                          const TempoConfig& tempo_cfg = {},
                                          const ChordConfig& chord_cfg = {}) {
            if (sr <= 0) sr = global_config().sample_rate;
            FullAnalysis out;
            out.loudness = measure_audio(buf, sr);
            const Buffer mono = buf.to_mono();
            out.pitch      = track_pitch(mono, sr, pitch_cfg);
            out.tempo      = detect_tempo(mono, sr, tempo_cfg);
            out.chromagram = compute_chromagram(mono, sr, chord_cfg.chroma_cfg);
            out.chords     = detect_chords(out.chromagram, chord_cfg);
            out.key        = detect_key(out.chromagram, chord_cfg.prefer_flats);
            return out;
        }

        inline FullAnalysis analyze_audio(const Buffer& buf, int sr = 0,
                                          const PitchConfig& pitch_cfg = {},
                                          const TempoConfig& tempo_cfg = {},
                                          const ChordConfig& chord_cfg = {}) {
            StereoBuffer sb;
            sb.L = buf;
            sb.R = buf;
            return analyze_audio(sb, sr, pitch_cfg, tempo_cfg, chord_cfg);
        }

    } // namespace analyze
} // namespace wauvio
