#pragma once

#include "V2LTypes.h"
#include <algorithm>
#include <atomic>
#include <cstdint>
#include <vector>

namespace v2l
{
/** True when the host playhead moved backwards (loop wrap or seek), ignoring tiny rounding jitter. */
inline bool playheadJumpedBack (double prevPpq, double nowPpq) { return nowPpq < prevPpq - 0.001; }

/** Whether this block records, in a plugin host. The Record button (manual) runs until Stop, whatever the transport
    does; Wait for Play (armed) records one pass of the transport. */
inline bool shouldRecord (bool capturing, bool manual, bool armed, bool playing, bool wasPlaying, bool jumped)
{
    if (manual) return true;
    if (capturing) return armed && playing && ! jumped; // stop, disarm, loop wrap or seek ends the take
    return armed && playing && ! wasPlaying;            // a take starts only when the transport starts
}

/** Fixed-size mono recorder. prepare() allocates on the message thread; start/append/stop run on the
    audio thread without allocating or locking; takeSnapshot() reads on the message thread once stopped. */
class CaptureBuffer
{
public:
    void prepare (double sampleRate, double maxSeconds = 60.0)
    {
        rate = sampleRate;
        data.assign ((size_t) (sampleRate * maxSeconds), 0.0f);
        length = 0;
        capturing = false;
        full = false;
    }

    void start (const HostPosition& pos)
    {
        position = pos;
        length = 0;
        full = false;
        capturing = ! data.empty();
    }

    /** Returns false once the buffer is full; capture stops at that point. */
    bool append (const float* mono, int n)
    {
        if (! capturing) return false;
        const auto len = length.load (std::memory_order_relaxed);
        const auto room = (int64_t) data.size() - len;
        const auto count = std::min<int64_t> (n, room);
        std::copy (mono, mono + count, data.begin() + len);
        length.store (len + count, std::memory_order_release);
        if (len + count == (int64_t) data.size())
        {
            full = true; // reached the cap: the take is cut here
            capturing = false;
        }
        return count == n;
    }

    void stop() { capturing = false; }

    double getSampleRate() const { return rate; }
    bool isCapturing() const { return capturing; }
    bool overflowed() const { return full; }
    int64_t size() const { return length.load (std::memory_order_acquire); }

    Take takeSnapshot (int trimStartSamples) const
    {
        Take t;
        t.sampleRate = rate;
        t.pos = position;
        const auto len = length.load (std::memory_order_acquire);
        const auto from = std::clamp<int64_t> (trimStartSamples, 0, len);
        t.audio.assign (data.begin() + from, data.begin() + len);
        return t;
    }

private:
    double rate = 48000;
    std::vector<float> data;
    std::atomic<int64_t> length { 0 };
    std::atomic<bool> capturing { false }, full { false };
    HostPosition position;
};
} // namespace v2l
