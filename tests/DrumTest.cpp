#include <juce_core/juce_core.h>
#include "Synth.h"
#include "drums/Drums.h"

using v2l::DrumKind;

namespace
{
const double sr = 48000;

synth::Sig decay (synth::Sig s, double tau)
{
    for (size_t i = 0; i < s.size(); ++i) s[i] *= (float) std::exp (-(double) i / sr / tau);
    return s;
}

synth::Sig kick (float amp = 0.8f) { return decay (synth::sine (60, 0.25, sr, amp), 0.08); }

synth::Sig snare()
{
    auto n = synth::noise (0.25, sr, 0.5f), body = synth::sine (200, 0.25, sr, 0.5f);
    for (size_t i = 0; i < n.size(); ++i) n[i] = 0.5f * n[i] + body[i];
    return decay (n, 0.06);
}

synth::Sig hat()
{
    auto n = synth::noise (0.1, sr, 0.6f);
    float lp = 0;
    for (auto& x : n) { lp += 0.2f * (x - lp); x -= lp; } // high-passed
    return decay (n, 0.02);
}

std::vector<v2l::DrumHit> hits (synth::Sig s)
{
    v2l::Take t;
    t.sampleRate = sr;
    t.audio = std::move (s);
    return v2l::detectDrums (t, v2l::analyzeTake (t));
}
} // namespace

struct DrumTest : juce::UnitTest
{
    DrumTest() : juce::UnitTest ("Drums", "v2l") {}

    void runTest() override
    {
        beginTest ("kickSnareHatClassified");
        {
            auto h = hits (synth::concat ({ synth::silence (0.05, sr), kick(), synth::silence (0.15, sr), snare(), synth::silence (0.15, sr), hat(), synth::silence (0.2, sr) }));
            expectEquals ((int) h.size(), 3);
            if (h.size() == 3)
            {
                expect (h[0].kind == DrumKind::Kick, "kick " + juce::String ((int) h[0].kind));
                expect (h[1].kind == DrumKind::Snare, "snare " + juce::String ((int) h[1].kind));
                expect (h[2].kind == DrumKind::HiHat, "hat " + juce::String ((int) h[2].kind));
                expectWithinAbsoluteError ((double) h[0].sample / sr, 0.05, 0.02);
            }
        }

        beginTest ("velocityFollowsLevel");
        {
            auto h = hits (synth::concat ({ kick (0.8f), synth::silence (0.2, sr), kick (0.2f), synth::silence (0.2, sr) }));
            expect (h.size() == 2 && h[0].velocity > h[1].velocity && h[1].velocity >= 1 && h[0].velocity <= 127);
        }

        beginTest ("melodyInDrumsModeGivesHits");
        {
            auto h = hits (synth::concat ({ synth::sine (262, 0.3, sr), synth::silence (0.1, sr), synth::sine (294, 0.3, sr) }));
            expect (h.size() >= 1);
        }

        beginTest ("drumNotesShortAndMapped");
        {
            v2l::DrumMap m;
            m.snare = 40;
            auto n = v2l::drumNotes ({ { 0, DrumKind::Kick, 100 }, { 1440, DrumKind::Snare, 90 }, { 48000, DrumKind::HiHat, 80 } }, m, sr);
            expectEquals ((int) n.size(), 3);
            if (n.size() == 3)
            {
                expect (n[0].midiPitch == 36 && n[1].midiPitch == 40 && n[2].midiPitch == 42);
                expectEquals ((int) n[0].endSample, 1440, "ends at the next hit");
                expectEquals ((int) (n[2].endSample - n[2].startSample), (int) (0.06 * sr));
                expectEquals (n[1].velocity, 90);
            }
        }

        beginTest ("drumMapJson");
        {
            v2l::DrumMap m;
            m.hihat = 46;
            v2l::DrumMap back;
            expect (v2l::drumMapFromJson (v2l::drumMapToJson (m), back) && back.hihat == 46 && back.kick == 36);
            v2l::DrumMap partial;
            juce::StringArray warnings;
            expect (v2l::drumMapFromJson (R"({"kick": 35, "snare": "D1"})", partial, &warnings));
            expect (partial.kick == 35 && partial.snare == 38 && warnings.contains ("snare"));
            v2l::DrumMap broken;
            expect (! v2l::drumMapFromJson ("{nope", broken) && broken.kick == 36);
        }
    }
};

static DrumTest drumTest;
