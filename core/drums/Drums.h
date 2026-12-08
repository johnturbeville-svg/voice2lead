#pragma once

#include "Analyzer.h"
#include "edit/NoteEdits.h"
#include <juce_core/juce_core.h>

namespace v2l
{
enum class DrumKind { Kick, Snare, HiHat };

struct DrumHit
{
    int64_t sample;   // original-rate samples
    DrumKind kind;
    int velocity;
};

/** Beatbox → drum hits: one per onset, classified from its first 40 ms (low-band share and brightness). */
std::vector<DrumHit> detectDrums (const Take& take, const AnalysisResult& r);

/** MIDI notes for each drum, editable as DrumMap.json to match CONGA LINE, DRUMLINE, BACKBEAT or any kit. */
struct DrumMap
{
    int kick = 36, snare = 38, hihat = 42; // General MIDI
    int noteFor (DrumKind k) const { return k == DrumKind::Kick ? kick : k == DrumKind::Snare ? snare : hihat; }
};

juce::String drumMapToJson (const DrumMap&);
bool drumMapFromJson (const juce::String& json, DrumMap& out, juce::StringArray* warnings = nullptr);

/** One short note per hit (60 ms, or up to the next hit). */
Notes drumNotes (const std::vector<DrumHit>& hits, const DrumMap& map, double sampleRate);
} // namespace v2l
