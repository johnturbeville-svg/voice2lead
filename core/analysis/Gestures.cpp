#include "Gestures.h"
#include "Onsets.h"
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

/** How the note was started, from the frames just before and after its first voiced frame. */
Onset detectOnset (const std::vector<PitchFrame>& frames, double start, float gate)
{
    // A consonant: a loud unvoiced frame in the 50 ms before the voice starts. Bright (high zcr) = "t/k".
    bool burst = false, bright = false;
    for (auto& f : frames)
        if (f.timeSec >= start - 0.05 && f.timeSec < start - 0.005 && f.rmsDb >= gate && f.f0Hz <= 0)
        {
            burst = true;
            bright = bright || f.zcr >= 0.25f;
        }
    if (burst) return bright ? Onset::Hard : Onset::Soft;

    // No consonant: a vowel start swells in (>= 40 ms to get within 3 dB of its early peak); "d/b" is quick.
    float peak = -200.0f;
    for (auto& f : frames)
        if (f.timeSec >= start && f.timeSec < start + 0.15) peak = std::max (peak, f.rmsDb);
    for (auto& f : frames)
        if (f.timeSec >= start && f.rmsDb >= peak - 3.0f) return f.timeSec - start >= 0.04 ? Onset::Vowel : Onset::Soft;
    return Onset::Soft;
}

/** Growl: a 15-60 Hz amplitude flutter inside the note (a gritty "rrr"), from the 2 ms envelope. */
bool detectGrowl (const std::vector<float>& envelope, double start, double end)
{
    const auto a = (size_t) std::max (0.0, (start + 0.05) / 0.002), b = (size_t) std::max (0.0, (end - 0.05) / 0.002);
    if (b > envelope.size() || b <= a + 50) return false; // needs >= 100 ms of note body
    std::vector<double> d;
    double mean = 0;
    constexpr size_t half = 7; // 30 ms moving average removes swells, keeps the flutter
    for (size_t i = a; i < b; ++i)
    {
        double sum = 0;
        size_t n = 0;
        for (size_t k = i >= half ? i - half : 0; k <= std::min (envelope.size() - 1, i + half); ++k) { sum += envelope[k]; ++n; }
        d.push_back (envelope[i] - sum / (double) n);
        mean += envelope[i];
    }
    mean /= (double) d.size();
    if (mean <= 1e-6) return false;
    double var = 0;
    int crossings = 0;
    for (size_t i = 0; i < d.size(); ++i)
    {
        var += d[i] * d[i];
        if (i > 0 && (d[i] < 0) != (d[i - 1] < 0)) ++crossings;
    }
    const double depth = std::sqrt (var / (double) d.size()) / mean;
    const double rate = crossings / 2.0 / ((double) d.size() * 0.002);
    return depth >= 0.2 && rate >= 15.0 && rate <= 60.0;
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

std::vector<Gesture> analyzeGestures (const std::vector<Note>& notes, const std::vector<PitchFrame>& frames, double originalRate,
                                      const std::vector<float>& envelope)
{
    std::vector<Gesture> out (notes.size());
    const float gate = takeGateDb (frames);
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
        g.onset = detectOnset (frames, start, gate);
        g.accent = g.accent || g.onset == Onset::Hard; // a "t" is an accent
        g.growl = detectGrowl (envelope, start, end);
        if (end - start >= 0.6 && ! levels.empty())
        {
            // fp<: the attack, the softest point early on, and the loudest point near the end, each >= 8 dB apart from the dip.
            const auto len = end - start;
            const auto head = where (s, s.level, start, start + 0.1), dip = where (s, s.level, start + 0.1, start + 0.45 * len),
                       tail = where (s, s.level, end - 0.25 * len, end);
            if (! head.empty() && ! dip.empty() && ! tail.empty())
            {
                const float low = *std::min_element (dip.begin(), dip.end());
                g.swell = *std::max_element (head.begin(), head.end()) - low >= 8.0f && *std::max_element (tail.begin(), tail.end()) - low >= 8.0f;
            }
        }

        if (i > 0)
        {
            const double gap = start - (double) notes[i - 1].endSample / originalRate;
            const float rise = maxLevel (frames, start - 0.02, start + 0.02) - minLevel (frames, start - 0.06, start);
            g.slurredIn = (gap <= 0.03 && rise < 6.0f) || (g.onset == Onset::Vowel && gap <= 0.15); // "oo" joins on
            if (g.slurredIn) g.scoopCents = 0; // the glide in is the slur from the previous note, played by legato
        }
    }
    return out;
}
} // namespace v2l
