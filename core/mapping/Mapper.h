#pragma once

#include "V2LTypes.h"
#include "analysis/Gestures.h"
#include "mapping/Profile.h"
#include <vector>

namespace v2l
{
/** Picks the Session Horns articulation for a note, then falls back to one the profile has. */
Articulation chooseArticulation (const Note& n, const Gesture& g, double lengthSec, double gapAfterSec, const InstrumentProfile& p);

/** a if the profile has a keyswitch for it, else the nearest available fallback (ending at NonVibrato). */
Articulation availableOrFallback (Articulation a, const InstrumentProfile& p);
} // namespace v2l
