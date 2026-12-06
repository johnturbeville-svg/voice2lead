#pragma once
// Test signal helpers. Header-only, deterministic.

#include <cmath>
#include <initializer_list>
#include <random>
#include <vector>

namespace synth
{
using Sig = std::vector<float>;
constexpr double twoPi = 6.283185307179586;

inline Sig sine (double hz, double sec, double sr, float amp = 0.5f)
{
    Sig s ((size_t) (sec * sr));
    for (size_t i = 0; i < s.size(); ++i)
        s[i] = amp * (float) std::sin (twoPi * hz * (double) i / sr);
    return s;
}

/** Band-limited sawtooth: harmonics below sr/2, amplitude 1/k. */
inline Sig saw (double hz, double sec, double sr, float amp = 0.5f)
{
    Sig s ((size_t) (sec * sr), 0.0f);
    for (int k = 1; k * hz < sr / 2; ++k)
        for (size_t i = 0; i < s.size(); ++i)
            s[i] += (float) (amp * 0.6 / k * std::sin (twoPi * k * hz * (double) i / sr));
    return s;
}

inline Sig noise (double sec, double sr, float amp)
{
    std::mt19937 rng (1234);
    std::uniform_real_distribution<float> d (-1.0f, 1.0f);
    Sig s ((size_t) (sec * sr));
    for (auto& x : s) x = amp * d (rng);
    return s;
}

inline Sig silence (double sec, double sr) { return Sig ((size_t) (sec * sr), 0.0f); }

/** Exponential glide between two frequencies. */
inline Sig glide (double hzFrom, double hzTo, double sec, double sr, float amp = 0.5f)
{
    Sig s ((size_t) (sec * sr));
    double phase = 0;
    for (size_t i = 0; i < s.size(); ++i)
    {
        const double t = (double) i / (double) s.size();
        phase += twoPi * hzFrom * std::pow (hzTo / hzFrom, t) / sr;
        s[i] = amp * (float) std::sin (phase);
    }
    return s;
}

inline Sig vibrato (double hz, double sec, double sr, float amp, double rateHz, double depthCents)
{
    Sig s ((size_t) (sec * sr));
    double phase = 0;
    for (size_t i = 0; i < s.size(); ++i)
    {
        const double f = hz * std::pow (2.0, depthCents / 1200.0 * std::sin (twoPi * rateHz * (double) i / sr));
        phase += twoPi * f / sr;
        s[i] = amp * (float) std::sin (phase);
    }
    return s;
}

inline Sig concat (std::initializer_list<Sig> parts)
{
    Sig out;
    for (auto& p : parts) out.insert (out.end(), p.begin(), p.end());
    return out;
}

inline Sig scaled (Sig s, float gain)
{
    for (auto& x : s) x *= gain;
    return s;
}

inline double centsOff (double a, double b) { return 1200.0 * std::log2 (a / b); }

inline double midiToHz (int midi) { return 440.0 * std::pow (2.0, (midi - 69) / 12.0); }
} // namespace synth
