#pragma once

#include "V2LTypes.h"
#include <juce_core/juce_core.h>
#include <array>

namespace v2l
{
/** How one sampled instrument patch wants to be played. Edited by hand as JSON until confirmed. */
struct InstrumentProfile
{
    juce::String name = "Solo Tenor Sax";
    bool confirmed = false;             // keyswitch numbers checked against the real Kontakt patch
    int lowNote = 44, highNote = 76;    // concert-pitch playable range (Ab2..E5)
    int bendRangeSemitones = 2;
    int dynamicsCC = 11;
    int keyswitchLeadMs = 20;
    bool latching = true;               // keyswitch stays active until the next one
    bool legatoOverlap = true;          // slurred notes overlap the next note slightly
    std::array<int, (size_t) Articulation::Count> keyswitch {}; // MIDI note per articulation, -1 = not available
};

InstrumentProfile soloTenorDefault();
juce::String profileToJson (const InstrumentProfile&);

/** Returns false if json isn't a JSON object (out unchanged). Missing fields keep out's current values.
    Fields that aren't numbers keep their current values and their names are added to warnings. */
bool profileFromJson (const juce::String& json, InstrumentProfile& out, juce::StringArray* warnings = nullptr);
} // namespace v2l
