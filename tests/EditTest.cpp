#include <juce_core/juce_core.h>
#include "edit/NoteEdits.h"
#include "edit/NoteHistory.h"

using v2l::Articulation;

namespace
{
v2l::Note mk (int64_t start, int64_t end, int pitch, Articulation a = Articulation::NonVibrato, int vel = 100)
{
    v2l::Note n { 0, start, end, pitch, 0.9f, vel, false };
    n.articulation = a;
    return n;
}

v2l::Notes three() { return { mk (0, 1000, 60), mk (1000, 3000, 62, Articulation::Vibrato), mk (4000, 5000, 64) }; }
} // namespace

struct EditTest : juce::UnitTest
{
    EditTest() : juce::UnitTest ("Edit", "v2l") {}

    void expectIds (const v2l::Notes& n)
    {
        for (size_t i = 0; i < n.size(); ++i)
        {
            expectEquals (n[i].id, (int) i, "ids renumbered");
            if (i > 0) expect (n[i - 1].startSample <= n[i].startSample, "sorted");
        }
    }

    void runTest() override
    {
        beginTest ("transposeSelected");
        {
            auto n = v2l::transpose (three(), { 0, 2 }, 2);
            expectEquals (n[0].midiPitch, 62);
            expectEquals (n[1].midiPitch, 62);
            expectEquals (n[2].midiPitch, 66);
            expectIds (n);
        }

        beginTest ("transposeClamps");
        {
            v2l::Notes n { mk (0, 10, 126), mk (10, 20, 2) };
            n = v2l::transpose (n, { 0, 1 }, 5);
            expectEquals (n[0].midiPitch, 127);
            n = v2l::transpose (n, { 1 }, -20);
            expectEquals (n[1].midiPitch, 0);
        }

        beginTest ("removeAndRenumber");
        {
            auto n = v2l::removeNotes (three(), { 1 });
            expectEquals ((int) n.size(), 2);
            expectEquals (n[1].midiPitch, 64);
            expectIds (n);
        }

        beginTest ("splitInMiddle");
        {
            auto n = v2l::splitAt (three(), 1, 2000, 100);
            expectEquals ((int) n.size(), 4);
            expect (n[1].startSample == 1000 && n[1].endSample == 2000);
            expect (n[2].startSample == 2000 && n[2].endSample == 3000);
            expect (n[1].midiPitch == 62 && n[2].midiPitch == 62);
            expect (n[2].articulation == Articulation::Vibrato && n[2].slurredIn);
            expectIds (n);
        }

        beginTest ("splitRefusesTinyHalves");
        {
            expectEquals ((int) v2l::splitAt (three(), 1, 1050, 100).size(), 3);
            expectEquals ((int) v2l::splitAt (three(), 1, 2990, 100).size(), 3);
            expectEquals ((int) v2l::splitAt (three(), 1, 3500, 100).size(), 3);
        }

        beginTest ("mergeSpansAndKeepsLongestPitch");
        {
            auto n = v2l::mergeNotes (three(), { 0, 1 });
            expectEquals ((int) n.size(), 2);
            expect (n[0].startSample == 0 && n[0].endSample == 3000);
            expectEquals (n[0].midiPitch, 62);
            expect (n[0].articulation == Articulation::NonVibrato, "articulation of the first");
            expectIds (n);
        }

        beginTest ("mergeNeedsTwo");
        expectEquals ((int) v2l::mergeNotes (three(), { 1 }).size(), 3);

        beginTest ("setArticulationOnSelection");
        {
            auto n = v2l::setArticulation (three(), { 0, 2 }, Articulation::Staccato);
            expect (n[0].articulation == Articulation::Staccato && n[2].articulation == Articulation::Staccato);
            expect (n[1].articulation == Articulation::Vibrato);
        }

        beginTest ("ignoresBadIndices");
        {
            expectEquals ((int) v2l::removeNotes (three(), { -1, 7 }).size(), 3);
            expectEquals (v2l::transpose (three(), { 9 }, 3)[0].midiPitch, 60);
            expectEquals ((int) v2l::splitAt (three(), 5, 100, 10).size(), 3);
        }

        beginTest ("compSwapsOnlyThatPhrase");
        {
            // Two phrases: [0..1000, 1000..3000] and [10000..11000]; replace the first with the other take's.
            v2l::Notes current { mk (0, 1000, 60), mk (1000, 3000, 62), mk (10000, 11000, 64) };
            v2l::Notes other { mk (50, 1500, 70), mk (1600, 2900, 71), mk (10000, 11000, 99) };
            auto n = v2l::compPhrase (current, 1, other, 0, 100, 500);
            expectEquals ((int) n.size(), 3);
            if (n.size() == 3)
            {
                expect (n[0].midiPitch == 70 && n[1].midiPitch == 71, "phrase from the other take");
                expectEquals (n[2].midiPitch, 64, "the other phrase is untouched");
            }
            expectIds (n);
        }

        beginTest ("compAlignsByOffset");
        {
            v2l::Notes current { mk (5000, 6000, 60) };
            v2l::Notes other { mk (1000, 2000, 67) }; // recorded 4000 samples later in the song's terms
            auto n = v2l::compPhrase (current, 0, other, 4000, 100, 500);
            expect (n.size() == 1 && n[0].midiPitch == 67 && n[0].startSample == 5000 && n[0].endSample == 6000);
        }

        beginTest ("compWithEmptyPhrase");
        {
            v2l::Notes current { mk (0, 1000, 60), mk (5000, 6000, 62) };
            auto n = v2l::compPhrase (current, 0, { mk (5000, 6000, 80) }, 0, 100, 500);
            expect (n.size() == 1 && n[0].midiPitch == 62, "the phrase is emptied, nothing else changes");
            expectEquals ((int) v2l::compPhrase (current, 7, {}, 0, 100, 500).size(), 2, "bad index: unchanged");
        }

        beginTest ("compTakesEarlyEntry");
        {
            // The other pass came in 200 samples early: its whole phrase still comes across.
            v2l::Notes current { mk (10000, 11000, 60), mk (11100, 12000, 62) };
            v2l::Notes other { mk (9800, 10900, 70), mk (11000, 12000, 72) };
            auto n = v2l::compPhrase (current, 0, other, 0, 50, 500);
            expect (n.size() == 2 && n[0].midiPitch == 70 && n[1].midiPitch == 72, "both notes of the early phrase");
        }

        beginTest ("compStopsAtNeighbourPhrase");
        {
            // The other pass ran one phrase into the next: notes overlapping the next phrase stay out.
            v2l::Notes current { mk (0, 1000, 60), mk (3000, 4000, 64) };
            v2l::Notes other { mk (0, 1000, 70), mk (1200, 2000, 71), mk (2400, 3500, 72) };
            auto n = v2l::compPhrase (current, 0, other, 0, 50, 500);
            expect (n.size() == 3 && n[0].midiPitch == 70 && n[1].midiPitch == 71 && n[2].midiPitch == 64);
        }

        beginTest ("historyUndoRedo");
        {
            v2l::NoteHistory h;
            v2l::Notes a { mk (0, 10, 60) }, b { mk (0, 10, 61) }, c { mk (0, 10, 62) }, d { mk (0, 10, 63) };
            h.reset (a);
            expect (! h.canUndo());
            h.push (b);
            h.push (c);
            expect (h.undo() && h.current()[0].midiPitch == 61);
            expect (h.undo() && h.current()[0].midiPitch == 60);
            expect (! h.undo());
            expect (h.redo() && h.current()[0].midiPitch == 61);
            h.push (d); // drops the redo branch (c)
            expect (! h.canRedo());
            expect (h.undo() && h.current()[0].midiPitch == 61);
        }

        beginTest ("historyCapped");
        {
            v2l::NoteHistory h;
            h.reset ({ mk (0, 10, 1) });
            for (int i = 0; i < 105; ++i) h.push ({ mk (0, 10, 10 + i) });
            int undos = 0;
            while (h.undo()) ++undos;
            expectEquals (undos, (int) v2l::NoteHistory::cap - 1);
            expectEquals (h.first()[0].midiPitch, 1);
        }
    }
};

static EditTest editTest;
