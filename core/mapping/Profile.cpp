#include "Profile.h"
#include <iterator>

namespace v2l
{
InstrumentProfile soloTenorDefault()
{
    // John's Session Horns Pro Solo Tenor Sax keyswitch panel (2026-12-08). Kontakt C-1 = MIDI 12.
    using A = Articulation;
    InstrumentProfile p;
    p.confirmed = true;
    p.keyswitch.fill (-1);
    p.keyswitch[(size_t) A::NonVibrato] = 12;    // C-1
    p.keyswitch[(size_t) A::Vibrato] = 13;       // C#-1
    p.keyswitch[(size_t) A::FoPiCre2Beat] = 14;  // D-1
    p.keyswitch[(size_t) A::Grace] = 15;         // D#-1
    p.keyswitch[(size_t) A::GraceVibrato] = 16;  // E-1
    p.keyswitch[(size_t) A::Growl] = 17;         // F-1
    p.keyswitch[(size_t) A::Staccato] = 18;      // F#-1
    p.keyswitch[(size_t) A::Rip] = 19;           // G-1
    p.keyswitch[(size_t) A::MarcatoMedium] = 20; // G#-1 (slot 9, set to Marcato Medium in Kontakt)
    return p;
}

Articulation slotArticulation (const InstrumentProfile& p, int slot)
{
    for (int i = 0; i < (int) Articulation::Count; ++i)
        if (p.keyswitch[(size_t) i] == firstSlotNote + slot) return (Articulation) i;
    return Articulation::Count;
}

void setSlotArticulation (InstrumentProfile& p, int slot, Articulation a)
{
    for (auto& k : p.keyswitch)
        if (k == firstSlotNote + slot) k = -1;
    if (a < Articulation::Count) p.keyswitch[(size_t) a] = firstSlotNote + slot;
    p.confirmed = true; // set by hand to match Kontakt
}

const char* instrumentName (Instrument i)
{
    static const char* names[] = { "Tenor Sax", "Trumpet", "Mute Trumpet", "Flugelhorn", "Tenor Trombone", "Bass Trombone", "Tuba",
                                   "Alto Sax", "Baritone Sax", "Trumpet 2" };
    static_assert (std::size (names) == (size_t) Instrument::Count);
    return i < Instrument::Count ? names[(int) i] : "";
}

int gmProgram (Instrument i)
{
    // GM has no flugelhorn or bass trombone: they take Trumpet and Trombone.
    static const int programs[] = { 66, 56, 59, 56, 57, 57, 58, 65, 67, 56 };
    static_assert (std::size (programs) == (size_t) Instrument::Count);
    return i < Instrument::Count ? programs[(int) i] : 0;
}

InstrumentProfile defaultProfile (Instrument i)
{
    auto p = soloTenorDefault();
    if (i == Instrument::TenorSax) return p;
    // Concert-pitch MIDI ranges. Trumpet, Mute Trumpet, Alto and Bari are Kontakt's blue keys (John's screenshots, 2026-12-10).
    // shortcut: Flugelhorn, the trombones and tuba are textbook ranges, Trumpet 2 copies Trumpet 1; replace with their blue keys once John sends them.
    struct Range { int low, high; };
    static const Range ranges[] = { { 44, 76 }, { 52, 89 }, { 52, 84 }, { 52, 82 }, { 40, 74 }, { 34, 67 }, { 26, 60 }, { 49, 81 }, { 36, 68 }, { 52, 89 } };
    static_assert (std::size (ranges) == (size_t) Instrument::Count);
    p.name = instrumentName (i);
    p.lowNote = ranges[(int) i].low;
    p.highNote = ranges[(int) i].high;
    p.confirmed = i == Instrument::Trumpet || i == Instrument::MuteTrumpet || i == Instrument::BaritoneSax;
    for (auto& k : p.keyswitch)
        if (k == firstSlotNote + numSlots - 1) k = -1; // G#-1 is empty in Kontakt's factory panel
    if (i != Instrument::AltoSax && i != Instrument::BaritoneSax)
        for (auto a : { Articulation::TrillSemi, Articulation::TrillWhole }) p.keyswitch[(size_t) a] = -1; // sax-only
    return p;
}

juce::String profileToJson (const InstrumentProfile& p)
{
    auto* ks = new juce::DynamicObject();
    for (int i = 0; i < (int) Articulation::Count; ++i)
        ks->setProperty (articulationName ((Articulation) i), p.keyswitch[(size_t) i]);

    auto* o = new juce::DynamicObject();
    o->setProperty ("_help", "Keyswitches are MIDI note numbers: 12 = Kontakt C-1, 13 = C#-1 ... Use -1 if the patch has no such "
                             "articulation. Set confirmed to true once they match your Session Horns Pro keyswitch panel.");
    o->setProperty ("name", p.name);
    o->setProperty ("confirmed", p.confirmed);
    o->setProperty ("lowNote", p.lowNote);
    o->setProperty ("highNote", p.highNote);
    o->setProperty ("bendRangeSemitones", p.bendRangeSemitones);
    o->setProperty ("dynamicsCC", p.dynamicsCC);
    o->setProperty ("keyswitchLeadMs", p.keyswitchLeadMs);
    o->setProperty ("keyswitchMode", p.latching ? "latching" : "momentary");
    o->setProperty ("legato", p.legatoOverlap ? "overlap" : "none");
    o->setProperty ("keyswitches", juce::var (ks));
    return juce::JSON::toString (juce::var (o));
}

bool profileFromJson (const juce::String& json, InstrumentProfile& out, juce::StringArray* warnings)
{
    const auto v = juce::JSON::parse (json);
    if (! v.isObject()) return false;

    auto p = out;
    // Only real numbers count: "C#-1", null or true would silently become MIDI note 0 or 1.
    auto number = [&] (const juce::var& x, const juce::String& key, int& field)
    {
        if (x.isInt() || x.isInt64() || x.isDouble()) field = (int) x;
        else if (warnings != nullptr) warnings->add (key);
    };
    auto getInt = [&] (const char* key, int& field) { if (v.hasProperty (key)) number (v[key], key, field); };
    if (v.hasProperty ("name")) p.name = v["name"].toString();
    if (v.hasProperty ("confirmed")) p.confirmed = (bool) v["confirmed"];
    getInt ("lowNote", p.lowNote);
    getInt ("highNote", p.highNote);
    getInt ("bendRangeSemitones", p.bendRangeSemitones);
    getInt ("dynamicsCC", p.dynamicsCC);
    getInt ("keyswitchLeadMs", p.keyswitchLeadMs);
    if (v.hasProperty ("keyswitchMode")) p.latching = v["keyswitchMode"].toString() != "momentary";
    if (v.hasProperty ("legato")) p.legatoOverlap = v["legato"].toString() != "none";

    if (auto ks = v["keyswitches"]; ks.isObject())
        for (int i = 0; i < (int) Articulation::Count; ++i)
            if (const auto* key = articulationName ((Articulation) i); ks.hasProperty (key))
            {
                number (ks[key], key, p.keyswitch[(size_t) i]);
                p.keyswitch[(size_t) i] = juce::jlimit (-1, 127, p.keyswitch[(size_t) i]);
            }

    // Keep values sane even if hand-edited badly.
    p.bendRangeSemitones = juce::jlimit (1, 24, p.bendRangeSemitones);
    p.dynamicsCC = juce::jlimit (0, 127, p.dynamicsCC);
    p.keyswitchLeadMs = juce::jlimit (1, 200, p.keyswitchLeadMs);
    out = p;
    return true;
}
} // namespace v2l
