#include "NoteEdits.h"
#include <algorithm>

namespace v2l
{
namespace
{
Notes tidy (Notes n)
{
    std::stable_sort (n.begin(), n.end(), [] (const Note& a, const Note& b) { return a.startSample < b.startSample; });
    for (size_t i = 0; i < n.size(); ++i) n[i].id = (int) i;
    return n;
}

bool valid (const Notes& n, int i) { return i >= 0 && i < (int) n.size(); }
} // namespace

Notes transpose (Notes n, const Selection& s, int semitones)
{
    for (int i : s)
        if (valid (n, i)) n[(size_t) i].midiPitch = std::clamp (n[(size_t) i].midiPitch + semitones, 0, 127);
    return tidy (std::move (n));
}

Notes removeNotes (Notes n, const Selection& s)
{
    Notes out;
    for (int i = 0; i < (int) n.size(); ++i)
        if (std::find (s.begin(), s.end(), i) == s.end()) out.push_back (n[(size_t) i]);
    return tidy (std::move (out));
}

Notes splitAt (Notes n, int index, int64_t sample, int64_t minSamples)
{
    if (! valid (n, index)) return tidy (std::move (n));
    const auto original = n[(size_t) index];
    if (sample - original.startSample < minSamples || original.endSample - sample < minSamples) return tidy (std::move (n));

    auto second = original;
    n[(size_t) index].endSample = sample;
    second.startSample = sample;
    second.slurredIn = true; // the two halves still join smoothly
    n.push_back (second);
    return tidy (std::move (n));
}

Notes mergeNotes (Notes n, const Selection& s)
{
    std::vector<int> picked;
    for (int i : s)
        if (valid (n, i) && std::find (picked.begin(), picked.end(), i) == picked.end()) picked.push_back (i);
    if (picked.size() < 2) return tidy (std::move (n));
    std::sort (picked.begin(), picked.end());

    auto merged = n[(size_t) picked.front()]; // first note's articulation and legato flag
    const Note* longest = &n[(size_t) picked.front()];
    for (int i : picked)
    {
        const auto& x = n[(size_t) i];
        merged.startSample = std::min (merged.startSample, x.startSample);
        merged.endSample = std::max (merged.endSample, x.endSample);
        merged.velocity = std::max (merged.velocity, x.velocity);
        if (x.endSample - x.startSample > longest->endSample - longest->startSample) longest = &x;
    }
    merged.midiPitch = longest->midiPitch;
    merged.centsOff = longest->centsOff;

    Notes out;
    for (int i = 0; i < (int) n.size(); ++i)
        if (std::find (picked.begin(), picked.end(), i) == picked.end()) out.push_back (n[(size_t) i]);
    out.push_back (merged);
    return tidy (std::move (out));
}

Notes setArticulation (Notes n, const Selection& s, Articulation a)
{
    for (int i : s)
        if (valid (n, i)) n[(size_t) i].articulation = a;
    return tidy (std::move (n));
}
} // namespace v2l
