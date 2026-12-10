#pragma once
// WvbBank: loads and validates a WVB2 spectral voicebank.
#include "format.hpp"
#include "../yune-v3/voices/profile.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <memory>

namespace wauvio {
    namespace vocal {
        namespace v4 {

            struct OpenOptions {
                bool verify_checksum = true;
            };

            class WvbBank {
            public:
                struct IdRange {
                    const uint32_t* begin;
                    const uint32_t* end;
                    size_t size() const { return size_t(end - begin); }
                };

                WvbBank() = default;
                bool open(const std::string& path, std::string* err = nullptr, OpenOptions opt = {}) {
                    FILE* f = std::fopen(path.c_str(), "rb");
                    if (!f) return fail(err, "cannot open " + path);
                    std::fseek(f, 0, SEEK_END);
                    const long n = std::ftell(f);
                    std::fseek(f, 0, SEEK_SET);
                    if (n <= 0) { std::fclose(f); return fail(err, "empty or unreadable file " + path); }
                    std::vector<uint8_t> raw(static_cast<size_t>(n));
                    const size_t got = std::fread(raw.data(), 1, size_t(n), f);
                    std::fclose(f);
                    if (got != size_t(n)) return fail(err, "short read of " + path);
                    return open_memory(std::move(raw), err, opt);
                }

                bool open_memory(std::vector<uint8_t>&& raw, std::string* err = nullptr, OpenOptions opt = {}) {
                    clear();
                    if (!host_is_little_endian()) return fail(err, "big-endian hosts are not supported");
                    if (raw.size() < sizeof(FileHeader)) return fail(err, "file too small");
                    buf_ = std::move(raw);
                    std::string e;
                    if (!parse(e, opt)) { clear(); return fail(err, e); }
                    return true;
                }

                bool open_memory(const void* data, size_t n, std::string* err = nullptr, OpenOptions opt = {}) {
                    if (!data || n < sizeof(FileHeader)) { clear(); return fail(err, "file too small"); }
                    std::vector<uint8_t> copy(static_cast<const uint8_t*>(data), static_cast<const uint8_t*>(data) + n);
                    return open_memory(std::move(copy), err, opt);
                }

                bool is_open() const { return open_ && !buf_.empty(); }
                const HeadBlock& head() const { return head_; }
                uint32_t sample_rate() const { return head_.sample_rate; }
                uint32_t hop_samples() const { return head_.hop_samples; }
                uint32_t n_bins() const { return head_.n_bins; }
                uint32_t n_ap() const { return head_.n_ap; }
                uint32_t unit_count() const { return head_.unit_count; }
                uint32_t layer_count() const { return head_.layer_count; }
                const UnitRecord& unit(uint32_t i) const { return units_ptr()[i]; }
                bool has_profile() const { return has_profile_; }
                const std::string& profile_text() const { return prof_text_; }
                const v3::VoiceProfile& profile() const { return profile_; }
                const std::vector<float>& env_freqs() const { return env_freqs_; }
                const std::vector<float>& ap_freqs() const { return ap_freqs_; }

                bool style_honored(const std::string& name) const {
                    const auto& nm = v3::profile_detail::style_names();
                    for (size_t i = 0; i < nm.size(); ++i)
                        if (nm[i] == name) return (head_.style_mask >> i) & 1u;
                    if (name == "devoicing") return (head_.style_mask >> nm.size()) & 1u;
                    return false;
                }

                IdRange by_mora(uint16_t key) const {
                    const uint32_t* b = order_.data();
                    const uint32_t* e = b + order_.size();
                    auto lo = std::lower_bound(b, e, key, [&](uint32_t i, uint16_t k) { return units_ptr()[i].mora_key < k; });
                    auto hi = std::upper_bound(lo, e, key, [&](uint16_t k, uint32_t i) { return k < units_ptr()[i].mora_key; });
                    return { lo, hi };
                }

                uint32_t index_of_id(uint32_t id) const {
                    auto it = std::lower_bound(by_id_.begin(), by_id_.end(), id, [&](uint32_t i, uint32_t v) { return units_ptr()[i].id < v; });
                    return (it != by_id_.end() && units_ptr()[*it].id == id) ? *it : WVB_NONE;
                }

                // Reads one decoded spectral frame from unit `ui` at local frame index `fi`.
                void read_frame(uint32_t ui, uint32_t fi, SpecFrame& out) const {
                    const UnitRecord& u = units_ptr()[ui];
                    const uint32_t clamped = fi < u.frame_count ? fi : (u.frame_count > 0 ? u.frame_count - 1u : 0u);
                    const uint32_t stride = spec_frame_floats(head_.n_bins, head_.n_ap);
                    const uint8_t* p = spec_ptr() + (uint64_t(u.frame_offset) + uint64_t(clamped)) * uint64_t(stride) * 2u;
                    out.env.resize(head_.n_bins);
                    out.ap.resize(head_.n_ap);
                    auto rd = [&](uint32_t idx) { uint16_t h; std::memcpy(&h, p + 2u * idx, 2); return f16_to_f32(h); };
                    for (uint32_t k = 0; k < head_.n_bins; ++k) out.env[k] = rd(k);
                    for (uint32_t k = 0; k < head_.n_ap; ++k) out.ap[k] = std::max(0.f, std::min(1.f, rd(head_.n_bins + k)));
                    out.voicing = std::max(0.f, std::min(1.f, rd(head_.n_bins + head_.n_ap)));
                    out.gain    = std::max(0.f, rd(head_.n_bins + head_.n_ap + 1u));
                }

                // Reads an interpolated spectral frame at fractional frame position `fpos` (zero temporary allocations).
                void read_frame_interp(uint32_t ui, double fpos, SpecFrame& out) const {
                    const UnitRecord& u = units_ptr()[ui];
                    if (u.frame_count == 0) { out.resize(head_.n_bins, head_.n_ap); return; }
                    if (fpos <= 0.0) { read_frame(ui, 0, out); return; }
                    if (fpos >= double(u.frame_count - 1u)) { read_frame(ui, u.frame_count - 1u, out); return; }
                    const uint32_t i0 = uint32_t(fpos);
                    const float t = float(fpos - double(i0));
                    const uint32_t stride = spec_frame_floats(head_.n_bins, head_.n_ap);
                    const uint64_t fbytes = uint64_t(stride) * 2u;
                    const uint8_t* p0 = spec_ptr() + (uint64_t(u.frame_offset) + uint64_t(i0)) * fbytes;
                    const uint8_t* p1 = p0 + fbytes;
                    auto rd = [](const uint8_t* p, uint32_t idx) { uint16_t h; std::memcpy(&h, p + 2u * idx, 2); return f16_to_f32(h); };
                    out.env.resize(head_.n_bins);
                    out.ap.resize(head_.n_ap);
                    for (uint32_t k = 0; k < head_.n_bins; ++k) {
                        const float a = rd(p0, k), b = rd(p1, k);
                        out.env[k] = a + (b - a) * t;
                    }
                    for (uint32_t k = 0; k < head_.n_ap; ++k) {
                        const float a = std::max(0.f, std::min(1.f, rd(p0, head_.n_bins + k)));
                        const float b = std::max(0.f, std::min(1.f, rd(p1, head_.n_bins + k)));
                        out.ap[k] = a + (b - a) * t;
                    }
                    const float va = std::max(0.f, std::min(1.f, rd(p0, head_.n_bins + head_.n_ap)));
                    const float vb = std::max(0.f, std::min(1.f, rd(p1, head_.n_bins + head_.n_ap)));
                    out.voicing = va + (vb - va) * t;
                    const float ga = std::max(0.f, rd(p0, head_.n_bins + head_.n_ap + 1u));
                    const float gb = std::max(0.f, rd(p1, head_.n_bins + head_.n_ap + 1u));
                    out.gain = ga + (gb - ga) * t;
                }

            private:
                std::vector<uint8_t> buf_;
                HeadBlock head_{};
                size_t units_off_ = 0;
                size_t spec_off_ = 0;
                bool open_ = false;
                const UnitRecord* units_ptr() const noexcept { return reinterpret_cast<const UnitRecord*>(buf_.data() + units_off_); }
                const uint8_t* spec_ptr() const noexcept { return buf_.data() + spec_off_; }
                bool has_profile_ = false;
                std::string prof_text_;
                v3::VoiceProfile profile_;
                std::vector<uint32_t> order_, by_id_;
                std::vector<float> env_freqs_, ap_freqs_;

                static bool fail(std::string* err, const std::string& m) { if (err) *err = m; return false; }
                static bool inb(uint64_t off, uint64_t sz, uint64_t tot) { return off <= tot && sz <= tot - off; }

                void clear() {
                    buf_.clear(); head_ = HeadBlock{}; units_off_ = 0; spec_off_ = 0; open_ = false;
                    has_profile_ = false; prof_text_.clear(); profile_ = v3::VoiceProfile();
                    order_.clear(); by_id_.clear(); env_freqs_.clear(); ap_freqs_.clear();
                }

                bool parse(std::string& e, const OpenOptions& opt) {
                    const uint8_t* base = buf_.data();
                    const uint64_t total = buf_.size();
                    FileHeader fh; std::memcpy(&fh, base, sizeof fh);
                    if (std::memcmp(fh.magic, WVB_MAGIC, 4) != 0) { e = "bad magic (not a WVB2 file)"; return false; }
                    if (fh.version_major != WVB_VERSION_MAJOR) { e = "unsupported major version"; return false; }
                    if (fh.header_size != sizeof(FileHeader) || fh.file_size != total) { e = "bad header or file_size"; return false; }
                    if (fh.section_count < 1 || fh.section_count > WVB_MAX_SECTIONS) { e = "bad section_count"; return false; }
                    if (fh.table_offset % 16 || !inb(fh.table_offset, uint64_t(fh.section_count) * sizeof(SectionEntry), total)) { e = "section table out of bounds"; return false; }

                    std::vector<SectionEntry> secs(fh.section_count);
                    std::memcpy(secs.data(), base + fh.table_offset, secs.size() * sizeof(SectionEntry));
                    for (const auto& s : secs) {
                        if (s.offset % 16 || !inb(s.offset, s.size, total)) { e = "section out of bounds or unaligned"; return false; }
                    }
                    auto find = [&](uint32_t tag) -> const SectionEntry* {
                        for (const auto& s : secs) if (s.tag == tag) return &s;
                        return nullptr;
                    };
                    const SectionEntry *sh = find(TAG_HEAD), *su = find(TAG_UNIT), *ss = find(TAG_SPEC), *sf = find(TAG_FOOT);
                    if (!sh || !su || !ss || !sf) { e = "missing mandatory section"; return false; }
                    if (sf->size != sizeof(FootBlock)) { e = "bad FOOT size"; return false; }
                    FootBlock ft; std::memcpy(&ft, base + sf->offset, sizeof ft);
                    if (ft.covered != sf->offset) { e = "bad FOOT coverage"; return false; }
                    if (opt.verify_checksum && crc32_update(0, base, size_t(sf->offset)) != ft.crc32) { e = "checksum mismatch"; return false; }

                    if (sh->size != sizeof(HeadBlock)) { e = "bad HEAD size"; return false; }
                    std::memcpy(&head_, base + sh->offset, sizeof head_);
                    if (head_.sample_rate < 8000 || head_.sample_rate > 192000 || head_.hop_samples < 16 || head_.hop_samples > head_.sample_rate) { e = "HEAD sample_rate/hop invalid"; return false; }
                    if (head_.n_bins < 8 || head_.n_bins > 256 || head_.n_ap < 1 || head_.n_ap > 64) { e = "HEAD n_bins/n_ap invalid"; return false; }
                    if (head_.layer_count < 1 || head_.layer_count > WVB_MAX_LAYERS || head_.persona_count < 1) { e = "HEAD layers/personas invalid"; return false; }
                    if (!(std::isfinite(head_.fmin_hz) && std::isfinite(head_.fmax_hz) && head_.fmin_hz > 10.f && head_.fmax_hz > head_.fmin_hz && head_.fmax_hz <= float(head_.sample_rate))) { e = "HEAD frequency range invalid"; return false; }

                    if (const SectionEntry* sp = find(TAG_PROF); sp && sp->size > 0) {
                        prof_text_.assign(reinterpret_cast<const char*>(base + sp->offset), size_t(sp->size));
                        std::string pe;
                        if (!v3::profile_from_text(prof_text_, profile_, &pe)) { e = "PROF: " + pe; return false; }
                        has_profile_ = true;
                    }

                    if (su->size != uint64_t(head_.unit_count) * sizeof(UnitRecord)) { e = "UNIT size mismatch"; return false; }
                    units_off_ = size_t(su->offset);
                    spec_off_  = size_t(ss->offset);
                    open_ = true;
                    const uint64_t frame_bytes = uint64_t(spec_frame_floats(head_.n_bins, head_.n_ap)) * 2u;
                    const uint64_t total_frames = frame_bytes > 0 ? ss->size / frame_bytes : 0;

                    for (uint32_t i = 0; i < head_.unit_count; ++i) {
                        const UnitRecord& u = units_ptr()[i];
                        if (u.type >= UT_COUNT || u.layer >= head_.layer_count || u.persona >= head_.persona_count) { e = "unit metadata out of range"; return false; }
                        if (u.frame_count == 0 || !inb(u.frame_offset, u.frame_count, total_frames)) { e = "unit frames out of bounds"; return false; }
                        if (u.vowel_onset_frame > u.frame_count) { e = "vowel_onset_frame out of bounds"; return false; }
                        if ((u.flags & UF_LOOPABLE) && !(u.loop_start_frame < u.loop_end_frame && u.loop_end_frame <= u.frame_count)) { e = "loop frames invalid"; return false; }
                    }

                    env_freqs_ = make_mel_freqs(head_.n_bins, head_.fmin_hz, head_.fmax_hz);
                    ap_freqs_  = make_mel_freqs(head_.n_ap, head_.fmin_hz, head_.fmax_hz);

                    by_id_.resize(head_.unit_count);
                    order_.resize(head_.unit_count);
                    for (uint32_t i = 0; i < head_.unit_count; ++i) by_id_[i] = order_[i] = i;
                    std::sort(by_id_.begin(), by_id_.end(), [&](uint32_t a, uint32_t b) { return units_ptr()[a].id < units_ptr()[b].id; });
                    for (size_t i = 1; i < by_id_.size(); ++i)
                        if (units_ptr()[by_id_[i]].id == units_ptr()[by_id_[i - 1]].id) { e = "duplicate unit id"; return false; }
                    std::sort(order_.begin(), order_.end(), [&](uint32_t a, uint32_t b) {
                        const UnitRecord &x = units_ptr()[a], &y = units_ptr()[b];
                        if (x.mora_key != y.mora_key) return x.mora_key < y.mora_key;
                        if (x.type != y.type)         return x.type < y.type;
                        if (x.layer != y.layer)       return x.layer < y.layer;
                        if (x.persona != y.persona)   return x.persona < y.persona;
                        if (x.midi != y.midi)         return x.midi < y.midi;
                        return x.id < y.id;
                    });
                    return true;
                }
            };

        }
    }
}
