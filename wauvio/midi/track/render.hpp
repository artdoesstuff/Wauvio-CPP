#pragma once

#include "midi_music.hpp"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <memory>
#include <mutex>

namespace wauvio {
    namespace midi {
        namespace track {

            namespace detail {

                inline std::string sanitize_filename(const std::string& name) {
                    std::string out;
                    out.reserve(name.size());
                    for (char c : name) {
                        if (std::isalnum(static_cast<unsigned char>(c)) || c == '_' || c == '-') out.push_back(c);
                        else if (c == ' ') out.push_back('_');
                    }
                    if (out.empty()) out = "part";
                    return out;
                }

            }

            inline StereoBuffer render_to_buffer(const MidiMusic& music, const RenderOptions& opts = RenderOptions()) {
                struct InterpGuard {
                    wauvio::music::InterpolationQuality prior;
                    ~InterpGuard() { wauvio::music::default_interpolation_quality() = prior; }
                } guard{ wauvio::music::default_interpolation_quality() };
                wauvio::music::default_interpolation_quality() = opts.interpolation;

                int sample_rate = opts.sample_rate > 0 ? opts.sample_rate : global_config().sample_rate;
                size_t total = music.total_samples(sample_rate);
                const size_t n_parts = music.part_count();

                StereoBuffer mix(total, 0.0f);
                mix.sub_flags = SUB_MIDI;

                // Parts are added in order as they finish and freed straight away, so memory use follows
                // the number of threads, not the number of parts, and the result never depends on timing.
                std::vector<std::unique_ptr<MidiMusic::PartAudio>> finished(n_parts);
                std::mutex mix_mtx;
                size_t next_to_mix = 0;
                const unsigned workers = wauvio::render_detail::resolve_worker_count(opts.worker_threads);
                wauvio::render_detail::parallel_for(n_parts, workers, opts.interpolation, [&](size_t i) {
                    auto span = std::make_unique<MidiMusic::PartAudio>(music.render_part_span(i, sample_rate, total));
                    std::lock_guard<std::mutex> lk(mix_mtx);
                    finished[i] = std::move(span);
                    for (; next_to_mix < n_parts && finished[next_to_mix]; ++next_to_mix) {
                        finished[next_to_mix]->add_to(mix);
                        finished[next_to_mix].reset();
                    }
                });

                return mix;
            }

            inline std::vector<std::string> render_stems(const MidiMusic& music, const std::string& output_dir,
                                                          const RenderOptions& opts = RenderOptions())
            {
                std::filesystem::create_directories(output_dir);
                struct InterpGuard {
                    wauvio::music::InterpolationQuality prior;
                    ~InterpGuard() { wauvio::music::default_interpolation_quality() = prior; }
                } guard{ wauvio::music::default_interpolation_quality() };
                wauvio::music::default_interpolation_quality() = opts.interpolation;

                int sample_rate = opts.sample_rate > 0 ? opts.sample_rate : global_config().sample_rate;
                size_t total = music.total_samples(sample_rate);
                const size_t n_parts = music.part_count();

                RenderOptions stem_opts = opts;
                stem_opts.normalize = false;

                std::vector<std::string> written_paths(n_parts);
                unsigned workers = wauvio::render_detail::resolve_worker_count(opts.worker_threads);

                auto render_and_write = [&](size_t i) {
                    StereoBuffer buf = music.render_part(i, sample_rate, total);
                    const MidiPart& p = music.part(i);
                    std::string base = detail::sanitize_filename(p.name.empty() ? ("part" + std::to_string(i)) : p.name);
                    std::string filename = std::to_string(i) + "_" + base + ".wav";
                    std::string full_path = (std::filesystem::path(output_dir) / filename).string();
                    RenderOptions stem_resolved = stem_opts;
                    stem_resolved.sample_rate = sample_rate;
                    wauvio::render(buf, full_path, stem_resolved);
                    written_paths[i] = full_path;
                };

                wauvio::render_detail::parallel_for(n_parts, workers, opts.interpolation, render_and_write);
                return written_paths;
            }

        }
    }

    inline void render(const midi::track::MidiMusic& music, const std::string& path, const RenderOptions& opts = RenderOptions()) {
        const int sr = opts.sample_rate > 0 ? opts.sample_rate : global_config().sample_rate;
        RenderOptions resolved = opts;
        resolved.sample_rate = sr;
        StereoBuffer buf = midi::track::render_to_buffer(music, resolved);
        wauvio::render(buf, path, resolved);
    }
}
