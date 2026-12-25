#pragma once

#include <algorithm>
#include <array>
#include <atomic>
#include <cassert>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <functional>
#include <limits>
#include <list>
#include <memory>
#include <mutex>
#include <random>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

#if defined(__SSE__) || defined(_M_X64) || (defined(_M_IX86_FP) && _M_IX86_FP >= 1)
#  include <xmmintrin.h>
#  define WAUVIO_HAS_SSE_FTZ 1
#endif
#if defined(__SSE3__) || defined(_M_X64)
#  include <pmmintrin.h>
#  define WAUVIO_HAS_SSE_DAZ 1
#endif

#ifdef _WIN32
#  define WAUVIO_WINDOWS
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  ifndef NOMINMAX
#    define NOMINMAX
#  endif
#  include <windows.h>
#  include <mmsystem.h>
#else
#  define WAUVIO_LINUX
#  include <pthread.h>
#  include <signal.h>
#endif

namespace wauvio {
    // =============================================================================
    //  §1  CONSTANTS
    // =============================================================================

    constexpr double TWO_PI = 6.283185307179586476925286766559;
    constexpr double PI     = 3.141592653589793238462643383279;

    // =============================================================================
    //  §2  GLOBAL CONFIGURATION
    // =============================================================================

    constexpr uint8_t PROVENANCE_NONE             = 0u;
    constexpr uint8_t PROVENANCE_USER             = 1u;
    constexpr uint8_t PROVENANCE_COMPOSE          = 2u;
    constexpr uint8_t PROVENANCE_USER_AND_COMPOSE = 3u;

    // Subsystem provenance bitmask (combinable across FX / SFX / MIDI / VOCAL)
    constexpr uint8_t SUB_NONE  = 0x00u;
    constexpr uint8_t SUB_FX    = 0x01u;
    constexpr uint8_t SUB_SFX   = 0x02u;
    constexpr uint8_t SUB_MIDI  = 0x04u;
    constexpr uint8_t SUB_VOCAL = 0x08u;

    // Vocal engine generation (V1 intentionally omitted)
    constexpr uint8_t VOCAL_GEN_NONE = 0u;
    constexpr uint8_t VOCAL_GEN_V2   = 2u;
    constexpr uint8_t VOCAL_GEN_V3   = 3u;
    constexpr uint8_t VOCAL_GEN_V4   = 4u;

    struct SingerTag {
        std::string id;
        uint8_t     gen      = VOCAL_GEN_NONE; // 2=V2, 3=V3, 4=V4
        bool        official = false;
    };

    inline std::string to_lower_ascii(std::string s) {
        for (char& c : s) {
            if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
        }
        return s;
    }

    inline bool is_official_singer_id(const std::string& id) {
        const std::string k = to_lower_ascii(id);
        return k == "yune" || k == "yune-old" || k == "reiha" ||
               k == "koharu" || k == "itsuki" || k == "akari" || k == "mio" ||
               k == "kyouka";
    }

    inline SingerTag make_singer_tag(const std::string& id, uint8_t gen) {
        if (id.empty() || gen == 1u) return SingerTag{}; // V1 intentionally excluded
        SingerTag t;
        t.id       = id;
        t.gen      = (gen == VOCAL_GEN_V2 || gen == VOCAL_GEN_V3 || gen == VOCAL_GEN_V4) ? gen : VOCAL_GEN_NONE;
        t.official = is_official_singer_id(id);
        return t;
    }

    inline void merge_singers(std::vector<SingerTag>& dst, const std::vector<SingerTag>& src) {
        for (const auto& s : src) {
            if (s.id.empty() || s.gen == 1u) continue; // V1 intentionally excluded
            const std::string sk = to_lower_ascii(s.id);
            bool found = false;
            for (auto& d : dst) {
                if (to_lower_ascii(d.id) == sk && d.gen == s.gen) {
                    d.official = d.official || s.official;
                    found = true;
                    break;
                }
            }
            if (!found) dst.push_back(s);
        }
    }

    struct Config {
        int      sample_rate              = 44100;
        int      channels                 = 1;
        int      bits                     = 16;
        bool     watermark_enabled        = true;
        uint64_t watermark_creator_id     = 0u;
        uint64_t watermark_key64          = 0u;
        bool     watermark_use_custom_key = false;
    };

    inline Config& global_config() {
        static Config cfg;
        return cfg;
    }

    /// RAII guard enabling hardware Flush-To-Zero / Denormals-Are-Zero during DSP blocks.
    struct ScopedFlushDenormals {
#ifdef WAUVIO_HAS_SSE_FTZ
        unsigned int prev_ftz;
#ifdef WAUVIO_HAS_SSE_DAZ
        unsigned int prev_daz;
#endif
        ScopedFlushDenormals() noexcept
            : prev_ftz(_MM_GET_FLUSH_ZERO_MODE())
#ifdef WAUVIO_HAS_SSE_DAZ
            , prev_daz(_MM_GET_DENORMALS_ZERO_MODE())
#endif
        {
            _MM_SET_FLUSH_ZERO_MODE(_MM_FLUSH_ZERO_ON);
#ifdef WAUVIO_HAS_SSE_DAZ
            _MM_SET_DENORMALS_ZERO_MODE(_MM_DENORMALS_ZERO_ON);
#endif
        }
        ~ScopedFlushDenormals() noexcept {
            _MM_SET_FLUSH_ZERO_MODE(prev_ftz);
#ifdef WAUVIO_HAS_SSE_DAZ
            _MM_SET_DENORMALS_ZERO_MODE(prev_daz);
#endif
        }
#else
        ScopedFlushDenormals() noexcept = default;
#endif
        ScopedFlushDenormals(const ScopedFlushDenormals&) = delete;
        ScopedFlushDenormals& operator=(const ScopedFlushDenormals&) = delete;
    };

    // =============================================================================
    //  §3  BUFFER SYSTEM
    //  Mono: std::vector<float>
    //  Stereo: StereoBuffer - pair of equal-length mono buffers (L, R)
    // =============================================================================

    using Buffer = std::vector<float>;

    struct StereoBuffer {
        Buffer L, R;
        uint8_t                provenance  = PROVENANCE_NONE;
        bool                   watermarked = false;
        uint8_t                sub_flags   = SUB_NONE;
        std::vector<SingerTag> singers;

        StereoBuffer() = default;
        StereoBuffer(size_t n, float val = 0.0f) : L(n, val), R(n, val) {}

        size_t size() const noexcept { return std::min(L.size(), R.size()); }
        bool   empty() const noexcept { return L.empty() || R.empty(); }

        void resize(size_t n, float val = 0.0f) { L.resize(n, val); R.resize(n, val); }

        /// Collapse to mono by averaging L+R.
        Buffer to_mono() const {
            const size_t n = std::min(L.size(), R.size());
            Buffer out(n);
            for (size_t i = 0; i < n; ++i)
                out[i] = (L[i] + R[i]) * 0.5f;
            return out;
        }

        /// Interleave L/R into LRLRLR… PCM for stereo WAV output.
        Buffer interleave() const {
            const size_t n = std::min(L.size(), R.size());
            Buffer out;
            out.reserve(n * 2);
            for (size_t i = 0; i < n; ++i) {
                out.push_back(L[i]);
                out.push_back(R[i]);
            }
            return out;
        }
    };

    /// Tracks whether a mix can keep its `watermarked` flag. A mix only counts as marked when every
    /// source in it is marked, so audio with one marked clip in it still gets its own mark on export.
    struct WatermarkMix {
        bool any = false;
        bool all = true;
        void add(bool source_marked) noexcept {
            any = true;
            all = all && source_marked;
        }
        void add(const StereoBuffer& src) noexcept {
            if (!src.empty()) add(src.watermarked);
        }
        bool marked() const noexcept { return any && all; }
    };

    // ---------------------------------------------------------------------------
    //  Mono buffer helpers
    // ---------------------------------------------------------------------------

    inline Buffer make_buffer(double seconds, int sample_rate = 0) {
        if (sample_rate <= 0) sample_rate = global_config().sample_rate;
        return Buffer(static_cast<size_t>(seconds * sample_rate), 0.0f);
    }

    inline StereoBuffer make_stereo(double seconds, int sample_rate = 0) {
        if (sample_rate <= 0) sample_rate = global_config().sample_rate;
        return StereoBuffer(static_cast<size_t>(seconds * sample_rate), 0.0f);
    }

    inline void mix_into(Buffer& dst, const Buffer& src, float gain = 1.0f) {
        size_t n = std::min(dst.size(), src.size());
        for (size_t i = 0; i < n; ++i) dst[i] += src[i] * gain;
    }

    inline void mix_into(StereoBuffer& dst, const StereoBuffer& src, float gain = 1.0f) {
        size_t n = std::min(dst.size(), src.size());
        bool dst_had_audio = false;
        bool src_has_audio = false;
        for (size_t i = 0; i < n; ++i) {
            if (!dst_had_audio && (dst.L[i] != 0.0f || dst.R[i] != 0.0f)) dst_had_audio = true;
            if (!src_has_audio && (src.L[i] != 0.0f || src.R[i] != 0.0f)) src_has_audio = true;
            dst.L[i] += src.L[i] * gain;
            dst.R[i] += src.R[i] * gain;
        }
        if (src_has_audio || src.provenance != PROVENANCE_NONE) {
            const uint8_t src_p = (src.provenance != PROVENANCE_NONE) ? src.provenance : PROVENANCE_USER;
            if (dst.provenance == PROVENANCE_NONE && dst_had_audio) {
                dst.provenance = static_cast<uint8_t>(PROVENANCE_USER | src_p);
            } else {
                dst.provenance = static_cast<uint8_t>(dst.provenance | src_p);
            }
        }
        if (src_has_audio && dst.watermarked != src.watermarked) {
            // Audio past the overlap counts too, so look at all of dst before deciding.
            const auto audible = [](float s) { return s != 0.0f; };
            const bool dst_audible = dst_had_audio
                || std::any_of(dst.L.begin() + static_cast<std::ptrdiff_t>(n), dst.L.end(), audible)
                || std::any_of(dst.R.begin() + static_cast<std::ptrdiff_t>(n), dst.R.end(), audible);
            dst.watermarked = src.watermarked && !dst_audible;
        }
        dst.sub_flags   = static_cast<uint8_t>(dst.sub_flags | src.sub_flags);
        merge_singers(dst.singers, src.singers);
    }

    inline void apply_gain(Buffer& buf, float gain) {
        for (auto& s : buf) s *= gain;
    }

    inline void apply_gain(StereoBuffer& buf, float gain) {
        for (auto& s : buf.L) s *= gain;
        for (auto& s : buf.R) s *= gain;
    }

    inline void clamp_buffer(Buffer& buf) {
        for (auto& s : buf) s = std::max(-1.0f, std::min(1.0f, s));
    }

    inline void clamp_buffer(StereoBuffer& buf) {
        for (auto& s : buf.L) s = std::max(-1.0f, std::min(1.0f, s));
        for (auto& s : buf.R) s = std::max(-1.0f, std::min(1.0f, s));
    }

    inline void normalize(Buffer& buf, float target = 0.9f) {
        float peak = 0.0f;
        for (const auto& s : buf) peak = std::max(peak, std::abs(s));
        if (peak > 1e-7f) { const float inv = target / peak; for (auto& s : buf) s *= inv; }
    }

    inline void normalize(StereoBuffer& buf, float target = 0.9f) {
        float peak = 0.0f;
        for (const auto& s : buf.L) peak = std::max(peak, std::abs(s));
        for (const auto& s : buf.R) peak = std::max(peak, std::abs(s));
        if (peak > 1e-7f) {
            const float inv = target / peak;
            for (auto& s : buf.L) s *= inv;
            for (auto& s : buf.R) s *= inv;
        }
    }

    inline void fade_in(Buffer& buf, double fade_seconds, int sample_rate = 0) {
        if (sample_rate <= 0) sample_rate = global_config().sample_rate;
        size_t n = std::min(buf.size(), static_cast<size_t>(fade_seconds * sample_rate));
        for (size_t i = 0; i < n; ++i)
            buf[i] *= static_cast<float>(i) / static_cast<float>(n);
    }

    inline void fade_out(Buffer& buf, double fade_seconds, int sample_rate = 0) {
        if (sample_rate <= 0) sample_rate = global_config().sample_rate;
        size_t n = std::min(buf.size(), static_cast<size_t>(fade_seconds * sample_rate));
        for (size_t i = 0; i < n; ++i)
            buf[buf.size() - 1 - i] *= static_cast<float>(i) / static_cast<float>(n);
    }

    inline void fade_in(StereoBuffer& buf, double fade_seconds, int sample_rate = 0) {
        if (sample_rate <= 0) sample_rate = global_config().sample_rate;
        size_t n = std::min(buf.size(), static_cast<size_t>(fade_seconds * sample_rate));
        for (size_t i = 0; i < n; ++i) {
            float f = static_cast<float>(i) / static_cast<float>(n);
            buf.L[i] *= f;  buf.R[i] *= f;
        }
    }

    inline void fade_out(StereoBuffer& buf, double fade_seconds, int sample_rate = 0) {
        if (sample_rate <= 0) sample_rate = global_config().sample_rate;
        size_t n = std::min(buf.size(), static_cast<size_t>(fade_seconds * sample_rate));
        for (size_t i = 0; i < n; ++i) {
            float f = static_cast<float>(i) / static_cast<float>(n);
            buf.L[buf.size()-1-i] *= f;
            buf.R[buf.size()-1-i] *= f;
        }
    }

    inline std::vector<int16_t> to_pcm16(const Buffer& buf) {
        std::vector<int16_t> out;
        out.reserve(buf.size());
        for (float s : buf)
            out.push_back(static_cast<int16_t>(std::max(-1.0f,std::min(1.0f,s)) * 32767.0f));
        return out;
    }

    // =============================================================================
    //  §20  STEREO BUFFER UTILITIES
    // =============================================================================

    /// Pan a mono buffer into a stereo buffer using constant-power panning.
    /// pan: -1.0 = full left, 0.0 = centre, 1.0 = full right
    inline StereoBuffer pan_mono(const Buffer& mono, float pan, int sample_rate = 0) {
        if (sample_rate <= 0) sample_rate = global_config().sample_rate;
        const float p = std::clamp(pan, -1.0f, 1.0f);
        const float angle = (p + 1.0f) * static_cast<float>(PI) * 0.25f; // [0, π/2]
        const float gainL = std::cos(angle);
        const float gainR = std::sin(angle);
        StereoBuffer out(mono.size());
        for (size_t i = 0; i < mono.size(); ++i) {
            out.L[i] = mono[i] * gainL;
            out.R[i] = mono[i] * gainR;
        }
        return out;
    }

    /// Equal-power stereo pan. Gives the same result as pan_mono() for a centred source, and
    /// keeps the stereo width (narrowing it towards the edges) for a stereo one.
    inline void pan_stereo(StereoBuffer& buf, float pan) noexcept {
        const float p     = std::clamp(pan, -1.0f, 1.0f);
        const float angle = (p + 1.0f) * static_cast<float>(PI) * 0.25f;
        const float gainL = std::cos(angle);
        const float gainR = std::sin(angle);
        const float width = 1.0f - std::abs(p);
        for (size_t i = 0, n = buf.size(); i < n; ++i) {
            const float mid  = 0.5f * (buf.L[i] + buf.R[i]);
            const float side = 0.5f * (buf.L[i] - buf.R[i]) * width;
            buf.L[i] = (mid + side) * gainL;
            buf.R[i] = (mid - side) * gainR;
        }
    }

    /// Haas stereo widening: L = original, R = original + tiny delay (1–30 ms).
    inline StereoBuffer haas_widen(const Buffer& mono, double delay_ms = 12.0,
                                    int sample_rate = 0) {
        if (sample_rate <= 0) sample_rate = global_config().sample_rate;
        const size_t delay_samples = static_cast<size_t>(std::max(0.0, delay_ms) * 0.001 * sample_rate);
        StereoBuffer out(mono.size());
        for (size_t i = 0; i < mono.size(); ++i) {
            out.L[i] = mono[i];
            out.R[i] = (i >= delay_samples) ? mono[i - delay_samples] : 0.0f;
        }
        return out;
    }

    /// Mix a mono buffer into a stereo bus at given pan position.
    inline void mix_panned(StereoBuffer& dst, const Buffer& src,
                            float pan = 0.0f, float gain = 1.0f) {
        const float p = std::clamp(pan, -1.0f, 1.0f);
        const float angle = (p + 1.0f) * static_cast<float>(PI) * 0.25f;
        const float gL = std::cos(angle) * gain;
        const float gR = std::sin(angle) * gain;
        size_t n = std::min(dst.size(), src.size());
        for (size_t i = 0; i < n; ++i) {
            dst.L[i] += src[i] * gL;
            dst.R[i] += src[i] * gR;
        }
    }

    /// Mix a stereo buffer into a stereo bus.
    inline void mix_stereo(StereoBuffer& dst, const StereoBuffer& src, float gain = 1.0f) {
        size_t n = std::min(dst.size(), src.size());
        for (size_t i = 0; i < n; ++i) {
            dst.L[i] += src.L[i] * gain;
            dst.R[i] += src.R[i] * gain;
        }
    }
}
