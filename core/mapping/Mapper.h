#pragma once

#include "V2LTypes.h"
#include "analysis/Gestures.h"
#include "mapping/Profile.h"
#include "mapping/Snap.h"
#include "midi/Feel.h"
#include <vector>

namespace v2l
{
/** A playing style: one click sets feel and snap (stylePreset), and it leans the articulation choices. New ones go last. */
enum class Style { Original, ModernJazz, FiftiesJazz, Blues, Latin, Reggae, Count };
const char* styleName (Style);
struct StylePreset { FeelGrid grid; float strength, swing; SnapType snap; }; // strength and swing in percent
StylePreset stylePreset (Style);

/** Picks the Session Horns articulation for a note, then falls back to one the profile has. */
Articulation chooseArticulation (const Note& n, const Gesture& g, double lengthSec, double gapAfterSec, const InstrumentProfile& p,
                                 double bpm = 120.0, Style style = Style::Original);

/** a if the profile has a keyswitch for it, else the nearest available fallback (ending at NonVibrato). */
Articulation availableOrFallback (Articulation a, const InstrumentProfile& p);

/** Everything the MIDI clip needs beyond plain notes. */
struct Performance
{
    std::vector<Note> notes;          // with articulations set
    std::vector<Gesture> gestures;    // one per note
    std::vector<CurvePoint> dynamics; // CC values 20..127
    std::vector<CurvePoint> bend;     // pitch wheel -8192..8191, 0 = centre
};

/** CC11 curve following the voice's loudness: thinned to >= 15 ms apart and changes >= 2. */
/** Comping: replaces target's points in [from, to) with source's (shifted by offset), jumping to the source's value
    at `from` and back to the target's value at `to`. An empty curve reads as emptyValue. */
void borrowCurve (std::vector<CurvePoint>& target, int64_t from, int64_t to,
                  const std::vector<CurvePoint>& source, int64_t offset, int emptyValue);

std::vector<CurvePoint> dynamicsCurve (const std::vector<PitchFrame>& frames, double originalRate);

/** Pitch bend for scoops (first 150 ms) and falls (last 200 ms) that the articulation doesn't already play. */
std::vector<CurvePoint> bendCurve (const std::vector<Note>& notes, const std::vector<Gesture>& g,
                                   const std::vector<PitchFrame>& frames, double originalRate, const InstrumentProfile& p);

/** Gestures → articulations → curves. */
Performance mapPerformance (const std::vector<Note>& notes, const std::vector<PitchFrame>& frames, const Take& take, const InstrumentProfile& p,
                            const std::vector<float>& envelope = {}, Style style = Style::Original);
} // namespace v2l
