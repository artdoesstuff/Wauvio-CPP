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
            render_detail::parallel_for(n, workers, opts.interpolation, [&](size_t i) { rendered[i] = arr.track_at(i).render(sr); });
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
            render_detail::write_watermarked_wav(std::move(b), path, sr, o);
        }
    }
}
