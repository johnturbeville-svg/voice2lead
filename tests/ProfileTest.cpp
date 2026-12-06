#include <juce_core/juce_core.h>
#include "mapping/Profile.h"

using v2l::Articulation;

struct ProfileTest : juce::UnitTest
{
    ProfileTest() : juce::UnitTest ("Profile", "v2l") {}

    static int ks (const v2l::InstrumentProfile& p, Articulation a) { return p.keyswitch[(size_t) a]; }

    void runTest() override
    {
        beginTest ("defaultsAreProvisional");
        {
            auto p = v2l::soloTenorDefault();
            expect (! p.confirmed);
            for (int i = 0; i < (int) Articulation::Count; ++i) expectEquals (ks (p, (Articulation) i), 12 + i);
            expectEquals (p.lowNote, 44);
            expectEquals (p.highNote, 76);
        }

        beginTest ("jsonRoundTrip");
        {
            auto p = v2l::soloTenorDefault();
            p.confirmed = true;
            p.keyswitch[(size_t) Articulation::Vibrato] = 25;
            p.keyswitch[(size_t) Articulation::Fall] = -1;
            p.latching = false;
            auto q = v2l::soloTenorDefault();
            expect (v2l::profileFromJson (v2l::profileToJson (p), q));
            expect (q.confirmed);
            expect (! q.latching);
            expectEquals (ks (q, Articulation::Vibrato), 25);
            expectEquals (ks (q, Articulation::Fall), -1);
            expectEquals (ks (q, Articulation::Staccato), 16);
        }

        beginTest ("partialJsonKeepsDefaults");
        {
            auto q = v2l::soloTenorDefault();
            expect (v2l::profileFromJson (R"({"confirmed": true, "keyswitches": {"Vibrato": 30}})", q));
            expect (q.confirmed);
            expectEquals (ks (q, Articulation::Vibrato), 30);
            expectEquals (ks (q, Articulation::NonVibrato), 12);
            expectEquals (q.bendRangeSemitones, 2);
        }

        beginTest ("brokenJsonRejected");
        {
            auto q = v2l::soloTenorDefault();
            expect (! v2l::profileFromJson ("{not json", q));
            expect (! q.confirmed);
            expectEquals (ks (q, Articulation::Vibrato), 13);
        }

        beginTest ("unavailableArticulation");
        {
            auto q = v2l::soloTenorDefault();
            expect (v2l::profileFromJson (R"({"keyswitches": {"Rip": -1}})", q));
            expectEquals (ks (q, Articulation::Rip), -1);
        }
    }
};

static ProfileTest profileTest;
