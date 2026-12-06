#include <juce_core/juce_core.h>
#include "V2LTypes.h"

struct SmokeTest : juce::UnitTest
{
    SmokeTest() : juce::UnitTest ("Smoke", "v2l") {}

    void runTest() override
    {
        beginTest ("default take is 48 kHz");
        expectEquals (v2l::Take{}.sampleRate, 48000.0);
    }
};

static SmokeTest smokeTest;
