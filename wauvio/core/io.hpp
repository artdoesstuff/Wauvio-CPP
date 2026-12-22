#pragma once

#include "common.hpp"
#include "../ext/watermark.hpp"

namespace wauvio {
    // =============================================================================
    //  §28  WAV FILE EXPORT  (mono and stereo)
    // =============================================================================

    namespace detail {
        /// Write a standard 16-bit PCM WAV header and samples to an open file.
        /// `channels` must be 1 (mono) or 2 (stereo).
        inline void write_wav_impl(FILE* f, const std::vector<int16_t>& pcm,
                                    int sample_rate, int channels,
                                    const std::vector<uint8_t>* meta_chunks = nullptr)
        {
            const uint32_t meta_sz = (meta_chunks != nullptr) ? static_cast<uint32_t>(meta_chunks->size()) : 0u;
            if (pcm.size() > (std::numeric_limits<uint32_t>::max() - 36u - meta_sz) / 2u)
                throw std::overflow_error("write_wav_impl: audio exceeds 4 GiB WAV limit");
            const uint32_t dsz   = static_cast<uint32_t>(pcm.size() * 2u);
            const uint32_t chksz = 36u + dsz + meta_sz;
            const uint16_t ch    = static_cast<uint16_t>(channels);
            const uint16_t ba    = static_cast<uint16_t>(ch * 2u);   // block align
            const uint32_t abps  = static_cast<uint32_t>(sample_rate) * ba;

            bool ok = true;
            auto ws = [&](const void* p, size_t n){ ok = ok && std::fwrite(p, 1, n, f) == n; };
            auto w4 = [&](uint32_t v){ ws(&v, 4); };
            auto w2 = [&](uint16_t v){ ws(&v, 2); };

            ws("RIFF", 4);  w4(chksz);  ws("WAVE", 4);
            ws("fmt ",  4);  w4(16u);   w2(1u);  w2(ch);
            w4(static_cast<uint32_t>(sample_rate));  w4(abps);  w2(ba);  w2(16u);
            ws("data",  4);  w4(dsz);
            ws(pcm.data(), pcm.size() * 2u);
            if (meta_chunks != nullptr && !meta_chunks->empty()) ws(meta_chunks->data(), meta_chunks->size());
            if (!ok) throw std::runtime_error("write_wav_impl: short write to WAV file");
        }

        /// Output file that closes itself. Call finish() after the last write: it reports data that
        /// could not be flushed to disk, which a plain fclose() would hide.
        class OutputFile {
        public:
            OutputFile(const std::string& path, const char* who) : who_(who), path_(path) {
#ifdef WAUVIO_WINDOWS
                if (fopen_s(&f_, path.c_str(), "wb") != 0) f_ = nullptr;
#else
                f_ = std::fopen(path.c_str(), "wb");
#endif
                if (!f_) throw std::runtime_error(who_ + ": cannot open " + path_);
            }
            ~OutputFile() { if (f_) std::fclose(f_); }
            OutputFile(const OutputFile&) = delete;
            OutputFile& operator=(const OutputFile&) = delete;

            FILE* get() const noexcept { return f_; }
            void finish() {
                FILE* f = f_;
                f_ = nullptr;
                const bool ok = std::ferror(f) == 0;
                if (std::fclose(f) != 0 || !ok) throw std::runtime_error(who_ + ": could not write " + path_);
            }

        private:
            std::string who_, path_;
            FILE*       f_ = nullptr;
        };

        inline void save_pcm16(const std::vector<int16_t>& pcm, const std::string& path, int sample_rate,
                               int channels, const std::vector<uint8_t>& meta_chunks, const char* who)
        {
            OutputFile f(path, who);
            write_wav_impl(f.get(), pcm, sample_rate, channels, meta_chunks.empty() ? nullptr : &meta_chunks);
            f.finish();
        }

        inline std::vector<wauvio::watermark::SingerInfo> to_watermark_singers(
            const std::vector<SingerTag>& tags)
        {
            std::vector<wauvio::watermark::SingerInfo> out;
            out.reserve(tags.size());
            for (const auto& t : tags) {
                if (t.id.empty() || t.gen == 1u) continue;
                wauvio::watermark::SingerInfo s;
                s.id       = t.id;
                s.gen      = t.gen;
                s.official = t.official || wauvio::watermark::is_official_singer(t.id);
                out.push_back(std::move(s));
            }
            return out;
        }

        inline wauvio::watermark::EmbedConfig make_default_embed_cfg(
            uint8_t provenance_flags,
            uint8_t sub_flags = SUB_NONE,
            const std::vector<SingerTag>& singers = {})
        {
            const auto& g = global_config();
            wauvio::watermark::EmbedConfig ecfg{};
            ecfg.origin    = wauvio::watermark::origin_from_flags(provenance_flags);
            ecfg.sub_flags = sub_flags;
            ecfg.singers   = to_watermark_singers(singers);
            if (ecfg.sub_flags != wauvio::watermark::kSubNone || !ecfg.singers.empty()) {
                ecfg.payload = wauvio::watermark::pack_extended_payload(
                    wauvio::watermark::kDefaultEngineVersion, ecfg.sub_flags, ecfg.singers,
                    g.watermark_creator_id);
            } else {
                ecfg.payload = wauvio::watermark::pack_payload(
                    wauvio::watermark::kDefaultEngineVersion, g.watermark_creator_id);
            }
            if (g.watermark_use_custom_key) {
                ecfg.key = wauvio::watermark::Key::from_uint64(g.watermark_key64);
            }
            return ecfg;
        }

        inline wauvio::watermark::MetadataConfig make_default_meta_cfg(
            const wauvio::watermark::EmbedConfig& ecfg, int sample_rate, bool dsp_embedded)
        {
            wauvio::watermark::MetadataConfig mcfg{};
            mcfg.payload        = ecfg.payload;
            mcfg.engine_version = ecfg.engine_version;
            mcfg.key            = ecfg.key;
            mcfg.sample_rate    = static_cast<uint32_t>(sample_rate);
            mcfg.dsp_embedded   = dsp_embedded;
            mcfg.origin         = ecfg.origin;
            mcfg.sub_flags      = ecfg.sub_flags;
            mcfg.singers        = ecfg.singers;
            return mcfg;
        }
    }

    /// Save a mono buffer as a 16-bit PCM WAV file with explicit subsystem & singer provenance tags.
    inline void save_wav_tagged(const Buffer& buf, const std::string& path,
                                uint8_t sub_flags, const std::vector<SingerTag>& singers = {},
                                int sample_rate = 0)
    {
        if (sample_rate <= 0) sample_rate = global_config().sample_rate;
        Buffer work = buf;
        std::vector<uint8_t> meta_chunks;
        const bool mandatory_vocal = ((sub_flags & SUB_VOCAL) != 0u) || !singers.empty();
        if (mandatory_vocal || global_config().watermark_enabled) {
            const auto ecfg = detail::make_default_embed_cfg(PROVENANCE_USER, sub_flags, singers);
            const bool embedded = wauvio::watermark::embed_interleaved(
                work.data(), work.size(), static_cast<uint32_t>(sample_rate), 1u, ecfg);
            const auto mcfg = detail::make_default_meta_cfg(ecfg, sample_rate, embedded);
            meta_chunks = wauvio::watermark::build_wav_metadata_chunks(mcfg);
        }
        detail::save_pcm16(to_pcm16(work), path, sample_rate, 1, meta_chunks, "save_wav");
    }

    /// Save a mono buffer as a 16-bit PCM WAV file.
    inline void save_wav(const Buffer& buf, const std::string& path, int sample_rate = 0) {
        save_wav_tagged(buf, path, SUB_NONE, {}, sample_rate);
    }

    /// Save a stereo buffer as an interleaved L/R 16-bit PCM WAV file.
    inline void save_wav_stereo(const StereoBuffer& buf, const std::string& path,
                                 int sample_rate = 0)
    {
        if (sample_rate <= 0) sample_rate = global_config().sample_rate;
        Buffer il = buf.interleave();
        std::vector<uint8_t> meta_chunks;
        const bool mandatory_vocal = ((buf.sub_flags & SUB_VOCAL) != 0u) || !buf.singers.empty();
        if (mandatory_vocal || global_config().watermark_enabled) {
            const auto ecfg = detail::make_default_embed_cfg(buf.provenance, buf.sub_flags, buf.singers);
            const bool embedded = buf.watermarked
                ? true
                : wauvio::watermark::embed_interleaved(
                      il.data(), buf.size(), static_cast<uint32_t>(sample_rate), 2u, ecfg);
            const auto mcfg = detail::make_default_meta_cfg(ecfg, sample_rate, embedded);
            meta_chunks = wauvio::watermark::build_wav_metadata_chunks(mcfg);
        }
        detail::save_pcm16(to_pcm16(il), path, sample_rate, 2, meta_chunks, "save_wav_stereo");
    }

    // =============================================================================
    //  §29  PLAYBACK  v1.3.3
    // =============================================================================

    namespace detail {
        // ---------------------------------------------------------------------------
        //  Internal state of one playback stream
        // ---------------------------------------------------------------------------
        class PlaybackInstance {
        public:
            // Construct with a pre-converted PCM buffer + metadata.
            // The PCM data is moved in - this instance owns it exclusively.
            PlaybackInstance(std::vector<int16_t> pcm, int sample_rate, int channels)
                : pcm_(std::move(pcm))
                , sample_rate_(sample_rate)
                , channels_(channels)
                , stopped_(false)
                , paused_(false)
                , playing_(true)
                , volume_(1.0f)
            {}

            // Non-copyable, non-movable (shared_ptr is the indirection layer).
            PlaybackInstance(const PlaybackInstance&)            = delete;
            PlaybackInstance& operator=(const PlaybackInstance&) = delete;

            // ---- Public control API ----

            void stop() {
                stopped_.store(true, std::memory_order_release);
                // Wake the worker if it is paused so it can exit cleanly.
                {
                    std::lock_guard<std::mutex> lk(pause_mtx_);
                    paused_.store(false, std::memory_order_release);
                }
                pause_cv_.notify_all();
            }

            void pause() {
                paused_.store(true, std::memory_order_release);
            }

            void resume() {
                {
                    std::lock_guard<std::mutex> lk(pause_mtx_);
                    paused_.store(false, std::memory_order_release);
                }
                pause_cv_.notify_all();
            }

            bool is_playing() const noexcept {
                return playing_.load(std::memory_order_acquire);
            }

            void set_volume(float v) noexcept {
                volume_.store(v < 0.0f ? 0.0f : (v > 2.0f ? 2.0f : v),
                              std::memory_order_relaxed);
            }

            float volume() const noexcept {
                return volume_.load(std::memory_order_relaxed);
            }

            /// Returns the current playback position in seconds.
            double position_seconds() const noexcept {
                if (sample_rate_ <= 0 || channels_ <= 0) return 0.0;
                const size_t pos = position_.load(std::memory_order_relaxed);
                return static_cast<double>(pos) / (static_cast<double>(sample_rate_) * channels_);
            }

            /// Total duration of the buffer in seconds.
            double duration_seconds() const noexcept {
                if (sample_rate_ <= 0 || channels_ <= 0) return 0.0;
                return static_cast<double>(pcm_.size()) / (static_cast<double>(sample_rate_) * channels_);
            }

            /// Seek to `seconds` into the buffer.  Clamped to [0, duration].
            void seek(double seconds) noexcept {
                const size_t frames = static_cast<size_t>(
                    std::max(0.0, seconds) * sample_rate_);
                const size_t target = frames * static_cast<size_t>(std::max(1, channels_));
                const size_t clamped = std::min(target, pcm_.size());
                position_.store(clamped, std::memory_order_relaxed);
                seek_target_.store(clamped, std::memory_order_release);
            }

            // ---- Worker entry point ----
            // Called once from the worker thread spawned by PlaybackRuntime.

            void run() {
#ifdef WAUVIO_LINUX
                run_linux();
#elif defined(WAUVIO_WINDOWS)
                run_windows();
#endif
                playing_.store(false, std::memory_order_release);
            }

        private:
            // PCM data (owned exclusively by this instance)
            std::vector<int16_t> pcm_;
            int                  sample_rate_;
            int                  channels_;

            // Atomic flags - readable from any thread without locking
            std::atomic<bool>   stopped_;
            std::atomic<bool>   paused_;
            std::atomic<bool>   playing_;
            std::atomic<float>  volume_;
            std::atomic<size_t> position_{0};       ///< Current read position (in PCM samples)
            static constexpr size_t NO_SEEK = static_cast<size_t>(-1);
            std::atomic<size_t> seek_target_{NO_SEEK}; ///< Set by seek(), taken by the worker between chunks

            // Kept apart from position_, which the worker overwrites after every chunk.
            void take_seek(size_t& pos) noexcept {
                const size_t target = seek_target_.exchange(NO_SEEK, std::memory_order_acq_rel);
                if (target != NO_SEEK) pos = target;
            }

            // Pause mechanism
            std::mutex              pause_mtx_;
            std::condition_variable pause_cv_;

            // Block the worker while paused (or exit immediately if stopped).
            void wait_while_paused() {
                std::unique_lock<std::mutex> lk(pause_mtx_);
                pause_cv_.wait(lk, [this]{
                    return !paused_.load(std::memory_order_acquire)
                        || stopped_.load(std::memory_order_acquire);
                });
            }

            // Apply current volume to a chunk of samples (in-place, temporary copy).
            // We write from a local scaled buffer so the master pcm_ stays intact
            // (allows replay in future iterations if needed).
            static void scale_chunk(const int16_t* src, int16_t* dst,
                                     size_t count, float vol) noexcept
            {
                for (size_t i = 0; i < count; ++i) {
                    float s = static_cast<float>(src[i]) * vol;
                    s = s < -32768.0f ? -32768.0f : (s > 32767.0f ? 32767.0f : s);
                    dst[i] = static_cast<int16_t>(s);
                }
            }

#ifdef WAUVIO_LINUX
            // ---- Linux: stream PCM to ffmpeg/ffplay via popen ----
            // We write in small chunks so we can honour stop/pause between writes.

            static constexpr size_t CHUNK_FRAMES = 4096; // frames per write

            /// Blocks SIGPIPE on this thread only, and discards one that arrived in the meantime.
            struct SigpipeGuard {
                sigset_t pipe_set{}, old_set{};
                bool     was_pending = false;
                SigpipeGuard() {
                    sigemptyset(&pipe_set);
                    sigaddset(&pipe_set, SIGPIPE);
                    sigset_t pending;
                    sigpending(&pending);
                    was_pending = sigismember(&pending, SIGPIPE) == 1;
                    pthread_sigmask(SIG_BLOCK, &pipe_set, &old_set);
                }
                ~SigpipeGuard() {
                    sigset_t pending;
                    sigpending(&pending);
                    if (!was_pending && sigismember(&pending, SIGPIPE) == 1) {
                        int sig = 0;
                        sigwait(&pipe_set, &sig);
                    }
                    pthread_sigmask(SIG_SETMASK, &old_set, nullptr);
                }
                SigpipeGuard(const SigpipeGuard&) = delete;
                SigpipeGuard& operator=(const SigpipeGuard&) = delete;
            };

            void run_linux() {
                const std::string sr  = std::to_string(sample_rate_);
                const std::string ach = std::to_string(channels_);
                const std::string raw = "-f s16le -ar " + sr + " -ac " + ach;
                // Try each output with a moment of silence first. Chaining the real players with ||
                // would let a failing one swallow the start of the audio on the shared stdin.
                const std::string probe =
                    "ffmpeg -hide_banner -loglevel quiet -f lavfi -i anullsrc -t 0.01 ";
                const std::string cmd =
                    "if " + probe + "-f alsa default </dev/null >/dev/null 2>&1; then "
                    "exec ffmpeg -hide_banner -loglevel error " + raw + " -i pipe:0 -f alsa default 2>/dev/null; "
                    "elif " + probe + "-f pulse default </dev/null >/dev/null 2>&1; then "
                    "exec ffmpeg -hide_banner -loglevel error " + raw + " -i pipe:0 -f pulse default 2>/dev/null; "
                    "else exec ffplay -hide_banner -loglevel error -nodisp -autoexit " + raw + " -; fi";

                FILE* pipe = popen(cmd.c_str(), "w");
                if (!pipe) { playing_.store(false, std::memory_order_release); return; }

                // A player that exits early must end this stream, not the whole program.
                const SigpipeGuard sigpipe;

                const size_t chunk_samples = CHUNK_FRAMES * static_cast<size_t>(channels_);
                std::vector<int16_t> chunk(chunk_samples);
                size_t pos = position_.load(std::memory_order_relaxed);

                while (pos < pcm_.size()) {
                    // Honour stop
                    if (stopped_.load(std::memory_order_acquire)) break;

                    // Honour pause: block until resumed or stopped
                    if (paused_.load(std::memory_order_acquire)) {
                        wait_while_paused();
                        if (stopped_.load(std::memory_order_acquire)) break;
                    }

                    // Honour seek
                    take_seek(pos);

                    const size_t remaining = pcm_.size() - pos;
                    const size_t n         = remaining < chunk_samples ? remaining : chunk_samples;

                    scale_chunk(pcm_.data() + pos, chunk.data(), n,
                                volume_.load(std::memory_order_relaxed));

                    if (std::fwrite(chunk.data(), sizeof(int16_t), n, pipe) != n) break;
                    pos += n;
                    position_.store(pos, std::memory_order_relaxed);
                }

                pclose(pipe);
            }
#endif // WAUVIO_LINUX

#ifdef WAUVIO_WINDOWS
            // ---- Windows: stream PCM via WaveOut double-buffering ----
            // We use two alternating WAVEHDR buffers so we can check
            // stop/pause between buffer completions without a Sleep() spin.

            static constexpr DWORD CHUNK_FRAMES_WIN = 4096;

            void run_windows() {
                const DWORD  sr   = static_cast<DWORD>(sample_rate_);
                const WORD   ch   = static_cast<WORD>(channels_);
                const WORD   ba   = static_cast<WORD>(ch * 2);          // block align
                const DWORD  abps = static_cast<DWORD>(sr) * ba;        // avg bytes/sec

                WAVEFORMATEX wfx{};
                wfx.wFormatTag      = WAVE_FORMAT_PCM;
                wfx.nChannels       = ch;
                wfx.nSamplesPerSec  = sr;
                wfx.wBitsPerSample  = 16;
                wfx.nBlockAlign     = ba;
                wfx.nAvgBytesPerSec = abps;

                HWAVEOUT hwo = nullptr;
                if (waveOutOpen(&hwo, WAVE_MAPPER, &wfx, 0, 0, CALLBACK_NULL)
                        != MMSYSERR_NOERROR)
                    return;

                const size_t chunk_samples =
                    static_cast<size_t>(CHUNK_FRAMES_WIN) * static_cast<size_t>(channels_);
                const DWORD  chunk_bytes   = static_cast<DWORD>(chunk_samples * 2u);

                // Two alternating PCM buffers (double-buffering)
                std::vector<int16_t> bufs[2];
                bufs[0].resize(chunk_samples);
                bufs[1].resize(chunk_samples);
                WAVEHDR hdrs[2]{};
                for (int b = 0; b < 2; ++b) {
                    hdrs[b].lpData         = reinterpret_cast<LPSTR>(bufs[b].data());
                    hdrs[b].dwBufferLength = chunk_bytes;
                    waveOutPrepareHeader(hwo, &hdrs[b], sizeof(WAVEHDR));
                }

                size_t pos  = position_.load(std::memory_order_relaxed);
                int    slot = 0;

                while (pos < pcm_.size()) {
                    if (stopped_.load(std::memory_order_acquire)) break;
                    if (paused_.load(std::memory_order_acquire)) {
                        // Wait while paused, but don't block WaveOut - let it drain
                        wait_while_paused();
                        if (stopped_.load(std::memory_order_acquire)) break;
                    }

                    // Honour seek
                    take_seek(pos);

                    WAVEHDR& hdr = hdrs[slot];

                    // Wait for this slot to finish if it's still playing
                    while ((hdr.dwFlags & WHDR_INQUEUE) && !stopped_.load(std::memory_order_acquire)) {
                        Sleep(1);
                    }
                    if (stopped_.load(std::memory_order_acquire)) break;

                    const size_t remaining = pcm_.size() - pos;
                    const size_t n = remaining < chunk_samples ? remaining : chunk_samples;

                    scale_chunk(pcm_.data() + pos, bufs[slot].data(), n,
                                volume_.load(std::memory_order_relaxed));

                    // Zero-pad the last partial chunk
                    if (n < chunk_samples)
                        std::fill(bufs[slot].begin() + static_cast<ptrdiff_t>(n),
                                  bufs[slot].end(), int16_t{0});

                    hdr.dwBufferLength = static_cast<DWORD>(n * 2u);
                    waveOutWrite(hwo, &hdr, sizeof(WAVEHDR));

                    pos  += n;
                    position_.store(pos, std::memory_order_relaxed);
                    slot  = 1 - slot;
                }

                if (stopped_.load(std::memory_order_acquire)) {
                    waveOutReset(hwo);
                } else {
                    // Drain: wait for both buffers to complete
                    for (int b = 0; b < 2; ++b) {
                        while ((hdrs[b].dwFlags & WHDR_INQUEUE)) Sleep(1);
                    }
                }

                for (int b = 0; b < 2; ++b)
                    waveOutUnprepareHeader(hwo, &hdrs[b], sizeof(WAVEHDR));

                waveOutReset(hwo);
                waveOutClose(hwo);
            }
#endif // WAUVIO_WINDOWS
        };

        // ---------------------------------------------------------------------------
        //  PlaybackRuntime - singleton registry of active instances
        // ---------------------------------------------------------------------------
        class PlaybackRuntime {
        public:
            static PlaybackRuntime& instance() {
                static PlaybackRuntime rt;
                return rt;
            }

            // Launch a new PlaybackInstance on its own thread.
            // Returns a shared_ptr so the caller can build a PlaybackHandle.
            std::shared_ptr<PlaybackInstance> launch(
                    std::vector<int16_t> pcm, int sample_rate, int channels)
            {
                auto inst = std::make_shared<PlaybackInstance>(
                        std::move(pcm), sample_rate, channels);

                // Register a weak_ptr in the registry before spawning the thread.
                {
                    std::lock_guard<std::mutex> lk(registry_mtx_);
                    // Opportunistic cleanup of dead entries
                    registry_.remove_if(
                        [](const std::weak_ptr<PlaybackInstance>& w){ return w.expired(); });
                    registry_.emplace_back(inst);
                }

                // Spawn tracked worker thread so ~PlaybackRuntime() joins cleanly.
                {
                    std::lock_guard<std::mutex> lk(registry_mtx_);
                    workers_.remove_if([](WorkerEntry& e) {
                        if (e.done && e.done->load(std::memory_order_acquire)) {
                            if (e.th.joinable()) e.th.join();
                            return true;
                        }
                        return false;
                    });
                    auto done_flag = std::make_shared<std::atomic<bool>>(false);
                    workers_.push_back(WorkerEntry{
                        done_flag,
                        std::thread([inst, done_flag]() mutable {
                            inst->run();
                            done_flag->store(true, std::memory_order_release);
                        })
                    });
                }

                return inst;
            }

            // Request all active streams to stop and join finished workers.
            void stop_all() {
                std::list<WorkerEntry> to_join;
                {
                    std::lock_guard<std::mutex> lk(registry_mtx_);
                    for (auto& w : registry_) {
                        if (auto s = w.lock()) s->stop();
                    }
                    registry_.clear();
                    to_join.swap(workers_);
                }
                for (auto& e : to_join) {
                    if (e.th.joinable()) e.th.join();
                }
            }

            ~PlaybackRuntime() { stop_all(); }

        private:
            PlaybackRuntime() = default;

            struct WorkerEntry {
                std::shared_ptr<std::atomic<bool>> done;
                std::thread                        th;
            };

            std::mutex                                    registry_mtx_;
            std::list<std::weak_ptr<PlaybackInstance>>    registry_;
            std::list<WorkerEntry>                        workers_;
        };
    }

    // =============================================================================
    //  PUBLIC API - PlaybackHandle
    // =============================================================================

    /// Lightweight, copyable handle to an in-flight playback stream.
    /// All methods are thread-safe.
    /// Discarding the handle does NOT stop playback (fire-and-forget).
    class PlaybackHandle {
    public:
        PlaybackHandle() = default;
        explicit PlaybackHandle(std::shared_ptr<detail::PlaybackInstance> inst)
            : inst_(std::move(inst)) {}

        /// Stop playback immediately and release resources.
        void stop()   { if (inst_) inst_->stop();   }

        /// Pause playback (resume() to continue).
        void pause()  { if (inst_) inst_->pause();  }

        /// Resume after pause().
        void resume() { if (inst_) inst_->resume(); }

        /// Returns true while the worker thread is still active.
        bool is_playing() const noexcept {
            return inst_ && inst_->is_playing();
        }

        /// Set output volume multiplier [0.0, 2.0].  Thread-safe.
        void set_volume(float v) { if (inst_) inst_->set_volume(v); }

        /// Current playback position in seconds.
        double position_seconds() const noexcept {
            return inst_ ? inst_->position_seconds() : 0.0;
        }

        /// Total buffer duration in seconds.
        double duration_seconds() const noexcept {
            return inst_ ? inst_->duration_seconds() : 0.0;
        }

        /// Seek to `seconds`.  Best-effort: the worker honours it between chunks.
        void seek(double seconds) { if (inst_) inst_->seek(seconds); }

        /// Block the calling thread until playback finishes (or is stopped).
        void wait() const {
            if (!inst_) return;
            while (inst_->is_playing()) {
                std::this_thread::sleep_for(std::chrono::milliseconds(5));
            }
        }

        /// True if this handle refers to a real stream.
        explicit operator bool() const noexcept { return inst_ != nullptr; }

    private:
        std::shared_ptr<detail::PlaybackInstance> inst_;
    };

    // =============================================================================
    //  play_async  -  non-blocking launch
    // =============================================================================

    /// Launch mono buffer playback asynchronously.
    /// Returns immediately; audio runs on a background thread.
    inline PlaybackHandle play_async(const Buffer& buf, int sample_rate = 0) {
        if (sample_rate <= 0) sample_rate = global_config().sample_rate;
        Buffer work = buf;
        if (global_config().watermark_enabled) {
            const auto ecfg = detail::make_default_embed_cfg(PROVENANCE_USER);
            wauvio::watermark::embed_interleaved(
                work.data(), work.size(), static_cast<uint32_t>(sample_rate), 1u, ecfg);
        }
        auto pcm = to_pcm16(work);
        auto inst = detail::PlaybackRuntime::instance().launch(
                std::move(pcm), sample_rate, 1);
        return PlaybackHandle(std::move(inst));
    }

    /// Launch stereo buffer playback asynchronously.
    /// Returns immediately; audio runs on a background thread.
    inline PlaybackHandle play_async(const StereoBuffer& buf, int sample_rate = 0) {
        if (sample_rate <= 0) sample_rate = global_config().sample_rate;
        Buffer il  = buf.interleave();
        const bool mandatory_vocal = ((buf.sub_flags & SUB_VOCAL) != 0u) || !buf.singers.empty();
        if (!buf.watermarked && (mandatory_vocal || global_config().watermark_enabled)) {
            const auto ecfg = detail::make_default_embed_cfg(buf.provenance, buf.sub_flags, buf.singers);
            wauvio::watermark::embed_interleaved(
                il.data(), buf.size(), static_cast<uint32_t>(sample_rate), 2u, ecfg);
        }
        auto pcm   = to_pcm16(il);
        auto inst  = detail::PlaybackRuntime::instance().launch(
                std::move(pcm), sample_rate, 2);
        return PlaybackHandle(std::move(inst));
    }

    // =============================================================================
    //  play  -  blocking (backward-compatible)
    // =============================================================================

    /// Blocking playback of a mono buffer.
    /// Internally delegates to play_async() and waits for completion.
    inline void play(const Buffer& buf, int sample_rate = 0) {
        play_async(buf, sample_rate).wait();
    }

    /// Blocking playback of a stereo buffer.
    /// Internally delegates to play_async() and waits for completion.
    inline void play(const StereoBuffer& buf, int sample_rate = 0) {
        play_async(buf, sample_rate).wait();
    }

    /// Stop every active playback stream immediately.
    inline void stop_all_playback() {
        detail::PlaybackRuntime::instance().stop_all();
    }
}
