#include "Snap.h"
#include <algorithm>
#include <cmath>

namespace v2l
{
namespace
{
struct Def { const char* name; std::vector<int> iv; };

const Def& def (SnapType t)
{
    static const std::vector<Def> defs {
        { "Off", {} },
        { "Major", { 0, 2, 4, 5, 7, 9, 11 } },
        { "Minor", { 0, 2, 3, 5, 7, 8, 10 } },
        { "Major Pentatonic", { 0, 2, 4, 7, 9 } },
        { "Minor Pentatonic", { 0, 3, 5, 7, 10 } },
        { "Blues", { 0, 3, 5, 6, 7, 10 } },
        { "Chord: Major", { 0, 4, 7 } },
        { "Chord: Minor", { 0, 3, 7 } },
        { "Chord: 7", { 0, 4, 7, 10 } },
        { "Chord: Maj7", { 0, 4, 7, 11 } },
        { "Chord: m7", { 0, 3, 7, 10 } },
        { "Chord: m7b5", { 0, 3, 6, 10 } },
        { "Chord: dim", { 0, 3, 6 } },
        { "Chord: dim7", { 0, 3, 6, 9 } },
        { "Chord: aug", { 0, 4, 8 } },
        { "Chord: sus2", { 0, 2, 7 } },
        { "Chord: sus4", { 0, 5, 7 } },
        { "Chord: 7sus4", { 0, 5, 7, 10 } },
        { "Chord: 6", { 0, 4, 7, 9 } },
        { "Chord: m6", { 0, 3, 7, 9 } },
        { "Chord: add9", { 0, 2, 4, 7 } },
        { "Chord: 9", { 0, 2, 4, 7, 10 } },
        { "Chord: Maj9", { 0, 2, 4, 7, 11 } },
        { "Chord: m9", { 0, 2, 3, 7, 10 } },
        { "Chord: 11", { 0, 2, 4, 5, 7, 10 } },
        { "Chord: 13", { 0, 2, 4, 7, 9, 10 } },
    };
    const auto i = (size_t) t;
    return defs[i < defs.size() ? i : 0];
}
} // namespace

const char* snapTypeName (SnapType t) { return def (t).name; }
std::vector<int> snapIntervals (SnapType t) { return def (t).iv; }

int snapPitch (float sungMidi, int root, SnapType t)
{
    const auto& iv = def (t).iv;
    if (iv.empty()) return (int) std::lround (sungMidi);

    int best = (int) std::lround (sungMidi);
    float bestDist = 1e9f;
    const int centre = (int) std::floor (sungMidi);
    for (int p = centre - 12; p <= centre + 12; ++p)
    {
        const int pc = ((p - root) % 12 + 12) % 12;
        if (std::find (iv.begin(), iv.end(), pc) == iv.end()) continue;
        const float d = std::abs ((float) p - sungMidi);
        if (d < bestDist - 1e-4f || (std::abs (d - bestDist) <= 1e-4f && p > best)) { best = p; bestDist = d; } // tie: go up
    }
    return std::clamp (best, 0, 127);
}

void snapNotes (std::vector<Note>& notes, int root, SnapType t)
{
    if (t == SnapType::Off) return;
    for (auto& n : notes)
        n.midiPitch = snapPitch ((float) n.midiPitch + n.centsOff / 100.0f, root, t);
}
} // namespace v2l
