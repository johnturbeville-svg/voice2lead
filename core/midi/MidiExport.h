#pragma once

#include "V2LTypes.h"
#include <juce_audio_basics/juce_audio_basics.h>
#include <vector>

namespace v2l
{
struct ExportOptions
{
    int ppq = 960;
    int channel = 1;
    bool notesOnly = true;
};

/** Format-1 MIDI file: track 0 = tempo + time signature, track 1 = notes. Tick 0 = the start of the bar
    the capture began in (capture start itself when there is no host position).
    Without a valid host position the file uses 120 BPM, 4/4. */
juce::MidiFile buildMidi (const std::vector<Note>& notes, const Take& take, const ExportOptions& o = {});

/** Writes the file; true on success. */
bool writeMidiFile (const juce::MidiFile& f, const juce::File& dest);
} // namespace v2l
