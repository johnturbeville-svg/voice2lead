#include "StoredTake.h"
#include "analysis/Resample.h"
#include <algorithm>
#include <cmath>

namespace v2l
{
Take storeTake (const std::vector<float>& mono, double rate, double maxSeconds, HostPosition pos)
{
    Take t;
    t.sampleRate = storedRate;
    t.pos = pos;

    // Truncate before resampling so a 5-minute import doesn't resample 4.5 minutes it won't keep.
    const auto keepIn = std::min (mono.size(), (size_t) std::ceil (maxSeconds * rate));
    const std::vector<float> head (mono.begin(), mono.begin() + (long) keepIn);
    t.audio = std::abs (rate - storedRate) < 0.5 ? head : toAnalysisRate (head, rate, storedRate);
    t.audio.resize (std::min (t.audio.size(), (size_t) (maxSeconds * storedRate)));

    for (auto& x : t.audio) // 16-bit, as stored in the project
        x = (float) (std::round (std::clamp (x, -1.0f, 1.0f) * 32767.0f) / 32767.0);
    return t;
}
} // namespace v2l
