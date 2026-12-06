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

        beginTest ("nonNumericValuesKeepDefaultsAndWarn");
        {
            auto q = v2l::soloTenorDefault();
            juce::StringArray warnings;
            expect (v2l::profileFromJson (R"({"bendRangeSemitones": "two", "keyswitches": {"Vibrato": "C#-1", "Staccato": null, "Rip": true, "Grace": 19.0}})", q, &warnings));
            expectEquals (ks (q, Articulation::Vibrato), 13);
            expectEquals (ks (q, Articulation::Staccato), 16);
            expectEquals (ks (q, Articulation::Rip), 18);
            expectEquals (ks (q, Articulation::Grace), 19);
            expectEquals (q.bendRangeSemitones, 2);
            for (auto* key : { "Vibrato", "Staccato", "Rip", "bendRangeSemitones" })
                expect (warnings.joinIntoString (" ").contains (key), juce::String ("warns about ") + key);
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
