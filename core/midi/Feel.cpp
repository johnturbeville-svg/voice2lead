#include "Feel.h"
#include <cmath>
#include <initializer_list>

namespace v2l
{
const char* feelGridName (FeelGrid g)
{
    static const char* names[] = { "Off", "1/8", "1/16", "1/8T", "1/16T" };
    return g < FeelGrid::Count ? names[(int) g] : "Off";
}

double feelTick (double tick, int ppq, FeelGrid grid, float strength, float swing)
{
    if (grid == FeelGrid::Off || strength <= 0.0f) return tick;
    const double step = grid == FeelGrid::Eighth ? ppq / 2.0
                      : grid == FeelGrid::Sixteenth ? ppq / 4.0
                      : grid == FeelGrid::EighthTriplet ? ppq / 3.0
                                                        : ppq / 6.0;
    const bool straight = grid == FeelGrid::Eighth || grid == FeelGrid::Sixteenth;
    auto point = [&] (double k)
    {
        const bool offbeat = std::fmod (std::abs (k), 2.0) == 1.0;
        return k * step + (straight && offbeat ? swing * step / 3.0 : 0.0);
    };

    // The nearest swung grid point: check the neighbours around the tick.
    const double k0 = std::floor (tick / step);
    double best = point (k0);
    for (double k : { k0 - 1, k0 + 1, k0 + 2 })
        if (std::abs (point (k) - tick) < std::abs (best - tick)) best = point (k);
    return tick + (double) strength * (best - tick);
}
} // namespace v2l
