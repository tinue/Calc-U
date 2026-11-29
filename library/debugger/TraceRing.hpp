#pragma once

#include <algorithm>
#include <cstdint>

// A fixed-size ring of instruction frames, for a CPU core's trace: the core
// push()es one frame per traced instruction; a consumer (the machine's
// trace writer, a debug panel) drain()s them in order or peek()s the most
// recent without consuming. The ring takes what a burst of instructions
// writes between two drains; a drain after an overflow says how many frames
// were lost (the trace's gap record). Single-threaded, like the machine.
// N must be a power of two.

namespace calcu::debugger {

template <typename Frame, std::uint32_t N>
class TraceRing {
    static_assert(N != 0 && (N & (N - 1)) == 0, "TraceRing size must be a power of two");

public:
    static constexpr std::uint32_t kSize = N;

    void push(const Frame& f) {
        m_ring[m_totalWritten & kMask] = f;
        m_totalWritten++;
    }

    /// Copies up to `max` undrained frames, oldest first, and consumes
    /// them. `*outLost` (if given) receives how many were overwritten
    /// before they could be drained.
    std::uint32_t drain(Frame* out, std::uint32_t max, std::uint32_t* outLost) {
        std::uint32_t available = m_totalWritten - m_drainCursor;
        std::uint32_t lost = 0;
        if (available > N) {
            lost = available - N;
            m_drainCursor = m_totalWritten - N;
            available = N;
        }
        if (outLost) *outLost = lost;
        const std::uint32_t n = std::min(max, available);
        for (std::uint32_t i = 0; i < n; i++) out[i] = m_ring[(m_drainCursor + i) & kMask];
        m_drainCursor += n;
        return n;
    }

    /// Copies the most recent `max` frames (oldest of those first) without
    /// consuming anything: the drain cursor is untouched.
    std::uint32_t peek(Frame* out, std::uint32_t max) const {
        const std::uint32_t available = std::min(m_totalWritten, N);
        const std::uint32_t n = std::min(max, available);
        const std::uint32_t start = m_totalWritten - n;
        for (std::uint32_t i = 0; i < n; i++) out[i] = m_ring[(start + i) & kMask];
        return n;
    }

private:
    static constexpr std::uint32_t kMask = N - 1;
    Frame m_ring[N]{};
    std::uint32_t m_drainCursor{0};   // next read index
    std::uint32_t m_totalWritten{0};  // frames pushed so far: the next write index, and the overflow count
};

} // namespace calcu::debugger
