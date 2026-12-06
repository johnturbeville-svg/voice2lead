#include "Analyzer.h"
#include "analysis/Onsets.h"
#include "analysis/Pitch.h"
#include "analysis/Resample.h"
#include "analysis/Segment.h"
#include <algorithm>

namespace v2l
{
namespace
{
float riseDbFor (float sensitivity) { return 12.0f + (4.0f - 12.0f) * std::clamp (sensitivity, 0.0f, 1.0f); }
} // namespace

AnalysisResult analyzeTake (const Take& take, float sensitivity)
{
    AnalysisResult r;
    r.frames = trackPitch (toAnalysisRate (take.audio, take.sampleRate));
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
