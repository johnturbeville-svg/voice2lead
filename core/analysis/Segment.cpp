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

struct Span { int start, end; }; // frame indices, end exclusive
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
    auto close = [&] (int end) { spans.push_back ({ cur, end }); cur = -1; pending = 0; };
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
            }
        }
        else
        {
            pending = 0;
        }
        lastVoiced = i;
    }
    if (cur >= 0) close (lastVoiced + 1);

    // Take-relative loudness for velocity.
    std::vector<float> levels;
    for (auto& f : frames) levels.push_back (f.rmsDb);
    const float top = percentile (levels, 0.95);

    std::vector<Note> notes;
    for (auto [a, b] : spans)
    {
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
        note.midiPitch = (int) std::lround (median (pitches));
        note.confidence = (float) (confSum / (double) pitches.size());
        note.lowConfidence = note.confidence < 0.75f || (double) pitches.size() / (double) (b - a) < 0.7;
        const float norm = std::clamp ((attack - (top - 30.0f)) / 30.0f, 0.0f, 1.0f);
        note.velocity = (int) std::lround (30.0f + norm * 97.0f);
        notes.push_back (note);
    }
    return notes;
}
} // namespace v2l
