#pragma once

#include "common.hpp"

namespace wauvio {
    namespace detail {
        /// Everything read from a WAV file: samples per channel plus Wauvio's provenance tags.
        struct WavContents {
            int sample_rate = 44100;
            std::vector<std::vector<float>> channels;
            uint8_t provenance  = PROVENANCE_NONE;
            bool    watermarked = false;
            uint8_t sub_flags   = SUB_NONE;
            std::vector<SingerTag> singers;
            size_t frames() const { return channels.empty() ? 0 : channels[0].size(); }
        };

        /// The library's one WAV parser: 8/16/24/32-bit PCM and 32-bit float, plain or
        /// WAVE_FORMAT_EXTENSIBLE. `who` is the caller's name, used in error messages.
        inline WavContents read_wav_contents(const std::string& path, const char* who) {
            FILE* f = std::fopen(path.c_str(), "rb");
            if (!f) throw std::runtime_error(std::string(who) + ": cannot open " + path);
            std::vector<unsigned char> d;
            unsigned char tmp[65536]; size_t got;
            while ((got = std::fread(tmp, 1, sizeof tmp, f)) > 0) d.insert(d.end(), tmp, tmp + got);
            std::fclose(f);
            auto u16 = [&](size_t o) { return static_cast<uint32_t>(d[o]) | (static_cast<uint32_t>(d[o + 1]) << 8); };
            auto u32 = [&](size_t o) { return u16(o) | (u16(o + 2) << 16); };
            if (d.size() < 12 || std::memcmp(d.data(), "RIFF", 4) || std::memcmp(d.data() + 8, "WAVE", 4))
                throw std::runtime_error(std::string(who) + ": not a RIFF/WAVE file: " + path);
            int fmt_tag = 0, ch = 0, bits = 0, sr = 0; size_t data_off = 0, data_len = 0;
            uint8_t wav_prov = PROVENANCE_NONE;
            bool wav_watermarked = false;
            uint8_t wav_sub = SUB_NONE;
            std::vector<SingerTag> wav_singers;
            for (size_t o = 12; o + 8 <= d.size();) {
                const size_t len = u32(o + 4);
                if (!std::memcmp(d.data() + o, "fmt ", 4) && o + 8 + 16 <= d.size()) {
                    fmt_tag = static_cast<int>(u16(o + 8)); ch = static_cast<int>(u16(o + 10));
                    sr = static_cast<int>(u32(o + 12)); bits = static_cast<int>(u16(o + 22));
                    if (fmt_tag == 0xFFFE && len >= 26 && o + 8 + 26 <= d.size()) fmt_tag = static_cast<int>(u16(o + 8 + 24));
                } else if (!std::memcmp(d.data() + o, "data", 4) && data_off == 0) {
                    data_off = o + 8; data_len = std::min(len, d.size() - data_off);
                } else if (!std::memcmp(d.data() + o, "wauv", 4) && len >= 36 && o + 8 + 36 <= d.size()) {
                    if (!std::memcmp(d.data() + o + 8, "WVWM", 4)) {
                        const uint32_t wflags = u32(o + 32);
                        if ((wflags & 1u) != 0u) wav_watermarked = true;
                        const uint8_t origin_bits = static_cast<uint8_t>((wflags >> 2u) & 0x03u);
                        if (origin_bits != 0u) wav_prov = static_cast<uint8_t>(wav_prov | origin_bits);
                        const size_t body_avail = std::min(len, d.size() - (o + 8));
                        if (body_avail >= 42 && !std::memcmp(d.data() + o + 8 + 36, "WEX1", 4)) {
                            wav_sub = static_cast<uint8_t>(wav_sub | (d[o + 8 + 40] & 0x0Fu));
                            const size_t scount = d[o + 8 + 41];
                            size_t soff = o + 8 + 42;
                            const size_t send = o + 8 + body_avail;
                            for (size_t si = 0; si < scount && soff + 3 <= send; ++si) {
                                const uint8_t sgen = d[soff];
                                const bool soff_flag = d[soff + 1] != 0;
                                const size_t slen = d[soff + 2];
                                soff += 3;
                                if (soff + slen > send) break;
                                if (sgen != 1u && slen > 0) {
                                    SingerTag tag;
                                    tag.id.assign(reinterpret_cast<const char*>(d.data() + soff), slen);
                                    tag.gen = (sgen == VOCAL_GEN_V2 || sgen == VOCAL_GEN_V3 || sgen == VOCAL_GEN_V4) ? sgen : VOCAL_GEN_NONE;
                                    tag.official = soff_flag || is_official_singer_id(tag.id);
                                    merge_singers(wav_singers, { tag });
                                }
                                soff += slen;
                            }
                        }
                    }
                } else if (!std::memcmp(d.data() + o, "LIST", 4) && len >= 4 && o + 8 + len <= d.size() &&
                           !std::memcmp(d.data() + o + 8, "INFO", 4)) {
                    size_t sub = o + 12;
                    const size_t list_end = o + 8 + len;
                    while (sub + 8 <= list_end) {
                        const size_t slen = u32(sub + 4);
                        if (sub + 8 + slen > list_end) break;
                        if (!std::memcmp(d.data() + sub, "ISFT", 4) && slen > 0) {
                            std::string sw(reinterpret_cast<const char*>(d.data() + sub + 8), slen);
                            while (!sw.empty() && sw.back() == '\0') sw.pop_back();
                            if (sw == "Wauvio-USER+COMPOSE") wav_prov = static_cast<uint8_t>(wav_prov | PROVENANCE_USER_AND_COMPOSE);
                            else if (sw == "Wauvio-COMPOSE") wav_prov = static_cast<uint8_t>(wav_prov | PROVENANCE_COMPOSE);
                            else if (sw == "Wauvio-USER" || sw == "Wauvio-CPP") wav_prov = static_cast<uint8_t>(wav_prov | PROVENANCE_USER);
                        }
                        const size_t sstep = 8 + slen + (slen & 1);
                        if (sstep < 8 || sstep > list_end - sub) break;
                        sub += sstep;
                    }
                }
                const size_t step = 8 + len + (len & 1);
                if (step < 8 || step > d.size() - o) break;
                o += step;
            }
            if (!ch || sr <= 0 || !data_off) throw std::runtime_error(std::string(who) + ": missing fmt/data chunk: " + path);
            const bool is_float = (fmt_tag == 3);
            if (!(fmt_tag == 1 || fmt_tag == 3) || !(bits == 8 || bits == 16 || bits == 24 || bits == 32) || (is_float && bits != 32))
                throw std::runtime_error(std::string(who) + ": unsupported sample format in " + path);
            const size_t bps = static_cast<size_t>(bits / 8), frames = data_len / (bps * static_cast<size_t>(ch));
            WavContents out; out.sample_rate = sr; out.provenance = wav_prov; out.watermarked = wav_watermarked; out.sub_flags = wav_sub; out.singers = std::move(wav_singers); out.channels.assign(static_cast<size_t>(ch), std::vector<float>(frames));
            for (size_t i = 0; i < frames; ++i)
                for (int c = 0; c < ch; ++c) {
                    const unsigned char* p = d.data() + data_off + (i * static_cast<size_t>(ch) + static_cast<size_t>(c)) * bps;
                    float v;
                    if (is_float) { float x; std::memcpy(&x, p, 4); v = x; }
                    else if (bits == 8)  v = (static_cast<int>(p[0]) - 128) / 128.0f;
                    else if (bits == 16) v = static_cast<int16_t>(p[0] | (p[1] << 8)) / 32768.0f;
                    else if (bits == 24) { uint32_t u = (static_cast<uint32_t>(p[0]) << 8) | (static_cast<uint32_t>(p[1]) << 16) | (static_cast<uint32_t>(p[2]) << 24); int32_t x = static_cast<int32_t>(u); v = static_cast<float>(x / 2147483648.0); }
                    else { int32_t x = static_cast<int32_t>(static_cast<uint32_t>(p[0]) | (static_cast<uint32_t>(p[1]) << 8) |
                                                            (static_cast<uint32_t>(p[2]) << 16) | (static_cast<uint32_t>(p[3]) << 24));
                        v = static_cast<float>(x / 2147483648.0); }
                    out.channels[static_cast<size_t>(c)][i] = v;
                }
            return out;
        }
    }
}
