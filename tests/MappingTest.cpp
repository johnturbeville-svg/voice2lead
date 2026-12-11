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
            auto in = [&] (S s, v2l::Gesture g, double len, double gap = 1.0) { return v2l::chooseArticulation (n, g, len, gap, p, 120.0, v2l::triggersFor (s)); };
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

        beginTest ("johnsTriggersOverrideTheDefaults");
        {
            auto in = [&] (const v2l::Triggers& t, v2l::Gesture g, double len, double gap = 1.0) { return v2l::chooseArticulation (n, g, len, gap, p, 120.0, t); };
            v2l::Triggers t;
            v2l::Gesture plain, vib, accent, growl, scoop;
            vib.vibrato = true;
            accent.accent = true;
            growl.growl = true;
            scoop.scoopCents = -120;
            t.staccatoMax = 0.3;
            is (in (t, plain, 0.25), Articulation::Staccato, "staccato under 0.3 s");
            t.vibratoMinSec = 1.0;
            is (in (t, vib, 0.8), Articulation::NonVibrato, "vibrato only from 1 s");
            t.addVibratoSec = 2.0;
            is (in (t, plain, 2.5), Articulation::Vibrato, "added vibrato after 2 s");
            t.ripMinCents = 100;
            is (in (t, scoop, 0.5), Articulation::Rip, "rip from 100 cents");
            t.marcatoMinSec = 0.5;
            is (in (t, accent, 0.4), Articulation::NonVibrato, "marcato only from 0.5 s");
            t.growl = v2l::Triggers::Growl::Off;
            is (in (t, growl, 0.8), Articulation::NonVibrato, "growl off");
        }

        beginTest ("trillsAndTurnsAreStructured");
        {
            const double sr = 1000; // 1 sample = 1 ms
            auto run = [] (std::initializer_list<std::pair<int, int>> pitchAndLengthMs)
            {
                std::vector<v2l::Note> notes;
                int64_t t = 0;
                for (auto [pitch, len] : pitchAndLengthMs)
                {
                    v2l::Note x { (int) notes.size(), t, t + len, pitch, 0.9f, 100, false };
                    notes.push_back (x);
                    t += len + 5; // tiny gaps, as sung
                }
                return notes;
            };
            auto plainProfile = p;
            plainProfile.keyswitch[(size_t) Articulation::TrillSemi] = plainProfile.keyswitch[(size_t) Articulation::TrillWhole] = -1;

            // A ragged whole-step trill, then a held note: written out evenly, legato.
            auto notes = run ({ { 60, 70 }, { 62, 110 }, { 60, 60 }, { 62, 100 }, { 60, 90 }, { 60, 800 } });
            std::vector<v2l::Gesture> g (notes.size());
            v2l::structureOrnaments (notes, g, sr, 0.13, plainProfile);
            expectEquals ((int) notes.size(), 6);
            expectEquals ((int) (notes[1].endSample - notes[1].startSample), (int) (notes[3].endSample - notes[3].startSample));
            expect (notes[2].slurredIn && notes[1].endSample == notes[2].startSample, "legato and even");
            expectEquals ((int) notes[0].startSample, 0);
            expectEquals ((int) notes[4].endSample, 70 + 110 + 60 + 100 + 90 + 4 * 5);
            expectEquals ((int) (notes[5].endSample - notes[5].startSample), 800, "the held note is left alone");

            // Same trill with a Sax Trill Whole keyswitch: one trill note on the lower pitch.
            notes = run ({ { 60, 70 }, { 62, 110 }, { 60, 60 }, { 62, 100 }, { 60, 90 }, { 60, 800 } });
            g.assign (notes.size(), {});
            v2l::structureOrnaments (notes, g, sr, 0.13, p);
            expectEquals ((int) notes.size(), 2);
            expectEquals ((int) g.size(), 2);
            is (notes[0].articulation, Articulation::TrillWhole, "trill keyswitch");
            expectEquals (notes[0].midiPitch, 60);
            expectEquals (notes[1].id, 1);

            // A turn around D (E D C# D): even, legato.
            notes = run ({ { 64, 60 }, { 62, 100 }, { 61, 80 }, { 62, 120 }, { 64, 600 } });
            g.assign (notes.size(), {});
            v2l::structureOrnaments (notes, g, sr, 0.13, p);
            expectEquals ((int) notes.size(), 5);
            expectWithinAbsoluteError ((int) (notes[0].endSample - notes[0].startSample), (int) (notes[2].endSample - notes[2].startSample), 1);
            expect (notes[3].slurredIn && notes[3].endSample == 60 + 100 + 80 + 120 + 3 * 5, "even, legato, same span");

            // A fast run up a scale is not an ornament: untouched.
            notes = run ({ { 60, 80 }, { 62, 80 }, { 64, 80 }, { 65, 80 }, { 67, 80 } });
            const auto before = notes;
            g.assign (notes.size(), {});
            v2l::structureOrnaments (notes, g, sr, 0.13, p);
            expect (notes.size() == before.size() && notes[2].startSample == before[2].startSample, "scale run untouched");
        }

        beginTest ("octaveFitsTheHorn");
        {
            auto line = [] (std::initializer_list<int> pitches)
            {
                std::vector<v2l::Note> notes;
                for (int p : pitches) notes.push_back ({ (int) notes.size(), 0, 100, p, 0.9f, 100, false });
                return notes;
            };
            const auto voice = line ({ 50, 53, 55, 57, 60, 62 }); // a man's voice, D3 to D4
            expectEquals (v2l::bestOctaveShift (voice, 44, 76), 0, "tenor sax: as sung");
            expectEquals (v2l::bestOctaveShift (voice, 52, 89), 1, "trumpet: up one");
            expectEquals (v2l::bestOctaveShift (voice, 26, 60), -1, "tuba: down one");
            expectEquals (v2l::bestOctaveShift (line ({ 74, 76, 79 }), 26, 60), -2, "a high voice on tuba: down two, into its comfortable register");
            expectEquals (v2l::bestOctaveShift (voice, 36, 68), 0, "bari: as sung");
            expectEquals (v2l::bestOctaveShift (line ({ 69 }), 44, 76), 0, "one A4 on tenor stays put");
            expectEquals (v2l::bestOctaveShift ({}, 52, 89), 0);
        }

        beginTest ("hornStyles");
        {
            expectEquals (juce::String (v2l::styleName (v2l::Style::BigBand)), juce::String ("Big Band"));
            expectEquals (v2l::triggersFor (v2l::Style::Salsa).ripMinCents, 150.0f, "salsa trumpets rip");
            expect (v2l::triggersFor (v2l::Style::DeltaBlues).growl == v2l::Triggers::Growl::SungAndAccents);
            expect (v2l::stylePreset (v2l::Style::Funk).grid == v2l::FeelGrid::Sixteenth);
            for (int i = 0; i < (int) v2l::Style::Count; ++i)
                expect (juce::String (v2l::styleName ((v2l::Style) i)).isNotEmpty());
        }

        beginTest ("maxNoteLengthCutsHeldNotes");
        {
            v2l::Take t;
            t.sampleRate = 1000;
            t.audio.assign (5000, 0.0f);
            std::vector<v2l::Note> notes { { 0, 0, 4000, 60, 0.9f, 100, false }, { 1, 4100, 4500, 62, 0.9f, 100, false } };
            v2l::Triggers tr;
            tr.maxNoteSec = 1.5;
            const auto perf = v2l::mapPerformance (notes, {}, t, p, {}, tr);
            expectEquals ((int) perf.notes[0].endSample, 1500);
            expectEquals ((int) perf.notes[1].endSample, 4500);
        }
    }
};

static MappingTest mappingTest;
