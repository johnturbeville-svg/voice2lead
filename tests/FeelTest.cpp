#include "TestProfile.h"
#include <juce_core/juce_core.h>
#include "midi/Feel.h"
#include "midi/MidiExport.h"
#include <map>

using v2l::FeelGrid;

struct FeelTest : juce::UnitTest
{
    FeelTest() : juce::UnitTest ("Feel", "v2l") {}

    void runTest() override
    {
        beginTest ("feelOffIsIdentity");
        expectEquals (v2l::feelTick (251.0, 960, FeelGrid::Off, 1.0f, 1.0f), 251.0);
        expectEquals (v2l::feelTick (251.0, 960, FeelGrid::Sixteenth, 0.0f, 0.0f), 251.0);

        beginTest ("fullStrengthSnaps");
        expectEquals (v2l::feelTick (250.0, 960, FeelGrid::Sixteenth, 1.0f, 0.0f), 240.0);
        expectEquals (v2l::feelTick (370.0, 960, FeelGrid::Sixteenth, 1.0f, 0.0f), 480.0);

        beginTest ("halfStrength");
        expectEquals (v2l::feelTick (250.0, 960, FeelGrid::Sixteenth, 0.5f, 0.0f), 245.0);

        beginTest ("swingMovesOffbeats");
        expectEquals (v2l::feelTick (480.0, 960, FeelGrid::Eighth, 1.0f, 1.0f), 640.0);
        expectEquals (v2l::feelTick (960.0, 960, FeelGrid::Eighth, 1.0f, 1.0f), 960.0);
        expectEquals (v2l::feelTick (620.0, 960, FeelGrid::Eighth, 1.0f, 1.0f), 640.0); // nearest swung point
        expectEquals (v2l::feelTick (480.0, 960, FeelGrid::Eighth, 1.0f, 0.5f), 560.0);

        beginTest ("tripletGrid");
        expectEquals (v2l::feelTick (330.0, 960, FeelGrid::EighthTriplet, 1.0f, 1.0f), 320.0); // swing ignored
        expectEquals (v2l::feelTick (170.0, 960, FeelGrid::SixteenthTriplet, 1.0f, 0.0f), 160.0);

        beginTest ("namesForMenu");
        expectEquals (juce::String (v2l::feelGridName (FeelGrid::EighthTriplet)), juce::String ("1/8T"));

        beginTest ("feelNeverStacksOrOverlapsDetachedNotes");
        {
            v2l::Take take;
            take.sampleRate = 48000;
            take.pos.valid = true;
            take.pos.bpm = 120;
            auto mk = [] (double s, double len, int pitch) { return v2l::Note { 0, (int64_t) (s * 48000), (int64_t) ((s + len) * 48000), pitch, 0.9f, 100, false }; };
            auto check = [&] (const v2l::Performance& p, v2l::ExportOptions o, const char* what)
            {
                for (bool notesOnly : { false, true })
                {
                    o.notesOnly = notesOnly;
                    const juce::String tag = juce::String (what) + (notesOnly ? " (notes only)" : "");
                    auto f = v2l::buildMidi (p, take, everyArticulation(), o);
                    std::vector<std::pair<double, double>> spans; // (on, off) per sounding note, in order
                    std::map<int, double> open;
                    for (auto* e : *f.getTrack (1))
                    {
                        const auto& m = e->message;
                        if (! m.isNoteOnOrOff() || m.getNoteNumber() < 24) continue;
                        if (m.isNoteOn()) open[m.getNoteNumber()] = m.getTimeStamp();
                        else if (open.count (m.getNoteNumber())) { spans.push_back ({ open[m.getNoteNumber()], m.getTimeStamp() }); open.erase (m.getNoteNumber()); }
                    }
                    std::sort (spans.begin(), spans.end());
                    expectEquals ((int) spans.size(), (int) p.notes.size(), tag + ": every note kept");
                    for (size_t i = 0; i < spans.size(); ++i)
                    {
                        expect (spans[i].second > spans[i].first, tag + ": positive length");
                        if (i > 0) expect (spans[i].first > spans[i - 1].first, tag + ": note-ons strictly increasing");
                        if (i > 0) expect (spans[i - 1].second <= spans[i].first, tag + ": detached notes don't overlap");
                    }
                }
            };
            v2l::ExportOptions o;
            o.grid = FeelGrid::Eighth;
            o.strength = 1.0f;
            v2l::Performance run; // a sung 16th run quantised to 8ths
            run.notes = { mk (0.0, 0.12, 60), mk (0.125, 0.12, 60), mk (0.25, 0.12, 62), mk (0.375, 0.12, 64) };
            check (run, o, "16th run on an 8th grid");
            v2l::Performance detached;
            detached.notes = { mk (0.13, 0.11, 60), mk (0.26, 0.2, 62) };
            o.strength = 0.75f;
            check (detached, o, "detached notes at 75%");
        }

        beginTest ("feelKeepsLengthAndOrder");
        {
            v2l::Take take;
            take.sampleRate = 48000;
            take.pos.valid = true;
            take.pos.bpm = 120;
            v2l::Performance p;
            auto mk = [] (double s, double len, int pitch) { return v2l::Note { 0, (int64_t) (s * 48000), (int64_t) ((s + len) * 48000), pitch, 0.9f, 100, false }; };
            p.notes = { mk (0.26, 0.03, 60), mk (0.30, 0.2, 62), mk (0.52, 0.2, 62) };
            v2l::ExportOptions o;
            o.grid = FeelGrid::Eighth;
            o.strength = 1.0f;
            auto f = v2l::buildMidi (p, take, everyArticulation(), o);
            double lastOn = -1;
            std::map<int, double> onAt;
            for (auto* e : *f.getTrack (1))
            {
                const auto& m = e->message;
                if (! m.isNoteOnOrOff() || m.getNoteNumber() < 24) continue;
                if (m.isNoteOn()) { expect (m.getTimeStamp() >= lastOn, "order kept"); lastOn = m.getTimeStamp(); onAt[m.getNoteNumber()] = m.getTimeStamp(); }
                else expect (m.getTimeStamp() > onAt[m.getNoteNumber()], "positive length for " + juce::String (m.getNoteNumber()));
            }
            int ks = 0, firstOn = -1, firstKs = -1;
            for (auto* e : *f.getTrack (1))
            {
                const auto& m = e->message;
                if (m.isNoteOn() && m.getNoteNumber() < 24 && firstKs < 0) firstKs = (int) m.getTimeStamp();
                if (m.isNoteOn() && m.getNoteNumber() >= 24 && firstOn < 0) firstOn = (int) m.getTimeStamp();
                ks += m.isNoteOn() && m.getNoteNumber() < 24 ? 1 : 0;
            }
            expectEquals (firstOn, 480, "0.26 s snaps to the 8th at 480");
            expect (ks >= 1 && firstKs == firstOn - 38, "keyswitch follows the moved note");
        }
    }
};

static FeelTest feelTest;
