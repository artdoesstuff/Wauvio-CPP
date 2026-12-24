#pragma once

#include "core.hpp"
#include "../samples/sampling.hpp"
#include "../../core/watermark.hpp"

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
                                      const std::vector<uint8_t>* meta_chunks = nullptr, int channels = 2)
        {
            if (bit_depth != 16 && bit_depth != 24 && bit_depth != 32)
                throw std::invalid_argument("write_wav_custom: unsupported bit depth");
            if (channels != 1 && channels != 2)
                throw std::invalid_argument("write_wav_custom: channels must be 1 or 2");
            if (sample_rate <= 0) sample_rate = global_config().sample_rate;

            std::mt19937 rng(use_seed ? static_cast<uint32_t>(seed) : std::random_device{}());
            const size_t   n_frames         = buf.size();
            const uint16_t format_tag       = (bit_depth == 32) ? 3 : 1;
            const size_t   bytes_per_sample = static_cast<size_t>(bit_depth / 8);
            const size_t   frame_bytes      = bytes_per_sample * static_cast<size_t>(channels);
            const size_t   meta_sz          = meta_chunks ? meta_chunks->size() : 0u;
            if (n_frames > (0xFFFFFFFFu - 37u - meta_sz) / frame_bytes)
                throw std::overflow_error("write_wav_custom: audio exceeds the 4 GiB WAV limit");

            std::vector<unsigned char> data;
            data.reserve(n_frames * frame_bytes + 1u);

            const auto put = [&](float s) {
                s = std::max(-1.0f, std::min(1.0f, dither_sample(s, dither, rng, bit_depth)));
                if (bit_depth == 16) {
                    write_u16le(data, static_cast<uint16_t>(std::lround(s * 32767.0f)));
                } else if (bit_depth == 24) {
                    const uint32_t v = static_cast<uint32_t>(std::lround(s * 8388607.0f));
                    data.push_back(static_cast<unsigned char>(v & 0xFF));
                    data.push_back(static_cast<unsigned char>((v >> 8) & 0xFF));
                    data.push_back(static_cast<unsigned char>((v >> 16) & 0xFF));
                } else {
                    uint32_t v;
                    std::memcpy(&v, &s, 4);
                    write_u32le(data, v);
                }
            };
            for (size_t i = 0; i < n_frames; ++i) {
                if (channels == 1) {
                    put(0.5f * (buf.L[i] + buf.R[i]));
                } else {
                    put(buf.L[i]);
                    put(buf.R[i]);
                }
            }

            const uint32_t data_size = static_cast<uint32_t>(data.size());
            const uint32_t pad_byte  = data_size & 1u;
            if (pad_byte != 0u) data.push_back(0u);

            std::vector<unsigned char> header;
            header.reserve(44);
            header.insert(header.end(), {'R','I','F','F'});
            write_u32le(header, 36u + data_size + pad_byte + static_cast<uint32_t>(meta_sz));
            header.insert(header.end(), {'W','A','V','E'});
            header.insert(header.end(), {'f','m','t',' '});
            write_u32le(header, 16);
            write_u16le(header, format_tag);
            write_u16le(header, static_cast<uint16_t>(channels));
            write_u32le(header, static_cast<uint32_t>(sample_rate));
            write_u32le(header, static_cast<uint32_t>(sample_rate) * static_cast<uint32_t>(frame_bytes));
            write_u16le(header, static_cast<uint16_t>(frame_bytes));
            write_u16le(header, static_cast<uint16_t>(bit_depth));
            header.insert(header.end(), {'d','a','t','a'});
            write_u32le(header, data_size);

            wauvio::detail::OutputFile f(path, "write_wav_custom");
            std::fwrite(header.data(), 1, header.size(), f.get());
            std::fwrite(data.data(), 1, data.size(), f.get());
            if (meta_sz != 0u) std::fwrite(meta_chunks->data(), 1, meta_sz, f.get());
            f.finish();
        }

        /// Watermarks `buf` as `opts` asks (always for vocals) and writes it exactly as it is otherwise.
        /// Every stereo export goes through here.
        inline void write_watermarked_wav(StereoBuffer buf, const std::string& path, int sr, const RenderOptions& opts) {
            const int channels = (opts.channels == 1) ? 1 : 2;
            if (channels == 1) {
                buf.L = buf.to_mono();
                buf.R = buf.L;
            }
            std::vector<uint8_t> meta_chunks;
            const bool mandatory_vocal = ((buf.sub_flags & SUB_VOCAL) != 0u) || !buf.singers.empty();
            if (mandatory_vocal || (opts.watermark_enabled && global_config().watermark_enabled)) {
                const uint8_t pflags = opts.watermark_origin_override ? opts.watermark_origin_override : buf.provenance;
                auto ecfg = wauvio::detail::make_default_embed_cfg(pflags, buf.sub_flags, buf.singers);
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
                          ptrs, buf.size(), static_cast<uint32_t>(sr), static_cast<uint32_t>(channels), ecfg);
                if (channels == 1) buf.R = buf.L;
                const auto mcfg = wauvio::detail::make_default_meta_cfg(ecfg, sr, embedded);
                meta_chunks = wauvio::watermark::build_wav_metadata_chunks(mcfg);
            }
            write_wav_custom(buf, path, sr, opts.bit_depth, opts.dither,
                             opts.seed, opts.deterministic_seed_enabled,
                             meta_chunks.empty() ? nullptr : &meta_chunks, channels);
        }

        inline float peak_of(const StereoBuffer& b) {
            float p = 0.0f;
            for (size_t k = 0; k < b.size(); ++k) p = std::max({ p, std::fabs(b.L[k]), std::fabs(b.R[k]) });
            return p;
        }

        /// The gain that keeps audio with this peak whole in a file, which cannot hold more than full scale. The last 0.4 dB
        /// stay free for the watermark. 1 if it already fits.
        inline float file_safe_gain(float peak) { return peak > 0.95f ? 0.95f / peak : 1.0f; }

        /// Runs `job(i)` for every i below `count` on up to `workers` threads, with `interp` as each
        /// thread's interpolation quality (that setting is per thread). Rethrows the first error.
        template <class Job>
        inline void parallel_for(size_t count, unsigned workers, wauvio::music::InterpolationQuality interp, Job job) {
            workers = static_cast<unsigned>(std::min<size_t>(workers, count));
            if (workers <= 1) {
                for (size_t i = 0; i < count; ++i) job(i);
                return;
            }
            std::atomic<size_t> next{0};
            std::mutex err_mtx;
            std::exception_ptr err;
            std::vector<std::thread> pool;
            pool.reserve(workers);
            for (unsigned w = 0; w < workers; ++w) {
                pool.emplace_back([&]() {
                    try {
                        wauvio::music::default_interpolation_quality() = interp;
                        size_t idx;
                        while ((idx = next.fetch_add(1)) < count) job(idx);
                    } catch (...) {
                        std::lock_guard<std::mutex> lk(err_mtx);
                        if (!err) err = std::current_exception();
                    }
                });
            }
            for (auto& th : pool) th.join();
            if (err) std::rethrow_exception(err);
        }

    }

    /// `loop_len` is the length of one loop pass in samples, before `render_tail_sec`. Anything past it
    /// (an effect tail) rings on over the next pass. 0 = the whole buffer.
    inline void apply_render_options(StereoBuffer& buf, const RenderOptions& opts, size_t loop_len = 0) {
        const size_t rendered_len = buf.size();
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
            const size_t tail_pad = buf.size() - rendered_len;
            const size_t unit     = (loop_len > 0 && loop_len < rendered_len) ? loop_len + tail_pad : buf.size();
            const size_t passes   = static_cast<size_t>(opts.loop_count);
            StereoBuffer looped(unit * (passes - 1) + buf.size());
            for (size_t rep = 0; rep < passes; ++rep)
                for (size_t i = 0; i < buf.size(); ++i) {
                    looped.L[rep * unit + i] += buf.L[i];
                    looped.R[rep * unit + i] += buf.R[i];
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
        render_detail::write_watermarked_wav(std::move(buf), path, sr, opts);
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

            const unsigned workers = wauvio::render_detail::resolve_worker_count(opts.worker_threads);
            wauvio::render_detail::parallel_for(n_tracks, workers, opts.interpolation,
                                                [&](size_t i) { rendered[i] = arr.track_at(i).render(sr); });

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
                wauvio::fx::basic::distortion::soft_limit(out, arr.limiter_threshold());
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
        const int sr = opts.sample_rate > 0 ? opts.sample_rate : global_config().sample_rate;
        const size_t musical_len = static_cast<size_t>(std::llround(arr.musical_duration() * sr));
        apply_render_options(buf, post, musical_len);
        render_detail::write_watermarked_wav(std::move(buf), path, sr, opts);
    }
}
