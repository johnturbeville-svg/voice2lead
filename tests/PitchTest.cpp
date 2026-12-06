#include <juce_core/juce_core.h>
#include "Synth.h"
#include "analysis/Pitch.h"
#include "analysis/Resample.h"
#include <algorithm>

namespace
{
struct Summary { double medianHz = 0; double voicedFraction = 0; };

Summary summarise (const std::vector<v2l::PitchFrame>& frames)
{
    std::vector<double> f;
    for (auto& fr : frames)
        if (fr.f0Hz > 0) f.push_back (fr.f0Hz);
    Summary s;
    if (! frames.empty()) s.voicedFraction = (double) f.size() / (double) frames.size();
    if (! f.empty())
    {
        std::nth_element (f.begin(), f.begin() + (long) f.size() / 2, f.end());
        s.medianHz = f[f.size() / 2];
    }
    return s;
}
} // namespace

struct PitchTest : juce::UnitTest
{
    PitchTest() : juce::UnitTest ("Pitch", "v2l") {}

    void runTest() override
    {
        beginTest ("sinesWithinTenCents");
        for (double hz : { 110.0, 220.0, 440.0, 880.0 })
        {
            auto s = summarise (v2l::trackPitch (synth::sine (hz, 0.5, 16000)));
            expect (std::abs (synth::centsOff (s.medianHz, hz)) < 10.0, "median " + juce::String (s.medianHz) + " for " + juce::String (hz));
            expect (s.voicedFraction > 0.9, "voiced " + juce::String (s.voicedFraction) + " for " + juce::String (hz));
        }

        beginTest ("sawtoothFundamental");
        {
            auto s = summarise (v2l::trackPitch (synth::saw (110.0, 0.5, 16000)));
            expect (std::abs (synth::centsOff (s.medianHz, 110.0)) < 10.0, "median " + juce::String (s.medianHz));
        }

        beginTest ("breathyVoiceNoSubharmonic");
        {
            // 220 Hz voice with white noise at about 7 dB SNR: the fallback must not pick 2T or 3T.
            auto sig = synth::sine (220.0, 1.0, 16000, 0.5f);
            auto nz = synth::noise (1.0, 16000, 0.38f);
            for (size_t i = 0; i < sig.size(); ++i) sig[i] += nz[i];
            for (auto& fr : v2l::trackPitch (sig))
                if (fr.f0Hz > 0) expect (fr.f0Hz > 150.0f, "subharmonic " + juce::String (fr.f0Hz) + " Hz at " + juce::String (fr.timeSec));
        }

        beginTest ("noiseIsUnvoiced");
        {
            auto s = summarise (v2l::trackPitch (synth::noise (0.5, 16000, 0.3f)));
            expect (s.voicedFraction < 0.1, "voiced " + juce::String (s.voicedFraction));
        }

        beginTest ("resampleKeepsPitch");
        for (double rate : { 48000.0, 192000.0, 44100.0 })
        {
            auto in = synth::sine (440.0, 0.5, rate);
            auto out = v2l::toAnalysisRate (in, rate);
            const double expectedLen = (double) in.size() * 16000.0 / rate;
            expect (std::abs ((double) out.size() - expectedLen) <= 2.0, "len " + juce::String ((int) out.size()) + " at " + juce::String (rate));
            auto s = summarise (v2l::trackPitch (out));
            expect (std::abs (synth::centsOff (s.medianHz, 440.0)) < 10.0, "median " + juce::String (s.medianHz) + " at " + juce::String (rate));
        }

        beginTest ("frameTimes");
        {
            v2l::PitchParams p;
            auto frames = v2l::trackPitch (synth::sine (220.0, 0.3, 16000), p);
            expectEquals ((int) frames.size(), (4800 + p.hop - 1) / p.hop);
            for (size_t i = 0; i < frames.size(); ++i)
                expectWithinAbsoluteError (frames[i].timeSec, (double) i * p.hop / p.rate, 1e-9);
        }
    }
};

static PitchTest pitchTest;
