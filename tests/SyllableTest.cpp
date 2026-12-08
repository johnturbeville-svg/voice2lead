#include "TestProfile.h"
#include <juce_core/juce_core.h>
#include "Synth.h"
#include "Analyzer.h"
#include "mapping/Mapper.h"

using v2l::Onset;

namespace
{
const double sr = 48000;

struct Out { std::vector<v2l::Note> notes; std::vector<v2l::Gesture> g; v2l::Performance perf; };

Out run (synth::Sig s)
{
    v2l::Take t;
    t.sampleRate = sr;
    t.audio = std::move (s);
    auto r = v2l::analyzeTake (t);
    auto perf = v2l::mapPerformance (r.notes, r.frames, t, everyArticulation(), r.envelope);
    return { r.notes, perf.gestures, perf };
}

synth::Sig fadeIn (synth::Sig s, double sec)
{
    for (size_t i = 0; i < s.size() && i < (size_t) (sec * sr); ++i) s[i] *= (float) (i / (sec * sr));
    return s;
}

synth::Sig lowNoise (double sec, float amp) // "d"-like burst: dark noise
{
    auto n = synth::noise (sec, sr, amp);
    float y = 0;
    for (auto& x : n) { y += 0.04f * (x - y); x = y * 4.0f; }
    return n;
}

synth::Sig am (double hz, double sec, double modHz, double depth)
{
    auto s = synth::sine (hz, sec, sr, 0.5f);
    for (size_t i = 0; i < s.size(); ++i)
        s[i] *= (float) ((1.0 + depth * std::sin (synth::twoPi * modHz * (double) i / sr)) / (1.0 + depth));
    return s;
}
} // namespace

struct SyllableTest : juce::UnitTest
{
    SyllableTest() : juce::UnitTest ("Syllables", "v2l") {}

    void onsetIs (const Out& o, size_t i, Onset want, const char* what)
    {
        expect (o.g.size() > i && o.g[i].onset == want, juce::String (what) + ": onset " + juce::String (o.g.size() > i ? (int) o.g[i].onset : -1));
    }

    void runTest() override
    {
        const double a3 = 220.0;

        beginTest ("hardConsonantDetected");
        {
            auto o = run (synth::concat ({ synth::silence (0.1, sr), synth::noise (0.015, sr, 0.3f), synth::sine (a3, 0.4, sr) }));
            onsetIs (o, 0, Onset::Hard, "t");
            expect (o.g.size() == 1 && o.g[0].accent, "a hard start is an accent");
        }

        beginTest ("softConsonantDetected");
        {
            auto o = run (synth::concat ({ synth::silence (0.1, sr), lowNoise (0.01, 0.3f), synth::sine (a3, 0.4, sr) }));
            onsetIs (o, 0, Onset::Soft, "d");
        }

        beginTest ("abruptStartIsSoft");
        onsetIs (run (synth::concat ({ synth::silence (0.1, sr), synth::sine (a3, 0.4, sr) })), 0, Onset::Soft, "plain");

        beginTest ("vowelStartDetected");
        onsetIs (run (synth::concat ({ synth::silence (0.1, sr), fadeIn (synth::sine (a3, 0.5, sr), 0.1) })), 0, Onset::Vowel, "oo");

        beginTest ("vowelAfterHardIsSlurOnlyThere");
        {
            auto o = run (synth::concat ({ synth::silence (0.1, sr), synth::noise (0.015, sr, 0.3f), synth::sine (a3, 0.3, sr),
                                           synth::silence (0.08, sr), fadeIn (synth::sine (synth::midiToHz (60), 0.4, sr), 0.1) }));
            expectEquals ((int) o.notes.size(), 2);
            onsetIs (o, 0, Onset::Hard, "first");
            onsetIs (o, 1, Onset::Vowel, "second");
            if (o.perf.notes.size() == 2)
            {
                expect (! o.perf.notes[0].slurredIn);
                expect (o.perf.notes[1].slurredIn, "a vowel start after a short gap is a slur");
            }
        }

        beginTest ("growlDetected");
        {
            auto o = run (am (a3, 0.8, 30.0, 0.6));
            expect (o.g.size() == 1 && o.g[0].growl, "30 Hz flutter is a growl");
            expect (o.perf.notes.size() == 1 && o.perf.notes[0].articulation == v2l::Articulation::Growl);
        }

        beginTest ("vibratoIsNotGrowl");
        {
            auto o = run (synth::vibrato (a3, 0.8, sr, 0.5f, 5.5, 40));
            expect (o.g.size() == 1 && ! o.g[0].growl);
        }

        beginTest ("plainToneNoGrowl");
        {
            auto o = run (synth::sine (110.0, 0.8, sr)); // low voice: rectifier ripple must not look like growl
            expect (o.g.size() == 1 && ! o.g[0].growl);
        }

        beginTest ("growlHasKeyswitch");
        {
            const auto p = everyArticulation();
            expectEquals (p.keyswitch[(size_t) v2l::Articulation::Growl], 21);
            expectEquals (juce::String (v2l::articulationTag (v2l::Articulation::Growl)), juce::String ("growl"));
            expect (v2l::profileToJson (p).contains ("\"Growl\""));
        }
    }
};

static SyllableTest syllableTest;
