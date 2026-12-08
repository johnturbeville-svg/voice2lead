#include <juce_core/juce_core.h>
#include "Synth.h"
#include "Analyzer.h"
#include "analysis/Gestures.h"

namespace
{
const double sr = 48000;

struct Result { std::vector<v2l::Note> notes; std::vector<v2l::Gesture> g; };

Result run (synth::Sig s)
{
    v2l::Take t;
    t.sampleRate = sr;
    t.audio = std::move (s);
    auto r = v2l::analyzeTake (t);
    return { r.notes, v2l::analyzeGestures (r.notes, r.frames, sr) };
}

double cents (double c) { return std::pow (2.0, c / 1200.0); }
} // namespace

struct GestureTest : juce::UnitTest
{
    GestureTest() : juce::UnitTest ("Gestures", "v2l") {}

    void runTest() override
    {
        const double a4 = 440.0;

        beginTest ("vibratoDetected");
        {
            auto r = run (synth::vibrato (a4, 1.0, sr, 0.5f, 5.5, 40));
            expectEquals ((int) r.g.size(), 1);
            if (r.g.size() == 1)
            {
                expect (r.g[0].vibrato);
                expect (r.g[0].vibratoRateHz > 4.5f && r.g[0].vibratoRateHz < 6.5f, "rate " + juce::String (r.g[0].vibratoRateHz));
                expect (r.g[0].vibratoDepthCents > 25.0f && r.g[0].vibratoDepthCents < 60.0f, "depth " + juce::String (r.g[0].vibratoDepthCents));
            }
        }

        beginTest ("swellDetected"); // fp<: loud attack, drops ~16 dB, builds back up
        {
            auto tone = synth::sine (a4, 1.6, sr, 1.0f);
            for (size_t i = 0; i < tone.size(); ++i)
            {
                const double t = (double) i / sr;
                const double amp = t < 0.1 ? 0.5 : t < 0.3 ? 0.5 + (0.08 - 0.5) * (t - 0.1) / 0.2 : 0.08 + (0.5 - 0.08) * (t - 0.3) / 1.3;
                tone[i] *= (float) amp;
            }
            auto r = run (synth::concat ({ synth::silence (0.5, sr), tone, synth::silence (0.5, sr) }));
            expectEquals ((int) r.g.size(), 1);
            if (r.g.size() == 1) expect (r.g[0].swell);
            auto flat = run (synth::sine (a4, 1.6, sr, 0.5f));
            if (flat.g.size() == 1) expect (! flat.g[0].swell, "steady tone is not a swell");
        }

        beginTest ("plainToneNoVibrato");
        {
            auto r = run (synth::sine (a4, 1.0, sr));
            expect (r.g.size() == 1 && ! r.g[0].vibrato);
        }

        beginTest ("scoopDetected");
        {
            auto r = run (synth::concat ({ synth::glide (a4 * cents (-150), a4, 0.1, sr), synth::sine (a4, 0.5, sr) }));
            expectEquals ((int) r.g.size(), 1);
            if (r.g.size() == 1) expect (r.g[0].scoopCents >= -190.0f && r.g[0].scoopCents <= -100.0f, "scoop " + juce::String (r.g[0].scoopCents));
        }

        beginTest ("fallDetected");
        {
            auto r = run (synth::concat ({ synth::sine (a4, 0.5, sr), synth::glide (a4, a4 * cents (-300), 0.15, sr) }));
            expectEquals ((int) r.g.size(), 1);
            if (r.g.size() == 1) expect (r.g[0].fallCents <= -200.0f, "fall " + juce::String (r.g[0].fallCents));
        }

        beginTest ("accentDetected");
        {
            auto loud = run (synth::concat ({ synth::sine (a4, 0.04, sr, 0.47f), synth::sine (a4, 0.5, sr, 0.15f) }));
            expect (loud.g.size() == 1 && loud.g[0].accent, "accent");
            auto flat = run (synth::sine (a4, 0.54, sr, 0.15f));
            expect (flat.g.size() == 1 && ! flat.g[0].accent, "no accent");
        }

        beginTest ("legatoRunKeepsEveryNote");
        {
            // C D E F G A, 100 ms each, joined by 30 ms glides (how a real voice moves between notes)
            const int pitches[] = { 60, 62, 64, 65, 67, 69 };
            synth::Sig s;
            for (int i = 0; i < 6; ++i)
            {
                const double hz = synth::midiToHz (pitches[i]);
                auto part = synth::sine (hz, 0.1, sr);
                s.insert (s.end(), part.begin(), part.end());
                if (i < 5)
                {
                    auto g = synth::glide (hz, synth::midiToHz (pitches[i + 1]), 0.03, sr);
                    s.insert (s.end(), g.begin(), g.end());
                }
            }
            auto r = run (s);
            expectEquals ((int) r.notes.size(), 6);
            for (size_t i = 0; i < std::min<size_t> (6, r.notes.size()); ++i) expectEquals (r.notes[i].midiPitch, pitches[i]);
        }

        beginTest ("slurredGlideIsNotAScoop");
        {
            const double c4 = synth::midiToHz (60), e4 = synth::midiToHz (64);
            for (double glideSec : { 0.04, 0.08, 0.12 })
            {
                auto r = run (synth::concat ({ synth::sine (c4, 0.4, sr), synth::glide (c4, e4, glideSec, sr), synth::sine (e4, 0.4, sr) }));
                expectEquals ((int) r.notes.size(), 2);
                if (r.g.size() == 2)
                {
                    expect (r.g[1].slurredIn, "slurred");
                    expectEquals (r.g[1].scoopCents, 0.0f, "no scoop for a slur, glide " + juce::String (glideSec));
                }
            }
        }

        beginTest ("slurVsTongued");
        {
            const double c4 = synth::midiToHz (60), d4 = synth::midiToHz (62);
            auto slur = run (synth::concat ({ synth::sine (c4, 0.3, sr), synth::sine (d4, 0.3, sr) }));
            expect (slur.g.size() == 2 && slur.g[1].slurredIn, "slurred");
            auto tongued = run (synth::concat ({ synth::sine (c4, 0.3, sr), synth::silence (0.06, sr), synth::sine (d4, 0.3, sr) }));
            expect (tongued.g.size() == 2 && ! tongued.g[1].slurredIn, "tongued");
        }
    }
};

static GestureTest gestureTest;
