#include "Segment.h"
#include "Onsets.h"
#include <algorithm>
#include <cmath>

namespace v2l
{
namespace
{
constexpr float minConfidence = 0.6f;
constexpr float splitSemitones = 0.6f;
constexpr int medianSpan = 50;      // frames of recent pitch the running note median looks at
constexpr double bridgeSec = 0.05;  // unvoiced gaps up to this long are bridged when pitch is unchanged

float lerp (float a, float b, float t) { return a + (b - a) * t; }

float median (std::vector<float> v)
{
    if (v.empty()) return 0;
    std::nth_element (v.begin(), v.begin() + (long) v.size() / 2, v.end());
    return v[v.size() / 2];
}

float percentile (std::vector<float> v, double q)
{
    if (v.empty()) return 0;
    const auto k = (size_t) (q * (double) (v.size() - 1));
    std::nth_element (v.begin(), v.begin() + (long) k, v.end());
    return v[k];
}

struct Span { int start, end; bool pitchSplitIn = false; }; // frame indices, end exclusive; pitchSplitIn = began at a pitch change, no gap
} // namespace

std::vector<Note> segmentNotes (const std::vector<PitchFrame>& frames, const std::vector<double>& onsets,
                                double originalRate, int64_t takeLength, const SegmentParams& p)
{
    const int n = (int) frames.size();
    if (n == 0) return {};

    const float s = std::clamp (p.sensitivity, 0.0f, 1.0f);
    const double dt = n > 1 ? frames[1].timeSec - frames[0].timeSec : 0.01;
    const int bridgeFrames = (int) std::lround (bridgeSec / dt);
    const int needFrames = (int) std::lround (lerp (5.0f, 2.0f, s));
    const int minFrames = std::max (1, (int) std::lround (lerp (0.090f, 0.030f, s) / dt));
    const float gate = takeGateDb (frames);

    // Voiced frames as MIDI-float, median-filtered over 5 voiced neighbours.
    std::vector<bool> voiced ((size_t) n);
    std::vector<float> raw ((size_t) n, 0.0f), midi ((size_t) n, 0.0f);
    for (int i = 0; i < n; ++i)
    {
        const auto& f = frames[(size_t) i];
        voiced[(size_t) i] = f.f0Hz > 0 && f.confidence >= minConfidence && f.rmsDb >= gate;
        if (voiced[(size_t) i]) raw[(size_t) i] = 69.0f + 12.0f * std::log2 (f.f0Hz / 440.0f);
    }
    for (int i = 0; i < n; ++i)
    {
        if (! voiced[(size_t) i]) continue;
        std::vector<float> w;
        for (int k = std::max (0, i - 2); k <= std::min (n - 1, i + 2); ++k)
            if (voiced[(size_t) k]) w.push_back (raw[(size_t) k]);
        midi[(size_t) i] = median (w);
    }

    std::vector<bool> onsetAt ((size_t) n, false);
    for (double t : onsets)
    {
        const int k = (int) std::lround (t / dt);
        if (k >= 0 && k < n) onsetAt[(size_t) k] = true;
    }

    // Walk the frames, opening and closing spans.
    std::vector<Span> spans;
    int cur = -1, lastVoiced = -1, pending = 0;
    bool curPitchSplit = false;
    auto close = [&] (int end) { spans.push_back ({ cur, end, curPitchSplit }); cur = -1; pending = 0; curPitchSplit = false; };
    auto noteMedian = [&] (int upTo)
    {
        std::vector<float> v;
        for (int k = std::max (cur, upTo - medianSpan); k < upTo; ++k)
            if (voiced[(size_t) k]) v.push_back (midi[(size_t) k]);
        return median (v);
    };

    for (int i = 0; i < n; ++i)
    {
        if (! voiced[(size_t) i]) continue;
        if (cur < 0) { cur = i; lastVoiced = i; continue; }

        const int gap = i - lastVoiced - 1;
        bool onsetSince = false;
        for (int k = lastVoiced + 1; k <= i; ++k) onsetSince = onsetSince || onsetAt[(size_t) k];
        const float ref = noteMedian (i);

        if (gap > bridgeFrames || (gap > 0 && std::abs (midi[(size_t) i] - ref) > splitSemitones))
        {
            close (lastVoiced + 1);
            cur = i;
        }
        else if (onsetSince && i - cur >= minFrames)
        {
            close (gap > 0 ? lastVoiced + 1 : i);
            cur = i;
        }
        else if (std::abs (midi[(size_t) i] - ref) > splitSemitones)
        {
            if (++pending >= needFrames)
            {
                const int at = i - pending + 1;
                close (at);
                cur = at;
                curPitchSplit = true;
            }
        }
        else
        {
            pending = 0;
        }
        lastVoiced = i;
    }
    if (cur >= 0) close (lastVoiced + 1);

    // A quick scoop up into a note, or a fall off its end, is part of that note, not a note of its own.
    auto contour = [&] (const Span& sp)
    {
        std::vector<float> v;
        for (int k = sp.start; k < sp.end; ++k)
            if (voiced[(size_t) k]) v.push_back (midi[(size_t) k]);
        struct { float first, last, mid; bool ok; } c { 0, 0, 0, v.size() >= 2 };
        if (c.ok) { c.first = v.front(); c.last = v.back(); c.mid = median (v); }
        return c;
    };
    const int scoopMaxFrames = (int) std::lround (0.15 / dt), fallMaxFrames = (int) std::lround (0.25 / dt);
    // A glide never holds still; a sung note, however short, has a plateau (30 ms with almost no pitch change).
    auto isGlide = [&] (const Span& sp, float)
    {
        if (sp.end - sp.start < minFrames) return true; // too short to be a note of its own
        int flat = 0;
        for (int k = sp.start + 1; k < sp.end; ++k)
        {
            const bool still = voiced[(size_t) k] && voiced[(size_t) k - 1] && std::abs (midi[(size_t) k] - midi[(size_t) k - 1]) <= 0.04f;
            flat = still ? flat + 1 : 0;
            if (flat >= 3) return false;
        }
        return true;
    };
    for (size_t i = 0; i + 1 < spans.size();)
    {
        auto &a = spans[i], &b = spans[i + 1];
        const auto ca = contour (a), cb = contour (b);
        const bool scoop = b.pitchSplitIn && ca.ok && cb.ok && a.end - a.start < scoopMaxFrames
                        && ca.last - ca.first >= 0.4f && ca.mid < cb.mid - 0.4f && isGlide (a, ca.mid);
        const bool endsPhrase = i + 2 >= spans.size() || ! spans[i + 2].pitchSplitIn;
        const bool fall = b.pitchSplitIn && ca.ok && cb.ok && b.end - b.start < fallMaxFrames && endsPhrase
                       && cb.first - cb.last >= 0.4f && cb.mid < ca.mid - 0.4f && isGlide (b, cb.mid);
        // A glide can be cut into several pieces; after a merge, look at the previous pair again.
        if (scoop) { b.start = a.start; b.pitchSplitIn = a.pitchSplitIn; spans.erase (spans.begin() + (long) i); if (i > 0) --i; }
        else if (fall) { a.end = b.end; spans.erase (spans.begin() + (long) i + 1); if (i > 0) --i; }
        else ++i;
    }

    // Take-relative loudness for velocity.
    std::vector<float> levels;
    for (auto& f : frames) levels.push_back (f.rmsDb);
    const float top = percentile (levels, 0.95);

    std::vector<Note> notes;
    for (const auto& sp : spans)
    {
        const int a = sp.start, b = sp.end;
        if (b - a < minFrames) continue;

        std::vector<float> pitches;
        double confSum = 0;
        float attack = -200.0f;
        for (int k = a; k < b; ++k)
        {
            if (voiced[(size_t) k])
            {
                pitches.push_back (raw[(size_t) k]);
                confSum += frames[(size_t) k].confidence;
            }
            if (k < a + (int) std::lround (0.05 / dt)) attack = std::max (attack, frames[(size_t) k].rmsDb);
        }
        if (pitches.empty()) continue;

        Note note{};
        note.id = (int) notes.size();
        note.startSample = (int64_t) std::llround (frames[(size_t) a].timeSec * originalRate);
        note.endSample = (b >= n - bridgeFrames) ? takeLength
                                                 : (int64_t) std::llround (frames[(size_t) b].timeSec * originalRate);
        note.endSample = std::min (note.endSample, takeLength);
        const float sung = median (pitches);
        note.midiPitch = (int) std::lround (sung);
        note.centsOff = 100.0f * (sung - (float) note.midiPitch);
        note.confidence = (float) (confSum / (double) pitches.size());
        note.lowConfidence = note.confidence < 0.75f || (double) pitches.size() / (double) (b - a) < 0.7;
        const float norm = std::clamp ((attack - (top - 30.0f)) / 30.0f, 0.0f, 1.0f);
        note.velocity = (int) std::lround (30.0f + norm * 97.0f);
        notes.push_back (note);
    }
    return notes;
}
} // namespace v2l
