#pragma once

#include "V2LTypes.h"
#include <vector>

namespace v2l
{
struct AnalysisResult
{
    std::vector<PitchFrame> frames;
    std::vector<double> onsets;
    std::vector<Note> notes;
};

/** Full analysis: resample → pitch → onsets → notes. */
AnalysisResult analyzeTake (const Take& take, float sensitivity = 0.5f);

/** Re-runs onsets + segmentation on existing frames (no pitch re-analysis). */
std::vector<Note> resegment (const AnalysisResult& r, const Take& take, float sensitivity);
} // namespace v2l
