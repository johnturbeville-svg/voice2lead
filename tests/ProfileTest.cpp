#include <juce_core/juce_core.h>
#include "mapping/Profile.h"

using v2l::Articulation;

struct ProfileTest : juce::UnitTest
{
    ProfileTest() : juce::UnitTest ("Profile", "v2l") {}

    static int ks (const v2l::InstrumentProfile& p, Articulation a) { return p.keyswitch[(size_t) a]; }

    void runTest() override
    {
        beginTest ("defaultsMatchJohnsKontakt");
        {
            auto p = v2l::soloTenorDefault();
            expect (p.confirmed);
            expectEquals (ks (p, Articulation::NonVibrato), 12);    // C-1
            expectEquals (ks (p, Articulation::Vibrato), 13);       // C#-1
            expectEquals (ks (p, Articulation::FoPiCre2Beat), 14);  // D-1
            expectEquals (ks (p, Articulation::GraceVibrato), 16);  // E-1
            expectEquals (ks (p, Articulation::Grace), 15);         // D#-1
            expectEquals (ks (p, Articulation::Growl), 17);         // F-1
            expectEquals (ks (p, Articulation::Staccato), 18);      // F#-1
            expectEquals (ks (p, Articulation::Rip), 19);           // G-1
            expectEquals (ks (p, Articulation::MarcatoMedium), 20); // G#-1
            for (auto a : { Articulation::MarcatoLong, Articulation::Staccatissimo, Articulation::Fall })
                expectEquals (ks (p, a), -1);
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
            expectEquals (ks (q, Articulation::Staccato), 18);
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
            expect (q.confirmed, "unchanged");
            expectEquals (ks (q, Articulation::Vibrato), 13);
        }

        beginTest ("nonNumericValuesKeepDefaultsAndWarn");
        {
            auto q = v2l::soloTenorDefault();
            juce::StringArray warnings;
            expect (v2l::profileFromJson (R"({"bendRangeSemitones": "two", "keyswitches": {"Vibrato": "C#-1", "Staccato": null, "Rip": true, "Grace": 19.0}})", q, &warnings));
            expectEquals (ks (q, Articulation::Vibrato), 13);
            expectEquals (ks (q, Articulation::Staccato), 18);
            expectEquals (ks (q, Articulation::Rip), 19);
            expectEquals (ks (q, Articulation::Grace), 19);
            expectEquals (q.bendRangeSemitones, 2);
            for (auto* key : { "Vibrato", "Staccato", "Rip", "bendRangeSemitones" })
                expect (warnings.joinIntoString (" ").contains (key), juce::String ("warns about ") + key);
        }

        beginTest ("otherInstruments");
        {
            const auto tuba = v2l::defaultProfile (v2l::Instrument::Tuba);
            expect (! tuba.confirmed, "only the tenor has been checked against Kontakt");
            expect (tuba.name == "Tuba");
            expect (tuba.highNote < 64 && tuba.lowNote < 30, "tuba sits low");
            const auto trumpet = v2l::defaultProfile (v2l::Instrument::Trumpet);
            expect (trumpet.lowNote > 44 && trumpet.highNote > 76, "trumpet sits above the tenor");
            expectEquals (ks (trumpet, Articulation::Vibrato), 13, "same slots as the tenor to start");
            expect (v2l::defaultProfile (v2l::Instrument::TenorSax).confirmed);
            expect (trumpet.confirmed && v2l::slotArticulation (trumpet, 8) == Articulation::Count, "Kontakt's factory panel: G#-1 empty");
            const auto alto = v2l::defaultProfile (v2l::Instrument::AltoSax), bari = v2l::defaultProfile (v2l::Instrument::BaritoneSax);
            expect (alto.name == "Alto Sax" && alto.lowNote == 49 && alto.highNote == 81, "alto: Kontakt's C#2..A4");
            expect (bari.confirmed && bari.lowNote == 36 && bari.highNote == 68, "bari: Kontakt's C1..G#3");
        }

        beginTest ("slots");
        {
            auto p = v2l::soloTenorDefault();
            expect (v2l::slotArticulation (p, 0) == Articulation::NonVibrato);
            expect (v2l::slotArticulation (p, 8) == Articulation::MarcatoMedium);
            v2l::setSlotArticulation (p, 8, Articulation::Staccatissimo); // G#-1: Marcato Medium → Staccatissimo
            expectEquals (ks (p, Articulation::Staccatissimo), 20);
            expectEquals (ks (p, Articulation::MarcatoMedium), -1);
            v2l::setSlotArticulation (p, 0, Articulation::Vibrato); // moves Vibrato from C#-1 to C-1
            expectEquals (ks (p, Articulation::Vibrato), 12);
            expectEquals (ks (p, Articulation::NonVibrato), -1);
            expect (v2l::slotArticulation (p, 1) == Articulation::Count, "C#-1 is now empty");
            v2l::setSlotArticulation (p, 2, Articulation::Count);
            expectEquals (ks (p, Articulation::FoPiCre2Beat), -1);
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
