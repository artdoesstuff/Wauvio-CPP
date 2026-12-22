#pragma once
// WvbWriter: builds deterministic WVB2 spectral voicebank files.
#include "format.hpp"
#include "../yune-v3/voices/profile.hpp"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <set>

namespace wauvio {
    namespace vocal {
        namespace v4 {

            struct UnitSpec {
                uint32_t id = WVB_NONE;
                uint8_t  type = UT_CV_ONSET, layer = 0, persona = 0, flags = 0;
                uint16_t mora_key = 0xFFFF;
                uint8_t  surf = 0, vowel = 0;
                bool     palatal = false, labial = false;
                uint8_t  prev_vowel = WVB_CTX_NONE;
                uint32_t vowel_onset_frame = 0, loop_start_frame = 0, loop_end_frame = 0;
                float    f0_hz = 220.f;
                int16_t  midi = 57, cents = 0;
                float    rms = 0.1f;
                uint32_t seed = 0;
                std::vector<SpecFrame> frames;
            };

            class WvbWriter {
            public:
                uint32_t sample_rate = 44100;
                uint32_t hop_samples = 220;
                uint32_t n_bins = WVB_DEFAULT_BINS;
                uint32_t n_ap   = WVB_DEFAULT_AP;
                uint32_t layer_count = 1;
                int16_t  grid_low_midi = 48;
                uint16_t grid_step_cents = 300, grid_count = 1, persona_count = 1;
                uint32_t flags = HEAD_FLAT_BAKED;
                float    fmin_hz = WVB_FMIN_HZ, fmax_hz = WVB_FMAX_HZ;
                std::set<size_t> honored_styles;   ///< style bits, see HeadBlock::set_style_bit()
                float    layer_vel[8] = { 0.7f, 0, 0, 0, 0, 0, 0, 0 };
                std::string profile_text;

                void set_profile(const v3::VoiceProfile& p) {
                    profile_text = v3::profile_to_text(p);
                    persona_count = uint16_t(std::max<size_t>(1, p.personas.names().size()));
                }
                bool honor(const std::string& name) {
                    const auto& nm = v3::profile_detail::style_names();
                    for (size_t i = 0; i < nm.size(); ++i)
                        if (nm[i] == name) { honored_styles.insert(i); return true; }
                    if (name == "devoicing") { honored_styles.insert(nm.size()); return true; }
                    return false;
                }
                static const std::vector<std::string>& v4_honored_fields() {
                    static const std::vector<std::string> f = {
                        "vibrato_depth", "vibrato_rate", "vibrato_delay", "vibrato_fade", "portamento",
                        "pitch_response", "overshoot", "scoop", "exit_fall", "drift", "micro",
                        "volume", "velocity_response", "compression", "pitch_loud", "pitch_snap",
                        "undershoot", "porta_interval", "exit_fall_min", "natural", "vib_shape",
                        "vib_accel", "mora_weighting", "brightness", "breathiness", "formant_shift", "air"
                    };
                    return f;
                }
                void honor_v4_defaults() { for (const std::string& n : v4_honored_fields()) honor(n); }
                void add_unit(UnitSpec u) { units_.push_back(std::move(u)); }
                size_t unit_count() const { return units_.size(); }

                bool build(std::vector<uint8_t>& out, std::string* err = nullptr) const {
                    auto fail = [&](const std::string& m) { if (err) *err = m; return false; };
                    if (units_.empty()) return fail("no units");
                    std::vector<uint8_t> unit_bytes(units_.size() * sizeof(UnitRecord));
                    std::vector<uint8_t> spec_bytes;
                    uint32_t frame_cursor = 0;

                    auto put_f16 = [&](float v) {
                        const uint16_t h = f32_to_f16(v);
                        spec_bytes.push_back(uint8_t(h & 255u));
                        spec_bytes.push_back(uint8_t(h >> 8));
                    };

                    for (size_t i = 0; i < units_.size(); ++i) {
                        const UnitSpec& s = units_[i];
                        if (s.frames.empty()) return fail("unit " + std::to_string(i) + ": empty frames");
                        UnitRecord r{};
                        r.id = s.id == WVB_NONE ? uint32_t(i + 1) : s.id;
                        r.type = s.type; r.layer = s.layer; r.persona = s.persona; r.flags = s.flags;
                        r.mora_key = s.mora_key == 0xFFFF ? make_mora_key(s.surf, s.vowel, s.palatal, s.labial) : s.mora_key;
                        r.surf = s.surf; r.vowel = s.vowel; r.prev_vowel = s.prev_vowel;
                        r.frame_offset = frame_cursor;
                        r.frame_count  = uint32_t(s.frames.size());
                        r.vowel_onset_frame = s.vowel_onset_frame;
                        r.loop_start_frame  = s.loop_start_frame;
                        r.loop_end_frame    = s.loop_end_frame;
                        r.f0_hz = s.f0_hz; r.midi = s.midi; r.cents = s.cents;
                        r.rms = s.rms; r.seed = s.seed;
                        std::memcpy(unit_bytes.data() + i * sizeof(UnitRecord), &r, sizeof r);
                        frame_cursor += r.frame_count;

                        for (const SpecFrame& fr : s.frames) {
                            if (fr.env.size() != n_bins || fr.ap.size() != n_ap)
                                return fail("unit " + std::to_string(i) + ": frame band count mismatch");
                            for (float v : fr.env) put_f16(v);
                            for (float v : fr.ap)  put_f16(v);
                            put_f16(fr.voicing);
                            put_f16(fr.gain);
                        }
                    }

                    HeadBlock h{};
                    h.sample_rate = sample_rate; h.hop_samples = hop_samples;
                    h.n_bins = n_bins; h.n_ap = n_ap;
                    h.unit_count = uint32_t(units_.size()); h.layer_count = layer_count;
                    h.grid_low_midi = grid_low_midi; h.grid_step_cents = grid_step_cents;
                    h.grid_count = grid_count; h.persona_count = persona_count;
                    h.flags = flags; h.fmin_hz = fmin_hz; h.fmax_hz = fmax_hz;
                    for (size_t i : honored_styles) h.set_style_bit(i);
                    std::memcpy(h.layer_vel, layer_vel, sizeof layer_vel);

                    std::vector<uint8_t> head(sizeof h); std::memcpy(head.data(), &h, sizeof h);
                    std::vector<uint8_t> prof(profile_text.begin(), profile_text.end());
                    std::vector<uint8_t> foot(sizeof(FootBlock), 0);

                    struct Sec { uint32_t tag, flags; const std::vector<uint8_t>* data; };
                    std::vector<Sec> secs = {
                        { TAG_HEAD, SEC_REQUIRED, &head },
                        { TAG_PROF, 0,            &prof },
                        { TAG_UNIT, SEC_REQUIRED, &unit_bytes },
                        { TAG_SPEC, SEC_REQUIRED, &spec_bytes },
                        { TAG_FOOT, SEC_REQUIRED, &foot }
                    };

                    FileHeader fh{};
                    std::memcpy(fh.magic, WVB_MAGIC, 4);
                    fh.version_major = WVB_VERSION_MAJOR; fh.version_minor = WVB_VERSION_MINOR;
                    fh.header_size = sizeof(FileHeader);
                    fh.section_count = uint32_t(secs.size());
                    fh.table_offset = sizeof(FileHeader);

                    std::vector<SectionEntry> table(secs.size());
                    uint64_t pos = align16(fh.table_offset + secs.size() * sizeof(SectionEntry));
                    for (size_t i = 0; i < secs.size(); ++i) {
                        table[i] = { secs[i].tag, secs[i].flags, pos, secs[i].data->size() };
                        pos = align16(pos + secs[i].data->size());
                    }
                    const uint64_t foot_off = table.back().offset;
                    out.assign(size_t(foot_off + sizeof(FootBlock)), 0);
                    fh.file_size = out.size();
                    std::memcpy(out.data(), &fh, sizeof fh);
                    std::memcpy(out.data() + fh.table_offset, table.data(), table.size() * sizeof(SectionEntry));
                    for (size_t i = 0; i + 1 < secs.size(); ++i)
                        if (!secs[i].data->empty())
                            std::memcpy(out.data() + table[i].offset, secs[i].data->data(), secs[i].data->size());
                    FootBlock ft{};
                    ft.crc32 = crc32_update(0, out.data(), size_t(foot_off));
                    ft.covered = foot_off;
                    std::memcpy(out.data() + foot_off, &ft, sizeof ft);
                    return true;
                }

                bool write(const std::string& path, std::string* err = nullptr) const {
                    std::vector<uint8_t> b;
                    if (!build(b, err)) return false;
                    std::ofstream f(path, std::ios::binary);
                    if (!f) { if (err) *err = "cannot write " + path; return false; }
                    f.write(reinterpret_cast<const char*>(b.data()), std::streamsize(b.size()));
                    if (!f) { if (err) *err = "write failed for " + path; return false; }
                    return true;
                }

            private:
                std::vector<UnitSpec> units_;
            };

        }
    }
}
