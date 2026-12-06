#include "Mapper.h"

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
            case A::NonVibrato:    return A::NonVibrato; // nothing to fall back to: the KS is simply not sent
            default:               a = A::NonVibrato; break;
        }
    }
    return a;
}

Articulation chooseArticulation (const Note&, const Gesture& g, double lengthSec, double gapAfterSec, const InstrumentProfile& p)
{
    using A = Articulation;
    auto pick = [&]
    {
        const bool detached = gapAfterSec >= 0.03;
        if (detached && lengthSec < 0.08) return A::Staccatissimo;
        if (detached && lengthSec < 0.15) return A::Staccato;
        if (g.scoopCents < -200.0f) return A::Rip;
        if (g.scoopCents >= -150.0f && g.scoopCents <= -80.0f) return A::Grace;
        if (g.vibrato) return A::Vibrato;
        if (g.accent && lengthSec >= 0.6) return A::MarcatoLong;
        if (g.accent && lengthSec >= 0.25) return A::MarcatoMedium;
        if (g.fallCents < -200.0f) return A::Fall;
        return A::NonVibrato;
    };
    return availableOrFallback (pick(), p);
}
} // namespace v2l
