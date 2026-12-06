#pragma once

#include "V2LTypes.h"
#include <vector>

namespace v2l
{
/** Level gate for a take: 20th-percentile frame rmsDb + 6 dB. Frames below it count as background. */
float takeGateDb (const std::vector<PitchFrame>& frames);

/** Energy-based onsets (seconds, ascending): a rise of >= riseDb within 3 frames of a local minimum,
    above the gate, at least minGapSec after the previous onset. The first sounding frame is an onset. */
std::vector<double> detectOnsets (const std::vector<PitchFrame>& frames, float riseDb = 6.0f, double minGapSec = 0.06);
} // namespace v2l
