#include "Drums.h"
#include "analysis/Onsets.h"
#include "analysis/Resample.h"
#include <algorithm>
#include <cmath>

namespace v2l
{
std::vector<DrumHit> detectDrums (const Take& take, const AnalysisResult& r)
{
    constexpr double rate = 16000.0;
    const auto x = toAnalysisRate (take.audio, take.sampleRate, rate);
    const auto onsets = detectOnsets (r.frames, 6.0f, 0.05);

    struct Raw { int64_t sample; DrumKind kind; float peak; };
    std::vector<Raw> raw;
    const double lowCoef = 1.0 - std::exp (-2.0 * 3.14159265358979 * 200.0 / rate);
    for (double t : onsets)
    {
        const auto a = (size_t) std::max (0.0, (t - 0.01) * rate), b = std::min (x.size(), (size_t) ((t + 0.04) * rate));
        if (b <= a + 16) continue;
        double energy = 0, low = 0, lp = 0;
        int crossings = 0;
        float peak = 0;
        for (size_t i = a; i < b; ++i)
        {
            lp += lowCoef * (x[i] - lp);
            energy += (double) x[i] * x[i];
            low += lp * lp;
            peak = std::max (peak, std::abs (x[i]));
            if (i > a && (x[i] < 0) != (x[i - 1] < 0)) ++crossings;
        }
        if (energy <= 1e-12) continue;
        const double lowShare = low / energy, zcr = (double) crossings / (double) (b - a);
        const auto kind = (lowShare >= 0.5 && zcr < 0.1) ? DrumKind::Kick
                        : (zcr >= 0.3 && lowShare < 0.15) ? DrumKind::HiHat
                                                          : DrumKind::Snare;
        raw.push_back ({ (int64_t) std::llround (t * take.sampleRate), kind, peak });
    }

    float loudest = 0;
    for (auto& h : raw) loudest = std::max (loudest, h.peak);
    std::vector<DrumHit> out;
    for (auto& h : raw)
    {
        // Velocity on a 36 dB range below the loudest hit of the take.
        const float db = 20.0f * std::log10 (std::max (h.peak, 1e-6f) / std::max (loudest, 1e-6f));
        out.push_back ({ h.sample, h.kind, std::clamp ((int) std::lround (127.0f + db / 36.0f * 100.0f), 1, 127) });
    }
    return out;
}

juce::String drumMapToJson (const DrumMap& m)
{
    auto* o = new juce::DynamicObject();
    o->setProperty ("_help", "MIDI note for each beatbox sound (General MIDI: kick 36, snare 38, closed hi-hat 42). "
                             "Change them to match CONGA LINE, DRUMLINE, BACKBEAT or any drum plugin.");
    o->setProperty ("kick", m.kick);
    o->setProperty ("snare", m.snare);
    o->setProperty ("hihat", m.hihat);
    return juce::JSON::toString (juce::var (o));
}

bool drumMapFromJson (const juce::String& json, DrumMap& out, juce::StringArray* warnings)
{
    const auto v = juce::JSON::parse (json);
    if (! v.isObject()) return false;
    auto m = out;
    for (auto [key, field] : { std::pair<const char*, int*> { "kick", &m.kick }, { "snare", &m.snare }, { "hihat", &m.hihat } })
    {
        if (! v.hasProperty (key)) continue;
        const auto x = v[key];
        if (x.isInt() || x.isInt64() || x.isDouble()) *field = juce::jlimit (0, 127, (int) x);
        else if (warnings != nullptr) warnings->add (key); // "D1" or null would become note 0
    }
    out = m;
    return true;
}

Notes drumNotes (const std::vector<DrumHit>& hits, const DrumMap& map, double sampleRate)
{
    Notes out;
    const auto len = (int64_t) (0.06 * sampleRate);
    for (size_t i = 0; i < hits.size(); ++i)
    {
        Note n {};
        n.id = (int) i;
        n.startSample = hits[i].sample;
        n.endSample = i + 1 < hits.size() ? std::min (hits[i].sample + len, hits[i + 1].sample) : hits[i].sample + len;
        n.endSample = std::max (n.endSample, n.startSample + 1);
        n.midiPitch = map.noteFor (hits[i].kind);
        n.velocity = hits[i].velocity;
        n.confidence = 1.0f;
        out.push_back (n);
    }
    return out;
}
} // namespace v2l
