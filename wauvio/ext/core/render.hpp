#pragma once

#include "core.hpp"
#include "../samples/sampling.hpp"
#include "../watermark.hpp"

#include <atomic>
#include <cstdio>
#include <cstring>
#include <random>
#include <thread>
#include <vector>

namespace wauvio {
    enum class DitherType { None, Triangular };

    struct RenderOptions {
        int    sample_rate      = 44100;
        int    channels         = 2;
        int    bit_depth        = 16;
        bool   normalize        = true;
        float  normalize_peak   = 0.95f;
        DitherType dither       = DitherType::None;
        double render_tail_sec  = 0.0;
        int    loop_count       = 1;
        wauvio::music::InterpolationQuality interpolation = wauvio::music::InterpolationQuality::Linear;
        unsigned worker_threads = 0;
        bool     deterministic_seed_enabled = false;
        uint64_t seed = 0;
        bool     watermark_enabled = true;
        uint64_t watermark_creator_id = 0;
        uint8_t  watermark_origin_override = 0; // 0=auto, 1=USER, 2=COMPOSE, 3=USER+COMPOSE
    };

    namespace render_detail {

        inline unsigned resolve_worker_count(unsigned requested) {
            if (requested == 1) return 1;
            unsigned hw = std::thread::hardware_concurrency();
            if (hw == 0) hw = 2;
            return requested == 0 ? hw : requested;
        }

        inline void write_u32le(std::vector<unsigned char>& out, uint32_t v) {
            out.push_back(static_cast<unsigned char>(v & 0xFF));
            out.push_back(static_cast<unsigned char>((v >> 8) & 0xFF));
            out.push_back(static_cast<unsigned char>((v >> 16) & 0xFF));
            out.push_back(static_cast<unsigned char>((v >> 24) & 0xFF));
        }
        inline void write_u16le(std::vector<unsigned char>& out, uint16_t v) {
            out.push_back(static_cast<unsigned char>(v & 0xFF));
            out.push_back(static_cast<unsigned char>((v >> 8) & 0xFF));
        }

        inline float dither_sample(float s, DitherType dither, std::mt19937& rng, int bit_depth = 16) {
            if (dither == DitherType::None || bit_depth >= 32) return s;
            const float lsb = (bit_depth == 24) ? (1.0f / 16777216.0f) : (1.0f / 65536.0f);
            std::uniform_real_distribution<float> d(-1.0f, 1.0f);
            return s + (d(rng) + d(rng)) * lsb;
        }

        inline void write_wav_custom(const StereoBuffer& buf, const std::string& path, int sample_rate,
                                      int bit_depth, DitherType dither, uint64_t seed, bool use_seed,
                                      const std::vector<uint8_t>* meta_chunks = nullptr)
        {
            std::mt19937 rng(use_seed ? static_cast<uint32_t>(seed) : std::random_device{}());
            const uint16_t channels = 2;
            const uint32_t n_frames = static_cast<uint32_t>(buf.size());

            if (bit_depth != 16 && bit_depth != 24 && bit_depth != 32)
                throw std::invalid_argument("write_wav_custom: unsupported bit depth");
            if (sample_rate <= 0) sample_rate = global_config().sample_rate;
            uint16_t format_tag = (bit_depth == 32) ? 3 : 1;
            uint16_t bytes_per_sample = static_cast<uint16_t>(bit_depth / 8);
            uint32_t data_size = n_frames * channels * bytes_per_sample;

            std::vector<unsigned char> data;
            data.reserve(data_size);

            for (uint32_t i = 0; i < n_frames; ++i) {
                float l = dither_sample(buf.L[i], dither, rng, bit_depth);
                float r = dither_sample(buf.R[i], dither, rng, bit_depth);
                l = std::max(-1.0f, std::min(1.0f, l));
                r = std::max(-1.0f, std::min(1.0f, r));

                if (bit_depth == 16) {
                    int16_t li = static_cast<int16_t>(std::lround(l * 32767.0f));
                    int16_t ri = static_cast<int16_t>(std::lround(r * 32767.0f));
                    data.push_back(static_cast<unsigned char>(li & 0xFF));
                    data.push_back(static_cast<unsigned char>((li >> 8) & 0xFF));
                    data.push_back(static_cast<unsigned char>(ri & 0xFF));
                    data.push_back(static_cast<unsigned char>((ri >> 8) & 0xFF));
                } else if (bit_depth == 24) {
                    int32_t li = static_cast<int32_t>(std::lround(l * 8388607.0f));
                    int32_t ri = static_cast<int32_t>(std::lround(r * 8388607.0f));
                    data.push_back(static_cast<unsigned char>(li & 0xFF));
                    data.push_back(static_cast<unsigned char>((li >> 8) & 0xFF));
                    data.push_back(static_cast<unsigned char>((li >> 16) & 0xFF));
                    data.push_back(static_cast<unsigned char>(ri & 0xFF));
                    data.push_back(static_cast<unsigned char>((ri >> 8) & 0xFF));
                    data.push_back(static_cast<unsigned char>((ri >> 16) & 0xFF));
                } else if (bit_depth == 32) {
                    unsigned char lb[4], rb[4];
                    std::memcpy(lb, &l, 4);
                    std::memcpy(rb, &r, 4);
                    for (int k = 0; k < 4; ++k) data.push_back(lb[k]);
                    for (int k = 0; k < 4; ++k) data.push_back(rb[k]);
                } else {
                    throw std::runtime_error("write_wav_custom: unsupported bit depth " + std::to_string(bit_depth));
                }
            }

            const uint32_t pad_byte = static_cast<uint32_t>(data.size() & 1u);
            const uint32_t meta_sz  = (meta_chunks != nullptr) ? static_cast<uint32_t>(meta_chunks->size()) : 0u;
            std::vector<unsigned char> header;
            header.reserve(44);
            header.insert(header.end(), {'R','I','F','F'});
            write_u32le(header, 36u + static_cast<uint32_t>(data.size()) + pad_byte + meta_sz);
            header.insert(header.end(), {'W','A','V','E'});
            header.insert(header.end(), {'f','m','t',' '});
            write_u32le(header, 16);
            write_u16le(header, format_tag);
            write_u16le(header, channels);
            write_u32le(header, static_cast<uint32_t>(sample_rate));
            write_u32le(header, static_cast<uint32_t>(sample_rate) * channels * bytes_per_sample);
            write_u16le(header, static_cast<uint16_t>(channels * bytes_per_sample));
            write_u16le(header, static_cast<uint16_t>(bit_depth));
            header.insert(header.end(), {'d','a','t','a'});
            write_u32le(header, static_cast<uint32_t>(data.size()));

            FILE* f = std::fopen(path.c_str(), "wb");
            if (!f) throw std::runtime_error("write_wav_custom: cannot open for writing: " + path);
            std::fwrite(header.data(), 1, header.size(), f);
            std::fwrite(data.data(), 1, data.size(), f);
            if (pad_byte != 0u) {
                const unsigned char zero = 0u;
                std::fwrite(&zero, 1, 1, f);
            }
            if (meta_chunks != nullptr && !meta_chunks->empty()) {
                std::fwrite(meta_chunks->data(), 1, meta_chunks->size(), f);
            }
            std::fclose(f);
        }

    }

    inline void apply_render_options(StereoBuffer& buf, const RenderOptions& opts) {
        if (opts.render_tail_sec > 0.0) {
            const int sr = opts.sample_rate > 0 ? opts.sample_rate : global_config().sample_rate;
            size_t tail_samples = static_cast<size_t>(opts.render_tail_sec * sr);
            size_t old_size = buf.size();
            StereoBuffer padded(old_size + tail_samples);
            for (size_t i = 0; i < old_size; ++i) { padded.L[i] = buf.L[i]; padded.R[i] = buf.R[i]; }
            padded.provenance = buf.provenance;
            padded.watermarked = buf.watermarked;
            padded.sub_flags = buf.sub_flags;
            padded.singers = buf.singers;
            buf = std::move(padded);
        }
        if (opts.loop_count > 1) {
            size_t unit = buf.size();
            StereoBuffer looped(unit * static_cast<size_t>(opts.loop_count));
            for (int rep = 0; rep < opts.loop_count; ++rep)
                for (size_t i = 0; i < unit; ++i) {
                    looped.L[static_cast<size_t>(rep) * unit + i] = buf.L[i];
                    looped.R[static_cast<size_t>(rep) * unit + i] = buf.R[i];
                }
            looped.provenance = buf.provenance;
            looped.watermarked = buf.watermarked;
            looped.sub_flags = buf.sub_flags;
            looped.singers = buf.singers;
            buf = std::move(looped);
        }
        if (opts.normalize) normalize(buf, opts.normalize_peak);
        clamp_buffer(buf);
    }

    inline void render(const StereoBuffer& buf_in, const std::string& path, const RenderOptions& opts = RenderOptions()) {
        StereoBuffer buf = buf_in;
        apply_render_options(buf, opts);
        const int sr = opts.sample_rate > 0 ? opts.sample_rate : global_config().sample_rate;
        std::vector<uint8_t> meta_chunks;
        const bool mandatory_vocal = ((buf.sub_flags & SUB_VOCAL) != 0u) || !buf.singers.empty();
        if (mandatory_vocal || (opts.watermark_enabled && global_config().watermark_enabled)) {
            const uint8_t pflags = opts.watermark_origin_override ? opts.watermark_origin_override : buf.provenance;
            auto ecfg = detail::make_default_embed_cfg(pflags, buf.sub_flags, buf.singers);
            if (opts.watermark_creator_id != 0u) {
                if (ecfg.sub_flags != wauvio::watermark::kSubNone || !ecfg.singers.empty()) {
                    ecfg.payload = wauvio::watermark::pack_extended_payload(
                        ecfg.engine_version, ecfg.sub_flags, ecfg.singers, opts.watermark_creator_id);
                } else {
                    ecfg.payload = wauvio::watermark::pack_payload(ecfg.engine_version, opts.watermark_creator_id);
                }
            }
            float* ptrs[2] = { buf.L.data(), buf.R.data() };
            const bool embedded = buf.watermarked
                ? true
                : wauvio::watermark::embed_planar(
                      ptrs, buf.size(), static_cast<uint32_t>(sr), 2u, ecfg);
            const auto mcfg = detail::make_default_meta_cfg(ecfg, sr, embedded);
            meta_chunks = wauvio::watermark::build_wav_metadata_chunks(mcfg);
        }
        render_detail::write_wav_custom(buf, path, sr, opts.bit_depth, opts.dither,
                                         opts.seed, opts.deterministic_seed_enabled,
                                         meta_chunks.empty() ? nullptr : &meta_chunks);
    }

    namespace music {

        inline StereoBuffer render_to_buffer(const Arrangement& arr, const RenderOptions& opts = RenderOptions()) {
            struct InterpGuard {
                InterpolationQuality prior;
                ~InterpGuard() { default_interpolation_quality() = prior; }
            } guard{ default_interpolation_quality() };
            default_interpolation_quality() = opts.interpolation;

            const int sr = opts.sample_rate > 0 ? opts.sample_rate : global_config().sample_rate;
            const size_t n_tracks = arr.track_count();
            std::vector<StereoBuffer> rendered(n_tracks);

            unsigned workers = wauvio::render_detail::resolve_worker_count(opts.worker_threads);
            if (workers <= 1 || n_tracks <= 1) {
                for (size_t i = 0; i < n_tracks; ++i)
                    rendered[i] = arr.track_at(i).render(sr);
            } else {
                std::atomic<size_t> next{0};
                std::mutex err_mtx;
                std::exception_ptr err;
                std::vector<std::thread> pool;
                pool.reserve(workers);
                for (unsigned w = 0; w < workers; ++w) {
                    pool.emplace_back([&]() {
                        try {
                            size_t idx;
                            while ((idx = next.fetch_add(1)) < n_tracks)
                                rendered[idx] = arr.track_at(idx).render(sr);
                        } catch (...) {
                            std::lock_guard<std::mutex> lk(err_mtx);
                            if (!err) err = std::current_exception();
                        }
                    });
                }
                for (auto& th : pool) th.join();
                if (err) std::rethrow_exception(err);
            }

            wauvio::seq::MasterBus bus(sr);
            for (size_t i = 0; i < n_tracks; ++i)
                bus.schedule(std::move(rendered[i]), arr.start_time_at(i), arr.gain_at(i));
            StereoBuffer out = bus.mix_stereo();

            if (opts.render_tail_sec > 0.0 && arr.has_master_reverb()) {
                const size_t tail_samples = static_cast<size_t>(opts.render_tail_sec * sr);
                out.resize(out.size() + tail_samples, 0.0f);
            }

            if (arr.has_master_fx()) {
                arr.master_fx_ptr()->process(out, sr, true);
            }
            if (arr.has_master_reverb()) {
                wauvio::fx::basic::Reverb r = arr.master_reverb_settings();
                r.process(out, sr);
            }
            if (arr.has_limiter()) {
                float th = arr.limiter_threshold();
                for (auto& s : out.L) s = wauvio::fx::basic::distortion::soft_clip(s, 1.0f / std::max(0.05f, th));
                for (auto& s : out.R) s = wauvio::fx::basic::distortion::soft_clip(s, 1.0f / std::max(0.05f, th));
            }

            if (arr.has_master_fx() || arr.has_master_reverb() || arr.has_limiter()) {
                out.sub_flags = static_cast<uint8_t>(out.sub_flags | SUB_FX);
            }
            out.provenance = arr.provenance();
            return out;
        }

    }

    inline void render(const wauvio::music::Arrangement& arr, const std::string& path, const RenderOptions& opts = RenderOptions()) {
        StereoBuffer buf = wauvio::music::render_to_buffer(arr, opts);
        RenderOptions post = opts;
        if (arr.has_master_reverb()) post.render_tail_sec = 0.0;
        apply_render_options(buf, post);
        const int sr = opts.sample_rate > 0 ? opts.sample_rate : global_config().sample_rate;
        std::vector<uint8_t> meta_chunks;
        const bool mandatory_vocal = ((buf.sub_flags & SUB_VOCAL) != 0u) || !buf.singers.empty();
        if (mandatory_vocal || (opts.watermark_enabled && global_config().watermark_enabled)) {
            const uint8_t pflags = opts.watermark_origin_override ? opts.watermark_origin_override : buf.provenance;
            auto ecfg = detail::make_default_embed_cfg(pflags, buf.sub_flags, buf.singers);
            if (opts.watermark_creator_id != 0u) {
                if (ecfg.sub_flags != wauvio::watermark::kSubNone || !ecfg.singers.empty()) {
                    ecfg.payload = wauvio::watermark::pack_extended_payload(
                        ecfg.engine_version, ecfg.sub_flags, ecfg.singers, opts.watermark_creator_id);
                } else {
                    ecfg.payload = wauvio::watermark::pack_payload(ecfg.engine_version, opts.watermark_creator_id);
                }
            }
            float* ptrs[2] = { buf.L.data(), buf.R.data() };
            const bool embedded = buf.watermarked
                ? true
                : wauvio::watermark::embed_planar(
                      ptrs, buf.size(), static_cast<uint32_t>(sr), 2u, ecfg);
            const auto mcfg = detail::make_default_meta_cfg(ecfg, sr, embedded);
            meta_chunks = wauvio::watermark::build_wav_metadata_chunks(mcfg);
        }
        render_detail::write_wav_custom(buf, path, sr, opts.bit_depth, opts.dither,
                                         opts.seed, opts.deterministic_seed_enabled,
                                         meta_chunks.empty() ? nullptr : &meta_chunks);
    }
}
