#pragma once

#include "V2LTypes.h"
#include <vector>

namespace v2l
{
/** How a note was started: "t/k" (Hard), "d/b" (Soft) or straight on a vowel like "oo/ah" (Vowel). */
enum class Onset { Soft, Hard, Vowel };

/** What the voice did inside one note. Cents are relative to the note's MIDI pitch (negative = below). */
struct Gesture
{
    float scoopCents = 0, fallCents = 0;
    bool vibrato = false;
    float vibratoRateHz = 0, vibratoDepthCents = 0;
    bool accent = false;    // hard attack: loud start relative to the rest of the note
    bool slurredIn = false; // joined to the previous note with no new attack
    Onset onset = Onset::Soft;
    bool growl = false;     // a gritty "rrr": fast amplitude flutter inside the note
    bool swell = false;     // forte-piano-crescendo: loud start, drops soft, then builds
};

/** One Gesture per note, from the analysis frames. */
std::vector<Gesture> analyzeGestures (const std::vector<Note>& notes, const std::vector<PitchFrame>& frames, double originalRate,
                                      const std::vector<float>& envelope = {});
} // namespace v2l
