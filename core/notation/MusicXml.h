#pragma once

#include "midi/MidiExport.h"
#include <juce_core/juce_core.h>

namespace v2l
{
struct LeadSheetOptions
{
    bool tenorBb = false;   // written a major 9th above concert pitch, with a transpose element
    int keyRoot = 0;        // 0 = C ... 11 = B (from Key/Snap)
    bool minorKey = false;
    juce::String title = "Voice2Lead";
    int ppq = 960;
};

/** MusicXML 4.0 (partwise) lead sheet on a 16th-note grid: ties across barlines, rests in gaps,
    staccato/staccatissimo/accent/scoop/falloff marks. */
juce::String toMusicXml (const std::vector<TickNote>& notes, const Take& take, const LeadSheetOptions& o);
} // namespace v2l
