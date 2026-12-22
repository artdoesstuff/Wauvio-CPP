#pragma once
// WVB2 on-disk structures for Spectral HNM voicebanks.
// Little-endian, POD, deterministic, 16-byte aligned sections, IEEE CRC-32 footer.
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace wauvio {
    namespace vocal {
        namespace v4 {

            constexpr char     WVB_MAGIC[4]      = { 'W', 'V', 'B', '2' };
            constexpr uint16_t WVB_VERSION_MAJOR = 2, WVB_VERSION_MINOR = 0;
            constexpr uint32_t WVB_NONE          = 0xFFFFFFFFu;
            constexpr uint8_t  WVB_CTX_NONE      = 255;
            constexpr uint32_t WVB_MAX_SECTIONS  = 32;
            constexpr uint32_t WVB_MAX_LAYERS    = 8;
            constexpr uint32_t WVB_STYLE_BITS    = 61;

            // Default spectral analysis grid: 48 mel-spaced log-amplitude bands (60 Hz .. 14 kHz) + 8 aperiodicity bands.
            constexpr uint32_t WVB_DEFAULT_BINS  = 96;
            constexpr uint32_t WVB_DEFAULT_AP    = 8;
            constexpr float    WVB_FMIN_HZ       = 60.0f;
            constexpr float    WVB_FMAX_HZ       = 14000.0f;

            enum SectionFlag : uint32_t { SEC_REQUIRED = 1u };
            enum HeadFlag    : uint32_t { HEAD_FLAT_BAKED = 1u, HEAD_WIDE_STYLE_MASK = 2u };
            enum UnitType    : uint8_t  { UT_CV_ONSET = 0, UT_STEADY_VOWEL = 1, UT_N_TSU = 2, UT_COUNT = 3 };
            enum UnitFlag    : uint8_t  { UF_LOOPABLE = 1, UF_PHRASE_INITIAL = 2 };

            constexpr uint32_t make_tag(char a, char b, char c, char d) {
                return uint32_t(uint8_t(a)) | uint32_t(uint8_t(b)) << 8 | uint32_t(uint8_t(c)) << 16 | uint32_t(uint8_t(d)) << 24;
            }
            constexpr uint32_t TAG_HEAD = make_tag('H','E','A','D'),
                               TAG_PROF = make_tag('P','R','O','F'),
                               TAG_UNIT = make_tag('U','N','I','T'),
                               TAG_SPEC = make_tag('S','P','E','C'),
                               TAG_FOOT = make_tag('F','O','O','T');

#pragma pack(push, 1)
            struct FileHeader {
                char     magic[4];
                uint16_t version_major, version_minor;
                uint32_t header_size, section_count;
                uint64_t table_offset, file_size;
            };
            struct SectionEntry {
                uint32_t tag, flags;
                uint64_t offset, size;
            };
            struct HeadBlock {
                uint32_t sample_rate, hop_samples, n_bins, n_ap;
                uint32_t unit_count, layer_count;
                int16_t  grid_low_midi;
                uint16_t grid_step_cents, grid_count, persona_count;
                uint32_t flags;
                float    fmin_hz, fmax_hz;
                uint64_t style_mask;
                float    layer_vel[8];
                uint32_t style_mask_high;   ///< style bits 64 and up, valid with HEAD_WIDE_STYLE_MASK
                uint32_t reserved[2];

                // One bit per name in profile_detail::style_names(), then one for "devoicing".
                // Banks from before HEAD_WIDE_STYLE_MASK folded bits 64 and up onto the low ones.
                bool style_bit(size_t i) const noexcept {
                    if (i >= 64 && (flags & HEAD_WIDE_STYLE_MASK)) return i < 96 && ((style_mask_high >> (i - 64)) & 1u);
                    return (style_mask >> (i & 63)) & 1u;
                }
                void set_style_bit(size_t i) noexcept {
                    flags |= HEAD_WIDE_STYLE_MASK;
                    if (i < 64)      style_mask |= uint64_t(1) << i;
                    else if (i < 96) style_mask_high |= uint32_t(1) << (i - 64);
                }
            };
            struct UnitRecord {
                uint32_t id;
                uint8_t  type, layer, persona, flags;
                uint16_t mora_key;
                uint8_t  surf, vowel, prev_vowel, reserved_b;
                uint32_t frame_offset, frame_count;
                uint32_t vowel_onset_frame, loop_start_frame, loop_end_frame;
                float    f0_hz;
                int16_t  midi, cents;
                float    rms;
                uint32_t seed;
                uint16_t reserved_u;
                uint32_t reserved[3];
            };
            struct FootBlock {
                uint32_t crc32, flags;
                uint64_t covered;
            };
#pragma pack(pop)

            static_assert(sizeof(FileHeader)   == 32, "FileHeader size");
            static_assert(sizeof(SectionEntry) == 24, "SectionEntry size");
            static_assert(sizeof(HeadBlock)    == 96, "HeadBlock size");
            static_assert(sizeof(UnitRecord)   == 64, "UnitRecord size");
            static_assert(sizeof(FootBlock)    == 16, "FootBlock size");

            inline bool host_is_little_endian() { const uint16_t x = 1; uint8_t b; std::memcpy(&b, &x, 1); return b == 1; }
            inline uint64_t align16(uint64_t x) { return (x + 15u) & ~uint64_t(15); }

            // mora_key: bits 0..2 vowel, 3 palatal, 4 labial, 5..10 surf.
            inline uint16_t make_mora_key(int surf, int vowel, bool palatal, bool labial) {
                return uint16_t((vowel & 7) | (palatal ? 8 : 0) | (labial ? 16 : 0) | ((surf & 63) << 5));
            }

            // Mel frequency scale for spectral envelope and aperiodicity bands.
            inline double hz_to_mel(double hz) { return 2595.0 * std::log10(1.0 + std::max(0.0, hz) / 700.0); }
            inline double mel_to_hz(double mel) { return 700.0 * (std::pow(10.0, mel / 2595.0) - 1.0); }

            inline std::vector<float> make_mel_freqs(uint32_t count, float fmin_hz, float fmax_hz) {
                std::vector<float> out(count, fmin_hz);
                if (count <= 1) return out;
                const double m0 = hz_to_mel(fmin_hz), m1 = hz_to_mel(fmax_hz);
                for (uint32_t i = 0; i < count; ++i)
                    out[i] = float(mel_to_hz(m0 + (m1 - m0) * double(i) / double(count - 1)));
                return out;
            }

            // Frame layout in SPEC: [n_bins log-env][n_ap aperiodicity][voicing][gain] as float16.
            inline uint32_t spec_frame_floats(uint32_t n_bins, uint32_t n_ap) { return n_bins + n_ap + 2u; }

            // IEEE CRC-32.
            inline uint32_t crc32_update(uint32_t crc, const void* data, size_t n) {
                static const struct T {
                    uint32_t t[256];
                    T() {
                        for (uint32_t i = 0; i < 256; ++i) {
                            uint32_t c = i;
                            for (int k = 0; k < 8; ++k) c = (c & 1) ? 0xEDB88320u ^ (c >> 1) : c >> 1;
                            t[i] = c;
                        }
                    }
                } tab;
                const uint8_t* p = static_cast<const uint8_t*>(data);
                crc = ~crc;
                for (size_t i = 0; i < n; ++i) crc = tab.t[(crc ^ p[i]) & 255u] ^ (crc >> 8);
                return ~crc;
            }

            // Deterministic software IEEE binary16 <-> binary32.
            inline float f16_to_f32(uint16_t h) {
                const uint32_t s = uint32_t(h & 0x8000u) << 16;
                uint32_t e = (h >> 10) & 31u, m = h & 1023u, o;
                if (e == 0) {
                    if (m == 0) o = s;
                    else { e = 1; while (!(m & 1024u)) { m <<= 1; --e; } m &= 1023u; o = s | ((e + 112u) << 23) | (m << 13); }
                } else if (e == 31) o = s | 0x7F800000u | (m << 13);
                else o = s | ((e + 112u) << 23) | (m << 13);
                float f; std::memcpy(&f, &o, 4); return f;
            }
            inline uint16_t f32_to_f16(float f) {
                uint32_t x; std::memcpy(&x, &f, 4);
                const uint32_t s = (x >> 16) & 0x8000u;
                const int32_t e = int32_t((x >> 23) & 255u) - 127 + 15;
                uint32_t m = x & 0x7FFFFFu;
                if (((x >> 23) & 255u) == 255u) return uint16_t(s | 0x7C00u | (m ? 0x200u : 0u));
                if (e >= 31) return uint16_t(s | 0x7C00u);
                if (e <= 0) {
                    if (e < -10) return uint16_t(s);
                    m |= 0x800000u;
                    const int sh = 14 - e;
                    uint32_t r = m >> sh;
                    const uint32_t rem = m & ((1u << sh) - 1u), half = 1u << (sh - 1);
                    if (rem > half || (rem == half && (r & 1u))) ++r;
                    return uint16_t(s | r);
                }
                uint32_t r = (uint32_t(e) << 10) | (m >> 13);
                const uint32_t rem = m & 0x1FFFu;
                if (rem > 0x1000u || (rem == 0x1000u && (r & 1u))) ++r;
                return uint16_t(s | r);
            }

            // One decoded spectral frame (env in log-amplitude ln(amp + eps), ap in [0,1], voicing in [0,1], gain >= 0).
            struct SpecFrame {
                std::vector<float> env;
                std::vector<float> ap;
                float voicing = 0.f;
                float gain = 0.f;

                void resize(uint32_t nb, uint32_t na) {
                    env.assign(nb, -12.f);
                    ap.assign(na, 1.f);
                    voicing = 0.f;
                    gain = 0.f;
                }
            };

        }
    }
}
