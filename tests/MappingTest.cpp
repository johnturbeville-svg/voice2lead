#include "TestProfile.h"
#include <juce_core/juce_core.h>
#include "mapping/Mapper.h"

using v2l::Articulation;

struct MappingTest : juce::UnitTest
{
    MappingTest() : juce::UnitTest ("Mapping", "v2l") {}

    void runTest() override
    {
        const auto p = everyArticulation();
        const v2l::Note n { 0, 0, 48000, 60, 0.9f, 100, false };
        auto choose = [&] (v2l::Gesture g, double len, double gapAfter = 1.0, const v2l::InstrumentProfile* prof = nullptr)
        { return v2l::chooseArticulation (n, g, len, gapAfter, prof ? *prof : p); };
        auto is = [&] (Articulation got, Articulation want, const char* what)
        { expect (got == want, juce::String (what) + ": got " + v2l::articulationName (got)); };

        beginTest ("johnsPatch"); // the nine Kontakt slots: no Staccatissimo, Marcato Long or Fall
        {
            const auto john = v2l::soloTenorDefault();
            v2l::Gesture accent, fall;
            accent.accent = true;
            fall.fallCents = -500.0f;
            is (choose ({}, 0.07, 1.0, &john), Articulation::Staccato, "0.07 s");
            is (choose (accent, 0.8, 1.0, &john), Articulation::MarcatoMedium, "0.8 s accent");
            is (choose (fall, 1.0, 1.0, &john), Articulation::NonVibrato, "big fall");
        }

        beginTest ("shortNotes");
        is (choose ({}, 0.07), Articulation::Staccatissimo, "0.07 s");
        is (choose ({}, 0.12), Articulation::Staccato, "0.12 s");
        is (choose ({}, 0.12, 0.0), Articulation::NonVibrato, "0.12 s joined");

        beginTest ("vibratoNote");
        {
            v2l::Gesture g;
            g.vibrato = true;
            is (choose (g, 1.0), Articulation::Vibrato, "vibrato");
        }

        beginTest ("marcatoByLength");
        {
            v2l::Gesture g;
            g.accent = true;
            is (choose (g, 0.4), Articulation::MarcatoMedium, "0.4 s accent");
            is (choose (g, 0.8), Articulation::MarcatoLong, "0.8 s accent");
        }

        beginTest ("ripAndGrace");
        {
            v2l::Gesture g;
            g.scoopCents = -300;
            is (choose (g, 0.5), Articulation::Rip, "-300");
            g.scoopCents = -100;
            is (choose (g, 0.5), Articulation::Grace, "-100");
            g.scoopCents = -60;
            is (choose (g, 0.5), Articulation::NonVibrato, "-60");
        }

        beginTest ("graceVibratoGrowlVibratoAndSwell");
        {
            v2l::Gesture g;
            g.scoopCents = -100;
            g.vibrato = true;
            is (choose (g, 0.8), Articulation::GraceVibrato, "grace scoop + vibrato");
            v2l::Gesture gr;
            gr.growl = gr.vibrato = true;
            is (choose (gr, 0.8), Articulation::GrowlVibrato, "growl + vibrato");
            v2l::Gesture sw;
            sw.swell = true;
            is (choose (sw, 1.0), Articulation::FoPiCre2Beat, "1 s swell at 120 = 2 beats");
            is (v2l::chooseArticulation (n, sw, 2.0, 1.0, p, 120.0), Articulation::FoPiCre4Beat, "2 s swell at 120 = 4 beats");
            const auto john = v2l::soloTenorDefault(); // slot 3 has FoPiCre 2Beat only; no Growl Vibrato
            is (v2l::chooseArticulation (n, sw, 2.0, 1.0, john, 120.0), Articulation::FoPiCre2Beat, "4-beat swell on John's patch");
            is (choose (gr, 0.8, 1.0, &john), Articulation::Growl, "growl vibrato falls back to growl");
        }

        beginTest ("stylesLeanTheChoices");
        {
            using S = v2l::Style;
            auto in = [&] (S s, v2l::Gesture g, double len, double gap = 1.0) { return v2l::chooseArticulation (n, g, len, gap, p, 120.0, s); };
            v2l::Gesture plain, vib, accent;
            vib.vibrato = true;
            accent.accent = true;
            is (in (S::Original, plain, 0.8), Articulation::NonVibrato, "original: no vibrato sung, none played");
            is (in (S::FiftiesJazz, plain, 0.8), Articulation::Vibrato, "50s jazz: held note gets vibrato");
            is (in (S::ModernJazz, vib, 0.4), Articulation::NonVibrato, "modern jazz: short note plays straight");
            is (in (S::ModernJazz, vib, 0.9), Articulation::Vibrato, "modern jazz: long note keeps its vibrato");
            is (in (S::Blues, accent, 0.5), Articulation::Growl, "blues: a dug-in accent growls");
            is (in (S::Latin, plain, 0.2), Articulation::Staccato, "latin: 0.2 s detached is staccato");
            is (in (S::Original, plain, 0.2), Articulation::NonVibrato, "original: 0.2 s stays plain");
            v2l::Gesture growl;
            growl.growl = true;
            is (in (S::Reggae, growl, 0.8), Articulation::NonVibrato, "reggae: no growl");
            expect (v2l::stylePreset (S::Blues).snap == v2l::SnapType::Blues);
            expect (v2l::stylePreset (S::FiftiesJazz).swing > v2l::stylePreset (S::ModernJazz).swing, "50s jazz swings harder");
        }

        beginTest ("fallNote");
        {
            v2l::Gesture g;
            g.fallCents = -300;
            is (choose (g, 0.6), Articulation::Fall, "fall");
        }

        beginTest ("bigFallBeatsVibratoAndMarcato");
        {
            v2l::Gesture g;
            g.fallCents = -300;
            g.vibrato = true;
            is (choose (g, 1.0), Articulation::Fall, "vibrato + fall");
            g.vibrato = false;
            g.accent = true;
            is (choose (g, 1.0), Articulation::Fall, "marcato + fall");
        }

        beginTest ("fallsBackWhenUnavailable");
        {
            auto q = p;
            q.keyswitch[(size_t) Articulation::Rip] = -1;
            is (v2l::availableOrFallback (Articulation::Rip, q), Articulation::Grace, "no rip");
            q.keyswitch[(size_t) Articulation::Grace] = -1;
            is (v2l::availableOrFallback (Articulation::Rip, q), Articulation::NonVibrato, "no rip, no grace");
            q.keyswitch[(size_t) Articulation::Staccatissimo] = -1;
            is (v2l::availableOrFallback (Articulation::Staccatissimo, q), Articulation::Staccato, "no staccatissimo");
            q.keyswitch[(size_t) Articulation::MarcatoLong] = -1;
            is (v2l::availableOrFallback (Articulation::MarcatoLong, q), Articulation::MarcatoMedium, "no marcato long");
            v2l::Gesture g;
            g.scoopCents = -300;
            is (choose (g, 0.5, 1.0, &q), Articulation::NonVibrato, "choose uses fallback");
        }
    }
};

static MappingTest mappingTest;
