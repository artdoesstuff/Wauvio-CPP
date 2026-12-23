// Browser entry points for the Wauvio watermark verifier. Everything here only wraps wauvio/core/watermark.hpp.
#include "wauvio/core/watermark.hpp"

#include <cstdio>
#include <cstdlib>
#include <string>

using namespace wauvio::watermark;
#define EXPORT(name) extern "C" __attribute__((export_name(name)))

namespace {
    std::vector<KnownMark> g_known;
    std::vector<float> g_pcm;       // interleaved
    uint32_t g_rate = 0, g_channels = 0;
    Key g_key = Key::default_key();
    std::string g_out;

    std::string quote(const std::string& s) {
        std::string o = "\"";
        for (unsigned char c : s) {
            char b[8];
            if (c < 0x20 || c == '"' || c == '\\') { std::snprintf(b, sizeof b, "\\u%04x", c); o += b; }
            else o += static_cast<char>(c);
        }
        return o + "\"";
    }
    std::string number(double v) { char b[32]; std::snprintf(b, sizeof b, "%.4f", v); return b; }

    /// What one mark says about its file.
    std::string describe(uint64_t payload, uint8_t flags4) {
        uint16_t version = 0, official = 0;
        uint64_t id = 0;
        unpack_payload(payload, version, id);
        uint8_t sub = kSubNone, gens = 0;
        bool custom = false;
        std::vector<SingerInfo> singers;
        if (flags4 & kFlagExtendedPayload) {
            uint64_t track = 0;
            unpack_extended_low40(id, sub, gens, custom, official, track);
            populate_singers_from_dsp_masks(official, gens, custom, singers);
            id = track;
        }
        char hex[24];
        std::snprintf(hex, sizeof hex, "%016llx", static_cast<unsigned long long>(payload));
        return std::string("{\"payload\":\"") + hex + "\",\"flags\":" + std::to_string(flags4) +
               ",\"version\":\"" + std::to_string(version >> 10) + "." + std::to_string((version >> 4) & 63) + "." +
               std::to_string(version & 15) + "\",\"id\":\"" + std::to_string(id) + "\",\"origin\":" +
               quote(origin_software_label(origin_from_flags(flags4))) + ",\"parts\":" + quote(format_sub_flags(sub)) +
               ",\"singers\":" + quote(format_singers_list(singers, gens, custom)) + "}";
    }

    const char* report(const VerifyResult& r) {
        g_out = "{\"detected\":" + std::string(r.dsp_detected ? "true" : "false") + ",\"ambiguous\":" +
                (r.id_ambiguous ? "true" : "false") + ",\"sigma\":" + number(r.confidence_sigma) + ",\"match\":" +
                number(r.match_score) + ",\"speed\":" + number(r.speed) + ",\"pitch\":" + number(r.pitch) + ",\"marks\":[";
        for (std::size_t i = 0; i < r.marks.size(); ++i) {
            if (i) g_out += ',';
            g_out += describe(r.marks[i].payload, r.marks[i].flags4);
        }
        g_out += "]}";
        return g_out.c_str();
    }

    VerifyConfig config() {
        VerifyConfig c;
        c.key   = g_key;
        c.known = g_known;
        return c;
    }
}

EXPORT("alloc")   void* web_alloc(std::size_t n) { return std::malloc(n); }
EXPORT("release") void web_release(void* p) { std::free(p); }

EXPORT("set_key") void web_set_key(int custom, uint32_t low, uint32_t high) {
    g_key = custom ? Key::from_uint64((static_cast<uint64_t>(high) << 32) | low) : Key::default_key();
}
EXPORT("clear_known") void web_clear_known() { g_known.clear(); }
EXPORT("add_known") void web_add_known(uint32_t low, uint32_t high, int flags) {
    g_known.push_back({(static_cast<uint64_t>(high) << 32) | low, static_cast<uint8_t>(flags)});
}

/// Room for `frames` interleaved frames; the caller fills it and then calls check().
EXPORT("audio") float* web_audio(std::size_t frames, uint32_t channels, uint32_t rate) {
    g_channels = channels;
    g_rate     = rate;
    g_pcm.assign(frames * channels, 0.0f);
    return g_pcm.data();
}

/// The file label: what the WAV says about itself, which anyone could have written.
EXPORT("label") const char* web_label(const uint8_t* bytes, std::size_t size) {
    const WavMetadataInfo m = read_wav_metadata(bytes, size);
    if (!m.has_wauv_chunk || !m.crc_valid) return "null";
    uint16_t version = 0;
    uint64_t id = 0;
    unpack_payload(m.payload, version, id);
    if (m.sub_flags != kSubNone || !m.singers.empty()) id &= 0xFFFFu;
    g_out = "{\"version\":\"" + std::to_string(m.engine_version >> 10) + "." + std::to_string((m.engine_version >> 4) & 63) +
            "." + std::to_string(m.engine_version & 15) + "\",\"id\":\"" + std::to_string(id) + "\",\"origin\":" +
            quote(origin_software_label(m.origin)) + ",\"parts\":" + quote(format_sub_flags(m.sub_flags)) +
            ",\"singers\":" + quote(format_singers_list(m.singers)) + "}";
    return g_out.c_str();
}

EXPORT("check") const char* web_check() {
    return report(verify(g_pcm.data(), g_pcm.size() / g_channels, g_rate, g_channels, config()));
}

/// Looks for a changed speed in part `n` of `parts`, so that the page can show progress. mode: 1 standard, 2 deep.
EXPORT("search") const char* web_search(int mode, std::size_t n, std::size_t parts) {
    const std::size_t frames = g_pcm.size() / g_channels;
    const std::size_t len    = std::min<std::size_t>(frames, static_cast<std::size_t>(g_rate) * 15u);
    const std::size_t start  = static_cast<std::size_t>((static_cast<double>(n) + 0.5) / static_cast<double>(parts) *
                                                       static_cast<double>(frames - len));
    VerifyConfig c    = config();
    c.speed_search    = mode == 2 ? SpeedSearch::Deep : SpeedSearch::Standard;
    c.search_segments = 1;
    return report(verify(g_pcm.data() + start * g_channels, len, g_rate, g_channels, c));
}
