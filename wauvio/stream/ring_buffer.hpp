#pragma once

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>

namespace wauvio {
    namespace stream {

        // =====================================================================
        //  Lock-Free Single-Producer Single-Consumer Queue (Audio-Thread Safe)
        // =====================================================================

        template <typename T, size_t Capacity>
        class SpscQueue {
            static_assert(Capacity >= 2 && (Capacity & (Capacity - 1)) == 0,
                          "SpscQueue Capacity must be a power of two >= 2");
        public:
            bool push(const T& item) noexcept {
                const size_t head = head_.load(std::memory_order_relaxed);
                const size_t next = (head + 1) & kMask;
                if (next == tail_.load(std::memory_order_acquire)) return false; // full
                buf_[head] = item;
                head_.store(next, std::memory_order_release);
                return true;
            }

            bool pop(T& out) noexcept {
                const size_t tail = tail_.load(std::memory_order_relaxed);
                if (tail == head_.load(std::memory_order_acquire)) return false; // empty
                out = buf_[tail];
                tail_.store((tail + 1) & kMask, std::memory_order_release);
                return true;
            }

            bool empty() const noexcept {
                return tail_.load(std::memory_order_acquire) == head_.load(std::memory_order_acquire);
            }

            size_t size() const noexcept {
                const size_t h = head_.load(std::memory_order_acquire);
                const size_t t = tail_.load(std::memory_order_acquire);
                return (h - t) & kMask;
            }

            void clear() noexcept {
                tail_.store(head_.load(std::memory_order_acquire), std::memory_order_release);
            }

        private:
            static constexpr size_t kMask = Capacity - 1;
            std::array<T, Capacity> buf_{};
            alignas(64) std::atomic<size_t> head_{0};
            alignas(64) std::atomic<size_t> tail_{0};
        };

        // =====================================================================
        //  Zipper-Free Parameter Smoother (Linear / Exponential Ramp)
        // =====================================================================

        class SmoothedValue {
        public:
            explicit SmoothedValue(float initial = 0.0f) noexcept
                : current_(initial), target_(initial) {}

            void reset(float value) noexcept {
                current_ = target_ = value;
                step_ = 0.0f;
                remaining_ = 0;
            }

            void set_target(float target, int sample_rate, double ramp_ms = 5.0) noexcept {
                target_ = target;
                const int steps = std::max(1, static_cast<int>(std::llround(ramp_ms * 0.001 * std::max(1, sample_rate))));
                if (std::fabs(target_ - current_) < 1e-6f || steps <= 1) {
                    current_ = target_;
                    step_ = 0.0f;
                    remaining_ = 0;
                } else {
                    step_ = (target_ - current_) / static_cast<float>(steps);
                    remaining_ = steps;
                }
            }

            float next() noexcept {
                if (remaining_ > 0) {
                    current_ += step_;
                    if (--remaining_ == 0) current_ = target_;
                }
                return current_;
            }

            float current() const noexcept { return current_; }
            float target() const noexcept { return target_; }
            bool  is_smoothing() const noexcept { return remaining_ > 0; }

        private:
            float current_   = 0.0f;
            float target_    = 0.0f;
            float step_      = 0.0f;
            int   remaining_ = 0;
        };

    } // namespace stream
} // namespace wauvio
