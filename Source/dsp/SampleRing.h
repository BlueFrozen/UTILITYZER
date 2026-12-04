#pragma once

#include <atomic>
#include <vector>
#include <cstdint>

namespace ml
{
/** Single-producer (audio thread) / single-consumer (GUI) stereo history.
    The writer never blocks; the reader copies whatever is newer than its own cursor.
    Capacity is fixed at construction so prepareToPlay never reallocates under the reader. */
class SampleRing
{
public:
    static constexpr int capacityBits = 19; // 524288 samples per channel (~10.9 s @ 48 kHz)
    static constexpr int capacity = 1 << capacityBits;
    static constexpr uint64_t mask = (uint64_t) capacity - 1;

    SampleRing() : left ((size_t) capacity, 0.0f), right ((size_t) capacity, 0.0f) {}

    void push (const float* l, const float* r, int n) noexcept
    {
        const auto pos = written.load (std::memory_order_relaxed);
        for (int i = 0; i < n; ++i)
        {
            const auto idx = (size_t) ((pos + (uint64_t) i) & mask);
            left[idx] = l[i];
            right[idx] = r[i];
        }
        written.store (pos + (uint64_t) n, std::memory_order_release);
    }

    uint64_t getWritePosition() const noexcept { return written.load (std::memory_order_acquire); }

    /** Copy n samples starting at absolute position 'from'. Caller keeps from >= writePos - capacity/2. */
    void read (uint64_t from, float* l, float* r, int n) const noexcept
    {
        for (int i = 0; i < n; ++i)
        {
            const auto idx = (size_t) ((from + (uint64_t) i) & mask);
            l[i] = left[idx];
            r[i] = right[idx];
        }
    }

private:
    std::vector<float> left, right;
    std::atomic<uint64_t> written { 0 };
};
} // namespace ml
