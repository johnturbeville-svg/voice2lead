#include "NoteEdits.h"
#include <algorithm>
#include <limits>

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
Notes compPhrase (const Notes& current, int noteIndex, const Notes& other, int64_t otherOffset,
                  int64_t marginSamples, int64_t phraseGapSamples)
{
    if (! valid (current, noteIndex)) return tidy (current);

    // The phrase: neighbours joined by gaps shorter than phraseGapSamples.
    int first = noteIndex, last = noteIndex;
    while (first > 0 && current[(size_t) first].startSample - current[(size_t) first - 1].endSample < phraseGapSamples) --first;
    while (last + 1 < (int) current.size() && current[(size_t) last + 1].startSample - current[(size_t) last].endSample < phraseGapSamples) ++last;
    const int64_t from = current[(size_t) first].startSample - marginSamples, to = current[(size_t) last].endSample + marginSamples;
    // Room between the neighbouring phrases that stay.
    const int64_t floor = first > 0 ? current[(size_t) first - 1].endSample : std::numeric_limits<int64_t>::min();
    const int64_t ceiling = last + 1 < (int) current.size() ? current[(size_t) last + 1].startSample : std::numeric_limits<int64_t>::max();

    Notes out;
    for (int i = 0; i < (int) current.size(); ++i)
        if (i < first || i > last) out.push_back (current[(size_t) i]);

    // The other take's phrases (same gap rule) that overlap this one come across whole, so an entry sung a
    // little early or late isn't cut off; notes that would run into a neighbouring phrase stay out.
    auto shifted = tidy (other);
    for (auto& n : shifted) { n.startSample += otherOffset; n.endSample += otherOffset; }
    for (size_t a = 0; a < shifted.size();)
    {
        size_t b = a + 1;
        while (b < shifted.size() && shifted[b].startSample - shifted[b - 1].endSample < phraseGapSamples) ++b;
        if (shifted[a].startSample <= to && shifted[b - 1].endSample >= from)
            for (size_t i = a; i < b; ++i)
                if (shifted[i].startSample >= floor && shifted[i].endSample <= ceiling) out.push_back (shifted[i]);
        a = b;
    }
    return tidy (std::move (out));
}
} // namespace v2l
