// ============================================================================
// wauvio/core/watermark.hpp
// Zero-dependency, header-only C++17 audio watermarking & provenance metadata
// system for Wauvio-CPP.
//
// Features:
//   - Spread-spectrum STFT watermark in 96 sub-band pairs from ~0.5 to 8.8 kHz
//     (2048-sample sqrt-Hann window, 50% hop; 4096 at >= 88.2 kHz), residual
//     synthesis for bit-exact silence and out-of-band preservation. Its strength
//     follows a masking estimate and drops ahead of sharp attacks (no pre-echo).
//   - Gain-invariant 2-bin sub-band differential log-energy modulation with
//     2-hop temporal spreading (immune to Hann main-lobe cancellation and
//     arbitrary codec/encoder sample delays), local spectral masking, and
//     soft-clipping (tanh) blind detector whitening.
//   - Keyed sync beacon (168-hop cyclic alignment) + 64-bit payload (magic,
//     Wauvio version, 40-bit creator/track ID) protected by CRC-16 and
//     soft-decision Maximum-Likelihood Extended Golay(24, 12) ECC.
//   - Matching against a list of known marks (VerifyConfig::known), which still
//     names a mark when too little is left to decode, and can name two at once.
//   - Optional search for changed speed, tempo or pitch (VerifyConfig::speed_search).
//   - Reads marks made by Wauvio 2.16.1 and earlier (32 pairs, 1.5-4.5 kHz).
//   - Dual keying: uint64_t (SplitMix64) or 32-byte key (RFC 8439 ChaCha20).
//   - Provenance metadata: Native WAV RIFF `wauv` chunk + `LIST/INFO` (`ISFT`)
//     and FFmpeg `-metadata` flag builder/parser (`encoder=Wauvio-CPP`,
//     `WAUVIO_SIG=...`).
//   - Two-tier blind verifier (`wauvio::watermark::verify`): Tier 1 fast
//     metadata inspection (< 1 ms), Tier 2 blind STFT cross-correlation.
//
// Strictly clean under: -std=c++17 -Wall -Wextra -Werror -Wpedantic
// ============================================================================

#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <iomanip>
#include <limits>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace wauvio {
namespace watermark {

// ============================================================================
// Constants & Version / Payload Packing
// ============================================================================

inline constexpr uint8_t     kPayloadMagic        = 0x57u; // 'W'
inline constexpr uint16_t    kWauvFormatVersion   = 1u;
inline constexpr uint32_t    kDefaultSampleRate   = 48000u;

inline constexpr std::size_t kBinsPerSubband      = 2u;
inline constexpr std::size_t kBinsPerPair         = 4u;    // 2 bins (+) + 2 bins (-)
inline constexpr std::size_t kPayloadBitsPerSym   = 2u;

// How a mark is laid out in the spectrum. The verifier reads both; the embedder writes the second
// unless EmbedConfig::legacy_layout is set.
struct Layout {
    std::size_t pairs;           // sub-band pairs = sync_pairs + kPayloadBitsPerSym * pairs_per_bit
    std::size_t sync_pairs;
    std::size_t pairs_per_bit;
    float       min_hz;
    float       max_hz;
    bool        keyed_sync;      // the sync pattern follows the key, so it cannot be cancelled without it
    bool        scrambled;       // payload bits are mixed, so similar IDs do not get similar marks
    bool        masked;          // strength follows a masking estimate instead of being fixed
};
inline constexpr Layout kLayoutV1{32u, 12u, 10u, 1500.0f, 4500.0f, false, false, false};  // up to Wauvio 2.16.1
inline constexpr Layout kLayoutV2{96u, 36u, 30u,  500.0f, 8800.0f, true,  true,  true};

inline constexpr std::size_t kMaxPairs            = 96u;
inline constexpr std::size_t kMaxSyncPairs        = 36u;
inline constexpr std::size_t kMaxPairsPerBit      = 30u;

// 168 coded bits (7 Golay(24,12) blocks) / 2 bits per symbol = 84 symbols
// Each symbol spans 2 consecutive 50%-overlap hops -> 168 hops (~3.58 s @ 48 kHz)
inline constexpr std::size_t kGolayBlocks         = 7u;
inline constexpr std::size_t kCodedBits           = 168u;  // 7 * 24
inline constexpr std::size_t kSuperframeSymbols   = 84u;   // 168 / 2
inline constexpr std::size_t kHopsPerSymbol       = 2u;
inline constexpr std::size_t kSuperframeHops      = kSuperframeSymbols * kHopsPerSymbol; // 168

inline constexpr uint64_t    kEngineSyncSeed      = 0x57415556494F5359ULL; // "WAUVIOSY"
inline constexpr uint64_t    kDefaultPayloadKey64 = 0x57415556494F504BULL; // "WAUVIOPK"

inline constexpr uint16_t pack_engine_version(uint8_t major, uint8_t minor, uint8_t patch) noexcept {
    return static_cast<uint16_t>(
        ((static_cast<uint16_t>(major) & 0x3Fu) << 10u) |
        ((static_cast<uint16_t>(minor) & 0x3Fu) << 4u)  |
        (static_cast<uint16_t>(patch) & 0x0Fu));
}

inline constexpr void unpack_engine_version(uint16_t packed,
                                            uint8_t& major,
                                            uint8_t& minor,
                                            uint8_t& patch) noexcept {
    major = static_cast<uint8_t>((packed >> 10u) & 0x3Fu);
    minor = static_cast<uint8_t>((packed >> 4u) & 0x3Fu);
    patch = static_cast<uint8_t>(packed & 0x0Fu);
}

inline constexpr uint16_t kDefaultEngineVersion = pack_engine_version(2u, 20u, 1u);

// 64-bit payload layout:
//   [63..56] 8-bit magic (0x57 = 'W')
//   [55..40] 16-bit engine_version
//   [39.. 0] 40-bit creator/track ID
inline constexpr uint64_t pack_payload(uint16_t engine_version, uint64_t creator_track_id) noexcept {
    return (static_cast<uint64_t>(kPayloadMagic) << 56u) |
           (static_cast<uint64_t>(engine_version) << 40u) |
           (creator_track_id & 0x000000FFFFFFFFFFULL);
}

inline constexpr bool unpack_payload(uint64_t payload,
                                     uint16_t& engine_version,
                                     uint64_t& creator_track_id) noexcept {
    const uint8_t magic = static_cast<uint8_t>((payload >> 56u) & 0xFFu);
    engine_version      = static_cast<uint16_t>((payload >> 40u) & 0xFFFFu);
    creator_track_id    = payload & 0x000000FFFFFFFFFFULL;
    return magic == kPayloadMagic;
}

// ============================================================================
// Public Configuration & Result Types
// ============================================================================


// Provenance origin marking:
//   User           -> "Wauvio-USER"         (general Wauvio creations / default)
//   Compose        -> "Wauvio-COMPOSE"      (Wauvio Compose creations)
//   UserAndCompose -> "Wauvio-USER+COMPOSE" (mix of both)
enum class Origin : uint8_t {
    User           = 1u,
    Compose        = 2u,
    UserAndCompose = 3u
};

inline const char* origin_software_label(Origin origin) noexcept {
    switch (origin) {
        case Origin::Compose:        return "Wauvio-COMPOSE";
        case Origin::UserAndCompose: return "Wauvio-USER+COMPOSE";
        case Origin::User:
        default:                     return "Wauvio-USER";
    }
}

inline Origin origin_from_flags(uint8_t flags) noexcept {
    const uint8_t masked = static_cast<uint8_t>(flags & 0x03u);
    if (masked == 2u) return Origin::Compose;
    if (masked == 3u) return Origin::UserAndCompose;
    return Origin::User;
}

inline Origin origin_from_software_label(const std::string& label) noexcept {
    if (label == "Wauvio-USER+COMPOSE") return Origin::UserAndCompose;
    if (label == "Wauvio-COMPOSE")      return Origin::Compose;
    return Origin::User;
}

// Subsystem provenance bitmask (combinable across FX / SFX / MIDI / VOCAL)
inline constexpr uint8_t kSubNone  = 0x00u;
inline constexpr uint8_t kSubFx    = 0x01u;
inline constexpr uint8_t kSubSfx   = 0x02u;
inline constexpr uint8_t kSubMidi  = 0x04u;
inline constexpr uint8_t kSubVocal = 0x08u;

// Vocal engine generation (V1 intentionally omitted)
inline constexpr uint8_t kVocalGenNone = 0u;
inline constexpr uint8_t kVocalGenV2   = 2u;
inline constexpr uint8_t kVocalGenV3   = 3u;
inline constexpr uint8_t kVocalGenV4   = 4u;

// Vocal generation bitmask for compact 3-bit DSP encoding
inline constexpr uint8_t kVocalGenMaskV2 = 0x01u;
inline constexpr uint8_t kVocalGenMaskV3 = 0x02u;
inline constexpr uint8_t kVocalGenMaskV4 = 0x04u;

// flags4 bit 3: extended 40-bit DSP payload (sub_flags + official singer mask + gen mask)
inline constexpr uint8_t kFlagExtendedPayload = 0x08u;

struct SingerInfo {
    std::string id;
    uint8_t     gen      = kVocalGenNone; // 2=V2, 3=V3, 4=V4 (V1 omitted)
    bool        official = false;
};

inline std::string to_lower_ascii_wm(const std::string& s) {
    std::string out;
    out.reserve(s.size());
    for (char c : s) {
        out.push_back((c >= 'A' && c <= 'Z') ? static_cast<char>(c - 'A' + 'a') : c);
    }
    return out;
}

// Bits are part of the mark: add new singers at the end (16 fit) and never renumber or reuse one.
inline constexpr int kOfficialSingerCount = 8;

inline int official_singer_bit(const std::string& id) noexcept {
    const std::string k = to_lower_ascii_wm(id);
    if (k == "yune")     return 0;
    if (k == "yune-old") return 1;
    if (k == "reiha")    return 2;
    if (k == "koharu")   return 3;
    if (k == "itsuki")   return 4;
    if (k == "akari")    return 5;
    if (k == "mio")      return 6;
    if (k == "kyouka")   return 7;
    return -1;
}

inline bool is_official_singer(const std::string& id) noexcept {
    return official_singer_bit(id) >= 0;
}

inline const char* official_singer_id(int bit) noexcept {
    switch (bit) {
        case 0: return "yune";
        case 1: return "yune-old";
        case 2: return "reiha";
        case 3: return "koharu";
        case 4: return "itsuki";
        case 5: return "akari";
        case 6: return "mio";
        case 7: return "kyouka";
        default: return "";
    }
}

inline const char* official_singer_display_name(int bit) noexcept {
    switch (bit) {
        case 0: return "Yune";
        case 1: return "Yune-Old";
        case 2: return "Reiha";
        case 3: return "Koharu";
        case 4: return "Itsuki";
        case 5: return "Akari";
        case 6: return "Mio";
        case 7: return "Kyouka";
        default: return "";
    }
}

inline SingerInfo make_singer_info(const std::string& id, uint8_t gen) {
    if (id.empty() || gen == 1u) return SingerInfo{}; // V1 intentionally excluded
    SingerInfo info;
    info.id       = id;
    info.gen      = (gen == kVocalGenV2 || gen == kVocalGenV3 || gen == kVocalGenV4) ? gen : kVocalGenNone;
    info.official = is_official_singer(id);
    return info;
}

inline void merge_singer_info(std::vector<SingerInfo>& dst, const std::vector<SingerInfo>& src) {
    for (const auto& s : src) {
        if (s.id.empty() || s.gen == 1u) continue; // V1 intentionally excluded
        const std::string sk = to_lower_ascii_wm(s.id);
        bool found = false;
        for (auto& d : dst) {
            if (to_lower_ascii_wm(d.id) == sk && d.gen == s.gen) {
                d.official = d.official || s.official;
                found = true;
                break;
            }
        }
        if (!found) {
            SingerInfo clean = s;
            if (clean.gen != kVocalGenV2 && clean.gen != kVocalGenV3 && clean.gen != kVocalGenV4) {
                clean.gen = kVocalGenNone;
            }
            clean.official = clean.official || is_official_singer(clean.id);
            dst.push_back(std::move(clean));
        }
    }
}

inline uint8_t vocal_gen_to_mask(uint8_t gen) noexcept {
    if (gen == kVocalGenV2) return kVocalGenMaskV2;
    if (gen == kVocalGenV3) return kVocalGenMaskV3;
    if (gen == kVocalGenV4) return kVocalGenMaskV4;
    return 0u;
}

inline std::string format_sub_flags(uint8_t sub_flags) {
    std::string out;
    auto add = [&](const char* label) {
        if (!out.empty()) out += "+";
        out += label;
    };
    if ((sub_flags & kSubMidi)  != 0u) add("MIDI");
    if ((sub_flags & kSubVocal) != 0u) add("VOCAL");
    if ((sub_flags & kSubSfx)   != 0u) add("SFX");
    if ((sub_flags & kSubFx)    != 0u) add("FX");
    return out.empty() ? std::string("none") : out;
}

inline std::string format_vocal_gen_mask(uint8_t gen_mask) {
    std::string out;
    auto add = [&](const char* label) {
        if (!out.empty()) out += "/";
        out += label;
    };
    if ((gen_mask & kVocalGenMaskV2) != 0u) add("V2");
    if ((gen_mask & kVocalGenMaskV3) != 0u) add("V3");
    if ((gen_mask & kVocalGenMaskV4) != 0u) add("V4");
    return out;
}

inline std::string sanitize_custom_singer_id(const std::string& id) {
    if (id.empty()) return {};
    if (to_lower_ascii_wm(id) == "custom") return "Custom";
    if (id.size() >= 4u && id.compare(id.size() - 4u, 4u, "....") == 0) {
        return id;
    }
    if (id.size() > 3u) {
        return id.substr(0u, 3u) + "....";
    }
    return id;
}

inline std::string format_singer_info(const SingerInfo& s) {
    if (s.id.empty() || s.gen == 1u) return {};
    const int bit = official_singer_bit(s.id);
    const bool is_off = s.official || (bit >= 0);
    std::string out = is_off
        ? ((bit >= 0) ? std::string(official_singer_display_name(bit)) : s.id)
        : sanitize_custom_singer_id(s.id);
    if (s.gen == kVocalGenV2)      out += " [V2]";
    else if (s.gen == kVocalGenV3) out += " [V3]";
    else if (s.gen == kVocalGenV4) out += " [V4]";
    out += is_off ? " [OFFICIAL]" : " [CUSTOM]";
    return out;
}

inline std::string format_singers_list(const std::vector<SingerInfo>& singers,
                                       uint8_t fallback_gen_mask = 0u,
                                       bool has_custom_singer = false) {
    std::string out;
    bool has_named_custom = false;
    for (const auto& s : singers) {
        const std::string item = format_singer_info(s);
        if (item.empty()) continue;
        if (!s.official && official_singer_bit(s.id) < 0) {
            has_named_custom = true;
        }
        if (!out.empty()) out += ", ";
        out += item;
    }
    if (has_custom_singer && !has_named_custom) {
        if (!out.empty()) out += ", ";
        out += "Custom";
        const std::string gm = format_vocal_gen_mask(fallback_gen_mask);
        if (!gm.empty()) out += " [" + gm + "]";
        out += " [CUSTOM]";
    }
    return out.empty() ? std::string("none") : out;
}

// Extended 40-bit low payload layout (active when flags4 & kFlagExtendedPayload):
//   [39..36] 4-bit sub_flags (FX=1, SFX=2, MIDI=4, VOCAL=8)
//   [35..33] 3-bit vocal_gen_mask (bit0=V2, bit1=V3, bit2=V4)
//   [32]     1-bit has_custom_singer
//   [31..16] 16-bit official_singer_mask (bit0=yune..bit7=kyouka)
//   [15.. 0] 16-bit creator_track_id (low 16 bits)
inline uint64_t pack_extended_payload(uint16_t engine_version,
                                      uint8_t sub_flags,
                                      const std::vector<SingerInfo>& singers,
                                      uint64_t creator_track_id = 0u) noexcept {
    uint8_t gen_mask = 0u;
    uint16_t official_mask = 0u;
    bool has_custom = false;
    for (const auto& s : singers) {
        if (s.id.empty() || s.gen == 1u) continue;
        gen_mask = static_cast<uint8_t>(gen_mask | vocal_gen_to_mask(s.gen));
        const int bit = official_singer_bit(s.id);
        if (bit >= 0 && bit < 16) {
            official_mask = static_cast<uint16_t>(official_mask | (1u << static_cast<unsigned>(bit)));
        } else {
            has_custom = true;
        }
    }
    const uint64_t low40 =
        (static_cast<uint64_t>(sub_flags & 0x0Fu) << 36u) |
        (static_cast<uint64_t>(gen_mask & 0x07u) << 33u) |
        (static_cast<uint64_t>(has_custom ? 1u : 0u) << 32u) |
        (static_cast<uint64_t>(official_mask) << 16u) |
        (creator_track_id & 0xFFFFULL);
    return pack_payload(engine_version, low40);
}

inline void unpack_extended_low40(uint64_t low40,
                                  uint8_t& out_sub_flags,
                                  uint8_t& out_gen_mask,
                                  bool& out_has_custom,
                                  uint16_t& out_official_mask,
                                  uint64_t& out_creator_id16) noexcept {
    out_sub_flags     = static_cast<uint8_t>((low40 >> 36u) & 0x0Fu);
    out_gen_mask      = static_cast<uint8_t>((low40 >> 33u) & 0x07u);
    out_has_custom    = ((low40 >> 32u) & 1ULL) != 0ULL;
    out_official_mask = static_cast<uint16_t>((low40 >> 16u) & 0xFFFFu);
    out_creator_id16  = low40 & 0xFFFFULL;
}

inline void populate_singers_from_dsp_masks(uint16_t official_mask,
                                            uint8_t gen_mask,
                                            bool has_custom,
                                            std::vector<SingerInfo>& out_singers) {
    out_singers.clear();
    // If exactly one generation bit is set, attach it directly to each decoded singer
    uint8_t single_gen = kVocalGenNone;
    if (gen_mask == kVocalGenMaskV2)      single_gen = kVocalGenV2;
    else if (gen_mask == kVocalGenMaskV3) single_gen = kVocalGenV3;
    else if (gen_mask == kVocalGenMaskV4) single_gen = kVocalGenV4;

    for (int bit = 0; bit < kOfficialSingerCount; ++bit) {
        if ((official_mask & (1u << static_cast<unsigned>(bit))) != 0u) {
            SingerInfo s;
            s.id       = official_singer_id(bit);
            s.gen      = single_gen;
            s.official = true;
            out_singers.push_back(std::move(s));
        }
    }
    if (has_custom) {
        SingerInfo s;
        s.id       = "Custom";
        s.gen      = single_gen;
        s.official = false;
        out_singers.push_back(std::move(s));
    }
}

struct Key {
    enum class Type : uint8_t {
        Default = 0,
        UInt64  = 1,
        Bytes32 = 2
    };

    Type type = Type::Default;
    uint64_t key64 = kDefaultPayloadKey64;
    std::array<uint8_t, 32> key32{};

    static Key default_key() noexcept {
        return Key{};
    }

    static Key from_uint64(uint64_t k) noexcept {
        Key out;
        out.type  = Type::UInt64;
        out.key64 = k;
        return out;
    }

    static Key from_bytes32(const std::array<uint8_t, 32>& k) noexcept {
        Key out;
        out.type  = Type::Bytes32;
        out.key32 = k;
        return out;
    }
};

struct EmbedConfig {
    uint64_t payload           = pack_payload(kDefaultEngineVersion, 0u);
    uint16_t engine_version    = kDefaultEngineVersion;
    Origin origin              = Origin::User;
    Key key                    = Key::default_key();
    float strength             = 0.170f;   // 0 = off. 0.17 = the tuned level; other values scale it
    float min_band_rms         = 1.5e-4f;  // Silence / quiet-tail gate (~ -76 dBFS)
    float min_freq_hz          = kLayoutV2.min_hz;  // Lower edge (current layout; the verifier needs the same value)
    float max_freq_hz          = kLayoutV2.max_hz;  // Upper edge
    bool legacy_layout         = false;    // Write the 2.16.1 mark, for files that an older verifier must read
    bool use_packed_version    = false;    // If true, overwrites payload's version/magic bits
    uint8_t sub_flags          = kSubNone; // Combinable FX/SFX/MIDI/VOCAL bitmask
    std::vector<SingerInfo> singers;       // Optional multi-singer provenance list (V2/V3/V4)
};

/// One mark to look for by name: the payload and flags that the embedder wrote. See known_mark().
struct KnownMark {
    uint64_t payload = 0u;
    uint8_t  flags4  = 0u;
};

enum class SpeedSearch : uint8_t {
    Off      = 0u,  // Only the original speed
    Standard = 1u,  // Speed, tempo alone or pitch alone, from min_speed to max_speed (a few seconds per 15 s checked)
    Deep     = 2u   // Also tempo and pitch changed by different amounts, up to about +-10% each (slower)
};

struct VerifyConfig {
    Key key                         = Key::default_key();
    float detection_threshold_sigma = 5.0f; // Sync score that counts as a mark when its payload cannot be read
    float min_band_rms              = 1.5e-4f;
    float min_freq_hz               = kLayoutV2.min_hz;
    float max_freq_hz               = kLayoutV2.max_hz;
    std::vector<KnownMark> known;           // Marks to match against. Finds an ID that can no longer be decoded
    float match_threshold           = 7.0f; // Score a known mark needs. Unmarked audio stayed below 6 in testing
    SpeedSearch speed_search        = SpeedSearch::Off;
    float min_speed                 = 0.75f;
    float max_speed                 = 1.34f;
    std::size_t search_segments     = 4u;   // Long files: how many 15 s parts the speed search may try
    bool always_run_dsp             = false; // If false, Tier 1 valid metadata short-circuits (< 1 ms)
    bool check_alternate_sample_rates = true; // Retry 44.1kHz <-> 48kHz on Tier 2 miss (YouTube/Spotify resampling)
};

struct MetadataConfig {
    uint64_t payload          = pack_payload(kDefaultEngineVersion, 0u);
    uint16_t engine_version   = kDefaultEngineVersion;
    Key key                   = Key::default_key();
    uint32_t sample_rate      = kDefaultSampleRate;
    bool dsp_embedded         = true;
    bool include_list_info    = true;
    Origin origin             = Origin::User;
    std::string software_name; // Empty -> auto from origin ("Wauvio-USER", "Wauvio-COMPOSE", "Wauvio-USER+COMPOSE")
    uint8_t sub_flags         = kSubNone;
    std::vector<SingerInfo> singers;
};

struct VerifyResult {
    bool detected             = false;
    float confidence_sigma    = 0.0f;
    bool metadata_present     = false;
    uint64_t payload          = 0;
    uint16_t engine_version   = 0;
    bool payload_valid        = false;
    bool dsp_detected         = false;
    uint64_t creator_track_id = 0;
    Origin origin             = Origin::User;
    std::string metadata_software;
    uint8_t sub_flags         = kSubNone;
    uint8_t vocal_gen_mask    = 0u;
    bool has_custom_singer    = false;
    std::vector<SingerInfo> singers;
    std::vector<KnownMark> marks;       // Every mark identified in the audio, clearest first (two if it was marked twice)
    float match_score         = 0.0f;   // Best score against VerifyConfig::known
    bool id_ambiguous         = false;  // Two known marks fit equally well, so neither is reported
    float speed               = 1.0f;   // Playback speed and pitch at which the mark was found
    float pitch               = 1.0f;

    std::string origin_label() const {
        return origin_software_label(origin);
    }

    std::string sub_label() const {
        return format_sub_flags(sub_flags);
    }

    std::string singers_label() const {
        return format_singers_list(singers, vocal_gen_mask, has_custom_singer);
    }
};

struct WavMetadataInfo {
    bool has_wauv_chunk      = false;
    bool has_list_info       = false;
    bool crc_valid           = false;
    uint16_t format_version  = 0;
    uint16_t engine_version  = 0;
    uint64_t payload         = 0;
    uint64_t signature_hash  = 0;
    uint32_t flags           = 0;
    uint32_t sample_rate     = 0;
    Origin origin            = Origin::User;
    std::string software_name;
    std::string comment_sig;
    uint8_t sub_flags        = kSubNone;
    std::vector<SingerInfo> singers;
};

// ============================================================================
// Internal Primitives: PRNG (SplitMix64 & ChaCha20), CRC-16, CRC-32, Golay, FFT
// ============================================================================

namespace detail {

// --- SplitMix64 ---
struct SplitMix64 {
    uint64_t state;
    explicit constexpr SplitMix64(uint64_t seed) noexcept : state(seed) {}

    constexpr uint64_t next_u64() noexcept {
        uint64_t z = (state += 0x9E3779B97F4A7C15ULL);
        z = (z ^ (z >> 30u)) * 0xBF58476D1CE4E5B9ULL;
        z = (z ^ (z >> 27u)) * 0x94D049BB133111EBULL;
        return z ^ (z >> 31u);
    }
};

// --- Little-endian serialization helpers ---
inline constexpr uint32_t rotl32(uint32_t v, unsigned int n) noexcept {
    return (v << n) | (v >> (32u - n));
}

inline uint16_t load_le16(const uint8_t* p) noexcept {
    return static_cast<uint16_t>(
        static_cast<uint16_t>(p[0]) |
        (static_cast<uint16_t>(p[1]) << 8u));
}

inline uint32_t load_le32(const uint8_t* p) noexcept {
    return static_cast<uint32_t>(p[0]) |
           (static_cast<uint32_t>(p[1]) << 8u) |
           (static_cast<uint32_t>(p[2]) << 16u) |
           (static_cast<uint32_t>(p[3]) << 24u);
}

inline uint64_t load_le64(const uint8_t* p) noexcept {
    return static_cast<uint64_t>(load_le32(p)) |
           (static_cast<uint64_t>(load_le32(p + 4u)) << 32u);
}

inline void store_le16(uint8_t* p, uint16_t v) noexcept {
    p[0] = static_cast<uint8_t>(v & 0xFFu);
    p[1] = static_cast<uint8_t>((v >> 8u) & 0xFFu);
}

inline void store_le32(uint8_t* p, uint32_t v) noexcept {
    p[0] = static_cast<uint8_t>(v & 0xFFu);
    p[1] = static_cast<uint8_t>((v >> 8u) & 0xFFu);
    p[2] = static_cast<uint8_t>((v >> 16u) & 0xFFu);
    p[3] = static_cast<uint8_t>((v >> 24u) & 0xFFu);
}

inline void store_le64(uint8_t* p, uint64_t v) noexcept {
    store_le32(p, static_cast<uint32_t>(v & 0xFFFFFFFFu));
    store_le32(p + 4u, static_cast<uint32_t>((v >> 32u) & 0xFFFFFFFFu));
}

// --- RFC 8439 ChaCha20 Block Generator ---
inline void chacha_quarter_round(uint32_t& a, uint32_t& b, uint32_t& c, uint32_t& d) noexcept {
    a += b; d ^= a; d = rotl32(d, 16u);
    c += d; b ^= c; b = rotl32(b, 12u);
    a += b; d ^= a; d = rotl32(d, 8u);
    c += d; b ^= c; b = rotl32(b, 7u);
}

inline std::array<uint32_t, 16> chacha20_block(const std::array<uint8_t, 32>& key,
                                               uint32_t counter,
                                               const std::array<uint32_t, 3>& nonce) noexcept {
    std::array<uint32_t, 16> state{};
    state[0]  = 0x61707865u; // "expa"
    state[1]  = 0x3320646Eu; // "nd 3"
    state[2]  = 0x79622D32u; // "2-by"
    state[3]  = 0x6B206574u; // "te k"
    for (std::size_t i = 0; i < 8u; ++i) {
        state[4u + i] = load_le32(key.data() + i * 4u);
    }
    state[12] = counter;
    state[13] = nonce[0];
    state[14] = nonce[1];
    state[15] = nonce[2];

    std::array<uint32_t, 16> working = state;
    for (int round = 0; round < 10; ++round) {
        chacha_quarter_round(working[0], working[4], working[8],  working[12]);
        chacha_quarter_round(working[1], working[5], working[9],  working[13]);
        chacha_quarter_round(working[2], working[6], working[10], working[14]);
        chacha_quarter_round(working[3], working[7], working[11], working[15]);
        chacha_quarter_round(working[0], working[5], working[10], working[15]);
        chacha_quarter_round(working[1], working[6], working[11], working[12]);
        chacha_quarter_round(working[2], working[7], working[8],  working[13]);
        chacha_quarter_round(working[3], working[4], working[9],  working[14]);
    }
    for (std::size_t i = 0; i < 16u; ++i) {
        working[i] += state[i];
    }
    return working;
}

inline uint64_t keyed_word(const Key& key, uint32_t domain, uint32_t index) noexcept {
    if (key.type == Key::Type::Bytes32) {
        const std::array<uint32_t, 3> nonce = {domain, 0x57415556u, index >> 3u};
        const auto blk = chacha20_block(key.key32, index, nonce);
        return static_cast<uint64_t>(blk[0]) | (static_cast<uint64_t>(blk[1]) << 32u);
    }
    const uint64_t base = (key.type == Key::Type::UInt64) ? key.key64 : kDefaultPayloadKey64;
    SplitMix64 rng(base ^ (static_cast<uint64_t>(domain) << 32u) ^
                   (static_cast<uint64_t>(index) * 0x9E3779B97F4A7C15ULL));
    return rng.next_u64();
}

// --- CRC-16-CCITT (poly 0x1021, init 0xFFFF) ---
inline uint16_t crc16_ccitt(const uint8_t* data, std::size_t len) noexcept {
    uint16_t crc = 0xFFFFu;
    for (std::size_t i = 0; i < len; ++i) {
        crc = static_cast<uint16_t>(crc ^ (static_cast<uint16_t>(data[i]) << 8u));
        for (int b = 0; b < 8; ++b) {
            if ((crc & 0x8000u) != 0u) {
                crc = static_cast<uint16_t>((crc << 1u) ^ 0x1021u);
            } else {
                crc = static_cast<uint16_t>(crc << 1u);
            }
        }
    }
    return crc;
}

inline uint16_t payload_crc16(uint64_t payload, uint8_t flags4) noexcept {
    uint8_t buf[9];
    store_le64(buf, payload);
    buf[8] = static_cast<uint8_t>(flags4 & 0x0Fu);
    return crc16_ccitt(buf, sizeof(buf));
}

// --- CRC-32 (IEEE 802.3, poly 0xEDB88320) ---
inline uint32_t crc32_ieee(const uint8_t* data, std::size_t len) noexcept {
    uint32_t crc = 0xFFFFFFFFu;
    for (std::size_t i = 0; i < len; ++i) {
        crc ^= static_cast<uint32_t>(data[i]);
        for (int b = 0; b < 8; ++b) {
            const uint32_t mask = static_cast<uint32_t>(-static_cast<int32_t>(crc & 1u));
            crc = (crc >> 1u) ^ (0xEDB88320u & mask);
        }
    }
    return ~crc;
}

// --- Extended Binary Golay(24, 12) Code (d_min = 8, corrects up to 3 hard / 4+ soft errors) ---
inline constexpr std::array<uint16_t, 12> build_golay_p_rows() noexcept {
    constexpr uint16_t qr0_mask = (1u << 0u) | (1u << 1u) | (1u << 3u) |
                                  (1u << 4u) | (1u << 5u) | (1u << 9u);
    std::array<uint16_t, 12> p{};
    for (unsigned int i = 0; i < 11u; ++i) {
        uint16_t row = (1u << 11u);
        for (unsigned int j = 0; j < 11u; ++j) {
            const unsigned int diff = (j + 11u - i) % 11u;
            if (((qr0_mask >> diff) & 1u) != 0u) {
                row = static_cast<uint16_t>(row | (1u << j));
            }
        }
        p[i] = row;
    }
    p[11] = 0x07FFu;
    return p;
}

inline constexpr std::array<uint16_t, 12> kGolayP = build_golay_p_rows();

inline constexpr uint32_t golay24_encode(uint16_t data12) noexcept {
    uint16_t parity = 0u;
    for (unsigned int i = 0; i < 12u; ++i) {
        if (((data12 >> i) & 1u) != 0u) {
            parity = static_cast<uint16_t>(parity ^ kGolayP[i]);
        }
    }
    return (static_cast<uint32_t>(data12 & 0x0FFFu)) |
           (static_cast<uint32_t>(parity & 0x0FFFu) << 12u);
}

inline uint16_t golay24_decode_soft(const float* llr24) noexcept {
    float best_score = -std::numeric_limits<float>::infinity();
    uint16_t best_data = 0u;

    uint32_t gray_prev = 0u;
    uint16_t parity = 0u;

    {
        float score = 0.0f;
        for (std::size_t b = 0; b < 24u; ++b) {
            score -= llr24[b];
        }
        best_score = score;
        best_data  = 0u;
    }

    for (uint32_t idx = 1u; idx < 4096u; ++idx) {
        const uint32_t gray = idx ^ (idx >> 1u);
        const uint32_t diff = gray ^ gray_prev;
        unsigned int bit = 0u;
        uint32_t tmp = diff;
        while ((tmp & 1u) == 0u) {
            tmp >>= 1u;
            ++bit;
        }
        parity = static_cast<uint16_t>(parity ^ kGolayP[bit]);
        gray_prev = gray;

        const uint32_t cw = gray | (static_cast<uint32_t>(parity) << 12u);
        float score = 0.0f;
        for (unsigned int b = 0; b < 24u; ++b) {
            score += (((cw >> b) & 1u) != 0u) ? llr24[b] : -llr24[b];
        }
        if (score > best_score) {
            best_score = score;
            best_data  = static_cast<uint16_t>(gray);
        }
    }
    return best_data;
}

// --- Self-Contained Radix-2 Cooley-Tukey FFT ---
struct Complex {
    float re;
    float im;
};

class Radix2FFT {
public:
    Radix2FFT() = default;

    explicit Radix2FFT(std::size_t n) {
        init(n);
    }

    void init(std::size_t n) {
        if (n_ == n && !bitrev_.empty()) {
            return;
        }
        n_ = n;
        log2n_ = 0u;
        for (std::size_t tmp = n; tmp > 1u; tmp >>= 1u) {
            ++log2n_;
        }

        bitrev_.resize(n_);
        for (std::size_t i = 0; i < n_; ++i) {
            std::size_t rev = 0u;
            std::size_t x = i;
            for (std::size_t b = 0; b < log2n_; ++b) {
                rev = (rev << 1u) | (x & 1u);
                x >>= 1u;
            }
            bitrev_[i] = static_cast<uint32_t>(rev);
        }

        twiddles_.resize(n_ / 2u);
        constexpr double kTwoPi = 6.283185307179586476925286766559;
        for (std::size_t k = 0; k < n_ / 2u; ++k) {
            const double angle = -kTwoPi * static_cast<double>(k) / static_cast<double>(n_);
            twiddles_[k] = {static_cast<float>(std::cos(angle)),
                            static_cast<float>(std::sin(angle))};
        }
    }

    std::size_t size() const noexcept { return n_; }

    void forward(Complex* data) const noexcept {
        transform(data, false);
    }

    void inverse(Complex* data) const noexcept {
        transform(data, true);
        const float inv_n = 1.0f / static_cast<float>(n_);
        for (std::size_t i = 0; i < n_; ++i) {
            data[i].re *= inv_n;
            data[i].im *= inv_n;
        }
    }

private:
    void transform(Complex* data, bool inv) const noexcept {
        for (std::size_t i = 0; i < n_; ++i) {
            const std::size_t j = static_cast<std::size_t>(bitrev_[i]);
            if (i < j) {
                std::swap(data[i], data[j]);
            }
        }

        for (std::size_t len = 2u; len <= n_; len <<= 1u) {
            const std::size_t half = len >> 1u;
            const std::size_t step = n_ / len;
            for (std::size_t i = 0; i < n_; i += len) {
                for (std::size_t j = 0; j < half; ++j) {
                    const Complex tw = twiddles_[j * step];
                    const float wr = tw.re;
                    const float wi = inv ? -tw.im : tw.im;

                    const Complex u = data[i + j];
                    const Complex v = data[i + j + half];
                    const float tr = v.re * wr - v.im * wi;
                    const float ti = v.re * wi + v.im * wr;

                    data[i + j]        = {u.re + tr, u.im + ti};
                    data[i + j + half] = {u.re - tr, u.im - ti};
                }
            }
        }
    }

    std::size_t n_ = 0u;
    std::size_t log2n_ = 0u;
    std::vector<uint32_t> bitrev_;
    std::vector<Complex> twiddles_;
};

// --- Sync & Payload Spread-Spectrum Tables ---
struct SpreadTables {
    std::array<float, kMaxSyncPairs> sync_base{};
    std::array<float, kSuperframeSymbols> sync_sym_seq{};
    std::array<std::size_t, kMaxSyncPairs> sync_pair_idx{};
    std::array<std::array<std::size_t, kMaxPairsPerBit>, kPayloadBitsPerSym> pay_pair_idx{};
};

inline SpreadTables make_spread_tables(const Layout& lay, const Key& key) noexcept {
    SpreadTables t{};
    // Interleave sync and payload pairs so both get uniform frequency diversity.
    std::size_t s_i = 0u;
    std::size_t p_i = 0u;
    for (std::size_t pair = 0u; pair < lay.pairs; ++pair) {
        const bool is_sync = (s_i < lay.sync_pairs) && ((pair * lay.sync_pairs) / lay.pairs >= s_i);
        if (is_sync) {
            t.sync_pair_idx[s_i++] = pair;
        } else {
            t.pay_pair_idx[p_i % kPayloadBitsPerSym][p_i / kPayloadBitsPerSym] = pair;
            ++p_i;
        }
    }

    // Balanced pseudo-random chips across the sync pairs, then a balanced cyclic sequence across symbols.
    SplitMix64 rng(lay.keyed_sync ? keyed_word(key, 0x53594E43u, 0u) : kEngineSyncSeed);
    auto fill_balanced = [&rng](auto& chips, std::size_t count) {
        for (std::size_t i = 0; i < count; ++i) chips[i] = (i < count / 2u) ? 1.0f : -1.0f;
        for (std::size_t i = count - 1u; i > 0u; --i) {
            std::swap(chips[i], chips[static_cast<std::size_t>(rng.next_u64() % (i + 1u))]);
        }
    };
    fill_balanced(t.sync_base, lay.sync_pairs);
    fill_balanced(t.sync_sym_seq, kSuperframeSymbols);

    // A sequence that resembles a shifted copy of itself is hard to place, and a key could draw such a one.
    // So take the best of many draws.
    if (lay.keyed_sync) {
        auto worst_echo = [](const std::array<float, kSuperframeSymbols>& seq) {
            float worst = 0.0f;
            for (std::size_t lag = 1u; lag <= kSuperframeSymbols / 2u; ++lag) {
                float sum = 0.0f;
                for (std::size_t i = 0u; i < kSuperframeSymbols; ++i) sum += seq[i] * seq[(i + lag) % kSuperframeSymbols];
                worst = std::max(worst, std::fabs(sum));
            }
            return worst;
        };
        float best = worst_echo(t.sync_sym_seq);
        std::array<float, kSuperframeSymbols> draw{};
        for (int n = 0; n < 200; ++n) {
            fill_balanced(draw, kSuperframeSymbols);
            const float echo = worst_echo(draw);
            if (echo < best) {
                best = echo;
                t.sync_sym_seq = draw;
            }
        }
    }
    return t;
}

inline void generate_payload_chips(const Key& key,
                                   uint32_t sym_pos,
                                   uint32_t bit_slot,
                                   std::size_t count,
                                   std::array<float, kMaxPairsPerBit>& out_chips) noexcept {
    const uint64_t word = keyed_word(key, 0x50415931u + bit_slot, sym_pos);
    for (std::size_t i = 0; i < count; ++i) {
        out_chips[i] = (((word >> i) & 1ULL) != 0ULL) ? 1.0f : -1.0f;
    }
}

// --- Reversible payload mixing (current layout) ---
inline constexpr uint64_t kMixMul = 0xD6E8FEB86659FD93ULL;
inline constexpr uint64_t inverse_mod_2_64(uint64_t a) noexcept {
    uint64_t x = a;  // correct to 3 bits; each step doubles that
    for (int i = 0; i < 6; ++i) x *= 2u - a * x;
    return x;
}
inline constexpr uint64_t scramble_payload(uint64_t v) noexcept {
    v ^= v >> 32u; v *= kMixMul;
    v ^= v >> 32u; v *= kMixMul;
    return v ^ (v >> 32u);
}
inline constexpr uint64_t unscramble_payload(uint64_t v) noexcept {
    constexpr uint64_t inv = inverse_mod_2_64(kMixMul);
    v ^= v >> 32u; v *= inv;
    v ^= v >> 32u; v *= inv;
    return v ^ (v >> 32u);
}
static_assert(unscramble_payload(scramble_payload(0x5709801234567890ULL)) == 0x5709801234567890ULL);

inline std::size_t select_fft_size(uint32_t sample_rate) noexcept {
    if (sample_rate >= 88200u) {
        return 4096u;
    }
    return 2048u;
}

inline void compute_band_bins(uint32_t sample_rate,
                              std::size_t fft_size,
                              float min_freq_hz,
                              float max_freq_hz,
                              std::size_t pairs,
                              std::size_t& bin_start,
                              std::size_t& num_pairs) noexcept {
    const double df = static_cast<double>(sample_rate) / static_cast<double>(fft_size);
    const std::size_t nyquist_bin = fft_size / 2u;
    const std::size_t needed_bins = pairs * kBinsPerPair;
    std::size_t b0 = static_cast<std::size_t>(std::max(1.0, std::floor(static_cast<double>(min_freq_hz) / df)));
    std::size_t b1 = static_cast<std::size_t>(std::ceil(static_cast<double>(max_freq_hz) / df));
    if (b1 > nyquist_bin - 2u) {
        b1 = nyquist_bin - 2u;
    }
    if (b0 + needed_bins <= nyquist_bin - 1u) {
        const std::size_t avail = (b1 > b0) ? (b1 - b0) : 0u;
        if (avail > needed_bins) {
            b0 += (avail - needed_bins) / 2u;
        }
        bin_start = b0;
        num_pairs = pairs;
    } else {
        bin_start = b0;
        num_pairs = (nyquist_bin > b0 + kBinsPerPair)
                        ? std::min(pairs, (nyquist_bin - 1u - b0) / kBinsPerPair)
                        : 0u;
    }
}

inline void encode_payload_to_coded_bits(uint64_t payload,
                                         uint8_t flags4,
                                         bool scrambled,
                                         std::array<float, kCodedBits>& coded_signs) noexcept {
    const uint16_t crc = payload_crc16(payload, flags4);
    if (scrambled) payload = scramble_payload(payload);
    std::array<uint8_t, 84> data_bits{};
    for (std::size_t i = 0; i < 64u; ++i) {
        data_bits[i] = static_cast<uint8_t>((payload >> i) & 1ULL);
    }
    for (std::size_t i = 0; i < 4u; ++i) {
        data_bits[64u + i] = static_cast<uint8_t>((flags4 >> i) & 1u);
    }
    for (std::size_t i = 0; i < 16u; ++i) {
        data_bits[68u + i] = static_cast<uint8_t>((crc >> i) & 1u);
    }

    for (std::size_t blk = 0; blk < kGolayBlocks; ++blk) {
        uint16_t word12 = 0u;
        for (std::size_t b = 0; b < 12u; ++b) {
            if (data_bits[blk * 12u + b] != 0u) {
                word12 = static_cast<uint16_t>(word12 | (1u << b));
            }
        }
        const uint32_t cw = golay24_encode(word12);
        for (std::size_t b = 0; b < 24u; ++b) {
            coded_signs[b * kGolayBlocks + blk] = (((cw >> b) & 1u) != 0u) ? 1.0f : -1.0f;
        }
    }
}

inline bool decode_coded_llrs_to_payload(const std::array<float, kCodedBits>& llr,
                                         bool scrambled,
                                         uint64_t& out_payload,
                                         uint8_t& out_flags4) noexcept {
    std::array<uint8_t, 84> data_bits{};
    std::array<float, 24> blk_llr{};
    for (std::size_t blk = 0; blk < kGolayBlocks; ++blk) {
        for (std::size_t b = 0; b < 24u; ++b) {
            blk_llr[b] = llr[b * kGolayBlocks + blk];
        }
        const uint16_t word12 = golay24_decode_soft(blk_llr.data());
        for (std::size_t b = 0; b < 12u; ++b) {
            data_bits[blk * 12u + b] = static_cast<uint8_t>((word12 >> b) & 1u);
        }
    }

    uint64_t payload = 0u;
    for (std::size_t i = 0; i < 64u; ++i) {
        if (data_bits[i] != 0u) {
            payload |= (1ULL << i);
        }
    }
    if (scrambled) payload = unscramble_payload(payload);
    uint8_t flags4 = 0u;
    for (std::size_t i = 0; i < 4u; ++i) {
        if (data_bits[64u + i] != 0u) {
            flags4 = static_cast<uint8_t>(flags4 | (1u << i));
        }
    }
    uint16_t rx_crc = 0u;
    for (std::size_t i = 0; i < 16u; ++i) {
        if (data_bits[68u + i] != 0u) {
            rx_crc = static_cast<uint16_t>(rx_crc | (1u << i));
        }
    }

    out_payload = payload;
    out_flags4  = flags4;
    return rx_crc == payload_crc16(payload, flags4);
}

inline uint64_t compute_metadata_sig_hash(const Key& key,
                                          uint16_t engine_version,
                                          uint64_t payload) noexcept {
    const uint64_t k1 = keyed_word(key, 0x4D455441u, static_cast<uint32_t>(engine_version));
    const uint64_t k2 = keyed_word(key, 0x5349474Eu, static_cast<uint32_t>(payload & 0xFFFFFFFFu));
    SplitMix64 mix(k1 ^ k2 ^ payload ^ (static_cast<uint64_t>(engine_version) << 48u));
    return mix.next_u64();
}

inline std::string to_hex_u16(uint16_t v) {
    std::ostringstream oss;
    oss << std::uppercase << std::hex << std::setfill('0') << std::setw(4) << v;
    return oss.str();
}

inline std::string to_hex_u32(uint32_t v) {
    std::ostringstream oss;
    oss << std::uppercase << std::hex << std::setfill('0') << std::setw(8) << v;
    return oss.str();
}

inline std::string to_hex_u64(uint64_t v) {
    std::ostringstream oss;
    oss << std::uppercase << std::hex << std::setfill('0') << std::setw(16) << v;
    return oss.str();
}

inline bool parse_hex_u64(const std::string& s, uint64_t& out) noexcept {
    if (s.empty() || s.size() > 16u) {
        return false;
    }
    uint64_t val = 0u;
    for (char c : s) {
        uint64_t nibble = 0u;
        if (c >= '0' && c <= '9') {
            nibble = static_cast<uint64_t>(c - '0');
        } else if (c >= 'A' && c <= 'F') {
            nibble = static_cast<uint64_t>(c - 'A' + 10);
        } else if (c >= 'a' && c <= 'f') {
            nibble = static_cast<uint64_t>(c - 'a' + 10);
        } else {
            return false;
        }
        val = (val << 4u) | nibble;
    }
    out = val;
    return true;
}

} // namespace detail

/// The payload and flags that embedding with `cfg` writes. Keep these to look the file up later
/// through VerifyConfig::known.
inline KnownMark known_mark(const EmbedConfig& cfg) noexcept {
    const bool use_ext = (cfg.sub_flags != kSubNone) || !cfg.singers.empty();
    uint64_t eff_payload = cfg.payload;
    if (use_ext) {
        uint16_t ver = cfg.engine_version;
        uint64_t id_part = cfg.payload & 0xFFFFULL;
        uint16_t pv = 0u;
        uint64_t pcid = 0u;
        if (!cfg.use_packed_version && unpack_payload(cfg.payload, pv, pcid)) {
            ver = pv;
            id_part = pcid & 0xFFFFULL;
        }
        eff_payload = pack_extended_payload(ver, cfg.sub_flags, cfg.singers, id_part);
    } else if (cfg.use_packed_version) {
        const uint64_t id_part = cfg.payload & 0x000000FFFFFFFFFFULL;
        eff_payload = pack_payload(cfg.engine_version, id_part);
    }

    const uint8_t flags4 = static_cast<uint8_t>(
        (static_cast<uint8_t>(cfg.origin) & 0x03u) |
        ((cfg.key.type == Key::Type::Default) ? 0u : 0x04u) |
        (use_ext ? kFlagExtendedPayload : 0u));
    return KnownMark{eff_payload, flags4};
}

// ============================================================================
// Reusable Zero-Allocation-Per-Call DSP Processor (Embedder & Verifier)
// ============================================================================

class Processor {
public:
    explicit Processor(uint32_t sample_rate = kDefaultSampleRate) {
        prepare(sample_rate);
    }

    void prepare(uint32_t sample_rate) {
        const std::size_t n = detail::select_fft_size(sample_rate);
        if (fft_size_ == n && sample_rate_ == sample_rate) {
            return;
        }
        sample_rate_ = sample_rate;
        layout_ready_ = false;
        fft_size_    = n;
        hop_size_    = n / 2u;
        fft_.init(n);

        // sqrt-Hann (sine) window: w_a[n] * w_s[n] = Hann[n], exact 50% COLA = 1.0
        window_.resize(n);
        constexpr double kPi = 3.1415926535897932384626433832795;
        for (std::size_t i = 0; i < n; ++i) {
            window_[i] = static_cast<float>(
                std::sin(kPi * (static_cast<double>(i) + 0.5) / static_cast<double>(n)));
        }

        fft_buf_.resize(n);
        delta_buf_.resize(n);
        pow_ch0_.resize(n / 2u + 1u);
        pow_ch1_.resize(n / 2u + 1u);
        prepare_masking();
    }

    // ------------------------------------------------------------------------
    // Embedder (Interleaved PCM)
    // ------------------------------------------------------------------------
    bool embed_interleaved(float* pcm,
                           std::size_t frame_count,
                           uint32_t sample_rate,
                           uint32_t channels,
                           const EmbedConfig& cfg = {}) {
        if (pcm == nullptr || frame_count == 0u || channels == 0u || sample_rate == 0u) {
            return false;
        }
        prepare(sample_rate);
        if (frame_count < fft_size_) {
            return false;
        }

        std::size_t bin_start = 0u;
        std::size_t num_pairs = 0u;
        use_layout(cfg.legacy_layout ? kLayoutV1 : kLayoutV2, cfg.key);
        detail::compute_band_bins(sample_rate, fft_size_,
                                  cfg.legacy_layout ? layout_.min_hz : cfg.min_freq_hz,
                                  cfg.legacy_layout ? layout_.max_hz : cfg.max_freq_hz,
                                  layout_.pairs, bin_start, num_pairs);
        if (num_pairs < layout_.pairs) {
            return false;
        }

        const KnownMark mark = known_mark(cfg);
        std::array<float, kCodedBits> coded_signs{};
        detail::encode_payload_to_coded_bits(mark.payload, mark.flags4, layout_.scrambled, coded_signs);

        const std::size_t num_hops = (frame_count - fft_size_) / hop_size_ + 1u;
        const float energy_floor = cfg.min_band_rms * cfg.min_band_rms *
                                   static_cast<float>(fft_size_) * static_cast<float>(fft_size_) * 0.125f;
        const float strength = std::clamp(cfg.strength, 0.0f, 0.25f);
        if (strength <= 0.0f) {
            return true;
        }

        for (uint32_t ch = 0; ch < channels; ch += 2u) {
            const bool has_second = (ch + 1u < channels);

            for (std::size_t h = 0; h < num_hops; ++h) {
                const std::size_t start = h * hop_size_;
                const std::size_t sym_pos = (h % kSuperframeHops) / kHopsPerSymbol;

                if (has_second) {
                    const float* src = pcm + start * static_cast<std::size_t>(channels);
                    if (layout_.masked) {
                        attack_limit_[0] = attack_limit(src + ch, channels);
                        attack_limit_[1] = attack_limit(src + ch + 1u, channels);
                    }
                    for (std::size_t i = 0; i < fft_size_; ++i) {
                        const float w = window_[i];
                        const std::size_t base = i * static_cast<std::size_t>(channels);
                        fft_buf_[i] = {src[base + ch] * w, src[base + ch + 1u] * w};
                    }
                } else {
                    const float* src = pcm + start * static_cast<std::size_t>(channels);
                    if (layout_.masked) attack_limit_[0] = attack_limit(src + ch, channels);
                    for (std::size_t i = 0; i < fft_size_; ++i) {
                        const float w = window_[i];
                        fft_buf_[i] = {src[i * static_cast<std::size_t>(channels) + ch] * w, 0.0f};
                    }
                }

                fft_.forward(fft_buf_.data());

                std::array<float, kMaxPairs> pair_signs{};
                build_symbol_pair_signs(sym_pos, coded_signs, pair_signs);

                const bool active = synthesize_residual_spectrum(
                    bin_start, pair_signs, strength, energy_floor, has_second);

                if (!active) {
                    continue;
                }

                fft_.inverse(delta_buf_.data());

                if (has_second) {
                    float* dst = pcm + start * static_cast<std::size_t>(channels);
                    for (std::size_t i = 0; i < fft_size_; ++i) {
                        const float w = window_[i];
                        const std::size_t base = i * static_cast<std::size_t>(channels);
                        dst[base + ch]      += delta_buf_[i].re * w;
                        dst[base + ch + 1u] += delta_buf_[i].im * w;
                    }
                } else {
                    float* dst = pcm + start * static_cast<std::size_t>(channels);
                    for (std::size_t i = 0; i < fft_size_; ++i) {
                        const float w = window_[i];
                        dst[i * static_cast<std::size_t>(channels) + ch] += delta_buf_[i].re * w;
                    }
                }
            }
        }
        return true;
    }

    // ------------------------------------------------------------------------
    // Embedder (Planar PCM)
    // ------------------------------------------------------------------------
    bool embed_planar(float* const* channel_ptrs,
                      std::size_t frame_count,
                      uint32_t sample_rate,
                      uint32_t channels,
                      const EmbedConfig& cfg = {}) {
        if (channel_ptrs == nullptr || frame_count == 0u || channels == 0u || sample_rate == 0u) {
            return false;
        }
        for (uint32_t ch = 0; ch < channels; ++ch) {
            if (channel_ptrs[ch] == nullptr) {
                return false;
            }
        }
        prepare(sample_rate);
        if (frame_count < fft_size_) {
            return false;
        }

        std::size_t bin_start = 0u;
        std::size_t num_pairs = 0u;
        use_layout(cfg.legacy_layout ? kLayoutV1 : kLayoutV2, cfg.key);
        detail::compute_band_bins(sample_rate, fft_size_,
                                  cfg.legacy_layout ? layout_.min_hz : cfg.min_freq_hz,
                                  cfg.legacy_layout ? layout_.max_hz : cfg.max_freq_hz,
                                  layout_.pairs, bin_start, num_pairs);
        if (num_pairs < layout_.pairs) {
            return false;
        }

        const KnownMark mark = known_mark(cfg);
        std::array<float, kCodedBits> coded_signs{};
        detail::encode_payload_to_coded_bits(mark.payload, mark.flags4, layout_.scrambled, coded_signs);

        const std::size_t num_hops = (frame_count - fft_size_) / hop_size_ + 1u;
        const float energy_floor = cfg.min_band_rms * cfg.min_band_rms *
                                   static_cast<float>(fft_size_) * static_cast<float>(fft_size_) * 0.125f;
        const float strength = std::clamp(cfg.strength, 0.0f, 0.25f);
        if (strength <= 0.0f) {
            return true;
        }

        for (uint32_t ch = 0; ch < channels; ch += 2u) {
            const bool has_second = (ch + 1u < channels);
            float* c0 = channel_ptrs[ch];
            float* c1 = has_second ? channel_ptrs[ch + 1u] : nullptr;

            for (std::size_t h = 0; h < num_hops; ++h) {
                const std::size_t start = h * hop_size_;
                const std::size_t sym_pos = (h % kSuperframeHops) / kHopsPerSymbol;

                if (layout_.masked) {
                    attack_limit_[0] = attack_limit(c0 + start, 1u);
                    if (has_second) attack_limit_[1] = attack_limit(c1 + start, 1u);
                }
                if (has_second) {
                    for (std::size_t i = 0; i < fft_size_; ++i) {
                        const float w = window_[i];
                        fft_buf_[i] = {c0[start + i] * w, c1[start + i] * w};
                    }
                } else {
                    for (std::size_t i = 0; i < fft_size_; ++i) {
                        fft_buf_[i] = {c0[start + i] * window_[i], 0.0f};
                    }
                }

                fft_.forward(fft_buf_.data());

                std::array<float, kMaxPairs> pair_signs{};
                build_symbol_pair_signs(sym_pos, coded_signs, pair_signs);

                const bool active = synthesize_residual_spectrum(
                    bin_start, pair_signs, strength, energy_floor, has_second);

                if (!active) {
                    continue;
                }

                fft_.inverse(delta_buf_.data());

                if (has_second) {
                    for (std::size_t i = 0; i < fft_size_; ++i) {
                        const float w = window_[i];
                        c0[start + i] += delta_buf_[i].re * w;
                        c1[start + i] += delta_buf_[i].im * w;
                    }
                } else {
                    for (std::size_t i = 0; i < fft_size_; ++i) {
                        c0[start + i] += delta_buf_[i].re * window_[i];
                    }
                }
            }
        }
        return true;
    }

    // ------------------------------------------------------------------------
    // Blind DSP Verifier (Interleaved PCM)
    // ------------------------------------------------------------------------
    VerifyResult verify_dsp_interleaved(const float* pcm,
                                        std::size_t frame_count,
                                        uint32_t sample_rate,
                                        uint32_t channels,
                                        const VerifyConfig& cfg = {}) {
        return verify_dsp_with_sr_fallback(pcm, nullptr, frame_count, sample_rate, channels, cfg);
    }

    // ------------------------------------------------------------------------
    // Blind DSP Verifier (Planar PCM)
    // ------------------------------------------------------------------------
    VerifyResult verify_dsp_planar(const float* const* channel_ptrs,
                                   std::size_t frame_count,
                                   uint32_t sample_rate,
                                   uint32_t channels,
                                   const VerifyConfig& cfg = {}) {
        return verify_dsp_with_sr_fallback(nullptr, channel_ptrs, frame_count, sample_rate, channels, cfg);
    }

private:
    static float catmull_rom(float y0, float y1, float y2, float y3, float t) noexcept {
        const float t2 = t * t;
        const float t3 = t2 * t;
        return 0.5f * ((2.0f * y1) +
                       (-y0 + y2) * t +
                       (2.0f * y0 - 5.0f * y1 + 4.0f * y2 - y3) * t2 +
                       (-y0 + 3.0f * y1 - 3.0f * y2 + y3) * t3);
    }

    // Tries the file as it is, then at the other common sample rate, for both layouts, then (if asked) other speeds.
    VerifyResult verify_dsp_with_sr_fallback(const float* interleaved,
                                             const float* const* planar,
                                             std::size_t frame_count,
                                             uint32_t sample_rate,
                                             uint32_t channels,
                                             const VerifyConfig& cfg) {
        if (frame_count < 4u || channels == 0u || sample_rate == 0u ||
            (interleaved == nullptr && planar == nullptr)) {
            return VerifyResult{};
        }
        prepare_known(cfg.known);

        std::array<uint32_t, 3> rates{sample_rate, 0u, 0u};
        std::size_t rate_count = 1u;
        if (cfg.check_alternate_sample_rates) {
            if (sample_rate == 48000u) {
                rates[rate_count++] = 44100u;
            } else if (sample_rate == 44100u) {
                rates[rate_count++] = 48000u;
            } else if (sample_rate == 96000u) {
                rates[rate_count++] = 48000u;
                rates[rate_count++] = 44100u;
            } else if (sample_rate == 88200u) {
                rates[rate_count++] = 44100u;
                rates[rate_count++] = 48000u;
            }
        }

        const bool use_stereo = (channels >= 2u);
        VerifyResult best{};
        for (std::size_t r = 0u; r < rate_count; ++r) {
            const float* rs_ptrs[2] = {nullptr, nullptr};
            std::size_t frames = frame_count;
            if (r > 0u) {
                frames = resample_for_rate(interleaved, planar, frame_count, sample_rate, rates[r], channels);
                if (frames < 2048u) continue;
                rs_ptrs[0] = rs_ch0_.data();
                rs_ptrs[1] = use_stereo ? rs_ch1_.data() : nullptr;
            }
            for (const Layout* lay : {&kLayoutV2, &kLayoutV1}) {
                const VerifyResult res = (r == 0u)
                    ? verify_dsp_impl(interleaved, planar, frames, sample_rate, channels, cfg, *lay, 1.0, false)
                    : verify_dsp_impl(nullptr, rs_ptrs, frames, rates[r], use_stereo ? 2u : 1u, cfg, *lay, 1.0, false);
                if (res.payload_valid) return res;
                if ((res.detected && !best.detected) ||
                    (res.detected == best.detected && res.confidence_sigma > best.confidence_sigma)) {
                    best = res;
                }
            }
        }
        if (cfg.speed_search != SpeedSearch::Off) {
            const VerifyResult res = search_speed(interleaved, planar, frame_count, sample_rate, channels, cfg,
                                                  rates.data(), rate_count);
            if (res.payload_valid) return res;
            best.match_score  = std::max(best.match_score, res.match_score);
            best.id_ambiguous = best.id_ambiguous || res.id_ambiguous;
        }
        return best;
    }

    std::size_t resample_for_rate(const float* interleaved, const float* const* planar, std::size_t frame_count,
                                  uint32_t from, uint32_t to, uint32_t channels) {
        const bool use_stereo = (channels >= 2u);
        const double ratio = static_cast<double>(from) / static_cast<double>(to);
        const std::size_t out_frames = static_cast<std::size_t>(static_cast<double>(frame_count) / ratio);
        rs_ch0_.resize(out_frames);
        if (use_stereo) rs_ch1_.resize(out_frames);

        const std::size_t last = frame_count - 1u;
        const std::size_t ch_stride = static_cast<std::size_t>(channels);
        for (std::size_t i = 0u; i < out_frames; ++i) {
            const double pos = static_cast<double>(i) * ratio;
            const std::size_t idx = std::min(static_cast<std::size_t>(pos), last);
            const float frac = static_cast<float>(pos - static_cast<double>(idx));
            const std::size_t i0 = (idx > 0u) ? (idx - 1u) : 0u;
            const std::size_t i2 = std::min(idx + 1u, last);
            const std::size_t i3 = std::min(idx + 2u, last);
            auto at = [&](std::size_t n, std::size_t c) {
                return interleaved != nullptr ? interleaved[n * ch_stride + c] : planar[c][n];
            };
            rs_ch0_[i] = catmull_rom(at(i0, 0u), at(idx, 0u), at(i2, 0u), at(i3, 0u), frac);
            if (use_stereo) rs_ch1_[i] = catmull_rom(at(i0, 1u), at(idx, 1u), at(i2, 1u), at(i3, 1u), frac);
        }
        return out_frames;
    }

    // ------------------------------------------------------------------------
    // Naming a mark: decode it, or match it against VerifyConfig::known
    // ------------------------------------------------------------------------
    using Code = std::array<uint8_t, kCodedBits / 8u>;  // the coded bits of one mark, packed
    using Llrs = std::array<float, kCodedBits>;

    void prepare_known(const std::vector<KnownMark>& known) {
        for (std::size_t v = 0u; v < 2u; ++v) {
            known_codes_[v].resize(known.size());
            for (std::size_t i = 0u; i < known.size(); ++i) {
                Llrs signs{};
                detail::encode_payload_to_coded_bits(known[i].payload, known[i].flags4, v == 1u, signs);
                Code code{};
                for (std::size_t b = 0u; b < kCodedBits; ++b) {
                    if (signs[b] > 0.0f) code[b / 8u] = static_cast<uint8_t>(code[b / 8u] | (1u << (b % 8u)));
                }
                known_codes_[v][i] = code;
            }
        }
    }

    struct KnownScore {
        std::size_t index = 0u;
        float best   = -1e9f;
        float second = -1e9f;
    };

    // Correlates soft bits with every known mark. The scores of unrelated marks are spread like unit normal noise.
    KnownScore score_known(const Llrs& llr) const {
        KnownScore out;
        const auto& codes = known_codes_[layout_.scrambled ? 1u : 0u];
        std::array<std::array<float, 256>, kCodedBits / 8u> table{};
        float total = 0.0f, energy = 1e-12f;
        for (std::size_t b = 0u; b < kCodedBits; ++b) {
            total  += llr[b];
            energy += llr[b] * llr[b];
        }
        for (std::size_t n = 0u; n < table.size(); ++n) {
            for (std::size_t v = 1u; v < 256u; ++v) {
                std::size_t low = 0u;
                while (((v >> low) & 1u) == 0u) ++low;
                table[n][v] = table[n][v & (v - 1u)] + llr[n * 8u + low];
            }
        }
        const float scale = 1.0f / std::sqrt(energy);
        for (std::size_t i = 0u; i < codes.size(); ++i) {
            float sum = 0.0f;
            for (std::size_t n = 0u; n < table.size(); ++n) sum += table[n][codes[i][n]];
            const float z = (2.0f * sum - total) * scale;
            if (z > out.best) {
                out.second = out.best;
                out.best   = z;
                out.index  = i;
            } else if (z > out.second) {
                out.second = z;
            }
        }
        return out;
    }

    // Takes an identified mark out of the soft bits, so that a second one written over it can be read.
    void remove_mark(Llrs& llr, const KnownMark& mark) const {
        Llrs signs{};
        detail::encode_payload_to_coded_bits(mark.payload, mark.flags4, layout_.scrambled, signs);
        float dot = 0.0f;
        for (std::size_t b = 0u; b < kCodedBits; ++b) dot += llr[b] * signs[b];
        dot /= static_cast<float>(kCodedBits);
        for (std::size_t b = 0u; b < kCodedBits; ++b) llr[b] -= dot * signs[b];
    }

    void name_marks(std::array<Llrs, 3>& llrs, const VerifyConfig& cfg, VerifyResult& res) const {
        constexpr std::size_t kMostMarks = 4u;
        auto add = [&](const KnownMark& m) {
            for (const auto& have : res.marks) {
                if (have.payload == m.payload && have.flags4 == m.flags4) return false;
            }
            res.marks.push_back(m);
            for (auto& llr : llrs) remove_mark(llr, m);
            return true;
        };
        while (res.marks.size() < kMostMarks) {
            bool found = false;
            for (auto& llr : llrs) {
                KnownMark m;
                uint16_t version = 0u;
                uint64_t id = 0u;
                if (detail::decode_coded_llrs_to_payload(llr, layout_.scrambled, m.payload, m.flags4) &&
                    unpack_payload(m.payload, version, id) && add(m)) {
                    found = true;
                    break;
                }
            }
            if (found) continue;
            if (cfg.known.empty()) return;

            KnownScore top;
            std::size_t from = 0u;
            for (std::size_t c = 0u; c < llrs.size(); ++c) {
                const KnownScore k = score_known(llrs[c]);
                if (k.best > top.best) {
                    top  = k;
                    from = c;
                }
            }
            if (res.marks.empty()) res.match_score = std::max(res.match_score, top.best);
            if (top.best < cfg.match_threshold) return;
            if (top.best - top.second < 1.0f) {
                // Either two marks are present, or two known marks are too alike to tell apart.
                Llrs rest = llrs[from];
                remove_mark(rest, cfg.known[top.index]);
                if (score_known(rest).best < cfg.match_threshold) {
                    if (res.marks.empty()) res.id_ambiguous = true;
                    return;
                }
            }
            if (!add(cfg.known[top.index])) return;
        }
    }

    static void report_mark(const KnownMark& mark, VerifyResult& res) {
        res.payload_valid = true;
        res.payload       = mark.payload;
        res.origin        = origin_from_flags(mark.flags4);
        uint16_t ver = 0u;
        uint64_t cid = 0u;
        if (!unpack_payload(mark.payload, ver, cid)) return;
        res.engine_version = ver;
        if ((mark.flags4 & kFlagExtendedPayload) != 0u) {
            uint16_t off_mask = 0u;
            unpack_extended_low40(cid, res.sub_flags, res.vocal_gen_mask, res.has_custom_singer, off_mask,
                                  res.creator_track_id);
            populate_singers_from_dsp_masks(off_mask, res.vocal_gen_mask, res.has_custom_singer, res.singers);
        } else {
            res.creator_track_id = cid;
        }
    }

    // ------------------------------------------------------------------------
    // Speed search: one fine STFT per part, scored for the sync pattern at every speed; the best few are then
    // resampled back to normal and read properly. Only a named mark counts: with this many tries the sync score
    // alone gets high by chance.
    // ------------------------------------------------------------------------
    struct SpeedTry {
        double score = 0.0, speed = 1.0, pitch = 1.0;
        bool   linked = true;   // speed and pitch move together (plain resampling)
    };

    VerifyResult search_speed(const float* interleaved, const float* const* planar, std::size_t frame_count,
                              uint32_t sample_rate, uint32_t channels, const VerifyConfig& cfg,
                              const uint32_t* rates, std::size_t rate_count) {
        VerifyResult none{};
        const bool stereo = channels >= 2u;
        const std::size_t len = std::min(frame_count, static_cast<std::size_t>(sample_rate) * 15u);
        prepare(sample_rate);
        if (len < fft_size_ * 8u) return none;
        const std::size_t parts = std::max<std::size_t>(1u, std::min(std::max<std::size_t>(1u, cfg.search_segments), frame_count / len));
        std::vector<float> part0(len), part1(stereo ? len : 0u);
        for (std::size_t n = 0u; n < parts; ++n) {
            const std::size_t start = static_cast<std::size_t>(
                (static_cast<double>(n) + 0.5) / static_cast<double>(parts) * static_cast<double>(frame_count - len));
            for (std::size_t i = 0u; i < len; ++i) {
                part0[i] = interleaved != nullptr ? interleaved[(start + i) * channels] : planar[0][start + i];
                if (stereo) part1[i] = interleaved != nullptr ? interleaved[(start + i) * channels + 1u] : planar[1][start + i];
            }
            prepare(sample_rate);
            const std::size_t file_fft = fft_size_;
            scan_spectrum(part0, part1);
            for (std::size_t r = 0u; r < rate_count; ++r) {
                for (const Layout* lay : {&kLayoutV2, &kLayoutV1}) {
                    use_layout(*lay, cfg.key);
                    for (const SpeedTry& t : best_speeds(cfg, sample_rate, file_fft, rates[r], len)) {
                        const double step = static_cast<double>(sample_rate) / (static_cast<double>(rates[r]) * t.pitch);
                        resample_sinc(part0, step, rs_ch0_);
                        if (stereo) resample_sinc(part1, step, rs_ch1_);
                        const float* ptrs[2] = {rs_ch0_.data(), stereo ? rs_ch1_.data() : nullptr};
                        VerifyResult res = verify_dsp_impl(nullptr, ptrs, rs_ch0_.size(), rates[r], stereo ? 2u : 1u,
                                                           cfg, *lay, t.pitch / t.speed, true);
                        if (res.payload_valid) {
                            res.speed = static_cast<float>(t.speed);
                            res.pitch = static_cast<float>(t.pitch);
                            return res;
                        }
                        none.match_score  = std::max(none.match_score, res.match_score);
                        none.id_ambiguous = none.id_ambiguous || res.id_ambiguous;
                    }
                }
            }
        }
        return none;
    }

    // Running sums of power over frequency, so that any fractional band can be read at once.
    void scan_spectrum(const std::vector<float>& c0, const std::vector<float>& c1) {
        const std::size_t hop = fft_size_ / 8u;
        scan_stride_ = fft_size_ / 2u + 2u;
        scan_frames_ = (c0.size() - fft_size_) / hop + 1u;
        scan_channels_ = c1.empty() ? 1u : 2u;
        for (std::size_t c = 0u; c < scan_channels_; ++c) scan_[c].assign(scan_frames_ * scan_stride_, 0.0);
        for (std::size_t h = 0u; h < scan_frames_; ++h) {
            for (std::size_t i = 0u; i < fft_size_; ++i) {
                fft_buf_[i] = {c0[h * hop + i] * window_[i], c1.empty() ? 0.0f : c1[h * hop + i] * window_[i]};
            }
            fft_.forward(fft_buf_.data());
            double* row0 = scan_[0].data() + h * scan_stride_;
            double* row1 = c1.empty() ? nullptr : scan_[1].data() + h * scan_stride_;
            for (std::size_t k = 0u; k <= fft_size_ / 2u; ++k) {
                const detail::Complex zp = fft_buf_[k];
                const detail::Complex zm = fft_buf_[(fft_size_ - k) % fft_size_];
                const double r0 = 0.5 * (zp.re + zm.re), i0 = 0.5 * (zp.im - zm.im);
                row0[k + 1u] = row0[k] + r0 * r0 + i0 * i0;
                if (row1 != nullptr) {
                    const double r1 = 0.5 * (zp.im + zm.im), i1 = 0.5 * (zm.re - zp.re);
                    row1[k + 1u] = row1[k] + r1 * r1 + i1 * i1;
                }
            }
        }
    }

    // How clearly the sync pattern shows if the part plays `speed` times faster and `pitch` times higher.
    // `hop`: samples between symbols' hops at normal speed. `bin0`, `bin_scale`: the layout's bins in this file's bins.
    double sync_score(double speed, double pitch, double hop, double bin0, double bin_scale) {
        const std::size_t pairs = layout_.sync_pairs;
        const double step = hop / speed / (static_cast<double>(scan_stride_ - 2u) / 4.0);
        const std::size_t n = static_cast<std::size_t>(static_cast<double>(scan_frames_ - 1u) / step) + 1u;
        if (n < 40u) return 0.0;
        std::array<std::array<std::size_t, 3>, kMaxSyncPairs> at{};
        std::array<std::array<float, 3>, kMaxSyncPairs> frac{};
        const double top = static_cast<double>(scan_stride_) - 2.0;
        for (std::size_t i = 0u; i < pairs; ++i) {
            for (std::size_t e = 0u; e < 3u; ++e) {
                const double edge = bin0 + static_cast<double>(tables_.sync_pair_idx[i] * kBinsPerPair + e * kBinsPerSubband) - 0.5;
                const double q = std::min(edge * bin_scale * pitch + 0.5, top);
                at[i][e]   = static_cast<std::size_t>(q);
                frac[i][e] = static_cast<float>(q - static_cast<double>(at[i][e]));
            }
        }
        try_y_.resize(n * pairs);
        try_d_.resize(n);
        try_sum_.assign(n, 0.0f);
        for (std::size_t h = 0u; h < n; ++h) {
            const std::size_t f = std::min(scan_frames_ - 1u, static_cast<std::size_t>(static_cast<double>(h) * step + 0.5));
            for (std::size_t i = 0u; i < pairs; ++i) {
                float v = 0.0f;
                for (std::size_t c = 0u; c < scan_channels_; ++c) {
                    const double* row = scan_[c].data() + f * scan_stride_;
                    std::array<double, 3> a{};
                    for (std::size_t e = 0u; e < 3u; ++e) {
                        const double lo = row[at[i][e]];
                        a[e] = lo + (row[at[i][e] + 1u] - lo) * static_cast<double>(frac[i][e]);
                    }
                    v += std::clamp(0.5f * std::log(static_cast<float>((a[1] - a[0] + 1e-9) / (a[2] - a[1] + 1e-9))), -4.0f, 4.0f);
                }
                try_y_[h * pairs + i] = v / static_cast<float>(scan_channels_);
            }
        }
        for (std::size_t i = 0u; i < pairs; ++i) {
            float sum = 0.0f, sq = 0.0f;
            std::size_t lo = 0u, hi = 0u;   // running window [lo, hi)
            for (std::size_t h = 0u; h < n; ++h) {
                while (hi < std::min(n, h + 7u)) sum += try_y_[hi++ * pairs + i];
                while (lo + 6u < h) sum -= try_y_[lo++ * pairs + i];
                const float d = try_y_[h * pairs + i] - sum / static_cast<float>(hi - lo);
                try_d_[h] = d;
                sq += d * d;
            }
            const float scale = 1.0f / (std::sqrt(sq / static_cast<float>(n)) + 0.12f);
            for (std::size_t h = 0u; h < n; ++h) try_sum_[h] += std::tanh(try_d_[h] * scale) * tables_.sync_base[i];
        }
        std::array<double, kSuperframeHops> fold{}, corr{};
        for (std::size_t h = 0u; h < n; ++h) fold[h % kSuperframeHops] += static_cast<double>(try_sum_[h]);
        for (std::size_t off = 0u; off < kSuperframeHops; ++off) {
            for (std::size_t h = 0u; h < kSuperframeHops; ++h) {
                corr[off] += fold[h] * static_cast<double>(
                    tables_.sync_sym_seq[((h + kSuperframeHops - off) % kSuperframeHops) / kHopsPerSymbol]);
            }
        }
        return peak_sigma(corr, static_cast<std::size_t>(std::max_element(corr.begin(), corr.end()) - corr.begin()),
                          kSuperframeHops);
    }

    // Height of corr[peak] over the rest, in standard deviations. The lobes of `peak` and `also_skip` are left out.
    static double peak_sigma(const std::array<double, kSuperframeHops>& corr, std::size_t peak, std::size_t also_skip) {
        double sum = 0.0, sq = 0.0;
        std::size_t count = 0u;
        for (std::size_t off = 0u; off < kSuperframeHops; ++off) {
            if (in_lobe(off, peak) || (also_skip < kSuperframeHops && in_lobe(off, also_skip))) continue;
            sum += corr[off];
            sq  += corr[off] * corr[off];
            ++count;
        }
        const double mean = sum / static_cast<double>(count);
        return (corr[peak] - mean) / std::sqrt(std::max(1e-18, sq / static_cast<double>(count) - mean * mean));
    }

    static bool in_lobe(std::size_t off, std::size_t peak) noexcept {
        const std::size_t d = (off + kSuperframeHops - peak) % kSuperframeHops;
        return std::min(d, kSuperframeHops - d) <= 2u;
    }

    std::vector<SpeedTry> best_speeds(const VerifyConfig& cfg, uint32_t file_rate, std::size_t file_fft,
                                      uint32_t mark_rate, std::size_t len) {
        const std::size_t mark_fft = detail::select_fft_size(mark_rate);
        std::size_t bin0 = 0u, num_pairs = 0u;
        detail::compute_band_bins(mark_rate, mark_fft, layout_.masked ? cfg.min_freq_hz : layout_.min_hz,
                                  layout_.masked ? cfg.max_freq_hz : layout_.max_hz, layout_.pairs, bin0, num_pairs);
        if (num_pairs < layout_.pairs) return {};
        const double hop   = static_cast<double>(mark_fft / 2u) * file_rate / mark_rate;
        const double scale = (static_cast<double>(mark_rate) / static_cast<double>(mark_fft)) /
                             (static_cast<double>(file_rate) / static_cast<double>(file_fft));
        auto score = [&](double speed, double pitch) {
            return sync_score(speed, pitch, hop, static_cast<double>(bin0), scale);
        };
        const double lo = std::log(std::clamp(static_cast<double>(cfg.min_speed), 0.4, 1.0));
        const double hi = std::log(std::clamp(static_cast<double>(cfg.max_speed), 1.0, 2.5));
        const double fine = std::max(0.0005, 0.6 * hop / static_cast<double>(len));  // drifts half a hop over the part

        std::vector<SpeedTry> all;
        auto add = [&](double speed, double pitch, bool linked) {
            all.push_back(SpeedTry{score(speed, pitch), speed, pitch, linked});
        };
        for (double q = lo; q <= hi; q += fine) add(std::exp(q), std::exp(q), true);
        for (double q = lo; q <= hi; q += fine) add(std::exp(q), 1.0, false);
        for (double q = lo; q <= hi; q += 0.004) add(1.0, std::exp(q), false);
        if (cfg.speed_search == SpeedSearch::Deep) {
            for (double q = -0.105; q <= 0.105; q += fine * 1.25) {
                for (double u = -0.105; u <= 0.105; u += 0.005) add(std::exp(q), std::exp(u), false);
            }
        }
        std::sort(all.begin(), all.end(), [](const SpeedTry& a, const SpeedTry& b) { return a.score > b.score; });

        std::vector<SpeedTry> top;
        for (const SpeedTry& t : all) {
            const bool repeat = std::any_of(top.begin(), top.end(), [&](const SpeedTry& o) {
                return std::fabs(o.speed / t.speed - 1.0) < 3.0 * fine && std::fabs(o.pitch / t.pitch - 1.0) < 0.006;
            });
            if (!repeat) top.push_back(t);
            if (top.size() == 5u) break;
        }
        for (SpeedTry& t : top) {
            const SpeedTry base = t;
            for (int d = -4; d <= 4; ++d) {
                for (int e = -1; e <= 1; ++e) {
                    if (base.linked && e != 0) continue;
                    const double m  = 1.0 + d * fine * 0.25;
                    const double sp = base.speed * m;
                    const double pi = base.pitch * (base.linked ? m : 1.0 + e * 0.002);
                    const double z  = score(sp, pi);
                    if (z > t.score) t = SpeedTry{z, sp, pi, base.linked};
                }
            }
        }
        return top;
    }

    // Windowed-sinc resampling: out[i] = in(i * step).
    static void resample_sinc(const std::vector<float>& in, double step, std::vector<float>& out) {
        constexpr int kHalf = 12, kPhases = 512;
        const double cut = std::min(1.0, 1.0 / step) * (step > 1.0 ? 0.97 : 1.0);
        std::vector<float> kernel(static_cast<std::size_t>(kHalf * 2 * (kPhases + 1)));
        constexpr double kPi = 3.1415926535897932384626433832795;
        for (int p = 0; p <= kPhases; ++p) {
            for (int k = 0; k < 2 * kHalf; ++k) {
                const double d = static_cast<double>(p) / kPhases + kHalf - 1 - k;
                const double v = kPi * d;
                const double sinc = std::fabs(v) < 1e-9 ? cut : std::sin(v * cut) / v;
                kernel[static_cast<std::size_t>(p * 2 * kHalf + k)] =
                    static_cast<float>(sinc * (0.5 + 0.5 * std::cos(std::min(1.0, std::fabs(d) / kHalf) * kPi)));
            }
        }
        out.resize(static_cast<std::size_t>(static_cast<double>(in.size() - 1u) / step));
        const long size = static_cast<long>(in.size());
        for (std::size_t i = 0u; i < out.size(); ++i) {
            const double pos = static_cast<double>(i) * step;
            const long base = static_cast<long>(pos);
            const int phase = static_cast<int>((pos - static_cast<double>(base)) * kPhases + 0.5);
            const float* w = kernel.data() + phase * 2 * kHalf;
            float sum = 0.0f;
            for (int k = 0; k < 2 * kHalf; ++k) {
                const long n = base - kHalf + 1 + k;
                if (n >= 0 && n < size) sum += in[static_cast<std::size_t>(n)] * w[k];
            }
            out[i] = sum;
        }
    }

    void use_layout(const Layout& lay, const Key& key) noexcept {
        const bool same_key = layout_ready_ && key.type == key_.type && key.key64 == key_.key64 && key.key32 == key_.key32;
        if (same_key && lay.pairs == layout_.pairs) return;
        layout_ = lay;
        key_    = key;
        tables_ = detail::make_spread_tables(lay, key);
        for (std::size_t sym = 0; sym < kSuperframeSymbols; ++sym) {
            for (std::size_t slot = 0; slot < kPayloadBitsPerSym; ++slot) {
                detail::generate_payload_chips(key, static_cast<uint32_t>(sym), static_cast<uint32_t>(slot),
                                               lay.pairs_per_bit, pay_chips_[sym][slot]);
            }
        }
        layout_ready_ = true;
    }

    void build_symbol_pair_signs(std::size_t sym_pos,
                                 const std::array<float, kCodedBits>& coded_signs,
                                 std::array<float, kMaxPairs>& pair_signs) const noexcept {
        const float sync_pol = tables_.sync_sym_seq[sym_pos];
        for (std::size_t i = 0; i < layout_.sync_pairs; ++i) {
            pair_signs[tables_.sync_pair_idx[i]] = tables_.sync_base[i] * sync_pol;
        }
        for (std::size_t slot = 0; slot < kPayloadBitsPerSym; ++slot) {
            const float bit_sign = coded_signs[sym_pos * kPayloadBitsPerSym + slot];
            for (std::size_t i = 0; i < layout_.pairs_per_bit; ++i) {
                pair_signs[tables_.pay_pair_idx[slot][i]] = pay_chips_[sym_pos][slot][i] * bit_sign;
            }
        }
    }

    // --- Masking estimate: how much a sub-band pair can change before the change stands out ---

    static constexpr float kMaskOffset  = 0.501f;  // -6 dB: keep the change this far below the estimated threshold
    static constexpr float kMaxGain     = 0.30f;
    static constexpr float kPreEcho     = 0.10f;   // -10 dB: the most the mark may add ahead of an attack
    static constexpr std::size_t kAttackBlocks = 16u;

    // Half-Bark bands and the spread of masking between them.
    void prepare_masking() {
        const std::size_t half = fft_size_ / 2u;
        band_of_.resize(half + 1u);
        for (std::size_t k = 0; k <= half; ++k) {
            const double f = static_cast<double>(k) * sample_rate_ / static_cast<double>(fft_size_);
            const double bark = 13.0 * std::atan(0.00076 * f) + 3.5 * std::atan((f / 7500.0) * (f / 7500.0));
            band_of_[k] = static_cast<uint16_t>(bark * 2.0);
        }
        bands_ = static_cast<std::size_t>(band_of_[half]) + 1u;
        band_size_.assign(bands_, 0.0f);
        for (std::size_t k = 0; k <= half; ++k) band_size_[band_of_[k]] += 1.0f;
        spread_.resize(bands_ * bands_);
        for (std::size_t i = 0; i < bands_; ++i) {
            for (std::size_t j = 0; j < bands_; ++j) {
                const double d = 0.5 * (static_cast<double>(i) - static_cast<double>(j)) + 0.474;
                spread_[i * bands_ + j] = static_cast<float>(
                    std::pow(10.0, (15.81 + 7.5 * d - 17.5 * std::sqrt(1.0 + d * d)) / 10.0));
            }
        }
        band_energy_.resize(bands_);
        band_log_.resize(bands_);
    }

    // Threshold per bin and band. Tonal bands mask less than noisy ones.
    void masking_threshold(const std::vector<float>& power, std::vector<float>& threshold) {
        std::fill(band_energy_.begin(), band_energy_.end(), 0.0f);
        std::fill(band_log_.begin(), band_log_.end(), 0.0f);
        for (std::size_t k = 0; k <= fft_size_ / 2u; ++k) {
            band_energy_[band_of_[k]] += power[k];
            band_log_[band_of_[k]]    += std::log(power[k] + 1e-12f);
        }
        threshold.assign(bands_, 0.0f);
        for (std::size_t i = 0; i < bands_; ++i) {
            if (band_size_[i] == 0.0f) continue;
            const float mean     = band_energy_[i] / band_size_[i];
            const float flatness = 10.0f * std::log10(std::exp(band_log_[i] / band_size_[i]) / (mean + 1e-12f) + 1e-12f);
            const float tonal    = std::clamp(flatness / -25.0f, 0.0f, 1.0f);
            const float offset   = tonal * (14.5f + 0.5f * static_cast<float>(i)) + (1.0f - tonal) * 5.5f;
            float e = 0.0f;
            for (std::size_t j = 0; j < bands_; ++j) e += band_energy_[j] * spread_[i * bands_ + j];
            threshold[i] = e * std::pow(10.0f, -offset / 10.0f) / band_size_[i];
        }
    }

    float masked_gain(const std::vector<float>& power, const std::vector<float>& threshold,
                      std::size_t k0, float strength, float limit) const noexcept {
        float e = 1e-12f, t = 0.0f;
        for (std::size_t k = k0; k < k0 + kBinsPerPair; ++k) {
            e += power[k];
            t += threshold[band_of_[k]];
        }
        return std::min({kMaxGain, kMaskOffset * std::sqrt(t / e), limit}) * (strength * (1.0f / 0.17f));
    }

    // A change to the spectrum spreads over the whole frame, so it would be heard just before a drum hit or a
    // plucked note. Returns the largest gain that stays below the sound in the quiet part ahead of the attack.
    float attack_limit(const float* x, std::size_t stride) const noexcept {
        const std::size_t len = fft_size_ / kAttackBlocks;
        std::array<float, kAttackBlocks> e{}, w2{};
        float prev = x[0], sum = 0.0f, wsum = 0.0f;
        std::size_t loudest = 0u;
        for (std::size_t b = 0; b < kAttackBlocks; ++b) {
            for (std::size_t i = b * len; i < (b + 1u) * len; ++i) {
                const float v = x[i * stride];
                const float d = v - 0.95f * prev;
                prev = v;
                e[b] += d * d;
            }
            const float w = window_[b * len + len / 2u];
            w2[b] = w * w;
            sum  += e[b] * w2[b];
            wsum += w2[b];
            if (e[b] > e[loudest]) loudest = b;
        }
        const float mean = sum / wsum;
        float limit = kMaxGain;
        for (std::size_t b = 0; b < loudest; ++b) {
            if (e[loudest] > 8.0f * e[b]) {
                limit = std::min(limit, std::sqrt(kPreEcho * e[b] / (mean * w2[b] + 1e-20f)));
            }
        }
        return limit;
    }

    bool synthesize_residual_spectrum(std::size_t bin_start,
                                      const std::array<float, kMaxPairs>& pair_signs,
                                      float strength,
                                      float energy_floor,
                                      bool has_second) noexcept {
        const std::size_t total_bins = layout_.pairs * kBinsPerPair;
        const std::size_t bin_end    = bin_start + total_bins;
        const std::size_t ctx_start  = layout_.masked ? 0u : (bin_start >= 4u) ? (bin_start - 4u) : 1u;
        const std::size_t ctx_end    = layout_.masked ? fft_size_ / 2u : std::min(fft_size_ / 2u - 1u, bin_end + 4u);

        float band_power0 = 0.0f;
        float band_power1 = 0.0f;

        for (std::size_t k = ctx_start; k <= ctx_end; ++k) {
            if (has_second) {
                const detail::Complex zp = fft_buf_[k];
                const detail::Complex zm = fft_buf_[(fft_size_ - k) % fft_size_];
                const float r0 = 0.5f * (zp.re + zm.re);
                const float i0 = 0.5f * (zp.im - zm.im);
                const float r1 = 0.5f * (zp.im + zm.im);
                const float i1 = 0.5f * (zm.re - zp.re);
                const float p0 = r0 * r0 + i0 * i0;
                const float p1 = r1 * r1 + i1 * i1;
                pow_ch0_[k] = p0;
                pow_ch1_[k] = p1;
                if (k >= bin_start && k < bin_end) {
                    band_power0 += p0;
                    band_power1 += p1;
                }
            } else {
                const detail::Complex z = fft_buf_[k];
                const float p0 = z.re * z.re + z.im * z.im;
                pow_ch0_[k] = p0;
                if (k >= bin_start && k < bin_end) {
                    band_power0 += p0;
                }
            }
        }

        const float inv_bins = 1.0f / static_cast<float>(total_bins);
        const bool active0 = (band_power0 * inv_bins) >= energy_floor;
        const bool active1 = has_second && ((band_power1 * inv_bins) >= energy_floor);
        if (!active0 && !active1) {
            return false;
        }

        std::memset(delta_buf_.data(), 0, fft_size_ * sizeof(detail::Complex));

        if (layout_.masked) {
            if (active0) masking_threshold(pow_ch0_, threshold0_);
            if (active1) masking_threshold(pow_ch1_, threshold1_);
        }

        constexpr float kEps = 1e-12f;
        for (std::size_t p = 0; p < layout_.pairs; ++p) {
            const std::size_t k0 = bin_start + p * kBinsPerPair;
            const float sign = pair_signs[p];

            // Local Bark-neighborhood energy for psychoacoustic masking
            float local_e0 = 0.0f;
            float local_e1 = 0.0f;
            for (std::size_t nb = k0 - 4u; nb < k0 + kBinsPerPair + 4u; ++nb) {
                local_e0 += pow_ch0_[nb];
                if (active1) {
                    local_e1 += pow_ch1_[nb];
                }
            }
            const float local_rms0 = std::sqrt(local_e0 * (1.0f / 12.0f));
            const float local_rms1 = std::sqrt(local_e1 * (1.0f / 12.0f));

            // Energy-preserving differential sub-band shaping:
            // Scale sub-band A by alpha*(1+g) and sub-band B by alpha*(1-g) where
            // alpha = sqrt((E_A + E_B) / ((1+g)^2 E_A + (1-g)^2 E_B)).
            // This preserves total pair energy identically (0.00 dB 2-4 kHz spectral lift)
            // while keeping log(E_A'/E_B') unchanged for blind detection.
            float c0_a = 0.0f, c0_b = 0.0f;
            if (active0) {
                const float ea = pow_ch0_[k0] + pow_ch0_[k0 + 1u];
                const float eb = pow_ch0_[k0 + 2u] + pow_ch0_[k0 + 3u];
                const float e_tot = ea + eb;
                const float pair_rms = std::sqrt(0.25f * e_tot);
                const float mask = std::clamp(pair_rms / (local_rms0 + kEps), 0.55f, 1.0f);
                const float g0 = sign * (layout_.masked
                    ? masked_gain(pow_ch0_, threshold0_, k0, strength, attack_limit_[0]) : strength * mask);
                const float ga = 1.0f + g0;
                const float gb = 1.0f - g0;
                const float e_new = ga * ga * ea + gb * gb * eb;
                const float alpha = std::sqrt(e_tot / (e_new + kEps));
                c0_a = alpha * ga - 1.0f;
                c0_b = alpha * gb - 1.0f;
            }

            float c1_a = 0.0f, c1_b = 0.0f;
            if (active1) {
                const float ea = pow_ch1_[k0] + pow_ch1_[k0 + 1u];
                const float eb = pow_ch1_[k0 + 2u] + pow_ch1_[k0 + 3u];
                const float e_tot = ea + eb;
                const float pair_rms = std::sqrt(0.25f * e_tot);
                const float mask = std::clamp(pair_rms / (local_rms1 + kEps), 0.55f, 1.0f);
                const float g1 = sign * (layout_.masked
                    ? masked_gain(pow_ch1_, threshold1_, k0, strength, attack_limit_[1]) : strength * mask);
                const float ga = 1.0f + g1;
                const float gb = 1.0f - g1;
                const float e_new = ga * ga * ea + gb * gb * eb;
                const float alpha = std::sqrt(e_tot / (e_new + kEps));
                c1_a = alpha * ga - 1.0f;
                c1_b = alpha * gb - 1.0f;
            }

            // Apply energy-preserving delta to sub-band A (k0, k0+1) and sub-band B (k0+2, k0+3)
            for (std::size_t offset = 0; offset < kBinsPerPair; ++offset) {
                const std::size_t k = k0 + offset;
                const bool is_a = (offset < kBinsPerSubband);
                const float c0 = is_a ? c0_a : c0_b;
                const float c1 = is_a ? c1_a : c1_b;

                if (has_second) {
                    const detail::Complex zp = fft_buf_[k];
                    const detail::Complex zm = fft_buf_[fft_size_ - k];
                    const float dr0 = c0 * 0.5f * (zp.re + zm.re);
                    const float di0 = c0 * 0.5f * (zp.im - zm.im);
                    const float dr1 = c1 * 0.5f * (zp.im + zm.im);
                    const float di1 = c1 * 0.5f * (zm.re - zp.re);

                    delta_buf_[k]             = {dr0 - di1, di0 + dr1};
                    delta_buf_[fft_size_ - k] = {dr0 + di1, -di0 + dr1};
                } else {
                    const detail::Complex z = fft_buf_[k];
                    const float dr0 = c0 * z.re;
                    const float di0 = c0 * z.im;
                    delta_buf_[k]             = {dr0, di0};
                    delta_buf_[fft_size_ - k] = {dr0, -di0};
                }
            }
        }
        return true;
    }

    VerifyResult verify_dsp_impl(const float* interleaved,
                                 const float* const* planar,
                                 std::size_t frame_count,
                                 uint32_t sample_rate,
                                 uint32_t channels,
                                 const VerifyConfig& cfg,
                                 const Layout& layout,
                                 double hop_scale,       // spacing of the hops against normal (speed search)
                                 bool named_only) {      // report nothing unless the mark can be named
        VerifyResult res{};
        if ((interleaved == nullptr && planar == nullptr) ||
            frame_count == 0u || channels == 0u || sample_rate == 0u) {
            return res;
        }
        prepare(sample_rate);
        if (frame_count < fft_size_) {
            return res;
        }

        std::size_t bin_start = 0u;
        std::size_t num_pairs = 0u;
        use_layout(layout, cfg.key);
        detail::compute_band_bins(sample_rate, fft_size_,
                                  layout_.masked ? cfg.min_freq_hz : layout_.min_hz,
                                  layout_.masked ? cfg.max_freq_hz : layout_.max_hz,
                                  layout_.pairs, bin_start, num_pairs);
        if (num_pairs < layout_.pairs) {
            return res;
        }

        const double hop = static_cast<double>(hop_size_) * hop_scale;
        const std::size_t num_hops = static_cast<std::size_t>(static_cast<double>(frame_count - fft_size_) / hop) + 1u;
        const std::size_t total_bins = layout_.pairs * kBinsPerPair;
        const float energy_floor = cfg.min_band_rms * cfg.min_band_rms *
                                   static_cast<float>(fft_size_) * static_cast<float>(fft_size_) * 0.125f;

        frame_sync_r_.assign(num_hops, 0.0f);
        frame_active_.assign(num_hops, 0u);
        frame_y_pay_.assign(num_hops * layout_.pairs, 0.0f);

        const bool use_stereo_pair = (channels >= 2u);
        constexpr float kEps = 1e-12f;

        std::size_t active_count = 0u;
        for (std::size_t h = 0; h < num_hops; ++h) {
            const std::size_t start = std::min(frame_count - fft_size_,
                                               static_cast<std::size_t>(static_cast<double>(h) * hop + 0.5));

            if (interleaved != nullptr) {
                const float* src = interleaved + start * static_cast<std::size_t>(channels);
                if (use_stereo_pair) {
                    for (std::size_t i = 0; i < fft_size_; ++i) {
                        const float w = window_[i];
                        const std::size_t base = i * static_cast<std::size_t>(channels);
                        fft_buf_[i] = {src[base] * w, src[base + 1u] * w};
                    }
                } else {
                    for (std::size_t i = 0; i < fft_size_; ++i) {
                        fft_buf_[i] = {src[i] * window_[i], 0.0f};
                    }
                }
            } else {
                const float* c0 = planar[0];
                const float* c1 = use_stereo_pair ? planar[1] : nullptr;
                if (use_stereo_pair) {
                    for (std::size_t i = 0; i < fft_size_; ++i) {
                        const float w = window_[i];
                        fft_buf_[i] = {c0[start + i] * w, c1[start + i] * w};
                    }
                } else {
                    for (std::size_t i = 0; i < fft_size_; ++i) {
                        fft_buf_[i] = {c0[start + i] * window_[i], 0.0f};
                    }
                }
            }

            fft_.forward(fft_buf_.data());

            float band_power0 = 0.0f;
            float band_power1 = 0.0f;
            const std::size_t bin_end = bin_start + total_bins;
            for (std::size_t k = bin_start; k < bin_end; ++k) {
                if (use_stereo_pair) {
                    const detail::Complex zp = fft_buf_[k];
                    const detail::Complex zm = fft_buf_[fft_size_ - k];
                    const float r0 = 0.5f * (zp.re + zm.re);
                    const float i0 = 0.5f * (zp.im - zm.im);
                    const float r1 = 0.5f * (zp.im + zm.im);
                    const float i1 = 0.5f * (zm.re - zp.re);
                    const float p0 = r0 * r0 + i0 * i0;
                    const float p1 = r1 * r1 + i1 * i1;
                    pow_ch0_[k] = p0;
                    pow_ch1_[k] = p1;
                    band_power0 += p0;
                    band_power1 += p1;
                } else {
                    const detail::Complex z = fft_buf_[k];
                    const float p0 = z.re * z.re + z.im * z.im;
                    pow_ch0_[k] = p0;
                    band_power0 += p0;
                }
            }

            const float inv_bins = 1.0f / static_cast<float>(total_bins);
            const bool a0 = (band_power0 * inv_bins) >= energy_floor;
            const bool a1 = use_stereo_pair && ((band_power1 * inv_bins) >= energy_floor);
            if (!a0 && !a1) {
                continue;
            }

            frame_active_[h] = 1u;
            ++active_count;

            std::array<float, kMaxPairs> y{};
            for (std::size_t p = 0; p < layout_.pairs; ++p) {
                const std::size_t k0 = bin_start + p * kBinsPerPair;
                float val = 0.0f;
                int cnt = 0;
                if (a0) {
                    const float ea = pow_ch0_[k0] + pow_ch0_[k0 + 1u];
                    const float eb = pow_ch0_[k0 + 2u] + pow_ch0_[k0 + 3u];
                    const float d0 = std::clamp(0.5f * std::log((ea + kEps) / (eb + kEps)), -4.0f, 4.0f);
                    val += d0;
                    ++cnt;
                }
                if (a1) {
                    const float ea = pow_ch1_[k0] + pow_ch1_[k0 + 1u];
                    const float eb = pow_ch1_[k0 + 2u] + pow_ch1_[k0 + 3u];
                    const float d1 = std::clamp(0.5f * std::log((ea + kEps) / (eb + kEps)), -4.0f, 4.0f);
                    val += d1;
                    ++cnt;
                }
                y[p] = (cnt > 1) ? (val * 0.5f) : val;
            }

            float* dst_all = frame_y_pay_.data() + h * layout_.pairs;
            for (std::size_t p = 0; p < layout_.pairs; ++p) {
                dst_all[p] = y[p];
            }
        }

        if (active_count < 8u) {
            return res;
        }

        // Per-pair temporal mean & variance whitening across active frames:
        // cancels stationary harmonics/EQ tilt and down-weights high-variance
        // tonal note onsets so steady mid-band pairs dominate SNR.
        // Local temporal high-pass (+-6 hops, ~256 ms) + per-pair inverse-variance whitening
        // cancels sustained musical harmonics (piano/strings/synths) while preserving 2-hop
        // pseudo-random watermark symbols.
        constexpr std::size_t kHpRadius = 6u;
        frame_y_hp_.assign(num_hops * layout_.pairs, 0.0f);
        std::array<double, kMaxPairs> pair_sq{};
        pair_sq.fill(0.0);
        for (std::size_t h = 0; h < num_hops; ++h) {
            if (frame_active_[h] == 0u) continue;
            const std::size_t h0 = (h > kHpRadius) ? (h - kHpRadius) : 0u;
            const std::size_t h1 = std::min(num_hops - 1u, h + kHpRadius);
            std::array<float, kMaxPairs> loc_sum{};
            loc_sum.fill(0.0f);
            std::size_t loc_cnt = 0u;
            for (std::size_t k = h0; k <= h1; ++k) {
                if (frame_active_[k] == 0u) continue;
                const float* r = frame_y_pay_.data() + k * layout_.pairs;
                for (std::size_t p = 0; p < layout_.pairs; ++p) {
                    loc_sum[p] += r[p];
                }
                ++loc_cnt;
            }
            const float inv_loc = (loc_cnt > 0u) ? (1.0f / static_cast<float>(loc_cnt)) : 0.0f;
            const float* cur = frame_y_pay_.data() + h * layout_.pairs;
            float* dst       = frame_y_hp_.data() + h * layout_.pairs;
            for (std::size_t p = 0; p < layout_.pairs; ++p) {
                const float hp = cur[p] - loc_sum[p] * inv_loc;
                dst[p] = hp;
                pair_sq[p] += static_cast<double>(hp) * static_cast<double>(hp);
            }
        }
        const double inv_active = 1.0 / static_cast<double>(active_count);
        std::array<float, kMaxPairs> pair_inv_scale{};
        for (std::size_t p = 0; p < layout_.pairs; ++p) {
            const double sd = std::sqrt(std::max(0.0, pair_sq[p] * inv_active));
            pair_inv_scale[p] = static_cast<float>(1.0 / (sd + 0.12));
        }
        for (std::size_t h = 0; h < num_hops; ++h) {
            if (frame_active_[h] == 0u) continue;
            const float* src_hp = frame_y_hp_.data() + h * layout_.pairs;
            float* row          = frame_y_pay_.data() + h * layout_.pairs;
            for (std::size_t p = 0; p < layout_.pairs; ++p) {
                row[p] = std::tanh(src_hp[p] * pair_inv_scale[p]);
            }
            float sync_dot = 0.0f;
            for (std::size_t i = 0; i < layout_.sync_pairs; ++i) {
                sync_dot += row[tables_.sync_pair_idx[i]] * tables_.sync_base[i];
            }
            frame_sync_r_[h] = sync_dot * (1.0f / static_cast<float>(layout_.sync_pairs));
        }

        // Cyclic superframe correlation.
        // Because adjacent hops within a 2-hop symbol are correlated, we calibrate
        // sigma_null empirically from the non-peak lags (excluding +-2 hops around peak),
        // giving an exact Z-score immune to musical autocorrelation.
        std::array<double, kSuperframeHops> scores{};
        double best_score = -1e18;
        std::size_t best_offset = 0u;

        for (std::size_t off = 0; off < kSuperframeHops; ++off) {
            double corr = 0.0;
            for (std::size_t h = 0; h < num_hops; ++h) {
                if (frame_active_[h] != 0u) {
                    const std::size_t pos = (h + kSuperframeHops - off) % kSuperframeHops;
                    const std::size_t sym = pos / kHopsPerSymbol;
                    corr += static_cast<double>(frame_sync_r_[h]) *
                            static_cast<double>(tables_.sync_sym_seq[sym]);
                }
            }
            scores[off] = corr;
            if (corr > best_score) {
                best_score  = corr;
                best_offset = off;
            }
        }

        res.confidence_sigma = static_cast<float>(peak_sigma(scores, best_offset, kSuperframeHops));
        const bool seen = res.confidence_sigma >= cfg.detection_threshold_sigma;
        constexpr double kWorthReading = 4.0;  // a payload proves itself (CRC, magic), so try it on weaker sync too
        if (!named_only && cfg.known.empty() && static_cast<double>(res.confidence_sigma) < kWorthReading) {
            return res;
        }

        // Decode the 168-bit Golay-coded payload at the superframe phase found (and +-1 hop, for trimmed audio),
        // then at the next clear phase, where a second mark from another recording would be.
        read_phase(best_offset, num_hops, cfg, res);
        std::size_t next_offset = kSuperframeHops;
        for (std::size_t off = 0; off < kSuperframeHops; ++off) {
            if (!in_lobe(off, best_offset) && (next_offset == kSuperframeHops || scores[off] > scores[next_offset])) {
                next_offset = off;
            }
        }
        if (peak_sigma(scores, next_offset, best_offset) >= kWorthReading) {
            read_phase(next_offset, num_hops, cfg, res);
        }

        if (!res.marks.empty()) {
            res.id_ambiguous = false;
            report_mark(res.marks.front(), res);
        }
        res.detected     = res.payload_valid || (seen && !named_only);
        res.dsp_detected = res.detected;
        return res;
    }

    void read_phase(std::size_t offset, std::size_t num_hops, const VerifyConfig& cfg, VerifyResult& res) const {
        const std::array<std::size_t, 3> offsets = {
            offset, (offset + 1u) % kSuperframeHops, (offset + kSuperframeHops - 1u) % kSuperframeHops};
        std::array<Llrs, 3> llrs{};
        for (std::size_t h = 0; h < num_hops; ++h) {
            if (frame_active_[h] == 0u) continue;
            const float* row = frame_y_pay_.data() + h * layout_.pairs;
            for (std::size_t c = 0; c < offsets.size(); ++c) {
                const std::size_t sym = ((h + kSuperframeHops - offsets[c]) % kSuperframeHops) / kHopsPerSymbol;
                for (std::size_t slot = 0; slot < kPayloadBitsPerSym; ++slot) {
                    float dot = 0.0f;
                    for (std::size_t i = 0; i < layout_.pairs_per_bit; ++i) {
                        dot += row[tables_.pay_pair_idx[slot][i]] * pay_chips_[sym][slot][i];
                    }
                    llrs[c][sym * kPayloadBitsPerSym + slot] += dot;
                }
            }
        }
        for (const KnownMark& m : res.marks) {
            for (auto& llr : llrs) remove_mark(llr, m);
        }
        name_marks(llrs, cfg, res);
    }

    uint32_t sample_rate_ = 0u;
    std::size_t fft_size_ = 0u;
    std::size_t hop_size_ = 0u;
    detail::Radix2FFT fft_;
    std::vector<float> window_;
    std::vector<detail::Complex> fft_buf_;
    std::vector<detail::Complex> delta_buf_;
    std::vector<float> pow_ch0_;
    std::vector<float> pow_ch1_;

    Layout layout_ = kLayoutV2;
    Key key_{};
    bool layout_ready_ = false;
    detail::SpreadTables tables_{};

    // Masking estimate
    std::size_t bands_ = 0u;
    std::vector<uint16_t> band_of_;
    std::vector<float> band_size_, spread_, band_energy_, band_log_, threshold0_, threshold1_;
    std::array<float, 2> attack_limit_{kMaxGain, kMaxGain};

    // Precomputed per-symbol payload chips (zero heap alloc per hop)
    std::array<std::array<std::array<float, kMaxPairsPerBit>, kPayloadBitsPerSym>,
               kSuperframeSymbols> pay_chips_{};

    // Verifier scratch buffers
    std::vector<float> frame_sync_r_;
    std::vector<uint8_t> frame_active_;
    std::vector<float> frame_y_pay_;
    std::vector<float> frame_y_hp_;
    std::vector<float> rs_ch0_;
    std::vector<float> rs_ch1_;
    std::array<std::vector<Code>, 2> known_codes_;  // for the older layout and the current one

    // Speed search scratch buffers
    std::size_t scan_frames_ = 0u, scan_stride_ = 0u, scan_channels_ = 0u;
    std::array<std::vector<double>, 2> scan_;
    std::vector<float> try_y_, try_d_, try_sum_;
};

// ============================================================================
// Convenience Free Functions for PCM Embedding & Blind Verification
// ============================================================================

inline bool embed_interleaved(float* pcm,
                              std::size_t frame_count,
                              uint32_t sample_rate,
                              uint32_t channels,
                              const EmbedConfig& cfg = {}) {
    Processor proc(sample_rate);
    return proc.embed_interleaved(pcm, frame_count, sample_rate, channels, cfg);
}

inline bool embed_planar(float* const* channel_ptrs,
                         std::size_t frame_count,
                         uint32_t sample_rate,
                         uint32_t channels,
                         const EmbedConfig& cfg = {}) {
    Processor proc(sample_rate);
    return proc.embed_planar(channel_ptrs, frame_count, sample_rate, channels, cfg);
}

// ============================================================================
// Container Provenance Metadata: FFmpeg Tags & Native WAV RIFF Chunks
// ============================================================================

// Format compact WAUVIO_SIG tag string: "WV1-<VER4>-<PAYLOAD16>-<CRC8>"
inline std::string format_wauvio_sig(const MetadataConfig& cfg) {
    uint8_t buf[10];
    detail::store_le16(buf, cfg.engine_version);
    detail::store_le64(buf + 2u, cfg.payload);
    const uint32_t crc = detail::crc32_ieee(buf, sizeof(buf));
    return "WV1-" + detail::to_hex_u16(cfg.engine_version) + "-" +
           detail::to_hex_u64(cfg.payload) + "-" + detail::to_hex_u32(crc);
}

inline bool parse_wauvio_sig(const std::string& sig,
                             uint16_t& out_engine_version,
                             uint64_t& out_payload) noexcept {
    if (sig.size() != 34u || sig.compare(0u, 4u, "WV1-") != 0 ||
        sig[8] != '-' || sig[25] != '-') {
        return false;
    }
    uint64_t ver64 = 0u;
    uint64_t payload = 0u;
    uint64_t crc64 = 0u;
    if (!detail::parse_hex_u64(sig.substr(4u, 4u), ver64) ||
        !detail::parse_hex_u64(sig.substr(9u, 16u), payload) ||
        !detail::parse_hex_u64(sig.substr(26u, 8u), crc64)) {
        return false;
    }
    uint8_t buf[10];
    detail::store_le16(buf, static_cast<uint16_t>(ver64));
    detail::store_le64(buf + 2u, payload);
    const uint32_t expected_crc = detail::crc32_ieee(buf, sizeof(buf));
    if (static_cast<uint32_t>(crc64) != expected_crc) {
        return false;
    }
    out_engine_version = static_cast<uint16_t>(ver64);
    out_payload        = payload;
    return true;
}

inline std::string resolve_software_name(const MetadataConfig& cfg) {
    return cfg.software_name.empty() ? std::string(origin_software_label(cfg.origin)) : cfg.software_name;
}

inline std::vector<std::string> build_ffmpeg_metadata_args(const MetadataConfig& cfg = {}) {
    const std::string origin_label = resolve_software_name(cfg);
    std::vector<std::string> args;
    args.reserve(10u);
    args.emplace_back("-metadata");
    args.emplace_back("encoder=" + origin_label);
    args.emplace_back("-metadata");
    args.emplace_back("WAUVIO_ORIGIN=" + origin_label);
    args.emplace_back("-metadata");
    args.emplace_back("WAUVIO_SIG=" + format_wauvio_sig(cfg));
    if (cfg.sub_flags != kSubNone) {
        args.emplace_back("-metadata");
        args.emplace_back("WAUVIO_SUB=" + format_sub_flags(cfg.sub_flags));
    }
    if (!cfg.singers.empty()) {
        const std::string s_list = format_singers_list(cfg.singers);
        if (s_list != "none") {
            args.emplace_back("-metadata");
            args.emplace_back("WAUVIO_SINGER=" + s_list);
        }
    }
    return args;
}

inline std::string format_ffmpeg_metadata_cli(const MetadataConfig& cfg = {}) {
    const std::string origin_label = resolve_software_name(cfg);
    std::string cli = "-metadata encoder=\"" + origin_label +
                      "\" -metadata WAUVIO_ORIGIN=\"" + origin_label +
                      "\" -metadata WAUVIO_SIG=\"" + format_wauvio_sig(cfg) + "\"";
    if (cfg.sub_flags != kSubNone) {
        cli += " -metadata WAUVIO_SUB=\"" + format_sub_flags(cfg.sub_flags) + "\"";
    }
    if (!cfg.singers.empty()) {
        const std::string s_list = format_singers_list(cfg.singers);
        if (s_list != "none") {
            cli += " -metadata WAUVIO_SINGER=\"" + s_list + "\"";
        }
    }
    return cli;
}

// Build binary RIFF `wauv` chunk (44-byte v1 core + optional WEX1 sub/singer tail)
inline std::vector<uint8_t> build_wauv_riff_chunk(const MetadataConfig& cfg = {}) {
    std::vector<uint8_t> out(44u, 0u);
    std::memcpy(out.data(), "wauv", 4u);
    detail::store_le32(out.data() + 4u, 36u);
    std::memcpy(out.data() + 8u, "WVWM", 4u);
    detail::store_le16(out.data() + 12u, kWauvFormatVersion);
    detail::store_le16(out.data() + 14u, cfg.engine_version);
    detail::store_le64(out.data() + 16u, cfg.payload);

    const uint64_t sig_hash = detail::compute_metadata_sig_hash(cfg.key, cfg.engine_version, cfg.payload);
    detail::store_le64(out.data() + 24u, sig_hash);

    uint32_t flags = 0u;
    if (cfg.dsp_embedded)                    flags |= 1u;
    if (cfg.key.type != Key::Type::Default)  flags |= 2u;
    flags |= (static_cast<uint32_t>(cfg.origin) & 0x03u) << 2u;
    if (cfg.include_list_info)               flags |= 16u;
    detail::store_le32(out.data() + 32u, flags);
    detail::store_le32(out.data() + 36u, cfg.sample_rate);

    const uint32_t crc = detail::crc32_ieee(out.data() + 8u, 32u);
    detail::store_le32(out.data() + 40u, crc);

    std::vector<SingerInfo> clean_singers;
    merge_singer_info(clean_singers, cfg.singers);
    if (cfg.sub_flags != kSubNone || !clean_singers.empty()) {
        out.insert(out.end(), {'W', 'E', 'X', '1'});
        out.push_back(static_cast<uint8_t>(cfg.sub_flags & 0x0Fu));
        const std::size_t count = std::min<std::size_t>(clean_singers.size(), 32u);
        out.push_back(static_cast<uint8_t>(count));
        for (std::size_t i = 0u; i < count; ++i) {
            const auto& s = clean_singers[i];
            const bool is_off = s.official || is_official_singer(s.id);
            const std::string stored_id = is_off ? s.id : sanitize_custom_singer_id(s.id);
            const std::size_t id_len = std::min<std::size_t>(stored_id.size(), 63u);
            out.push_back(s.gen);
            out.push_back(static_cast<uint8_t>(is_off ? 1u : 0u));
            out.push_back(static_cast<uint8_t>(id_len));
            out.insert(out.end(), stored_id.begin(), stored_id.begin() + static_cast<std::ptrdiff_t>(id_len));
        }
        const uint32_t body_sz = static_cast<uint32_t>(out.size() - 8u);
        detail::store_le32(out.data() + 4u, body_sz);
        if ((body_sz & 1u) != 0u) {
            out.push_back(0u);
        }
    }
    return out;
}

inline void parse_wex1_tail(const uint8_t* body, std::size_t body_size, WavMetadataInfo& info) {
    if (body == nullptr || body_size < 42u) return;
    if (std::memcmp(body + 36u, "WEX1", 4u) != 0) return;
    info.sub_flags = static_cast<uint8_t>(body[40u] & 0x0Fu);
    const std::size_t count = body[41u];
    std::size_t off = 42u;
    std::vector<SingerInfo> parsed;
    parsed.reserve(count);
    for (std::size_t i = 0u; i < count && off + 3u <= body_size; ++i) {
        const uint8_t gen = body[off];
        const bool off_flag = body[off + 1u] != 0u;
        const std::size_t id_len = body[off + 2u];
        off += 3u;
        if (off + id_len > body_size) break;
        SingerInfo s;
        s.id.assign(reinterpret_cast<const char*>(body + off), id_len);
        s.gen = (gen == kVocalGenV2 || gen == kVocalGenV3 || gen == kVocalGenV4) ? gen : kVocalGenNone;
        s.official = off_flag || is_official_singer(s.id);
        off += id_len;
        if (!s.id.empty() && gen != 1u) {
            parsed.push_back(std::move(s));
        }
    }
    merge_singer_info(info.singers, parsed);
}

inline std::vector<uint8_t> build_list_info_chunk(const MetadataConfig& cfg = {}) {
    auto append_subchunk = [](std::vector<uint8_t>& body, const char id[4], const std::string& text) {
        const std::size_t str_len = text.size() + 1u;
        const std::size_t padded_len = (str_len + 1u) & ~std::size_t(1u);
        const std::size_t off = body.size();
        body.resize(off + 8u + padded_len, 0u);
        std::memcpy(body.data() + off, id, 4u);
        detail::store_le32(body.data() + off + 4u, static_cast<uint32_t>(str_len));
        std::memcpy(body.data() + off + 8u, text.data(), text.size());
    };

    std::vector<uint8_t> body;
    body.reserve(128u);
    body.insert(body.end(), {'I', 'N', 'F', 'O'});
    append_subchunk(body, "ISFT", resolve_software_name(cfg));
    append_subchunk(body, "ICMT", "WAUVIO_SIG=" + format_wauvio_sig(cfg));

    std::vector<uint8_t> out(8u + body.size(), 0u);
    std::memcpy(out.data(), "LIST", 4u);
    detail::store_le32(out.data() + 4u, static_cast<uint32_t>(body.size()));
    std::memcpy(out.data() + 8u, body.data(), body.size());
    return out;
}

inline std::vector<uint8_t> build_wav_metadata_chunks(const MetadataConfig& cfg = {}) {
    std::vector<uint8_t> chunks = build_wauv_riff_chunk(cfg);
    if (cfg.include_list_info) {
        auto info = build_list_info_chunk(cfg);
        chunks.insert(chunks.end(), info.begin(), info.end());
    }
    return chunks;
}

inline bool inject_wav_metadata(std::vector<uint8_t>& wav_bytes, const MetadataConfig& cfg = {}) {
    if (wav_bytes.size() < 12u ||
        std::memcmp(wav_bytes.data(), "RIFF", 4u) != 0 ||
        std::memcmp(wav_bytes.data() + 8u, "WAVE", 4u) != 0) {
        return false;
    }
    if ((wav_bytes.size() & 1u) != 0u) {
        wav_bytes.push_back(0u);
    }
    const auto chunks = build_wav_metadata_chunks(cfg);
    wav_bytes.insert(wav_bytes.end(), chunks.begin(), chunks.end());
    detail::store_le32(wav_bytes.data() + 4u, static_cast<uint32_t>(wav_bytes.size() - 8u));
    return true;
}

inline WavMetadataInfo read_wav_metadata(const uint8_t* wav_bytes, std::size_t size) {
    WavMetadataInfo info{};
    if (wav_bytes == nullptr || size < 12u ||
        std::memcmp(wav_bytes, "RIFF", 4u) != 0 ||
        std::memcmp(wav_bytes + 8u, "WAVE", 4u) != 0) {
        return info;
    }

    std::size_t pos = 12u;
    while (pos + 8u <= size) {
        const uint8_t* hdr = wav_bytes + pos;
        const uint32_t chunk_size = detail::load_le32(hdr + 4u);
        const std::size_t data_pos = pos + 8u;
        if (data_pos + static_cast<std::size_t>(chunk_size) > size) {
            break;
        }

        if (std::memcmp(hdr, "wauv", 4u) == 0 && chunk_size >= 36u) {
            const uint8_t* body = wav_bytes + data_pos;
            if (std::memcmp(body, "WVWM", 4u) == 0) {
                info.has_wauv_chunk = true;
                info.format_version = detail::load_le16(body + 4u);
                info.engine_version = detail::load_le16(body + 6u);
                info.payload        = detail::load_le64(body + 8u);
                info.signature_hash = detail::load_le64(body + 16u);
                info.flags          = detail::load_le32(body + 24u);
                info.origin         = origin_from_flags(static_cast<uint8_t>((info.flags >> 2u) & 0x03u));
                info.sample_rate    = detail::load_le32(body + 28u);
                const uint32_t rx_crc = detail::load_le32(body + 32u);
                info.crc_valid      = (rx_crc == detail::crc32_ieee(body, 32u));
                if (info.crc_valid && chunk_size > 36u) {
                    parse_wex1_tail(body, static_cast<std::size_t>(chunk_size), info);
                }
            }
        } else if (std::memcmp(hdr, "LIST", 4u) == 0 && chunk_size >= 4u &&
                   std::memcmp(wav_bytes + data_pos, "INFO", 4u) == 0) {
            info.has_list_info = true;
            std::size_t sub = data_pos + 4u;
            const std::size_t list_end = data_pos + static_cast<std::size_t>(chunk_size);
            while (sub + 8u <= list_end) {
                const uint32_t sub_sz = detail::load_le32(wav_bytes + sub + 4u);
                const std::size_t sub_data = sub + 8u;
                if (sub_data + static_cast<std::size_t>(sub_sz) > list_end) {
                    break;
                }
                auto extract_zstr = [&](std::size_t offset, uint32_t len) -> std::string {
                    std::size_t actual = static_cast<std::size_t>(len);
                    while (actual > 0u && wav_bytes[offset + actual - 1u] == 0u) {
                        --actual;
                    }
                    return std::string(reinterpret_cast<const char*>(wav_bytes + offset), actual);
                };
                if (std::memcmp(wav_bytes + sub, "ISFT", 4u) == 0) {
                    info.software_name = extract_zstr(sub_data, sub_sz);
                } else if (std::memcmp(wav_bytes + sub, "ICMT", 4u) == 0) {
                    info.comment_sig = extract_zstr(sub_data, sub_sz);
                }
                const std::size_t adv = (static_cast<std::size_t>(sub_sz) + 1u) & ~std::size_t(1u);
                sub = sub_data + adv;
            }
        }

        const std::size_t adv = (static_cast<std::size_t>(chunk_size) + 1u) & ~std::size_t(1u);
        pos = data_pos + adv;
    }
    return info;
}

inline WavMetadataInfo read_wav_metadata_file(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        return WavMetadataInfo{};
    }
    uint8_t riff_hdr[12];
    in.read(reinterpret_cast<char*>(riff_hdr), 12);
    if (in.gcount() != 12 ||
        std::memcmp(riff_hdr, "RIFF", 4u) != 0 ||
        std::memcmp(riff_hdr + 8u, "WAVE", 4u) != 0) {
        return WavMetadataInfo{};
    }

    WavMetadataInfo info{};
    while (in) {
        uint8_t chdr[8];
        in.read(reinterpret_cast<char*>(chdr), 8);
        if (in.gcount() != 8) {
            break;
        }
        const uint32_t chunk_size = detail::load_le32(chdr + 4u);
        const std::streamoff padded = static_cast<std::streamoff>(
            (static_cast<uint64_t>(chunk_size) + 1u) & ~uint64_t(1u));

        if (std::memcmp(chdr, "wauv", 4u) == 0 && chunk_size >= 36u && chunk_size <= 4096u) {
            std::vector<uint8_t> body(chunk_size);
            in.read(reinterpret_cast<char*>(body.data()), static_cast<std::streamsize>(chunk_size));
            if (static_cast<std::size_t>(in.gcount()) == static_cast<std::size_t>(chunk_size) &&
                std::memcmp(body.data(), "WVWM", 4u) == 0) {
                info.has_wauv_chunk = true;
                info.format_version = detail::load_le16(body.data() + 4u);
                info.engine_version = detail::load_le16(body.data() + 6u);
                info.payload        = detail::load_le64(body.data() + 8u);
                info.signature_hash = detail::load_le64(body.data() + 16u);
                info.flags          = detail::load_le32(body.data() + 24u);
                info.origin         = origin_from_flags(static_cast<uint8_t>((info.flags >> 2u) & 0x03u));
                info.sample_rate    = detail::load_le32(body.data() + 28u);
                const uint32_t rx_crc = detail::load_le32(body.data() + 32u);
                info.crc_valid      = (rx_crc == detail::crc32_ieee(body.data(), 32u));
                if (info.crc_valid && chunk_size > 36u) {
                    parse_wex1_tail(body.data(), static_cast<std::size_t>(chunk_size), info);
                }
            }
            if ((chunk_size & 1u) != 0u) {
                in.seekg(1, std::ios::cur);
            }
        } else if (std::memcmp(chdr, "LIST", 4u) == 0 && chunk_size >= 4u && chunk_size <= 65536u) {
            std::vector<uint8_t> buf(12u + 8u + chunk_size, 0u);
            std::memcpy(buf.data(), "RIFF", 4u);
            detail::store_le32(buf.data() + 4u, static_cast<uint32_t>(4u + 8u + chunk_size));
            std::memcpy(buf.data() + 8u, "WAVE", 4u);
            std::memcpy(buf.data() + 12u, chdr, 8u);
            in.read(reinterpret_cast<char*>(buf.data() + 20u), static_cast<std::streamsize>(chunk_size));
            if (static_cast<std::size_t>(in.gcount()) == static_cast<std::size_t>(chunk_size)) {
                const auto parsed = read_wav_metadata(buf.data(), buf.size());
                if (parsed.has_list_info) {
                    info.has_list_info = true;
                    if (!parsed.software_name.empty()) info.software_name = parsed.software_name;
                    if (!parsed.comment_sig.empty())   info.comment_sig   = parsed.comment_sig;
                }
            }
            if ((chunk_size & 1u) != 0u) {
                in.seekg(1, std::ios::cur);
            }
        } else {
            in.seekg(padded, std::ios::cur);
        }
    }
    return info;
}

// ============================================================================
// Two-Tier Blind Verifier: wauvio::watermark::verify(...)
// ============================================================================

inline VerifyResult verify(const float* pcm,
                           std::size_t frame_count,
                           uint32_t sample_rate,
                           uint32_t channels,
                           const VerifyConfig& cfg = {}) {
    Processor proc(sample_rate);
    return proc.verify_dsp_interleaved(pcm, frame_count, sample_rate, channels, cfg);
}

inline VerifyResult verify_planar(const float* const* channel_ptrs,
                                  std::size_t frame_count,
                                  uint32_t sample_rate,
                                  uint32_t channels,
                                  const VerifyConfig& cfg = {}) {
    Processor proc(sample_rate);
    return proc.verify_dsp_planar(channel_ptrs, frame_count, sample_rate, channels, cfg);
}

inline VerifyResult verify(const float* pcm,
                           std::size_t frame_count,
                           uint32_t sample_rate,
                           uint32_t channels,
                           const WavMetadataInfo* wav_meta,
                           const std::string& wauvio_sig_tag,
                           const VerifyConfig& cfg = {}) {
    VerifyResult res{};

    // --- Tier 1: Fast Metadata Check ---
    if (wav_meta != nullptr) {
        if (!wav_meta->software_name.empty()) {
            res.metadata_software = wav_meta->software_name;
        }
        if (wav_meta->has_wauv_chunk && wav_meta->crc_valid) {
            res.metadata_present = true;
            res.detected         = true;
            res.payload_valid    = true;
            res.payload          = wav_meta->payload;
            res.engine_version   = wav_meta->engine_version;
            res.origin           = wav_meta->origin;
            res.sub_flags        = wav_meta->sub_flags;
            res.singers          = wav_meta->singers;
            for (const auto& s : res.singers) {
                res.vocal_gen_mask = static_cast<uint8_t>(res.vocal_gen_mask | vocal_gen_to_mask(s.gen));
                if (!s.official && official_singer_bit(s.id) < 0) res.has_custom_singer = true;
            }
            uint16_t v = 0u;
            uint64_t cid = 0u;
            if (unpack_payload(wav_meta->payload, v, cid)) {
                const bool is_ext = (wav_meta->sub_flags != kSubNone) || !wav_meta->singers.empty();
                res.creator_track_id = is_ext ? (cid & 0xFFFFULL) : cid;
            }
            if (!cfg.always_run_dsp) {
                return res;
            }
        } else if (wav_meta->has_list_info && !wav_meta->comment_sig.empty()) {
            const std::string prefix = "WAUVIO_SIG=";
            if (wav_meta->comment_sig.rfind(prefix, 0u) == 0u) {
                uint16_t ver = 0u;
                uint64_t pay = 0u;
                if (parse_wauvio_sig(wav_meta->comment_sig.substr(prefix.size()), ver, pay)) {
                    res.metadata_present = true;
                    res.detected         = true;
                    res.payload_valid    = true;
                    res.payload          = pay;
                    res.engine_version   = ver;
                    if (!wav_meta->software_name.empty()) {
                        res.origin = origin_from_software_label(wav_meta->software_name);
                    }
                    uint16_t v = 0u;
                    uint64_t cid = 0u;
                    if (unpack_payload(pay, v, cid)) {
                        res.creator_track_id = cid;
                    }
                    if (!cfg.always_run_dsp) {
                        return res;
                    }
                }
            }
        }
    }

    if (!res.metadata_present && !wauvio_sig_tag.empty()) {
        uint16_t ver = 0u;
        uint64_t pay = 0u;
        if (parse_wauvio_sig(wauvio_sig_tag, ver, pay)) {
            res.metadata_present = true;
            res.detected         = true;
            res.payload_valid    = true;
            res.payload          = pay;
            res.engine_version   = ver;
            uint16_t v = 0u;
            uint64_t cid = 0u;
            if (unpack_payload(pay, v, cid)) {
                res.creator_track_id = cid;
            }
            if (!cfg.always_run_dsp) {
                return res;
            }
        }
    }

    // --- Tier 2: Blind DSP STFT Cross-Correlation ---
    if (pcm != nullptr && frame_count > 0u) {
        Processor proc(sample_rate);
        const VerifyResult dsp = proc.verify_dsp_interleaved(pcm, frame_count, sample_rate, channels, cfg);
        res.confidence_sigma = dsp.confidence_sigma;
        res.dsp_detected     = dsp.dsp_detected;
        res.marks            = dsp.marks;
        res.match_score      = dsp.match_score;
        res.id_ambiguous     = dsp.id_ambiguous;
        res.speed            = dsp.speed;
        res.pitch            = dsp.pitch;
        if (dsp.detected) {
            res.detected = true;
            if (dsp.payload_valid) {
                if (!res.metadata_present) {
                    res.payload           = dsp.payload;
                    res.engine_version    = dsp.engine_version;
                    res.payload_valid     = true;
                    res.creator_track_id  = dsp.creator_track_id;
                    res.origin            = dsp.origin;
                    res.sub_flags         = dsp.sub_flags;
                    res.vocal_gen_mask    = dsp.vocal_gen_mask;
                    res.has_custom_singer = dsp.has_custom_singer;
                    res.singers           = dsp.singers;
                } else if (res.sub_flags == kSubNone && res.singers.empty() &&
                           (dsp.sub_flags != kSubNone || !dsp.singers.empty())) {
                    res.sub_flags         = dsp.sub_flags;
                    res.vocal_gen_mask    = dsp.vocal_gen_mask;
                    res.has_custom_singer = dsp.has_custom_singer;
                    res.singers           = dsp.singers;
                    res.creator_track_id  = dsp.creator_track_id;
                }
            }
        }
    }
    return res;
}

inline VerifyResult verify_wav_bytes(const uint8_t* wav_bytes,
                                     std::size_t size,
                                     const VerifyConfig& cfg = {}) {
    const WavMetadataInfo meta = read_wav_metadata(wav_bytes, size);
    if (meta.has_wauv_chunk && meta.crc_valid && !cfg.always_run_dsp) {
        return verify(nullptr, 0u, meta.sample_rate, 0u, &meta, "", cfg);
    }

    if (wav_bytes == nullptr || size < 44u ||
        std::memcmp(wav_bytes, "RIFF", 4u) != 0 ||
        std::memcmp(wav_bytes + 8u, "WAVE", 4u) != 0) {
        return verify(nullptr, 0u, 0u, 0u, &meta, "", cfg);
    }

    uint16_t audio_format = 0u;
    uint16_t channels = 0u;
    uint32_t sample_rate = 0u;
    uint16_t bits_per_sample = 0u;
    const uint8_t* pcm_data = nullptr;
    std::size_t pcm_bytes = 0u;

    std::size_t pos = 12u;
    while (pos + 8u <= size) {
        const uint8_t* hdr = wav_bytes + pos;
        const uint32_t chunk_size = detail::load_le32(hdr + 4u);
        const std::size_t data_pos = pos + 8u;
        if (data_pos + static_cast<std::size_t>(chunk_size) > size) {
            break;
        }
        if (std::memcmp(hdr, "fmt ", 4u) == 0 && chunk_size >= 16u) {
            audio_format    = detail::load_le16(wav_bytes + data_pos);
            channels        = detail::load_le16(wav_bytes + data_pos + 2u);
            sample_rate     = detail::load_le32(wav_bytes + data_pos + 4u);
            bits_per_sample = detail::load_le16(wav_bytes + data_pos + 14u);
        } else if (std::memcmp(hdr, "data", 4u) == 0) {
            pcm_data  = wav_bytes + data_pos;
            pcm_bytes = static_cast<std::size_t>(chunk_size);
        }
        const std::size_t adv = (static_cast<std::size_t>(chunk_size) + 1u) & ~std::size_t(1u);
        pos = data_pos + adv;
    }

    if (pcm_data == nullptr || channels == 0u || sample_rate == 0u) {
        return verify(nullptr, 0u, 0u, 0u, &meta, "", cfg);
    }

    std::vector<float> pcm_float;
    if (audio_format == 3u && bits_per_sample == 32u) {
        const std::size_t total_samples = pcm_bytes / 4u;
        pcm_float.resize(total_samples);
        std::memcpy(pcm_float.data(), pcm_data, total_samples * sizeof(float));
    } else if (audio_format == 1u && bits_per_sample == 16u) {
        const std::size_t total_samples = pcm_bytes / 2u;
        pcm_float.resize(total_samples);
        constexpr float kInv32768 = 1.0f / 32768.0f;
        for (std::size_t i = 0; i < total_samples; ++i) {
            const uint16_t u = detail::load_le16(pcm_data + i * 2u);
            const int16_t s = static_cast<int16_t>(u);
            pcm_float[i] = static_cast<float>(s) * kInv32768;
        }
    } else if (audio_format == 1u && bits_per_sample == 24u) {
        const std::size_t total_samples = pcm_bytes / 3u;
        pcm_float.resize(total_samples);
        constexpr float kInv8388608 = 1.0f / 8388608.0f;
        for (std::size_t i = 0; i < total_samples; ++i) {
            const uint32_t b0 = pcm_data[i * 3u];
            const uint32_t b1 = pcm_data[i * 3u + 1u];
            const uint32_t b2 = pcm_data[i * 3u + 2u];
            int32_t v = static_cast<int32_t>((b2 << 24u) | (b1 << 16u) | (b0 << 8u)) >> 8;
            pcm_float[i] = static_cast<float>(v) * kInv8388608;
        }
    } else {
        return verify(nullptr, 0u, 0u, 0u, &meta, "", cfg);
    }

    const std::size_t frame_count = pcm_float.size() / static_cast<std::size_t>(channels);
    return verify(pcm_float.data(), frame_count, sample_rate, channels, &meta, "", cfg);
}


inline VerifyResult verify_wav_file(const std::string& path, const VerifyConfig& cfg = {}) {
    const WavMetadataInfo meta = read_wav_metadata_file(path);
    if (meta.has_wauv_chunk && meta.crc_valid && !cfg.always_run_dsp) {
        return verify(nullptr, 0u, meta.sample_rate, 0u, &meta, "", cfg);
    }
    std::ifstream in(path, std::ios::binary | std::ios::ate);
    if (!in) {
        return VerifyResult{};
    }
    const std::streamsize sz = in.tellg();
    if (sz <= 0) {
        return VerifyResult{};
    }
    std::vector<uint8_t> bytes(static_cast<std::size_t>(sz));
    in.seekg(0, std::ios::beg);
    if (!in.read(reinterpret_cast<char*>(bytes.data()), sz)) {
        return VerifyResult{};
    }
    return verify_wav_bytes(bytes.data(), bytes.size(), cfg);
}

} // namespace watermark
} // namespace wauvio
