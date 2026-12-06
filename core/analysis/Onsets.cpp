#include "Onsets.h"
#include <algorithm>

namespace v2l
{
namespace
{
float percentile (std::vector<float> v, double q)
{
    if (v.empty()) return -200.0f;
    const auto k = (size_t) (q * (double) (v.size() - 1));
    std::nth_element (v.begin(), v.begin() + (long) k, v.end());
    return v[k];
}
} // namespace

float takeGateDb (const std::vector<PitchFrame>& frames)
{
    std::vector<float> levels;
    levels.reserve (frames.size());
    for (auto& f : frames) levels.push_back (f.rmsDb);
    // Above the background, but never so high that a steady take with no silence gates itself out,
    // and never below an absolute floor so digital silence stays silent.
    const float relative = std::min (percentile (levels, 0.2) + 6.0f, percentile (levels, 0.95) - 20.0f);
    return std::max (relative, -70.0f);
}

std::vector<double> detectOnsets (const std::vector<PitchFrame>& frames, float riseDb, double minGapSec)
{
    std::vector<double> onsets;
    const float gate = takeGateDb (frames);
    double last = -1e9;

    auto add = [&] (double t)
    {
        if (t - last >= minGapSec) { onsets.push_back (t); last = t; }
    };

    for (size_t i = 0; i < frames.size(); ++i)
    {
        if (frames[i].rmsDb < gate) continue;

        if (i == 0 || frames[i - 1].rmsDb < gate) { add (frames[i].timeSec); continue; }

        // Re-attack: a rise of riseDb from a local minimum within the last 3 frames.
        size_t lo = i - 1;
        for (size_t k = i - 1; k + 3 >= i && k > 0; --k)
            if (frames[k - 1].rmsDb < frames[lo].rmsDb) lo = k - 1;
        if (frames[i].rmsDb - frames[lo].rmsDb >= riseDb)
            add (frames[lo + 1].timeSec);
    }
    return onsets;
}
} // namespace v2l
