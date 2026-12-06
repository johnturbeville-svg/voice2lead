#pragma once

#include <vector>

namespace v2l
{
/** Low-passes then resamples a mono signal to outRate (16 kHz for analysis). */
std::vector<float> toAnalysisRate (const std::vector<float>& in, double inRate, double outRate = 16000.0);
} // namespace v2l
