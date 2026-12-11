#include "Mapper.h"
#include <tuple>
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
    static const char* names[] = { "Original", "Modern Jazz", "50s Jazz", "Blues", "Latin", "Reggae",
                                   "Delta Blues", "Afro-Cuban", "Salsa", "Reggaeton", "Funk", "Big Band" };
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
        case Style::DeltaBlues:  return { G::Off, 75, 0, S::Blues };                // loose, as sung, bluesy notes
        case Style::AfroCuban:   return { G::Sixteenth, 70, 0, S::Off };            // clave-tight, chromatic jazz lines
        case Style::Salsa:       return { G::Sixteenth, 85, 0, S::Minor };          // locked to the montuno
        case Style::Reggaeton:   return { G::Sixteenth, 85, 0, S::Minor };          // dembow-tight stabs
        case Style::Funk:        return { G::Sixteenth, 80, 10, S::MinorPentatonic }; // tight sixteenths, a hair of swing
        case Style::BigBand:     return { G::Eighth, 60, 65, S::Off };              // swing eighths
        default:                 return { G::Off, 75, 0, S::Off };                  // exactly as sung
    }
}

int bestOctaveShift (const std::vector<Note>& notes, int low, int high)
{
    if (notes.empty()) return 0;
    std::vector<int> pitches;
    for (auto& n : notes) pitches.push_back (n.midiPitch);
    std::nth_element (pitches.begin(), pitches.begin() + (long) pitches.size() / 2, pitches.end());
    const int median = pitches[pitches.size() / 2];
    const double third = (high - low) / 6.0; // the comfortable register: the middle two-thirds of the range
    int best = 0;
    std::tuple<int, bool, int, double> bestScore { -1, false, 0, 0 };
    for (int k = -3; k <= 3; ++k)
    {
        const auto in = (int) std::count_if (notes.begin(), notes.end(), [&] (const Note& n) { return n.midiPitch + 12 * k >= low && n.midiPitch + 12 * k <= high; });
        const int m = median + 12 * k;
        // Most notes in range, then a comfortable middle, then the smallest move (as sung when it already suits), then nearest the middle.
        const std::tuple<int, bool, int, double> score { in, m >= low + third && m <= high - third, -std::abs (k), -std::abs (m - (low + high) / 2.0) };
        if (score > bestScore) { bestScore = score; best = k; }
    }
    return best;
}

bool Triggers::operator== (const Triggers& o) const
{
    using juce::exactlyEqual;
    return exactlyEqual (staccatissimoMax, o.staccatissimoMax) && exactlyEqual (staccatoMax, o.staccatoMax)
        && exactlyEqual (vibratoMinSec, o.vibratoMinSec) && exactlyEqual (addVibratoSec, o.addVibratoSec)
        && exactlyEqual (graceMinCents, o.graceMinCents) && exactlyEqual (ripMinCents, o.ripMinCents)
        && exactlyEqual (marcatoMinSec, o.marcatoMinSec) && growl == o.growl && ornaments == o.ornaments
        && exactlyEqual (ornamentMaxSec, o.ornamentMaxSec) && exactlyEqual (maxNoteSec, o.maxNoteSec);
}

Triggers triggersFor (Style s)
{
    Triggers t;
    using G = Triggers::Growl;
    switch (s)
    {
        case Style::ModernJazz:  t.vibratoMinSec = 0.6; break;                          // straight tone, vibrato saved for long notes
        case Style::FiftiesJazz: t.addVibratoSec = 0.5; t.graceMinCents = 50; break;    // warm vibrato and scoops
        case Style::Blues:       t.growl = G::SungAndAccents; t.graceMinCents = 50; break; // dig in: growls and bends
        case Style::Latin:       t.staccatissimoMax = 0.1; t.staccatoMax = 0.25; t.vibratoMinSec = 0.8; t.growl = G::Off; break; // punchy
        case Style::Reggae:      t.staccatoMax = 0.12; t.vibratoMinSec = 1.0; t.growl = G::Off; break; // smooth and plain
        case Style::DeltaBlues:  t.graceMinCents = 40; t.ripMinCents = 250; t.vibratoMinSec = 0.4; t.growl = G::SungAndAccents; break; // bent and dirty
        case Style::AfroCuban:   t.staccatissimoMax = 0.1; t.staccatoMax = 0.22; t.marcatoMinSec = 0.2; t.vibratoMinSec = 0.6; t.growl = G::Off; break;
        case Style::Salsa:       t.staccatissimoMax = 0.12; t.staccatoMax = 0.25; t.marcatoMinSec = 0.18; t.ripMinCents = 150; // bright stabs, rips up
                                 t.vibratoMinSec = 0.8; t.growl = G::Off; break;
        case Style::Reggaeton:   t.staccatissimoMax = 0.12; t.staccatoMax = 0.22; t.marcatoMinSec = 0.2; t.vibratoMinSec = 1.0; t.growl = G::Off; break;
        case Style::Funk:        t.staccatissimoMax = 0.1; t.staccatoMax = 0.22; t.marcatoMinSec = 0.15; t.ripMinCents = 150; // horn-section punches
                                 t.vibratoMinSec = 1.0; break;
        case Style::BigBand:     t.addVibratoSec = 0.6; t.marcatoMinSec = 0.2; t.ripMinCents = 150; break; // shout-chorus rips, lush long notes
        default: break;
    }
    return t;
}

Articulation chooseArticulation (const Note&, const Gesture& g, double lengthSec, double gapAfterSec, const InstrumentProfile& p, double bpm,
                                 const Triggers& t)
{
    using A = Articulation;
    const bool vibrato = (g.vibrato && lengthSec >= t.vibratoMinSec) || (t.addVibratoSec > 0 && lengthSec >= t.addVibratoSec);
    const bool growl = t.growl != Triggers::Growl::Off
                    && (g.growl || (t.growl == Triggers::Growl::SungAndAccents && g.accent && lengthSec >= 0.4));
    auto pick = [&]
    {
        const bool detached = gapAfterSec >= 0.03;
        if (detached && lengthSec < t.staccatissimoMax) return A::Staccatissimo;
        if (detached && lengthSec < t.staccatoMax) return A::Staccato;
        if (g.scoopCents < -t.ripMinCents) return A::Rip;
        if (g.scoopCents >= -t.ripMinCents && g.scoopCents <= -t.graceMinCents) return vibrato ? A::GraceVibrato : A::Grace;
        if (g.fallCents < -100.0f * (float) p.bendRangeSemitones) return A::Fall; // too big to bend: needs the Fall samples
        if (g.swell) return lengthSec * bpm / 60.0 >= 3.0 ? A::FoPiCre4Beat : A::FoPiCre2Beat; // the samples swell over 2 or 4 beats
        if (growl) return vibrato ? A::GrowlVibrato : A::Growl;
        if (vibrato) return A::Vibrato;
        if (g.accent && lengthSec >= std::max (0.6, t.marcatoMinSec)) return A::MarcatoLong;
        if (g.accent && lengthSec >= t.marcatoMinSec) return A::MarcatoMedium;
        return A::NonVibrato;
    };
    return availableOrFallback (pick(), p);
}

void structureOrnaments (std::vector<Note>& notes, std::vector<Gesture>& gestures, double rate, double maxShortSec, const InstrumentProfile& p)
{
    const auto maxShort = (int64_t) std::llround (maxShortSec * rate), maxGap = (int64_t) std::llround (0.04 * rate);
    for (size_t i = 0; i < notes.size(); ++i)
    {
        size_t j = i; // the run of short legato notes starting at i is [i, j)
        while (j < notes.size() && notes[j].endSample - notes[j].startSample < maxShort
               && (j == i || notes[j].startSample - notes[j - 1].endSample < maxGap))
            ++j;
        const int count = (int) (j - i);
        if (count < 4) continue;

        std::vector<int> pitches;
        bool steps = true; // every move is a half or whole step
        for (size_t k = i; k < j; ++k)
        {
            pitches.push_back (notes[k].midiPitch);
            if (k > i) { const int d = std::abs (notes[k].midiPitch - notes[k - 1].midiPitch); steps = steps && (d == 1 || d == 2); }
        }
        auto distinct = pitches;
        std::sort (distinct.begin(), distinct.end());
        distinct.erase (std::unique (distinct.begin(), distinct.end()), distinct.end());
        const bool trill = steps && distinct.size() == 2;
        const bool turn = steps && distinct.size() == 3 && count <= 5
                       && std::count (pitches.begin(), pitches.end(), distinct[1]) >= 2; // circles the middle (main) note
        if (! trill && ! turn) continue;

        const auto from = notes[i].startSample, to = notes[j - 1].endSample;
        const auto trillArt = distinct.size() == 2 && distinct[1] - distinct[0] == 1 ? Articulation::TrillSemi : Articulation::TrillWhole;
        for (size_t k = i; k < j; ++k) gestures[k].scoopCents = gestures[k].fallCents = 0; // the ornament is the movement
        if (trill && p.keyswitch[(size_t) trillArt] >= 0)
        {
            // One held note on the main (lower) pitch; the trill samples play the alternation.
            notes[i].endSample = to;
            notes[i].midiPitch = distinct[0];
            notes[i].articulation = trillArt;
            gestures[i].vibrato = false;
            notes.erase (notes.begin() + (long) i + 1, notes.begin() + (long) j);
            gestures.erase (gestures.begin() + (long) i + 1, gestures.begin() + (long) j);
            continue;
        }
        for (int k = 0; k < count; ++k) // written out: even and legato
        {
            auto& n = notes[i + (size_t) k];
            n.startSample = from + (to - from) * k / count;
            n.endSample = from + (to - from) * (k + 1) / count;
            n.articulation = Articulation::NonVibrato;
            if (k > 0) n.slurredIn = gestures[i + (size_t) k].slurredIn = true;
        }
        i = j - 1;
    }
    for (size_t k = 0; k < notes.size(); ++k) notes[k].id = (int) k;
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
                            const std::vector<float>& envelope, const Triggers& t)
{
    Performance perf;
    perf.notes = notes;
    if (t.maxNoteSec > 0)
        for (auto& n : perf.notes) n.endSample = std::min (n.endSample, n.startSample + (int64_t) std::llround (t.maxNoteSec * take.sampleRate));
    perf.gestures = analyzeGestures (perf.notes, frames, take.sampleRate, envelope);
    for (size_t i = 0; i < perf.notes.size(); ++i)
    {
        auto& n = perf.notes[i];
        const double len = (double) (n.endSample - n.startSample) / take.sampleRate;
        const double gapAfter = i + 1 < perf.notes.size() ? (double) (perf.notes[i + 1].startSample - n.endSample) / take.sampleRate : 1e9;
        n.articulation = chooseArticulation (n, perf.gestures[i], len, gapAfter, p, take.pos.valid && take.pos.bpm > 0 ? take.pos.bpm : 120.0, t);
        n.slurredIn = perf.gestures[i].slurredIn; // on the note, so it survives edits
    }
    if (t.ornaments) structureOrnaments (perf.notes, perf.gestures, take.sampleRate, t.ornamentMaxSec, p);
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
