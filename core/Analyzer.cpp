#include "Analyzer.h"
#include "analysis/Onsets.h"
#include "analysis/Pitch.h"
#include "analysis/Resample.h"
#include "analysis/Segment.h"
#include <algorithm>
#include <cmath>

namespace v2l
{
namespace
{
float riseDbFor (float sensitivity) { return 12.0f + (4.0f - 12.0f) * std::clamp (sensitivity, 0.0f, 1.0f); }
} // namespace

AnalysisResult analyzeTake (const Take& take, float sensitivity)
{
    AnalysisResult r;
    const auto x = toAnalysisRate (take.audio, take.sampleRate);
    r.frames = trackPitch (x);

    // Amplitude envelope every 2 ms: rectify, two one-pole low-passes at 70 Hz (keeps a 15-60 Hz growl
    // flutter, removes the voice's own pitch ripple), then decimate.
    const double a = 1.0 - std::exp (-2.0 * 3.14159265358979 * 70.0 / 16000.0);
    double y1 = 0, y2 = 0;
    const int hop = (int) std::lround (envelopeHopSec * 16000.0);
    for (size_t i = 0; i < x.size(); ++i)
    {
        y1 += a * (std::abs (x[i]) - y1);
        y2 += a * (y1 - y2);
        if (i % (size_t) hop == 0) r.envelope.push_back ((float) y2);
    }
    r.onsets = detectOnsets (r.frames, riseDbFor (sensitivity));
    r.notes = segmentNotes (r.frames, r.onsets, take.sampleRate, (int64_t) take.audio.size(), { sensitivity });
    return r;
}

std::vector<Note> resegment (const AnalysisResult& r, const Take& take, float sensitivity)
{
    return segmentNotes (r.frames, detectOnsets (r.frames, riseDbFor (sensitivity)), take.sampleRate,
                         (int64_t) take.audio.size(), { sensitivity });
}
} // namespace v2l
