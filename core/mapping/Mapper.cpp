#include "Mapper.h"
#include "analysis/Onsets.h"
#include <juce_core/juce_core.h>
#include <algorithm>
#include <iterator>
#include <cmath>

namespace v2l
{
namespace
{
bool has (Articulation a, const InstrumentProfile& p) { return p.keyswitch[(size_t) a] >= 0; }
} // namespace

Articulation availableOrFallback (Articulation a, const InstrumentProfile& p)
{
    using A = Articulation;
    for (int guard = 0; guard < (int) A::Count && ! has (a, p); ++guard)
    {
        switch (a)
        {
            case A::Staccatissimo: a = A::Staccato; break;
            case A::MarcatoLong:   a = has (A::MarcatoMedium, p) ? A::MarcatoMedium : A::NonVibrato; break;
            case A::MarcatoMedium: a = has (A::MarcatoLong, p) ? A::MarcatoLong : A::NonVibrato; break;
            case A::Rip:           a = A::Grace; break;
            case A::Growl:         a = A::NonVibrato; break;
            case A::GraceVibrato:  a = A::Grace; break;
            case A::GrowlVibrato:  a = A::Growl; break;
            case A::FoPiCre2Beat:  a = has (A::FoPiCre4Beat, p) ? A::FoPiCre4Beat : A::NonVibrato; break;
            case A::FoPiCre4Beat:  a = has (A::FoPiCre2Beat, p) ? A::FoPiCre2Beat : A::NonVibrato; break;
            case A::NonVibrato:    return A::NonVibrato; // nothing to fall back to: the KS is simply not sent
            default:               a = A::NonVibrato; break;
        }
    }
    return a;
}

const char* styleName (Style s)
{
    static const char* names[] = { "Original", "Modern Jazz", "50s Jazz", "Blues", "Latin", "Reggae" };
    static_assert (std::size (names) == (size_t) Style::Count);
    return s < Style::Count ? names[(int) s] : "";
}

StylePreset stylePreset (Style s)
{
    using G = FeelGrid;
    using S = SnapType;
    switch (s)
    {
        case Style::ModernJazz:  return { G::Eighth, 50, 45, S::Off };              // light swing, chromatic lines
        case Style::FiftiesJazz: return { G::Eighth, 60, 70, S::Off };              // deep swing
        case Style::Blues:       return { G::EighthTriplet, 50, 0, S::Blues };      // shuffle on the triplet grid
        case Style::Latin:       return { G::Sixteenth, 75, 0, S::Minor };          // tight, straight sixteenths
        case Style::Reggae:      return { G::Eighth, 60, 20, S::MinorPentatonic };  // laid back, a touch of lilt
        default:                 return { G::Off, 75, 0, S::Off };                  // exactly as sung
    }
}

namespace
{
/** How a style leans the articulation choices. */
struct Lean
{
    double staccatissimoMax = 0.08, staccatoMax = 0.15; // detached notes shorter than these (s)
    double vibratoMinSec = 0;       // sung vibrato on a shorter note plays plain
    double addVibratoSec = 1e9;     // held notes this long get vibrato even if none was sung
    float graceMinCents = 80;       // smallest scoop that becomes a Grace
    bool growlOnAccent = false, allowGrowl = true;
};

Lean leanFor (Style s)
{
    Lean l;
    switch (s)
    {
        case Style::ModernJazz:  l.vibratoMinSec = 0.6; break;                          // straight tone, vibrato saved for long notes
        case Style::FiftiesJazz: l.addVibratoSec = 0.5; l.graceMinCents = 50; break;    // warm vibrato and scoops
        case Style::Blues:       l.growlOnAccent = true; l.graceMinCents = 50; break;   // dig in: growls and bends
        case Style::Latin:       l.staccatissimoMax = 0.1; l.staccatoMax = 0.25; l.vibratoMinSec = 0.8; l.allowGrowl = false; break; // punchy
        case Style::Reggae:      l.staccatoMax = 0.12; l.vibratoMinSec = 1.0; l.allowGrowl = false; break; // smooth and plain
        default: break;
    }
    return l;
}
} // namespace

Articulation chooseArticulation (const Note&, const Gesture& g, double lengthSec, double gapAfterSec, const InstrumentProfile& p, double bpm,
                                 Style style)
{
    using A = Articulation;
    const auto lean = leanFor (style);
    const bool vibrato = (g.vibrato && lengthSec >= lean.vibratoMinSec) || lengthSec >= lean.addVibratoSec;
    auto pick = [&]
    {
        const bool detached = gapAfterSec >= 0.03;
        if (detached && lengthSec < lean.staccatissimoMax) return A::Staccatissimo;
        if (detached && lengthSec < lean.staccatoMax) return A::Staccato;
        if (g.scoopCents < -200.0f) return A::Rip;
        if (g.scoopCents >= -150.0f && g.scoopCents <= -lean.graceMinCents) return vibrato ? A::GraceVibrato : A::Grace;
        if (g.fallCents < -100.0f * (float) p.bendRangeSemitones) return A::Fall; // too big to bend: needs the Fall samples
        if (g.swell) return lengthSec * bpm / 60.0 >= 3.0 ? A::FoPiCre4Beat : A::FoPiCre2Beat; // the samples swell over 2 or 4 beats
        if (lean.allowGrowl && (g.growl || (lean.growlOnAccent && g.accent && lengthSec >= 0.4))) return vibrato ? A::GrowlVibrato : A::Growl;
        if (vibrato) return A::Vibrato;
        if (g.accent && lengthSec >= 0.6) return A::MarcatoLong;
        if (g.accent && lengthSec >= 0.25) return A::MarcatoMedium;
        return A::NonVibrato;
    };
    return availableOrFallback (pick(), p);
}
std::vector<CurvePoint> dynamicsCurve (const std::vector<PitchFrame>& frames, double originalRate)
{
    std::vector<CurvePoint> out;
    if (frames.empty()) return out;

    std::vector<float> levels;
    for (auto& f : frames) levels.push_back (f.rmsDb);
    auto sorted = levels;
    std::sort (sorted.begin(), sorted.end());
    const float top = sorted[(size_t) (0.95 * (double) (sorted.size() - 1))];
    const float gate = takeGateDb (frames);

    const int minGap = (int) std::lround (0.015 * originalRate);
    for (size_t i = 0; i < frames.size(); ++i)
    {
        if (frames[i].rmsDb < gate) continue; // silence: hold the last value
        float sum = 0;
        int n = 0;
        for (size_t k = i > 0 ? i - 1 : 0; k <= std::min (frames.size() - 1, i + 1); ++k) { sum += frames[k].rmsDb; ++n; } // 30 ms smoothing
        const float db = sum / (float) n;
        const int value = juce::jlimit (20, 127, (int) std::lround (20.0f + (db - (top - 36.0f)) / 36.0f * 107.0f));
        const auto sample = (int64_t) std::llround (frames[i].timeSec * originalRate);
        if (out.empty() || (sample - out.back().sample >= minGap && std::abs (value - out.back().value) >= 2))
            out.push_back ({ sample, value });
    }
    return out;
}

std::vector<CurvePoint> bendCurve (const std::vector<Note>& notes, const std::vector<Gesture>& g,
                                   const std::vector<PitchFrame>& frames, double originalRate, const InstrumentProfile& p)
{
    std::vector<CurvePoint> out;
    const double centsPerUnit = 100.0 * p.bendRangeSemitones / 8191.0;
    const int minGap = (int) std::lround (0.01 * originalRate);

    auto region = [&] (const Note& n, double from, double to)
    {
        for (auto& f : frames)
        {
            if (f.timeSec < from || f.timeSec >= to || f.f0Hz <= 0) continue;
            const double dev = 100.0 * (69.0 + 12.0 * std::log2 (f.f0Hz / 440.0) - n.midiPitch);
            const int value = juce::jlimit (-8192, 8191, (int) std::lround (dev / centsPerUnit));
            const auto sample = (int64_t) std::llround (f.timeSec * originalRate);
            if (out.empty() || sample - out.back().sample >= minGap) out.push_back ({ sample, value });
        }
        out.push_back ({ (int64_t) std::llround (to * originalRate), 0 }); // back to centre at the region end
    };

    for (size_t i = 0; i < notes.size() && i < g.size(); ++i)
    {
        const auto& n = notes[i];
        const auto a = n.articulation;
        const double start = (double) n.startSample / originalRate, end = (double) n.endSample / originalRate;
        const float range = 100.0f * (float) p.bendRangeSemitones;
        // Vibrato notes get no scoop bend (the vibrato samples play the start); a real fall is still bent.
        const bool playsScoop = a == Articulation::Vibrato || a == Articulation::Rip || a == Articulation::Grace
                             || a == Articulation::GraceVibrato || a == Articulation::GrowlVibrato;
        if (g[i].scoopCents < 0 && -g[i].scoopCents <= range && ! playsScoop)
            region (n, start, std::min (end, start + 0.15));
        if (g[i].fallCents < 0 && -g[i].fallCents <= range && a != Articulation::Fall) // never a clipped bend
            region (n, std::max (start + 0.15, end - 0.2), end);
    }
    return out;
}

Performance mapPerformance (const std::vector<Note>& notes, const std::vector<PitchFrame>& frames, const Take& take, const InstrumentProfile& p,
                            const std::vector<float>& envelope, Style style)
{
    Performance perf;
    perf.notes = notes;
    perf.gestures = analyzeGestures (notes, frames, take.sampleRate, envelope);
    for (size_t i = 0; i < perf.notes.size(); ++i)
    {
        auto& n = perf.notes[i];
        const double len = (double) (n.endSample - n.startSample) / take.sampleRate;
        const double gapAfter = i + 1 < perf.notes.size() ? (double) (perf.notes[i + 1].startSample - n.endSample) / take.sampleRate : 1e9;
        n.articulation = chooseArticulation (n, perf.gestures[i], len, gapAfter, p, take.pos.valid && take.pos.bpm > 0 ? take.pos.bpm : 120.0, style);
        n.slurredIn = perf.gestures[i].slurredIn; // on the note, so it survives edits
    }
    perf.dynamics = dynamicsCurve (frames, take.sampleRate);
    perf.bend = bendCurve (perf.notes, perf.gestures, frames, take.sampleRate, p);
    return perf;
}
void borrowCurve (std::vector<CurvePoint>& target, int64_t from, int64_t to,
                  const std::vector<CurvePoint>& source, int64_t offset, int emptyValue)
{
    if (to <= from) return;
    auto valueAt = [emptyValue] (const std::vector<CurvePoint>& c, int64_t s)
    {
        int v = c.empty() ? emptyValue : c.front().value;
        for (auto& p : c) { if (p.sample > s) break; v = p.value; }
        return v;
    };
    std::vector<CurvePoint> out;
    for (auto& p : target) if (p.sample < from || p.sample > to) out.push_back (p);
    out.push_back ({ from, valueAt (source, from - offset) });
    for (auto p : source)
    {
        p.sample += offset;
        if (p.sample > from && p.sample < to) out.push_back (p);
    }
    out.push_back ({ to, valueAt (target, to) });
    std::stable_sort (out.begin(), out.end(), [] (const CurvePoint& a, const CurvePoint& b) { return a.sample < b.sample; });
    target = std::move (out);
}

} // namespace v2l
