#pragma once
#include "../../ext.hpp"
#include "../../fx.hpp"

namespace wauvio {
    namespace fx {
        /// Build a Mixer from an Arrangement: one Source per track (start time and gain preserved).
        /// The Arrangement's own master_reverb()/limiter() are NOT applied - use fx effects instead.
        inline Mixer mixer_from_arrangement(const wauvio::music::Arrangement& arr, const RenderOptions& opts = RenderOptions()) {
            const int sr = opts.sample_rate > 0 ? opts.sample_rate : global_config().sample_rate;
            struct InterpGuard {
                wauvio::music::InterpolationQuality prior;
                ~InterpGuard() { wauvio::music::default_interpolation_quality() = prior; }
            } guard{ wauvio::music::default_interpolation_quality() };
            wauvio::music::default_interpolation_quality() = opts.interpolation;
            const size_t n = arr.track_count();
            std::vector<StereoBuffer> rendered(n);
            const unsigned workers = render_detail::resolve_worker_count(opts.worker_threads);
            if (workers <= 1 || n <= 1) {
                for (size_t i = 0; i < n; ++i) rendered[i] = arr.track_at(i).render(sr);
            } else {
                std::atomic<size_t> next{0};
                std::mutex err_mtx;
                std::exception_ptr err;
                std::vector<std::thread> pool;
                for (unsigned w = 0; w < workers; ++w)
                    pool.emplace_back([&]() {
                        try {
                            size_t i;
                            while ((i = next.fetch_add(1)) < n) rendered[i] = arr.track_at(i).render(sr);
                        } catch (...) {
                            std::lock_guard<std::mutex> lk(err_mtx);
                            if (!err) err = std::current_exception();
                        }
                    });
                for (auto& t : pool) t.join();
                if (err) std::rethrow_exception(err);
            }
            Mixer mix(sr);
            for (size_t i = 0; i < n; ++i) {
                Source s; s.name = "Track " + std::to_string(i); s.audio = std::move(rendered[i]);
                s.start_sec = arr.start_time_at(i); s.gain = arr.gain_at(i);
                mix.add_source(std::move(s));
            }
            return mix;
        }

        /// Write a stereo buffer exactly as it is (clamped to [-1, 1]; never normalised), so a
        /// loudness-mastered mix keeps its level. Uses the RenderOptions bit depth / dither / seed.
        inline void write_wav(const StereoBuffer& in, const std::string& path, const RenderOptions& opts = RenderOptions()) {
            StereoBuffer b = in;
            RenderOptions o = opts; o.normalize = false; o.render_tail_sec = 0.0; o.loop_count = 1;
            apply_render_options(b, o);
            const int sr = o.sample_rate > 0 ? o.sample_rate : global_config().sample_rate;
            std::vector<uint8_t> meta_chunks;
            const bool mandatory_vocal = ((b.sub_flags & SUB_VOCAL) != 0u) || !b.singers.empty();
            if (mandatory_vocal || (o.watermark_enabled && global_config().watermark_enabled)) {
                const uint8_t pflags = o.watermark_origin_override ? o.watermark_origin_override : b.provenance;
                auto ecfg = detail::make_default_embed_cfg(pflags, b.sub_flags, b.singers);
                if (o.watermark_creator_id != 0u) {
                    if (ecfg.sub_flags != wauvio::watermark::kSubNone || !ecfg.singers.empty()) {
                        ecfg.payload = wauvio::watermark::pack_extended_payload(
                            ecfg.engine_version, ecfg.sub_flags, ecfg.singers, o.watermark_creator_id);
                    } else {
                        ecfg.payload = wauvio::watermark::pack_payload(ecfg.engine_version, o.watermark_creator_id);
                    }
                }
                float* ptrs[2] = { b.L.data(), b.R.data() };
                const bool embedded = b.watermarked
                    ? true
                    : wauvio::watermark::embed_planar(
                          ptrs, b.size(), static_cast<uint32_t>(sr), 2u, ecfg);
                const auto mcfg = detail::make_default_meta_cfg(ecfg, sr, embedded);
                meta_chunks = wauvio::watermark::build_wav_metadata_chunks(mcfg);
            }
            render_detail::write_wav_custom(b, path, sr, o.bit_depth, o.dither, o.seed, o.deterministic_seed_enabled,
                                            meta_chunks.empty() ? nullptr : &meta_chunks);
        }
    }
}
