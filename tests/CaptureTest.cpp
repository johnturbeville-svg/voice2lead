#include <juce_core/juce_core.h>
#include "CaptureBuffer.h"

struct CaptureTest : juce::UnitTest
{
    CaptureTest() : juce::UnitTest ("Capture", "v2l") {}

    void runTest() override
    {
        beginTest ("capturesAndTrims");
        {
            v2l::CaptureBuffer c;
            c.prepare (48000);
            std::vector<float> ramp (4800);
            for (size_t i = 0; i < ramp.size(); ++i) ramp[i] = (float) i;
            c.start ({});
            expect (c.isCapturing());
            expect (c.append (ramp.data(), (int) ramp.size()));
            c.stop();
            expect (! c.isCapturing());
            auto t = c.takeSnapshot (480);
            expectEquals ((int) t.audio.size(), 4320);
            expectEquals (t.audio.front(), 480.0f);
            expectEquals (t.sampleRate, 48000.0);
        }

        beginTest ("keepsHostPosition");
        {
            v2l::CaptureBuffer c;
            c.prepare (44100);
            v2l::HostPosition pos { true, 16.0, 16.0, 97.0, 3, 4 };
            c.start (pos);
            float x[4] {};
            c.append (x, 4);
            c.stop();
            auto t = c.takeSnapshot (0);
            expect (t.pos.valid);
            expectEquals (t.pos.ppqAtStart, 16.0);
            expectEquals (t.pos.bpm, 97.0);
            expectEquals (t.pos.tsNum, 3);
        }

        beginTest ("trimLongerThanTakeGivesEmpty");
        {
            v2l::CaptureBuffer c;
            c.prepare (48000);
            float x[100] {};
            c.start ({});
            c.append (x, 100);
            c.stop();
            expectEquals ((int) c.takeSnapshot (480).audio.size(), 0);
        }

        beginTest ("captureCapsAtSixtySeconds");
        {
            v2l::CaptureBuffer c;
            c.prepare (48000, 60);
            std::vector<float> block (512, 0.1f);
            c.start ({});
            bool lastOk = true;
            for (int written = 0; written < 61 * 48000; written += 512)
                lastOk = c.append (block.data(), 512);
            expect (! lastOk);
            expect (c.overflowed());
            expect (! c.isCapturing(), "capture stops when full");
            expectEquals ((int) c.takeSnapshot (0).audio.size(), 2'880'000);
        }

        beginTest ("restartClearsPreviousTake");
        {
            v2l::CaptureBuffer c;
            c.prepare (48000);
            float x[1000] {};
            c.start ({});
            c.append (x, 1000);
            c.stop();
            c.start ({});
            c.append (x, 10);
            c.stop();
            expectEquals ((int) c.takeSnapshot (0).audio.size(), 10);
            expect (! c.overflowed());
        }

        beginTest ("captureStopsOnBackwardJump");
        {
            expect (v2l::playheadJumpedBack (8.0, 0.0));
            expect (v2l::playheadJumpedBack (8.0, 7.5));
            expect (! v2l::playheadJumpedBack (8.0, 8.1));
            expect (! v2l::playheadJumpedBack (8.0, 7.9995));
        }
    }
};

static CaptureTest captureTest;
