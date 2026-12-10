#pragma once

// Yune V4: Spectral Harmonic+Noise (HNM) singing voice engine.
// Coexists with v1-v3; reachable as wauvio::vocal::v4.
// Stores compact log-spectral envelopes + band aperiodicity (.wvb v2) rather than raw PCM waveforms,
// so pitch shifting, sustaining, and phoneme transitions happen smoothly in the spectral domain with zero splicing pops.
#include "v3.hpp"
#include "yune-v4/format.hpp"
#include "yune-v4/bank.hpp"
#include "yune-v4/writer.hpp"
#include "yune-v4/hnm.hpp"
#include "yune-v4/voices.hpp"
#include "yune-v4/singer.hpp"
