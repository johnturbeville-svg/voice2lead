#pragma once

#include "mapping/Profile.h"

/** A patch with a keyswitch for every articulation (MIDI 12 up), so mapping tests can see every choice. */
inline v2l::InstrumentProfile everyArticulation()
{
    auto p = v2l::soloTenorDefault();
    for (int i = 0; i < (int) v2l::Articulation::Count; ++i) p.keyswitch[(size_t) i] = 12 + i;
    return p;
}
