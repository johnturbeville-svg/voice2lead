#include <juce_core/juce_core.h>
#include "notation/MusicXml.h"

using v2l::Articulation;

namespace
{
v2l::Take take44()
{
    v2l::Take t;
    t.pos.valid = true;
    t.pos.bpm = 120;
    return t;
}

v2l::TickNote q (double beat, double beats, int pitch, Articulation a = Articulation::NonVibrato)
{
    return { beat * 960, (beat + beats) * 960, pitch, 100, a };
}

std::unique_ptr<juce::XmlElement> parse (const juce::String& s) { return juce::XmlDocument::parse (s); }

juce::StringArray notesOf (const juce::XmlElement& score) // "C4:4" or "rest:12", in order
{
    juce::StringArray out;
    if (auto* part = score.getChildByName ("part"))
        for (auto* m : part->getChildWithTagNameIterator ("measure"))
            for (auto* n : m->getChildWithTagNameIterator ("note"))
            {
                const auto dur = n->getChildElementAllSubText ("duration", {});
                if (n->getChildByName ("rest")) out.add ("rest:" + dur);
                else if (auto* p = n->getChildByName ("pitch"))
                {
                    juce::String step = p->getChildElementAllSubText ("step", {});
                    const int alter = p->getChildElementAllSubText ("alter", "0").getIntValue();
                    if (alter == 1) step << "#";
                    if (alter == -1) step << "b";
                    out.add (step + p->getChildElementAllSubText ("octave", {}) + ":" + dur);
                }
            }
    return out;
}
} // namespace

struct MusicXmlTest : juce::UnitTest
{
    MusicXmlTest() : juce::UnitTest ("MusicXml", "v2l") {}

    void runTest() override
    {
        const v2l::LeadSheetOptions concert;

        beginTest ("isWellFormedXml");
        {
            auto xml = parse (v2l::toMusicXml ({ q (0, 1, 60) }, take44(), concert));
            expect (xml != nullptr && xml->hasTagName ("score-partwise"));
        }

        beginTest ("quarterNoteAndRests");
        {
            auto xml = parse (v2l::toMusicXml ({ q (0, 1, 60) }, take44(), concert));
            if (xml != nullptr) expectEquals (notesOf (*xml).joinIntoString (" "), juce::String ("C4:4 rest:12"));
        }

        beginTest ("tieAcrossBarline");
        {
            auto xml = parse (v2l::toMusicXml ({ q (3, 2, 62) }, take44(), concert)); // beat 4 into the next bar
            if (xml != nullptr)
            {
                expectEquals (notesOf (*xml).joinIntoString (" "), juce::String ("rest:12 D4:4 D4:4 rest:12"));
                expect (xml->toString().contains ("<tie type=\"start\"/>") && xml->toString().contains ("<tie type=\"stop\"/>"));
            }
        }

        beginTest ("tenorTransposes");
        {
            v2l::LeadSheetOptions tenor;
            tenor.tenorBb = true;
            auto xml = parse (v2l::toMusicXml ({ q (0, 4, 60) }, take44(), tenor));
            if (xml != nullptr)
            {
                expectEquals (notesOf (*xml)[0], juce::String ("D5:16"));
                expect (xml->toString().contains ("<chromatic>-2</chromatic>") && xml->toString().contains ("<octave-change>-1</octave-change>"));
            }
        }

        beginTest ("articulationMarks");
        {
            auto s = v2l::toMusicXml ({ q (0, 0.5, 60, Articulation::Staccato), q (1, 1, 62, Articulation::MarcatoMedium),
                                        q (2, 1, 64, Articulation::Rip), q (3, 1, 65, Articulation::Fall) }, take44(), concert);
            for (auto* mark : { "<staccato/>", "<accent/>", "<scoop/>", "<falloff/>" })
                expect (s.contains (mark), mark);
        }

        beginTest ("keySignatureFromSnap");
        {
            v2l::LeadSheetOptions f;
            f.keyRoot = 5; // F major
            auto xml = parse (v2l::toMusicXml ({ q (0, 1, 70) }, take44(), f));
            if (xml != nullptr)
            {
                expect (xml->toString().contains ("<fifths>-1</fifths>"));
                expectEquals (notesOf (*xml)[0], juce::String ("Bb4:4"));
            }
            v2l::LeadSheetOptions a;
            a.keyRoot = 9;
            a.minorKey = true; // A minor = no sharps or flats
            expect (v2l::toMusicXml ({ q (0, 1, 69) }, take44(), a).contains ("<fifths>0</fifths>"));
        }

        beginTest ("offGridNotesSnapToSixteenths");
        {
            auto xml = parse (v2l::toMusicXml ({ { 250.0, 470.0, 60, 100, Articulation::NonVibrato } }, take44(), concert));
            if (xml != nullptr) expectEquals (notesOf (*xml).joinIntoString (" "), juce::String ("rest:1 C4:1 rest:12 rest:2"));
        }

        beginTest ("overlapsTrimmed");
        {
            auto xml = parse (v2l::toMusicXml ({ q (0, 1.5, 60), q (1, 1, 62) }, take44(), concert)); // legato overlap
            if (xml != nullptr) expectEquals (notesOf (*xml).joinIntoString (" "), juce::String ("C4:4 D4:4 rest:8"));
        }
    }
};

static MusicXmlTest musicXmlTest;
