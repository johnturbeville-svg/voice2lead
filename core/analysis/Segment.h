#pragma once

#include "V2LTypes.h"
#include <vector>

namespace v2l
{
struct SegmentParams { float sensitivity = 0.5f; }; // 0 = fewer, longer notes; 1 = more, shorter notes

/** Turns pitch frames + onsets into notes with times in original-rate samples. */
std::vector<Note> segmentNotes (const std::vector<PitchFrame>& frames, const std::vector<double>& onsets,
                                double originalRate, int64_t takeLength, const SegmentParams& p);
} // namespace v2l
