#include "MidiExport.h"
#include <algorithm>
#include <cmath>

namespace v2l
{
juce::MidiFile buildMidi (const std::vector<Note>& notes, const Take& take, const ExportOptions& o)
{
    const double bpm = take.pos.valid && take.pos.bpm > 0 ? take.pos.bpm : 120.0;
    const int num = take.pos.valid ? take.pos.tsNum : 4;
    const int den = take.pos.valid ? take.pos.tsDen : 4;
    // Tick 0 is the start of the bar recording began in, so dropping the clip on that bar lines it up.
    const double barOffset = take.pos.valid ? std::max (0.0, take.pos.ppqAtStart - take.pos.barStartPpq) * o.ppq : 0.0;
    auto ticks = [&] (int64_t sample) { return std::round (barOffset + (double) sample / take.sampleRate * bpm / 60.0 * o.ppq); };

    juce::MidiMessageSequence meta;
    meta.addEvent (juce::MidiMessage::tempoMetaEvent ((int) std::lround (60'000'000.0 / bpm)), 0);
    meta.addEvent (juce::MidiMessage::timeSignatureMetaEvent (num, den), 0);

    juce::MidiMessageSequence track;
    for (const auto& n : notes)
    {
        track.addEvent (juce::MidiMessage::noteOn (o.channel, n.midiPitch, (juce::uint8) juce::jlimit (1, 127, n.velocity)), ticks (n.startSample));
        track.addEvent (juce::MidiMessage::noteOff (o.channel, n.midiPitch), ticks (n.endSample));
    }
    track.sort();
    track.updateMatchedPairs();

    juce::MidiFile f;
    f.setTicksPerQuarterNote (o.ppq);
    f.addTrack (meta);
    f.addTrack (track);
    return f;
}

bool writeMidiFile (const juce::MidiFile& f, const juce::File& dest)
{
    juce::FileOutputStream out (dest);
    if (out.failedToOpen()) return false;
    out.setPosition (0);
    out.truncate();
    if (! f.writeTo (out)) return false;
    out.flush();
    return out.getStatus().wasOk();
}
} // namespace v2l
