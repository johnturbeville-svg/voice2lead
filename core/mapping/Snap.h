#pragma once

#include "V2LTypes.h"
#include <vector>

namespace v2l
{
enum class SnapType
{
    Off, Major, Minor, MajorPentatonic, MinorPentatonic, Blues,
    ChordMajor, ChordMinor, Chord7, ChordMaj7, ChordM7, ChordM7b5, ChordDim, ChordDim7, ChordAug,
    ChordSus2, ChordSus4, Chord7Sus4, Chord6, ChordM6, ChordAdd9, Chord9, ChordMaj9, ChordM9, Chord11, Chord13,
    Count
};

/** Menu text, e.g. "Major", "Minor Pentatonic", "Chord: m7b5". */
const char* snapTypeName (SnapType);

/** Semitones above the root that are allowed (sorted, starting at 0). Empty for Off. */
std::vector<int> snapIntervals (SnapType);

/** Nearest allowed MIDI pitch to the sung (fractional) pitch; an exact tie goes up. */
int snapPitch (float sungMidi, int root, SnapType);

/** Moves each note's midiPitch to the nearest allowed pitch, using its sung pitch (midiPitch + centsOff). */
void snapNotes (std::vector<Note>& notes, int root, SnapType);
} // namespace v2l
