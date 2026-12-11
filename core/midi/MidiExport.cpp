#include "MidiExport.h"
#include <algorithm>
#include <cmath>

namespace v2l
{
namespace
{
/** Sample → tick conversion shared by both clip builders. */
struct Timing
{
    double bpm, barOffset, ppq, rate;
    int num, den;

    Timing (const Take& take, int ppqIn)
        : bpm (take.pos.valid && take.pos.bpm > 0 ? take.pos.bpm : 120.0),
          // Tick 0 is the start of the bar recording began in, so dropping the clip on that bar lines it up.
          barOffset (take.pos.valid ? std::max (0.0, take.pos.ppqAtStart - take.pos.barStartPpq) * ppqIn : 0.0),
          ppq (ppqIn), rate (take.sampleRate),
          num (take.pos.valid ? take.pos.tsNum : 4), den (take.pos.valid ? take.pos.tsDen : 4) {}

    double ticks (int64_t sample) const { return std::round (barOffset + (double) sample / rate * bpm / 60.0 * ppq); }

    /** Note-on tick with the feel applied (rounded to whole ticks). */
    double feelOn (int64_t sample, const ExportOptions& o) const
    {
        return std::round (feelTick (ticks (sample), (int) ppq, o.grid, o.strength, o.swing));
    }
    double ticksForMs (double ms) const { return std::round (ms / 1000.0 * bpm / 60.0 * ppq); }

    juce::MidiMessageSequence meta() const
    {
        juce::MidiMessageSequence m;
        m.addEvent (juce::MidiMessage::tempoMetaEvent ((int) std::lround (60'000'000.0 / bpm)), 0);
        m.addEvent (juce::MidiMessage::timeSignatureMetaEvent (num, den), 0);
        return m;
    }
};

juce::MidiFile assemble (const Timing& t, juce::MidiMessageSequence& track, int ppq)
{
    track.sort();
    track.updateMatchedPairs();
    juce::MidiFile f;
    f.setTicksPerQuarterNote (ppq);
    f.addTrack (t.meta());
    f.addTrack (track);
    return f;
}

juce::uint8 vel (int v) { return (juce::uint8) juce::jlimit (1, 127, v); }
} // namespace

juce::MidiFile buildMidi (const std::vector<Note>& notes, const Take& take, const ExportOptions& o)
{
    const Timing t (take, o.ppq);
    auto plain = soloTenorDefault();
    plain.legatoOverlap = false; // plain notes: no overlaps
    Performance perf;
    perf.notes = notes;
    juce::MidiMessageSequence track;
    if (o.gmProgram >= 0) track.addEvent (juce::MidiMessage::programChange (o.channel, juce::jlimit (0, 127, o.gmProgram)), 0);
    for (const auto& n : clipNotes (perf, take, plain, o)) // same timing rules as the performance clip
    {
        track.addEvent (juce::MidiMessage::noteOn (o.channel, n.pitch, vel (n.velocity)), n.on);
        track.addEvent (juce::MidiMessage::noteOff (o.channel, n.pitch), n.off);
    }
    return assemble (t, track, o.ppq);
}

std::vector<TickNote> clipNotes (const Performance& perf, const Take& take, const InstrumentProfile& p, const ExportOptions& o)
{
    const Timing t (take, o.ppq);
    const double overlap = t.ticksForMs (10.0);
    const auto& notes = perf.notes;

    // Note-ons: keep your feel moves them toward the grid, but two notes never share a tick. A note whose
    // grid point is already taken stays where it was sung (never before the previous note).
    std::vector<double> ons;
    for (const auto& n : notes)
    {
        double on = t.feelOn (n.startSample, o);
        if (! ons.empty() && on <= ons.back()) on = std::max (t.ticks (n.startSample), ons.back() + 1);
        ons.push_back (on);
    }

    std::vector<TickNote> out;
    for (size_t i = 0; i < notes.size(); ++i)
    {
        const auto& n = notes[i];
        const double on = ons[i];
        double off = std::max (on + 1, t.ticks (n.endSample) + (on - t.ticks (n.startSample))); // length kept
        if (i + 1 < notes.size())
        {
            const auto& next = notes[i + 1];
            if (p.legatoOverlap && next.slurredIn && next.midiPitch != n.midiPitch) // same pitch: an overlap would cut the repeat short
                off = std::max (off, ons[i + 1] + overlap); // slur: overlap into the next note
            else if (off > ons[i + 1])
                off = std::max (on + 1, ons[i + 1]); // detached (or a repeat): never overlap, or Session Horns would slur
        }
        out.push_back ({ on, off, n.midiPitch, n.velocity, n.articulation });
    }
    return out;
}

juce::MidiFile buildMidi (const Performance& perf, const Take& take, const InstrumentProfile& p, const ExportOptions& o)
{
    if (o.notesOnly) return buildMidi (perf.notes, take, o);

    const Timing t (take, o.ppq);
    const int ch = o.channel;
    const double lead = std::max (1.0, t.ticksForMs (p.keyswitchLeadMs));
    const auto timed = clipNotes (perf, take, p, o);
    const auto centre = juce::MidiMessage::pitchWheel (ch, 8192);
    const auto phraseGap = (int64_t) (0.3 * take.sampleRate);

    juce::MidiMessageSequence track;
    // Start state: dynamics at the first curve value, bend centred.
    const bool cc = ! o.velocityDynamics, wheel = ! o.noPitchWheel;
    if (cc) track.addEvent (juce::MidiMessage::controllerEvent (ch, p.dynamicsCC, perf.dynamics.empty() ? 100 : perf.dynamics.front().value), 0);
    if (wheel) track.addEvent (centre, 0);

    // FoPiCre samples swell by themselves: hold the attack's level through the note so the voice doesn't swell it twice.
    auto isSwell = [] (Articulation a) { return a == Articulation::FoPiCre2Beat || a == Articulation::FoPiCre4Beat; };
    auto insideSwell = [&] (int64_t s)
    {
        for (auto& n : perf.notes)
            if (isSwell (n.articulation) && s >= n.startSample && s < n.endSample) return true;
        return false;
    };
    for (size_t i = 0; i < perf.notes.size(); ++i) // added before the notes, so a tie in time still lands first
    {
        const auto& n = perf.notes[i];
        if (! cc || ! isSwell (n.articulation) || perf.dynamics.empty()) continue;
        int level = perf.dynamics.front().value;
        const auto attackEnd = n.startSample + (int64_t) (0.1 * take.sampleRate);
        for (auto& c : perf.dynamics)
        {
            if (c.sample <= n.startSample) level = c.value;
            else if (c.sample <= attackEnd) level = std::max (level, c.value);
        }
        track.addEvent (juce::MidiMessage::controllerEvent (ch, p.dynamicsCC, juce::jlimit (0, 127, level)),
                        std::min ((double) t.ticks (n.startSample), timed[i].on));
    }
    double lastTick = 0;
    auto prevArt = Articulation::Count;
    for (size_t i = 0; i < perf.notes.size(); ++i)
    {
        const auto& n = perf.notes[i];
        const double on = timed[i].on, off = timed[i].off; // the KS follows the (feel-moved) note-on
        const bool phraseStart = i == 0 || n.startSample - perf.notes[i - 1].endSample >= phraseGap;
        const int ks = p.keyswitch[(size_t) n.articulation];

        if (ks >= 0 && (! p.latching || phraseStart || n.articulation != prevArt))
        {
            const double ksOn = std::max (0.0, on - lead);
            const double ksOff = on > 0 ? std::min (on - 1, ksOn + std::max (1.0, std::floor (lead / 2))) : 0.0;
            track.addEvent (juce::MidiMessage::noteOn (ch, ks, (juce::uint8) 100), ksOn);
            track.addEvent (juce::MidiMessage::noteOff (ch, ks), ksOff);
        }
        prevArt = n.articulation;

        if (wheel) track.addEvent (centre, on); // never start a note bent
        track.addEvent (juce::MidiMessage::noteOn (ch, n.midiPitch, vel (n.velocity)), on);

        track.addEvent (juce::MidiMessage::noteOff (ch, n.midiPitch), off);
        lastTick = std::max (lastTick, off);
    }

    for (auto& c : perf.dynamics)
        if (cc && ! insideSwell (c.sample))
            track.addEvent (juce::MidiMessage::controllerEvent (ch, p.dynamicsCC, juce::jlimit (0, 127, c.value)), t.ticks (c.sample));
    if (wheel)
    {
        for (auto& b : perf.bend)
            track.addEvent (juce::MidiMessage::pitchWheel (ch, juce::jlimit (0, 16383, b.value + 8192)), t.ticks (b.sample));
        track.addEvent (centre, lastTick); // leave the instrument in tune
    }

    return assemble (t, track, o.ppq);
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
