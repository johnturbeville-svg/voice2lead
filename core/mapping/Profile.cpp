#include "Profile.h"

namespace v2l
{
InstrumentProfile soloTenorDefault()
{
    InstrumentProfile p;
    // Provisional: Kontakt "C-1" octave (MIDI 12 up), one key per articulation, until checked against the patch.
    for (int i = 0; i < (int) Articulation::Count; ++i)
        p.keyswitch[(size_t) i] = 12 + i;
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

bool profileFromJson (const juce::String& json, InstrumentProfile& out)
{
    const auto v = juce::JSON::parse (json);
    if (! v.isObject()) return false;

    auto p = out;
    auto getInt = [&] (const char* key, int& field) { if (v.hasProperty (key)) field = (int) v[key]; };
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
            if (ks.hasProperty (articulationName ((Articulation) i)))
                p.keyswitch[(size_t) i] = juce::jlimit (-1, 127, (int) ks[articulationName ((Articulation) i)]);

    // Keep values sane even if hand-edited badly.
    p.bendRangeSemitones = juce::jlimit (1, 24, p.bendRangeSemitones);
    p.dynamicsCC = juce::jlimit (0, 127, p.dynamicsCC);
    p.keyswitchLeadMs = juce::jlimit (1, 200, p.keyswitchLeadMs);
    out = p;
    return true;
}
} // namespace v2l
