#pragma once

#include "V2LTypes.h"
#include "mapping/Mapper.h"
#include "midi/Feel.h"
#include <juce_audio_basics/juce_audio_basics.h>
#include <vector>

namespace v2l
{
struct ExportOptions
{
    int ppq = 960;
    int channel = 1;
    bool notesOnly = false; // performance clips only: plain notes, no keyswitches, CC or bend
    int gmProgram = -1;     // notes-only clips: a General MIDI program change (0-127) first, so PADLAB and GM players pick the horn
    FeelGrid grid = FeelGrid::Off; // keep your feel: quantize toward this grid...
    float strength = 0.0f;         // ...by this much (0..1)
    float swing = 0.0f;            // and delay off-beats (0..1, 1 = triplet shuffle)
    // Kontakt's CONTROL tab: Dynamic Control = Velocity ignores CC dynamics; Pitch Wheel = Doits/Falls fires a sample on any bend.
    bool velocityDynamics = false; // send no dynamics CC (note velocities still follow the voice)
    bool noPitchWheel = false;     // send no pitch wheel at all
};

/** Format-1 MIDI file: track 0 = tempo + time signature, track 1 = notes. Tick 0 = the start of the bar
    the capture began in (capture start itself when there is no host position).
    Without a valid host position the file uses 120 BPM, 4/4. */
juce::MidiFile buildMidi (const std::vector<Note>& notes, const Take& take, const ExportOptions& o = {});

/** Full performance: keyswitches (from the profile), CC dynamics, pitch bend and legato overlaps.
    With o.notesOnly it is the same as the notes-only overload. */
juce::MidiFile buildMidi (const Performance& perf, const Take& take, const InstrumentProfile& p, const ExportOptions& o = {});

/** A clip note in ticks (tick 0 = start of the bar the take began in), after feel and legato rules. */
struct TickNote
{
    double on, off;
    int pitch, velocity;
    Articulation articulation;
};

/** The note timing the performance clip uses; shared by the MIDI writer and the lead sheet. */
std::vector<TickNote> clipNotes (const Performance& perf, const Take& take, const InstrumentProfile& p, const ExportOptions& o = {});

/** Writes the file; true on success. */
bool writeMidiFile (const juce::MidiFile& f, const juce::File& dest);
} // namespace v2l
