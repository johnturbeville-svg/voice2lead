#include <juce_core/juce_core.h>
#include "Synth.h"
#include "analysis/Onsets.h"
#include "analysis/Pitch.h"

struct OnsetTest : juce::UnitTest
{
    OnsetTest() : juce::UnitTest ("Onsets", "v2l") {}

    void runTest() override
    {
        const double sr = 16000;

        beginTest ("twoBurstsSamePitch");
        {
            auto sig = synth::concat ({ synth::sine (220, 0.3, sr), synth::sine (220, 0.04, sr, 0.5f * 0.0316f), synth::sine (220, 0.3, sr) });
            auto on = v2l::detectOnsets (v2l::trackPitch (sig));
            expectEquals ((int) on.size(), 2);
            if (on.size() == 2)
            {
                expectWithinAbsoluteError (on[0], 0.0, 0.02);
                expectWithinAbsoluteError (on[1], 0.34, 0.02);
            }
        }

        beginTest ("steadyToneOneOnset");
        expectEquals ((int) v2l::detectOnsets (v2l::trackPitch (synth::sine (220, 1.0, sr))).size(), 1);

        beginTest ("vibratoNoExtraOnsets");
        expectEquals ((int) v2l::detectOnsets (v2l::trackPitch (synth::vibrato (440, 1.0, sr, 0.5f, 5.5, 40))).size(), 1);
    }
};

static OnsetTest onsetTest;
