#include <juce_core/juce_core.h>
#include "Synth.h"
#include "StoredTake.h"
#include "analysis/Pitch.h"
#include "analysis/Resample.h"

struct StoreTest : juce::UnitTest
{
    StoreTest() : juce::UnitTest ("Store", "v2l") {}

    void runTest() override
    {
        beginTest ("storeTakeResamplesAndTruncates");
        {
            auto t = v2l::storeTake (synth::sine (440, 40.0, 48000), 48000, 30.0);
            expectEquals (t.sampleRate, 44100.0);
            expectEquals ((int) t.audio.size(), 44100 * 30);
        }

        beginTest ("quantisedTo16Bit");
        {
            auto t = v2l::storeTake (synth::sine (440, 0.2, 48000, 0.7f), 48000, 30.0);
            bool onGrid = true;
            for (float x : t.audio)
            {
                const double v = (double) x * 32767.0;
                onGrid = onGrid && std::abs (v - std::round (v)) < 1e-3;
            }
            expect (onGrid);
        }

        beginTest ("passThroughAt44k");
        {
            auto in = synth::sine (440, 0.5, 44100);
            auto t = v2l::storeTake (in, 44100, 30.0);
            expectEquals ((int) t.audio.size(), (int) in.size());
            std::vector<double> f;
            for (auto& fr : v2l::trackPitch (v2l::toAnalysisRate (t.audio, 44100)))
                if (fr.f0Hz > 0) f.push_back (fr.f0Hz);
            std::sort (f.begin(), f.end());
            expect (! f.empty() && std::abs (synth::centsOff (f[f.size() / 2], 440)) < 10);
        }

        beginTest ("clipsOverRange");
        {
            auto t = v2l::storeTake ({ 1.5f, -2.0f, 0.5f }, 44100, 30.0);
            expectEquals (t.audio[0], 1.0f);
            expectEquals (t.audio[1], -1.0f);
        }

        beginTest ("keepsHostPosition");
        {
            v2l::HostPosition pos;
            pos.valid = true;
            pos.bpm = 97;
            expect (v2l::storeTake ({ 0.1f }, 48000, 30.0, pos).pos.bpm == 97.0);
        }
    }
};

static StoreTest storeTest;
