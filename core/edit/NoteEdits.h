#pragma once

#include "V2LTypes.h"
#include <vector>

namespace v2l
{
using Notes = std::vector<Note>;
using Selection = std::vector<int>; // note indices

// Every operation returns the edited list sorted by start, with ids renumbered 0..n-1.
// Out-of-range indices are ignored.
Notes transpose (Notes n, const Selection& s, int semitones);        // clamped to 0..127
Notes removeNotes (Notes n, const Selection& s);
Notes splitAt (Notes n, int index, int64_t sample, int64_t minSamples); // unchanged if either half < minSamples
Notes mergeNotes (Notes n, const Selection& s);                     // unchanged if fewer than 2 valid notes selected
Notes setArticulation (Notes n, const Selection& s, Articulation a);

/** Comping: replaces the phrase around noteIndex (notes joined by gaps < phraseGapSamples) with the notes of
    another take that fall in the same span (+/- marginSamples). otherOffset shifts the other take's notes
    onto this take's timeline (same song position). */
Notes compPhrase (const Notes& current, int noteIndex, const Notes& other, int64_t otherOffset,
                  int64_t marginSamples, int64_t phraseGapSamples);
} // namespace v2l
