#pragma once

#include "../core/common.hpp"
#include "../ext/core/core.hpp"
#include "../ext/core/render.hpp"
#include "../ext/watermark.hpp"
#include "../fx/mixer/mixer.hpp"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <iomanip>
#include <sstream>
#include <string>
#include <vector>

namespace wauvio {
    namespace stream {

        // =====================================================================
        //  One-Pass Stem Exporter (Arrangement & fx::Mixer -> Watermarked WAVs)
        // =====================================================================

        struct StemFile {
            std::string  name;
            StereoBuffer audio;
        };

        struct StemPack {
            StereoBuffer          master;
            std::vector<StemFile> stems;
        };

        namespace stem_detail {
            inline std::string sanitize_stem_name(const std::string& raw, size_t fallback_idx) {
                std::string out;
                out.reserve(raw.size());
                for (unsigned char c : raw) {
                    if (std::isalnum(c)) out.push_back(static_cast<char>(std::tolower(c)));
                    else if (c == ' ' || c == '-' || c == '_') {
                        if (!out.empty() && out.back() != '_') out.push_back('_');
                    }
                }
                while (!out.empty() && out.back() == '_') out.pop_back();
                if (out.empty()) out = "track_" + std::to_string(fallback_idx + 1);
                return out;
            }

            inline void write_watermarked_stem_wav(StereoBuffer buf, const std::string& path,
                                                   int sr, const RenderOptions& opts) {
                if (sr <= 0) sr = global_config().sample_rate;
                RenderOptions local = opts;
                local.sample_rate = sr;
                if (buf.provenance == PROVENANCE_NONE) buf.provenance = PROVENANCE_USER;

                std::vector<uint8_t> meta_chunks;
                const bool mandatory_vocal = ((buf.sub_flags & SUB_VOCAL) != 0u) || !buf.singers.empty();
                if (mandatory_vocal || (local.watermark_enabled && global_config().watermark_enabled)) {
                    const uint8_t pflags = local.watermark_origin_override ? local.watermark_origin_override : buf.provenance;
                    auto ecfg = wauvio::detail::make_default_embed_cfg(pflags, buf.sub_flags, buf.singers);
                    if (local.watermark_creator_id != 0u) {
                        if (ecfg.sub_flags != wauvio::watermark::kSubNone || !ecfg.singers.empty()) {
                            ecfg.payload = wauvio::watermark::pack_extended_payload(
                                ecfg.engine_version, ecfg.sub_flags, ecfg.singers, local.watermark_creator_id);
                        } else {
                            ecfg.payload = wauvio::watermark::pack_payload(ecfg.engine_version, local.watermark_creator_id);
                        }
                    }
                    float* ptrs[2] = { buf.L.data(), buf.R.data() };
                    const bool embedded = buf.watermarked
                        ? true
                        : wauvio::watermark::embed_planar(
                              ptrs, buf.size(), static_cast<uint32_t>(sr), 2u, ecfg);
                    const auto mcfg = wauvio::detail::make_default_meta_cfg(ecfg, sr, embedded);
                    meta_chunks = wauvio::watermark::build_wav_metadata_chunks(mcfg);
                }

                render_detail::write_wav_custom(buf, path, sr, local.bit_depth, local.dither,
                                                local.seed, local.deterministic_seed_enabled,
                                                meta_chunks.empty() ? nullptr : &meta_chunks);
            }
        } // namespace stem_detail

        /// Render an Arrangement in one pass, returning aligned per-track stems + master mix.
        inline StemPack export_arrangement_stems(const music::Arrangement& arr, int sample_rate = 0,
                                                 bool apply_master_fx = true) {
            const int sr = (sample_rate > 0) ? sample_rate : global_config().sample_rate;
            const size_t n_tracks = arr.track_count();
            std::vector<StereoBuffer> raw(n_tracks);
            size_t total = 0;

            for (size_t i = 0; i < n_tracks; ++i) {
                raw[i] = arr.track_at(i).render(sr);
                const size_t off = static_cast<size_t>(std::llround(std::max(0.0, arr.start_time_at(i)) * sr));
                total = std::max(total, off + raw[i].size());
            }

            StemPack pack;
            pack.master = StereoBuffer(total);
            pack.master.provenance = arr.provenance();
            pack.stems.reserve(n_tracks);

            for (size_t i = 0; i < n_tracks; ++i) {
                const size_t off = static_cast<size_t>(std::llround(std::max(0.0, arr.start_time_at(i)) * sr));
                const float g = arr.gain_at(i);
                StereoBuffer aligned(total);
                aligned.provenance  = static_cast<uint8_t>(raw[i].provenance | arr.provenance());
                aligned.watermarked = raw[i].watermarked;
                aligned.sub_flags   = raw[i].sub_flags;
                aligned.singers     = raw[i].singers;

                for (size_t j = 0; j < raw[i].size() && off + j < total; ++j) {
                    const float l = raw[i].L[j] * g;
                    const float r = raw[i].R[j] * g;
                    aligned.L[off + j] = l;
                    aligned.R[off + j] = r;
                    pack.master.L[off + j] += l;
                    pack.master.R[off + j] += r;
                }

                pack.master.sub_flags   = static_cast<uint8_t>(pack.master.sub_flags | aligned.sub_flags);
                pack.master.watermarked = pack.master.watermarked || aligned.watermarked;
                merge_singers(pack.master.singers, aligned.singers);

                const auto& tr = arr.track_at(i);
                std::string label = !tr.name.empty() ? tr.name
                                  : (tr.instrument() ? tr.instrument()->name : ("track_" + std::to_string(i + 1)));
                pack.stems.push_back({std::move(label), std::move(aligned)});
            }

            if (apply_master_fx) {
                if (arr.has_master_fx()) {
                    arr.master_fx_ptr()->process(pack.master, sr, true);
                }
                if (arr.has_master_reverb()) {
                    wauvio::fx::basic::Reverb r = arr.master_reverb_settings();
                    r.process(pack.master, sr);
                }
                if (arr.has_limiter()) {
                    const float th = arr.limiter_threshold();
                    for (auto& s : pack.master.L) s = wauvio::fx::basic::distortion::soft_clip(s, 1.0f / std::max(0.05f, th));
                    for (auto& s : pack.master.R) s = wauvio::fx::basic::distortion::soft_clip(s, 1.0f / std::max(0.05f, th));
                    pack.master.sub_flags = static_cast<uint8_t>(pack.master.sub_flags | SUB_FX);
                }
                if (arr.has_master_fx() || arr.has_master_reverb() || arr.has_limiter()) {
                    pack.master.sub_flags = static_cast<uint8_t>(pack.master.sub_flags | SUB_FX);
                }
                // Pad individual stems to match any master FX tail so every WAV stays sample-aligned
                if (pack.master.size() > total) {
                    for (auto& st : pack.stems) {
                        st.audio.L.resize(pack.master.size(), 0.0f);
                        st.audio.R.resize(pack.master.size(), 0.0f);
                    }
                }
            }

            return pack;
        }

        /// Render an `fx::Mixer` in one pass into a `StemPack` (source stems + send bus stems + master).
        inline StemPack export_mixer_stems(fx::Mixer& mixer, bool include_buses = true) {
            auto res = mixer.render_stems();
            StemPack pack;
            pack.master = std::move(res.master);
            const size_t master_n = pack.master.size();
            for (auto& s : res.source_stems) {
                if (s.audio.size() < master_n) {
                    s.audio.L.resize(master_n, 0.0f);
                    s.audio.R.resize(master_n, 0.0f);
                }
                pack.stems.push_back({std::move(s.name), std::move(s.audio)});
            }
            if (include_buses) {
                for (auto& b : res.bus_stems) {
                    if (b.audio.size() < master_n) {
                        b.audio.L.resize(master_n, 0.0f);
                        b.audio.R.resize(master_n, 0.0f);
                    }
                    pack.stems.push_back({"bus_" + b.name, std::move(b.audio)});
                }
            }
            return pack;
        }

        /// Save all stems (and optionally master.wav) to `out_dir` with full Wauvio watermarking.
        /// Returns the list of written file paths.
        inline std::vector<std::string> save_stems_wav(const StemPack& pack,
                                                       const std::string& out_dir,
                                                       int sample_rate = 0,
                                                       const std::string& prefix = "",
                                                       bool write_master = true,
                                                       const RenderOptions& opts = RenderOptions{}) {
            namespace fs = std::filesystem;
            const int sr = (sample_rate > 0) ? sample_rate : global_config().sample_rate;
            fs::create_directories(out_dir);

            std::vector<std::string> written;
            const std::string pre = prefix.empty() ? "" : (prefix + "_");

            for (size_t i = 0; i < pack.stems.size(); ++i) {
                std::ostringstream oss;
                oss << pre << std::setw(2) << std::setfill('0') << (i + 1) << "_"
                    << stem_detail::sanitize_stem_name(pack.stems[i].name, i) << ".wav";
                const std::string path = (fs::path(out_dir) / oss.str()).string();
                stem_detail::write_watermarked_stem_wav(pack.stems[i].audio, path, sr, opts);
                written.push_back(path);
            }

            if (write_master && !pack.master.empty()) {
                const std::string path = (fs::path(out_dir) / (pre + "master.wav")).string();
                stem_detail::write_watermarked_stem_wav(pack.master, path, sr, opts);
                written.push_back(path);
            }
            return written;
        }

    } // namespace stream
} // namespace wauvio
