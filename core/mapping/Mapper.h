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
enum class Style { Original, ModernJazz, FiftiesJazz, Blues, Latin, Reggae, DeltaBlues, AfroCuban, Salsa, Reggaeton, Funk, BigBand, Count }; // append only: projects store the index
const char* styleName (Style);
struct StylePreset { FeelGrid grid; float strength, swing; SnapType snap; }; // strength and swing in percent
StylePreset stylePreset (Style);

/** When each articulation is played: John's Triggers panel. A style fills these in (triggersFor); he can then change any. */
struct Triggers
{
    double staccatissimoMax = 0.08, staccatoMax = 0.15; // detached notes shorter than these (s)
    double vibratoMinSec = 0;       // sung vibrato on a shorter note plays plain
    double addVibratoSec = 0;       // held notes this long get vibrato even if none was sung (0 = off)
    float graceMinCents = 80;       // smallest scoop that becomes a Grace
    float ripMinCents = 200;        // scoops bigger than this become a Rip
    double marcatoMinSec = 0.25;    // accented notes at least this long become Marcato
    enum class Growl { Off, WhenSung, SungAndAccents } growl = Growl::WhenSung;
    bool ornaments = true;          // runs of very short notes become clean turns and trills
    double ornamentMaxSec = 0.16;   // "very short"
    double maxNoteSec = 0;          // longer notes are cut to this (0 = off): stops a wobbly held note running on
    bool operator== (const Triggers&) const;
};
Triggers triggersFor (Style);

/** Picks the Session Horns articulation for a note, then falls back to one the profile has. */
Articulation chooseArticulation (const Note& n, const Gesture& g, double lengthSec, double gapAfterSec, const InstrumentProfile& p,
                                 double bpm = 120.0, const Triggers& t = {});

/** Runs of short legato notes that alternate between two pitches a step apart (a trill, 4+ notes) or circle a main
    note (a turn, 4-5 notes) are made even: equal lengths, legato, plain. A trill becomes one Sax Trill note when the
    profile has that keyswitch. notes and gestures stay one-to-one. */
void structureOrnaments (std::vector<Note>& notes, std::vector<Gesture>& gestures, double originalRate, double maxShortSec,
                         const InstrumentProfile& p);

/** a if the profile has a keyswitch for it, else the nearest available fallback (ending at NonVibrato). */
Articulation availableOrFallback (Articulation a, const InstrumentProfile& p);

/** Everything the MIDI clip needs beyond plain notes. */
struct Performance
{
    std::vector<Note> notes;          // with articulations set
    std::vector<Gesture> gestures;    // one per note
    std::vector<CurvePoint> dynamics; // CC values 20..127
    std::vector<CurvePoint> bend;     // pitch wheel -8192..8191, 0 = centre
    int octaveShift = 0;              // whole octaves the sung line was moved to suit the instrument
};

/** Whole octaves (-3..+3) to move a sung line by so the most notes fall in [low, high]. Then the line's middle note
    should sit in the middle two-thirds of the range (the horn's comfortable register); then the smaller move wins. */
int bestOctaveShift (const std::vector<Note>& notes, int low, int high);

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
                            const std::vector<float>& envelope = {}, const Triggers& t = {});
} // namespace v2l
