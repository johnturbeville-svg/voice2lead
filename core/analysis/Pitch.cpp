#include "Pitch.h"
#include <algorithm>
#include <cmath>

namespace v2l
{
std::vector<PitchFrame> trackPitch (const std::vector<float>& x, const PitchParams& p)
{
    const int n = (int) x.size();
    const int numFrames = (n + p.hop - 1) / p.hop;
    const int minTau = std::max (2, (int) std::floor (p.rate / p.maxHz));
    const int maxTau = (int) std::ceil (p.rate / p.minHz);
    const int integ = p.window - maxTau - 1; // YIN integration window
    constexpr float unvoicedAbove = 0.35f;

    std::vector<PitchFrame> frames ((size_t) numFrames);
    std::vector<float> buf ((size_t) p.window), d ((size_t) maxTau + 2);

    for (int i = 0; i < numFrames; ++i)
    {
        const int start = i * p.hop - p.window / 2;
        double energy = 0;
        for (int j = 0; j < p.window; ++j)
        {
            const int k = start + j;
            buf[(size_t) j] = (k >= 0 && k < n) ? x[(size_t) k] : 0.0f;
            energy += (double) buf[(size_t) j] * buf[(size_t) j];
        }

        auto& fr = frames[(size_t) i];
        fr.timeSec = (double) i * p.hop / p.rate;
        // Level over a short centred window (2 hops = 20 ms) so short gaps between notes show up.
        double shortEnergy = 0;
        int crossings = 0;
        for (int j = p.window / 2 - p.hop; j < p.window / 2 + p.hop; ++j)
        {
            shortEnergy += (double) buf[(size_t) j] * buf[(size_t) j];
            if (j > p.window / 2 - p.hop && (buf[(size_t) j] < 0) != (buf[(size_t) j - 1] < 0)) ++crossings;
        }
        fr.zcr = (float) crossings / (float) (2 * p.hop);
        fr.rmsDb = (float) (20.0 * std::log10 (std::sqrt (shortEnergy / (2 * p.hop)) + 1e-9));
        const double rms = std::sqrt (energy / p.window);
        fr.f0Hz = 0;
        fr.confidence = 0;
        if (rms < 1e-5) continue;

        // Difference function, then cumulative mean normalised difference (in place).
        d[0] = 1.0f;
        double running = 0;
        for (int tau = 1; tau <= maxTau + 1; ++tau)
        {
            double sum = 0;
            for (int j = 0; j < integ; ++j)
            {
                const double diff = (double) buf[(size_t) j] - buf[(size_t) (j + tau)];
                sum += diff * diff;
            }
            running += sum;
            d[(size_t) tau] = running > 0 ? (float) (sum * tau / running) : 1.0f;
        }

        int best = -1;
        for (int tau = minTau; tau <= maxTau; ++tau)
        {
            if (d[(size_t) tau] < p.threshold)
            {
                while (tau + 1 <= maxTau && d[(size_t) tau + 1] < d[(size_t) tau]) ++tau;
                best = tau;
                break;
            }
        }
        if (best < 0)
        {
            // No dip under the threshold: take the first local minimum close to the global one, so a
            // breathy voice doesn't lock onto a multiple of the period (an octave or more too low).
            const float globalMin = *std::min_element (d.begin() + minTau, d.begin() + maxTau + 1);
            for (int tau = minTau; tau <= maxTau && best < 0; ++tau)
                if (d[(size_t) tau] <= globalMin + 0.1f && d[(size_t) tau] <= d[(size_t) tau - 1] && d[(size_t) tau] <= d[(size_t) tau + 1])
                    best = tau;
        }

        const float dBest = d[(size_t) best];
        if (dBest > unvoicedAbove) continue;

        // Parabolic interpolation around the minimum.
        double tauExact = best;
        const double a = d[(size_t) best - 1], b = dBest, c = d[(size_t) best + 1];
        const double denom = a - 2 * b + c;
        if (denom > 0) tauExact += 0.5 * (a - c) / denom;

        const double f0 = p.rate / tauExact;
        if (f0 < p.minHz || f0 > p.maxHz) continue;
        fr.f0Hz = (float) f0;
        fr.confidence = std::clamp (1.0f - dBest, 0.0f, 1.0f);
    }
    return frames;
}
} // namespace v2l
