#include "TestProfile.h"
#include <juce_core/juce_core.h>
#include "Synth.h"
#include "Analyzer.h"
#include "mapping/Mapper.h"
#include <algorithm>

namespace
{
const double sr = 48000;

v2l::Performance perform (synth::Sig s)
{
    v2l::Take t;
    t.sampleRate = sr;
    t.audio = std::move (s);
    auto r = v2l::analyzeTake (t);
    return v2l::mapPerformance (r.notes, r.frames, t, everyArticulation());
}

double cents (double c) { return std::pow (2.0, c / 1200.0); }

/** The controller value in effect at a time (the curve holds its last point). */
int valueAt (const std::vector<v2l::CurvePoint>& c, double sec)
{
    int v = -1;
    for (auto& p : c)
        if (p.sample <= sec * sr) v = p.value;
    return v;
}
} // namespace

struct CurveTest : juce::UnitTest
{
    CurveTest() : juce::UnitTest ("Curves", "v2l") {}

    void runTest() override
    {
        const double a4 = 440.0;

        beginTest ("borrowCurveSwapsOnlyTheSpan");
        {
            std::vector<v2l::CurvePoint> target { { 0, 100 }, { 100, 100 }, { 200, 100 }, { 300, 90 } };
            const std::vector<v2l::CurvePoint> source { { 0, 30 }, { 150, 40 }, { 400, 50 } }; // recorded 50 samples later
            v2l::borrowCurve (target, 100, 250, source, 50, 64);
            // before 100: target; 100: source at 50 (30); 200: source 150 → 40; 250: back to the target (100); 300: target
            const std::vector<std::pair<int64_t, int>> want { { 0, 100 }, { 100, 30 }, { 200, 40 }, { 250, 100 }, { 300, 90 } };
            expectEquals ((int) target.size(), (int) want.size());
            for (size_t i = 0; i < std::min (target.size(), want.size()); ++i)
                expect (target[i].sample == want[i].first && target[i].value == want[i].second,
                        juce::String (target[i].sample) + ":" + juce::String (target[i].value));

            std::vector<v2l::CurvePoint> bend;
            v2l::borrowCurve (bend, 0, 10, {}, 0, 0); // nothing to borrow: centred
            expect (! bend.empty() && bend.front().value == 0);
        }

        beginTest ("dynamicsInRangeAndThinned");
        {
            auto p = perform (synth::concat ({ synth::sine (a4, 0.4, sr, 0.5f), synth::sine (a4, 0.4, sr, 0.1f) }));
            expect (! p.dynamics.empty());
            for (size_t i = 0; i < p.dynamics.size(); ++i)
            {
                expect (p.dynamics[i].value >= 20 && p.dynamics[i].value <= 127);
                if (i > 0)
                {
                    expect (p.dynamics[i].sample - p.dynamics[i - 1].sample >= (int64_t) (0.015 * sr) - 1, "spacing");
                    expect (std::abs (p.dynamics[i].value - p.dynamics[i - 1].value) >= 2, "change");
                }
            }
        }

        beginTest ("dynamicsFollowLoudness");
        {
            auto p = perform (synth::concat ({ synth::sine (a4, 0.4, sr, 0.5f), synth::silence (0.1, sr), synth::sine (a4, 0.4, sr, 0.125f) }));
            const int loud = valueAt (p.dynamics, 0.3), quiet = valueAt (p.dynamics, 0.8);
            expect (loud > quiet && quiet > 0, juce::String (loud) + " vs " + juce::String (quiet));
        }

        beginTest ("scoopMakesNegativeBendThenZero");
        {
            auto p = perform (synth::concat ({ synth::glide (a4 * cents (-70), a4, 0.1, sr), synth::sine (a4, 0.5, sr) }));
            expect (p.notes.size() == 1 && p.notes[0].articulation == v2l::Articulation::NonVibrato, "plain note");
            expect (! p.bend.empty());
            if (! p.bend.empty())
            {
                expect (p.bend.front().value < -1500, "first bend " + juce::String (p.bend.front().value));
                expectEquals (p.bend.back().value, 0);
            }
        }

        beginTest ("vibratoNoteHasNoBend");
        {
            auto p = perform (synth::vibrato (a4, 1.0, sr, 0.5f, 5.5, 40));
            for (auto& b : p.bend) expectEquals (b.value, 0);
        }

        beginTest ("bendNeverExceedsRange");
        {
            auto p = perform (synth::concat ({ synth::glide (a4 * cents (-400), a4, 0.1, sr), synth::sine (a4, 0.5, sr) }));
            for (auto& b : p.bend) expect (b.value >= -8192 && b.value <= 8191);
            if (p.notes.size() == 1) expect (p.notes[0].articulation == v2l::Articulation::Rip, v2l::articulationName (p.notes[0].articulation));
        }

        beginTest ("fallBendRules");
        {
            const auto prof = everyArticulation();
            std::vector<v2l::PitchFrame> frames;
            for (int i = 0; i < 100; ++i) // 1 s at A4, dropping 150 cents over the last 150 ms
            {
                const double t = i * 0.01;
                const double c = t > 0.85 ? -150.0 * (t - 0.85) / 0.15 : 0.0;
                frames.push_back ({ t, (float) (440.0 * std::pow (2.0, c / 1200.0)), 0.9f, -10.0f });
            }
            v2l::Note n { 0, 0, (int64_t) sr, 69, 0.9f, 100, false };
            v2l::Gesture g;
            g.fallCents = -150;
            g.vibrato = true;
            n.articulation = v2l::Articulation::Vibrato;
            auto b = v2l::bendCurve ({ n }, { g }, frames, sr, prof);
            expect (! b.empty() && std::any_of (b.begin(), b.end(), [] (auto& p) { return p.value < -2000; }), "vibrato note keeps its fall bend");

            g.fallCents = -300; // beyond the bend range on a note that isn't a Fall: no clipped bend
            n.articulation = v2l::Articulation::Rip;
            expect (v2l::bendCurve ({ n }, { g }, frames, sr, prof).empty(), "no clipped fall bend");
        }

        beginTest ("mapPerformanceCopiesSlur");
        {
            auto p = perform (synth::concat ({ synth::sine (synth::midiToHz (60), 0.3, sr), synth::sine (synth::midiToHz (62), 0.3, sr) }));
            expect (p.notes.size() == 2 && p.notes[1].slurredIn && ! p.notes[0].slurredIn);
        }

        beginTest ("mapPerformanceAssignsArticulations");
        {
            auto p = perform (synth::vibrato (a4, 1.0, sr, 0.5f, 5.5, 40));
            expect (p.notes.size() == 1 && p.notes[0].articulation == v2l::Articulation::Vibrato);
            expectEquals ((int) p.gestures.size(), (int) p.notes.size());
        }

        beginTest ("sungTrillComesOutEven");
        {
            // A ragged A3-B3 trill (as sung), then a held A3.
            using synth::sine, synth::midiToHz;
            const double a = midiToHz (57), b = midiToHz (59);
            v2l::Take t;
            t.sampleRate = sr;
            t.audio = synth::concat ({ sine (a, 0.09, sr), sine (b, 0.12, sr), sine (a, 0.08, sr), sine (b, 0.11, sr),
                                       sine (a, 0.10, sr), sine (b, 0.09, sr), sine (a, 0.9, sr) });
            const auto r = v2l::analyzeTake (t);

            // John's slots have no Sax Trill: the trill is written out, every note the same length.
            const auto john = v2l::mapPerformance (r.notes, r.frames, t, v2l::soloTenorDefault());
            expectEquals ((int) john.notes.size(), 7);
            int maxLen = 0, minLen = 1 << 30;
            for (size_t i = 0; i + 1 < john.notes.size(); ++i)
            {
                maxLen = std::max (maxLen, (int) (john.notes[i].endSample - john.notes[i].startSample));
                minLen = std::min (minLen, (int) (john.notes[i].endSample - john.notes[i].startSample));
            }
            expect (maxLen - minLen <= 1, "trill notes are even: " + juce::String (minLen) + ".." + juce::String (maxLen));

            // With a Sax Trill Whole keyswitch: one trill note, then the held note.
            const auto withTrill = v2l::mapPerformance (r.notes, r.frames, t, everyArticulation());
            expectEquals ((int) withTrill.notes.size(), 2);
            expect (withTrill.notes[0].articulation == v2l::Articulation::TrillWhole && withTrill.notes[0].midiPitch == 57);
            expectEquals ((int) withTrill.gestures.size(), 2);
        }
    }
};

static CurveTest curveTest;
