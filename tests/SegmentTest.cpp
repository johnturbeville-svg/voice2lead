#include <juce_core/juce_core.h>
#include "Synth.h"
#include "Analyzer.h"

namespace
{
v2l::Take makeTake (synth::Sig s, double sr)
{
    v2l::Take t;
    t.sampleRate = sr;
    t.audio = std::move (s);
    return t;
}

synth::Sig threeNotes (double sr, float amp = 0.5f)
{
    return synth::concat ({ synth::sine (synth::midiToHz (60), 0.3, sr, amp),
                            synth::sine (synth::midiToHz (62), 0.3, sr, amp),
                            synth::sine (synth::midiToHz (64), 0.3, sr, amp) });
}

double sec (int64_t samples, double sr) { return (double) samples / sr; }
} // namespace

struct SegmentTest : juce::UnitTest
{
    SegmentTest() : juce::UnitTest ("Segment", "v2l") {}

    void expectPitches (const std::vector<v2l::Note>& notes, std::vector<int> want, const juce::String& what)
    {
        expectEquals ((int) notes.size(), (int) want.size(), what + " note count");
        for (size_t i = 0; i < std::min (notes.size(), want.size()); ++i)
            expectEquals (notes[i].midiPitch, want[i], what + " pitch " + juce::String ((int) i));
    }

    void runTest() override
    {
        const double sr = 48000;

        beginTest ("threeNotes");
        {
            auto notes = v2l::analyzeTake (makeTake (threeNotes (sr), sr)).notes;
            expectPitches (notes, { 60, 62, 64 }, "threeNotes");
            if (notes.size() == 3)
                for (int i = 0; i < 3; ++i)
                {
                    expectWithinAbsoluteError (sec (notes[(size_t) i].startSample, sr), 0.3 * i, 0.02);
                    expectWithinAbsoluteError (sec (notes[(size_t) i].endSample, sr), 0.3 * (i + 1), 0.03);
                }
        }

        beginTest ("repeatedPitchSplitsOnDip");
        {
            auto s = synth::concat ({ synth::sine (220, 0.3, sr), synth::sine (220, 0.04, sr, 0.5f * 0.0316f), synth::sine (220, 0.3, sr) });
            expectPitches (v2l::analyzeTake (makeTake (s, sr)).notes, { 57, 57 }, "repeated");
        }

        beginTest ("vibratoIsOneNote");
        expectPitches (v2l::analyzeTake (makeTake (synth::vibrato (440, 1.0, sr, 0.5f, 5.5, 40), sr)).notes, { 69 }, "vibrato");

        beginTest ("glideIsNotStaircase");
        {
            auto s = synth::concat ({ synth::glide (220, 247, 0.4, sr), synth::sine (247, 0.4, sr) });
            auto notes = v2l::analyzeTake (makeTake (s, sr)).notes;
            expect (! notes.empty() && notes.size() <= 2, "glide notes " + juce::String ((int) notes.size()));
            if (! notes.empty()) expectEquals (notes.back().midiPitch, 59);
        }

        beginTest ("silenceMakesNoNotes");
        expectEquals ((int) v2l::analyzeTake (makeTake (synth::silence (1.0, sr), sr)).notes.size(), 0);

        beginTest ("noiseMakesNoNotes");
        {
            auto s = synth::concat ({ synth::noise (0.2, sr, 0.0316f), synth::sine (synth::midiToHz (60), 0.3, sr) });
            auto notes = v2l::analyzeTake (makeTake (s, sr)).notes;
            expectPitches (notes, { 60 }, "noise");
            if (notes.size() == 1) expect (sec (notes[0].startSample, sr) >= 0.18, "start " + juce::String (sec (notes[0].startSample, sr)));
        }

        beginTest ("quietTakeStillDetected");
        expectPitches (v2l::analyzeTake (makeTake (threeNotes (sr, 0.01f), sr)).notes, { 60, 62, 64 }, "quiet");

        beginTest ("sameNotesAcrossRates");
        {
            auto ref = v2l::analyzeTake (makeTake (threeNotes (sr), sr)).notes;
            for (double rate : { 44100.0, 96000.0, 192000.0 })
            {
                auto notes = v2l::analyzeTake (makeTake (threeNotes (rate), rate)).notes;
                expectPitches (notes, { 60, 62, 64 }, juce::String (rate));
                for (size_t i = 0; i < std::min (notes.size(), ref.size()); ++i)
                    expectWithinAbsoluteError (sec (notes[i].startSample, rate), sec (ref[i].startSample, sr), 0.02);
            }
        }

        beginTest ("noteRunningToEndIsClosed");
        {
            auto t = makeTake (synth::sine (220, 0.3, sr), sr);
            auto notes = v2l::analyzeTake (t).notes;
            expectEquals ((int) notes.size(), 1);
            if (notes.size() == 1) expect (std::abs (notes[0].endSample - (int64_t) t.audio.size()) <= 480, "end " + juce::String (notes[0].endSample));
        }

        beginTest ("sensitivityChangesSplitting");
        {
            auto s = synth::concat ({ synth::sine (220, 0.3, sr), synth::sine (220, 0.04, sr, 0.5f * 0.398f), synth::sine (220, 0.3, sr) });
            auto t = makeTake (s, sr);
            auto r = v2l::analyzeTake (t);
            expectEquals ((int) v2l::resegment (r, t, 0.0f).size(), 1, "sensitivity 0");
            expectEquals ((int) v2l::resegment (r, t, 1.0f).size(), 2, "sensitivity 1");
        }

        beginTest ("velocityFollowsLoudness");
        {
            auto s = synth::concat ({ synth::sine (synth::midiToHz (60), 0.3, sr, 0.5f), synth::silence (0.1, sr),
                                      synth::sine (synth::midiToHz (60), 0.3, sr, 0.5f * 0.251f) });
            auto notes = v2l::analyzeTake (makeTake (s, sr)).notes;
            expectEquals ((int) notes.size(), 2);
            if (notes.size() == 2)
            {
                expect (notes[0].velocity > notes[1].velocity, juce::String (notes[0].velocity) + " vs " + juce::String (notes[1].velocity));
                for (auto& n : notes) expect (n.velocity >= 30 && n.velocity <= 127);
            }
        }
    }
};

static SegmentTest segmentTest;
