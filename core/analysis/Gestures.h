#pragma once

#include "V2LTypes.h"
#include <vector>

namespace v2l
{
/** What the voice did inside one note. Cents are relative to the note's MIDI pitch (negative = below). */
struct Gesture
{
    float scoopCents = 0, fallCents = 0;
    bool vibrato = false;
    float vibratoRateHz = 0, vibratoDepthCents = 0;
    bool accent = false;    // hard attack: loud start relative to the rest of the note
    bool slurredIn = false; // joined to the previous note with no new attack
};

/** One Gesture per note, from the analysis frames. */
std::vector<Gesture> analyzeGestures (const std::vector<Note>& notes, const std::vector<PitchFrame>& frames, double originalRate);
} // namespace v2l
