#include <juce_core/juce_core.h>
#include "Synth.h"
#include "Analyzer.h"
#include "mapping/Snap.h"

using v2l::SnapType;

struct SnapTest : juce::UnitTest
{
    SnapTest() : juce::UnitTest ("Snap", "v2l") {}

    void runTest() override
    {
        beginTest ("offLeavesNotes");
        {
            std::vector<v2l::Note> notes { { 0, 0, 100, 61, 1, 100, false } };
            notes[0].centsOff = 40;
            v2l::snapNotes (notes, 0, SnapType::Off);
            expectEquals (notes[0].midiPitch, 61);
        }

        beginTest ("majorScale");
        expectEquals (v2l::snapPitch (61.3f, 0, SnapType::Major), 62);
        expectEquals (v2l::snapPitch (60.7f, 0, SnapType::Major), 60);
        expectEquals (v2l::snapPitch (66.0f, 0, SnapType::Major), 67); // exact tie F#: goes up
        expectEquals (v2l::snapPitch (64.0f, 0, SnapType::Major), 64);

        beginTest ("minorPentatonicInA");
        expectEquals (v2l::snapPitch (64.0f, 9, SnapType::MinorPentatonic), 64);
        expectEquals (v2l::snapPitch (65.2f, 9, SnapType::MinorPentatonic), 64);
        expectEquals (v2l::snapPitch (65.8f, 9, SnapType::MinorPentatonic), 67);

        beginTest ("chordArpeggio");
        expectEquals (v2l::snapPitch (62.2f, 0, SnapType::ChordMaj7), 64);
        expectEquals (v2l::snapPitch (61.8f, 0, SnapType::ChordMaj7), 60);
        expectEquals (v2l::snapPitch (69.3f, 0, SnapType::ChordMaj7), 71);
        expectEquals (v2l::snapPitch (40.0f, 7, SnapType::ChordSus4), 38); // G sus4 = G C D: E2 (40) -> D2 (38)

        beginTest ("snapNotesUsesSungPitch");
        {
            std::vector<v2l::Note> notes { { 0, 0, 100, 61, 1, 100, false }, { 1, 100, 200, 61, 1, 100, false } };
            notes[0].centsOff = 30;  // sung 61.3 -> D
            notes[1].centsOff = -30; // sung 60.7 -> C
            v2l::snapNotes (notes, 0, SnapType::Major);
            expectEquals (notes[0].midiPitch, 62);
            expectEquals (notes[1].midiPitch, 60);
        }

        beginTest ("everyTypeHasRootAndSortedIntervals");
        for (int i = 1; i < (int) SnapType::Count; ++i)
        {
            const auto iv = v2l::snapIntervals ((SnapType) i);
            expect (! iv.empty() && iv.front() == 0, v2l::snapTypeName ((SnapType) i));
            expect (std::is_sorted (iv.begin(), iv.end()) && iv.back() < 12);
            expect (juce::String (v2l::snapTypeName ((SnapType) i)).isNotEmpty());
        }
        expect (v2l::snapIntervals (SnapType::Off).empty());
        expect (v2l::snapIntervals (SnapType::Major) == std::vector<int> { 0, 2, 4, 5, 7, 9, 11 });
        expect (v2l::snapIntervals (SnapType::Chord9) == std::vector<int> { 0, 2, 4, 7, 10 });
        expect (v2l::snapIntervals (SnapType::ChordM7b5) == std::vector<int> { 0, 3, 6, 10 });

        beginTest ("centsOffRecorded");
        {
            v2l::Take t;
            t.sampleRate = 48000;
            t.audio = synth::sine (440.0 * std::pow (2.0, 30.0 / 1200.0), 0.6, 48000);
            auto notes = v2l::analyzeTake (t).notes;
            expectEquals ((int) notes.size(), 1);
            if (notes.size() == 1)
            {
                expectEquals (notes[0].midiPitch, 69);
                expectWithinAbsoluteError (notes[0].centsOff, 30.0f, 10.0f);
            }
        }
    }
};

static SnapTest snapTest;
