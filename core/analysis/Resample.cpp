#include "Resample.h"
#include <juce_audio_basics/juce_audio_basics.h>
#include <algorithm>
#include <cmath>

namespace v2l
{
std::vector<float> toAnalysisRate (const std::vector<float>& in, double inRate, double outRate)
{
    if (in.empty()) return {};
    if (std::abs (inRate - outRate) < 1e-6) return in;

    // Anti-alias before decimating: two cascaded 2nd-order low-passes.
    std::vector<float> x (in);
    x.resize (in.size() + 16, 0.0f); // lets the interpolator read slightly past the end
    const double cutoff = 0.45 * std::min (outRate, inRate);
    for (int stage = 0; stage < 2; ++stage)
    {
        juce::IIRFilter f;
        f.setCoefficients (juce::IIRCoefficients::makeLowPass (inRate, cutoff));
        f.processSamples (x.data(), (int) x.size());
    }

    const auto numOut = (int) ((double) in.size() * outRate / inRate);
    std::vector<float> out ((size_t) numOut);
    juce::LagrangeInterpolator interp;
    interp.process (inRate / outRate, x.data(), out.data(), numOut);
    return out;
}
} // namespace v2l
