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

/** Session Horns Pro's solo instruments (Trumpet 1 and 2 share a profile). New ones go last: projects store the index. */
enum class Instrument { TenorSax, Trumpet, MuteTrumpet, Flugelhorn, TenorTrombone, BassTrombone, Tuba, AltoSax, BaritoneSax, Trumpet2, Count }; // append only
const char* instrumentName (Instrument);
/** The closest General MIDI program (0-based: Tenor Sax = 66), for notes-only clips played by GM instruments such as PADLAB's. */
int gmProgram (Instrument);
/** Tenor Sax is John's layout. The others use Kontakt's factory slots (C-1..G-1, G#-1 empty) and their own range;
    confirmed where John's screenshots showed the panel (Trumpet 1, Mute Trumpet, Baritone Sax). */
InstrumentProfile defaultProfile (Instrument);

/** Kontakt's Session Horns keyswitch panel: 9 slots, C-1 (MIDI 12) up to G#-1 (MIDI 20). */
constexpr int numSlots = 9, firstSlotNote = 12;
/** The articulation on a slot, or Articulation::Count when the slot is empty. */
Articulation slotArticulation (const InstrumentProfile& p, int slot);
/** Puts a on the slot (Count = empty). An articulation lives on one slot only, so it leaves any other one. */
void setSlotArticulation (InstrumentProfile& p, int slot, Articulation a);
juce::String profileToJson (const InstrumentProfile&);

/** Returns false if json isn't a JSON object (out unchanged). Missing fields keep out's current values.
    Fields that aren't numbers keep their current values and their names are added to warnings. */
bool profileFromJson (const juce::String& json, InstrumentProfile& out, juce::StringArray* warnings = nullptr);
} // namespace v2l
