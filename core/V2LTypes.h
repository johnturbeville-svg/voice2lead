#pragma once

#include <cstdint>
#include <iterator>
#include <vector>

namespace v2l
{
/** Host transport info captured when recording starts. valid == false means none (standalone, file load). */
struct HostPosition
{
    bool valid = false;
    double ppqAtStart = 0;
    double barStartPpq = 0; // start of the bar the take began in, so the clip can be dropped on that bar
    double bpm = 120;
    int tsNum = 4, tsDen = 4;
};

/** One mono voice recording at its original sample rate. */
struct Take
{
    double sampleRate = 48000;
    std::vector<float> audio;
    HostPosition pos;
};

/** One analysis frame. f0Hz == 0 means unvoiced. */
struct PitchFrame
{
    double timeSec;
    float f0Hz;
    float confidence;
    float rmsDb;
    float zcr; // zero crossings per sample over the 20 ms level window (high for "t", "s", hi-hats)
};

/** Session Horns style articulations. Order matters: it is the order of the default keyswitches. */
enum class Articulation { NonVibrato, Vibrato, MarcatoLong, MarcatoMedium, Staccato, Staccatissimo, Rip, Grace, Fall, Growl,
                          GraceVibrato, GrowlVibrato, FoPiCre2Beat, FoPiCre4Beat, TrillSemi, TrillWhole,
                          Count }; // new ones go last: saved projects store the index

/** Name used as the JSON key in instrument profiles. */
inline const char* articulationName (Articulation a)
{
    static const char* names[] = { "NonVibrato", "Vibrato", "MarcatoLong", "MarcatoMedium", "Staccato", "Staccatissimo", "Rip", "Grace", "Fall", "Growl",
                                   "GraceVibrato", "GrowlVibrato", "FoPiCre2Beat", "FoPiCre4Beat", "SaxTrillSemi", "SaxTrillWhole" };
    static_assert (std::size (names) == (size_t) Articulation::Count);
    return a < Articulation::Count ? names[(int) a] : "";
}

/** The name Kontakt's Session Horns keyswitch menu shows. */
inline const char* articulationLabel (Articulation a)
{
    static const char* labels[] = { "Non Vibrato", "Vibrato", "Marcato Long", "Marcato Medium", "Staccato", "Staccatissimo", "Rips", "Grace",
                                    "Fall (pitch bend)", "Growl", "Grace Vibrato", "Growl Vibrato", "FoPiCre 2Beat", "FoPiCre 4Beat",
                                    "Sax Trill Semi", "Sax Trill Whole" };
    static_assert (std::size (labels) == (size_t) Articulation::Count);
    return a < Articulation::Count ? labels[(int) a] : "";
}

/** Short label drawn on note bars ("" for plain sustain). */
inline const char* articulationTag (Articulation a)
{
    static const char* tags[] = { "", "vib", "marc", "marc", "stac", "stacc", "rip", "grace", "fall", "growl",
                                  "grace vib", "growl vib", "fp<", "fp<", "tr", "tr" };
    static_assert (std::size (tags) == (size_t) Articulation::Count);
    return a < Articulation::Count ? tags[(int) a] : "";
}

/** A controller value at a time in original-rate samples (CC11 0..127, or pitch bend -8192..8191). */
struct CurvePoint
{
    int64_t sample;
    int value;
};

/** A detected note. Times are in original-rate samples from the start of the take. */
struct Note
{
    int id;
    int64_t startSample, endSample;
    int midiPitch;
    float confidence;
    int velocity;
    bool lowConfidence;
    Articulation articulation = Articulation::NonVibrato;
    float centsOff = 0; // sung pitch minus midiPitch, in cents (median over the note)
    bool slurredIn = false; // joined to the previous note with no new attack (played legato)
    int curveTake = 0;       // comping: a note borrowed from a kept take (its id) plays that take's dynamics and bends,
    int64_t curveOffset = 0; //          shifted by curveOffset samples; 0 = this take's own
};
} // namespace v2l
