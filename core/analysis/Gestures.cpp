#include "Gestures.h"
#include <algorithm>
#include <cmath>

namespace v2l
{
namespace
{
constexpr float minConfidence = 0.6f;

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

struct Slice { std::vector<double> t; std::vector<float> dev, level; }; // voiced frames of one note

Slice sliceFor (const Note& n, const std::vector<PitchFrame>& frames, double rate)
{
    Slice s;
    const double a = (double) n.startSample / rate, b = (double) n.endSample / rate;
    for (auto& f : frames)
    {
        if (f.timeSec < a || f.timeSec >= b || f.f0Hz <= 0 || f.confidence < minConfidence) continue;
        s.t.push_back (f.timeSec);
        s.dev.push_back (100.0f * (69.0f + 12.0f * std::log2 (f.f0Hz / 440.0f) - (float) n.midiPitch));
        s.level.push_back (f.rmsDb);
    }
    return s;
}

std::vector<float> where (const Slice& s, const std::vector<float>& v, double from, double to)
{
    std::vector<float> out;
    for (size_t i = 0; i < s.t.size(); ++i)
        if (s.t[i] >= from && s.t[i] < to) out.push_back (v[i]);
    return out;
}

void detectVibrato (const Slice& s, Gesture& g)
{
    const size_t n = s.dev.size();
    if (n < 25) return; // needs >= 250 ms of voiced pitch
    constexpr int half = 7; // 150 ms moving average removes slow drift, keeps 4-7 Hz wobble
    std::vector<float> d (n);
    for (size_t i = 0; i < n; ++i)
    {
        const size_t a = i >= half ? i - half : 0, b = std::min (n - 1, i + half);
        float sum = 0;
        for (size_t k = a; k <= b; ++k) sum += s.dev[k];
        d[i] = s.dev[i] - sum / (float) (b - a + 1);
    }
    int crossings = 0;
    for (size_t i = 1; i < n; ++i)
        if ((d[i - 1] < 0) != (d[i] < 0)) ++crossings;
    const double duration = s.t.back() - s.t.front();
    if (duration <= 0) return;
    g.vibratoRateHz = (float) (crossings / 2.0 / duration);
    g.vibratoDepthCents = (percentile (d, 0.9) - percentile (d, 0.1)) / 2.0f;
    g.vibrato = g.vibratoRateHz >= 4.0f && g.vibratoRateHz <= 7.5f && g.vibratoDepthCents >= 20.0f;
}

void detectScoopAndFall (const Slice& s, Gesture& g)
{
    if (s.t.empty()) return;
    const double t0 = s.t.front(), t1 = s.t.back();

    const float head = median (where (s, s.dev, t0, t0 + 0.04));
    if (head < -40.0f)
    {
        const auto early = where (s, s.dev, t0, t0 + 0.15);
        if (std::any_of (early.begin(), early.end(), [] (float c) { return std::abs (c) <= 30.0f; }))
            g.scoopCents = head;
    }

    const float tail = median (where (s, s.dev, t1 - 0.04 + 1e-9, t1 + 1.0));
    if (tail < -80.0f)
    {
        const auto before = where (s, s.dev, t1 - 0.4, t1 - 0.2);
        if (! before.empty() && median (before) > -30.0f) g.fallCents = tail;
    }
}

float maxLevel (const std::vector<PitchFrame>& frames, double from, double to)
{
    float m = -200.0f;
    for (auto& f : frames)
        if (f.timeSec >= from && f.timeSec < to) m = std::max (m, f.rmsDb);
    return m;
}

float minLevel (const std::vector<PitchFrame>& frames, double from, double to)
{
    float m = 200.0f;
    for (auto& f : frames)
        if (f.timeSec >= from && f.timeSec < to) m = std::min (m, f.rmsDb);
    return m;
}
} // namespace

std::vector<Gesture> analyzeGestures (const std::vector<Note>& notes, const std::vector<PitchFrame>& frames, double originalRate)
{
    std::vector<Gesture> out (notes.size());
    for (size_t i = 0; i < notes.size(); ++i)
    {
        const auto& n = notes[i];
        auto& g = out[i];
        const auto s = sliceFor (n, frames, originalRate);
        detectVibrato (s, g);
        detectScoopAndFall (s, g);

        const double start = (double) n.startSample / originalRate, end = (double) n.endSample / originalRate;
        const auto levels = where (s, s.level, start, end);
        if (! levels.empty())
            g.accent = maxLevel (frames, start, start + 0.04) >= median (levels) + 6.0f;

        if (i > 0)
        {
            const double gap = start - (double) notes[i - 1].endSample / originalRate;
            const float rise = maxLevel (frames, start - 0.02, start + 0.02) - minLevel (frames, start - 0.06, start);
            g.slurredIn = gap <= 0.03 && rise < 6.0f;
            if (g.slurredIn) g.scoopCents = 0; // the glide in is the slur from the previous note, played by legato
        }
    }
    return out;
}
} // namespace v2l
