#pragma once

#include "V2LTypes.h"
#include <vector>

namespace v2l
{
struct PitchParams
{
    double rate = 16000;
    int hop = 160;      // 10 ms
    int window = 1024;  // 64 ms
    float minHz = 70, maxHz = 1000;
    float threshold = 0.15f;
};

/** YIN pitch tracker. Frame i is centred on sample i*hop (window [i*hop - window/2, i*hop + window/2),
    zero-padded at the edges) and has timeSec = i*hop/rate, so frame times are not biased by the window length.
    There are ceil(x.size()/hop) frames. */
std::vector<PitchFrame> trackPitch (const std::vector<float>& x, const PitchParams& p = {});
} // namespace v2l
