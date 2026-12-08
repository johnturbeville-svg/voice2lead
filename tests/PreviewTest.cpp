#include <juce_core/juce_core.h>
#include "preview/PreviewSynth.h"
#include "analysis/Pitch.h"
#include "analysis/Resample.h"
#include "Synth.h"

namespace
{
const double sr = 44100;

std::vector<float> play (v2l::PreviewSynth& s, double seconds)
{
    std::vector<float> out ((size_t) (seconds * sr), 0.0f);
    for (size_t i = 0; i < out.size(); i += 512)
        s.render (out.data() + i, (int) std::min<size_t> (512, out.size() - i), sr);
    return out;
}

double medianHz (const std::vector<float>& audio, double from, double to)
{
    std::vector<double> f;
    for (auto& fr : v2l::trackPitch (v2l::toAnalysisRate (audio, sr)))
        if (fr.f0Hz > 0 && fr.timeSec >= from && fr.timeSec < to) f.push_back (fr.f0Hz);
    if (f.empty()) return 0;
    std::sort (f.begin(), f.end());
    return f[f.size() / 2];
}

float peak (const std::vector<float>& a, double from, double to)
{
    float m = 0;
    for (size_t i = (size_t) (from * sr); i < std::min (a.size(), (size_t) (to * sr)); ++i) m = std::max (m, std::abs (a[i]));
    return m;
}

juce::MidiMessageSequence note (int pitch, double on, double off)
{
    juce::MidiMessageSequence s;
    s.addEvent (juce::MidiMessage::noteOn (1, pitch, (juce::uint8) 100), on);
    s.addEvent (juce::MidiMessage::noteOff (1, pitch), off);
    s.updateMatchedPairs();
    return s;
}
} // namespace

struct PreviewTest : juce::UnitTest
{
    PreviewTest() : juce::UnitTest ("Preview", "v2l") {}

    void runTest() override
    {
        beginTest ("previewEmptyIsSilent");
        {
            v2l::PreviewSynth s;
            s.setSequence ({}, {}, -1);
            s.start();
            auto out = play (s, 0.3);
            expectEquals (peak (out, 0, 0.3), 0.0f);
            expect (! s.isPlaying(), "nothing to play: stops");
        }

        beginTest ("previewPitchMatchesNote");
        {
            v2l::PreviewSynth s;
            s.setSequence (note (69, 0.1, 0.6), {}, -1);
            s.start();
            auto out = play (s, 0.8);
            expect (peak (out, 0.0, 0.09) < 1e-4f, "silent before the note");
            expect (peak (out, 0.2, 0.5) > 0.05f, "audible during the note");
            expect (std::abs (synth::centsOff (medianHz (out, 0.2, 0.5), 440.0)) < 15.0, juce::String (medianHz (out, 0.2, 0.5)));
        }

        beginTest ("keyswitchNotesAreSilent");
        {
            v2l::PreviewSynth s;
            s.setSequence (note (13, 0.0, 0.3), { 12, 13, 14 }, 13);
            s.start();
            expect (peak (play (s, 0.4), 0, 0.4) < 1e-4f);
        }

        beginTest ("bendRaisesPitch");
        {
            v2l::PreviewSynth s;
            auto seq = note (69, 0.05, 0.6);
            seq.addEvent (juce::MidiMessage::pitchWheel (1, 16383), 0.0);
            seq.sort();
            s.setSequence (seq, {}, -1);
            s.start();
            auto out = play (s, 0.7);
            const double hz = medianHz (out, 0.2, 0.5);
            expect (std::abs (synth::centsOff (hz, 440.0) - 200.0) < 20.0, juce::String (hz));
        }

        beginTest ("stopsAtEnd");
        {
            v2l::PreviewSynth s;
            s.setSequence (note (60, 0.0, 0.3), {}, -1);
            s.start();
            auto out = play (s, 1.5);
            expect (! s.isPlaying());
            expect (peak (out, 1.0, 1.5) < 1e-4f, "silent after the release");
        }

        beginTest ("previewPlaysDrumHits");
        {
            v2l::PreviewSynth s;
            s.setDrumNotes (36, 38, 42);
            auto seq = note (36, 0.05, 0.11);
            seq.addSequence (note (42, 0.4, 0.46), 0.0);
            seq.updateMatchedPairs();
            s.setSequence (seq, {}, -1);
            s.start();
            auto out = play (s, 0.8);
            expect (peak (out, 0.05, 0.15) > 0.05f, "kick heard");
            expect (peak (out, 0.4, 0.5) > 0.02f, "hat heard");
            expect (peak (out, 0.25, 0.35) < 0.01f, "short hits");
        }

        beginTest ("stopIsImmediate");
        {
            v2l::PreviewSynth s;
            s.setSequence (note (60, 0.0, 2.0), {}, -1);
            s.start();
            play (s, 0.2);
            s.stop();
            expect (peak (play (s, 0.2), 0, 0.2) < 1e-4f);
        }
    }
};

static PreviewTest previewTest;
