#include "TestProfile.h"
#include <juce_core/juce_core.h>
#include "midi/MidiExport.h"

namespace
{
v2l::Note note (double startSec, double lenSec, int pitch, int vel = 100, double sr = 48000)
{
    return { 0, (int64_t) (startSec * sr), (int64_t) ((startSec + lenSec) * sr), pitch, 0.9f, vel, false };
}

v2l::Take takeAt (double bpm, bool valid = true)
{
    v2l::Take t;
    t.sampleRate = 48000;
    t.pos.valid = valid;
    t.pos.bpm = bpm;
    return t;
}

std::vector<juce::MidiMessage> events (const juce::MidiFile& f, int track)
{
    std::vector<juce::MidiMessage> out;
    if (auto* seq = f.getTrack (track))
        for (auto* e : *seq) out.push_back (e->message);
    return out;
}
} // namespace

struct MidiTest : juce::UnitTest
{
    MidiTest() : juce::UnitTest ("Midi", "v2l") {}

    void runTest() override
    {
        beginTest ("tickConversionAt120");
        {
            auto ev = events (v2l::buildMidi ({ note (0.5, 0.25, 60) }, takeAt (120)), 1);
            expectEquals ((int) ev.size(), 2);
            if (ev.size() == 2)
            {
                expect (ev[0].isNoteOn());
                expectEquals ((int) ev[0].getTimeStamp(), 960);
                expect (ev[1].isNoteOff());
                expectEquals ((int) ev[1].getTimeStamp(), 1440);
            }
        }

        beginTest ("tickConversionAt90");
        {
            auto ev = events (v2l::buildMidi ({ note (1.0, 0.25, 60) }, takeAt (90)), 1);
            expect (! ev.empty() && (int) ev[0].getTimeStamp() == 1440);
        }

        beginTest ("clipStartsAtTheBarRecordingBeganIn");
        {
            auto t = takeAt (120);
            t.pos.ppqAtStart = 5.0;  // recording started on beat 2 of the bar starting at quarter 4
            t.pos.barStartPpq = 4.0;
            auto ev = events (v2l::buildMidi ({ note (0.0, 0.25, 60) }, t), 1);
            expect (! ev.empty() && (int) ev[0].getTimeStamp() == 960, "note-on at " + juce::String (ev.empty() ? -1 : (int) ev[0].getTimeStamp()));
        }

        beginTest ("unknownTempoDefaults");
        {
            auto ev = events (v2l::buildMidi ({ note (0.5, 0.25, 60) }, takeAt (90, false)), 0);
            bool tempo = false, sig = false;
            for (auto& m : ev)
            {
                if (m.isTempoMetaEvent() && m.getTimeStamp() == 0)
                    tempo = std::abs (m.getTempoSecondsPerQuarterNote() - 0.5) < 1e-9;
                if (m.isTimeSignatureMetaEvent() && m.getTimeStamp() == 0)
                {
                    int num = 0, den = 0;
                    m.getTimeSignatureInfo (num, den);
                    sig = num == 4 && den == 4;
                }
            }
            expect (tempo, "120 BPM tempo at tick 0");
            expect (sig, "4/4 at tick 0");
        }

        beginTest ("notesOnlyHasNoControllers");
        {
            auto f = v2l::buildMidi ({ note (0, 0.2, 60), note (0.3, 0.2, 62) }, takeAt (120));
            for (int t = 0; t < f.getNumTracks(); ++t)
                for (auto& m : events (f, t))
                {
                    expect (! m.isController() && ! m.isPitchWheel() && ! m.isProgramChange());
                    if (m.isNoteOnOrOff()) expectEquals (m.getChannel(), 1);
                }
        }

        beginTest ("notesOnlyCanNameTheHornForGM");
        {
            v2l::ExportOptions o;
            o.gmProgram = v2l::gmProgram (v2l::Instrument::Trumpet);
            auto f = v2l::buildMidi ({ note (0, 0.2, 60) }, takeAt (120), o);
            int programs = 0;
            for (int t = 0; t < f.getNumTracks(); ++t)
                for (auto& m : events (f, t))
                    if (m.isProgramChange()) { ++programs; expectEquals (m.getProgramChangeNumber(), 56); expectEquals (m.getTimeStamp(), 0.0); }
            expectEquals (programs, 1);
            expectEquals (v2l::gmProgram (v2l::Instrument::TenorSax), 66, "GM 67 Tenor Sax");
        }

        beginTest ("roundTrip");
        {
            auto tmp = juce::File::createTempFile (".mid");
            expect (v2l::writeMidiFile (v2l::buildMidi ({ note (0, 0.2, 60, 90), note (0.3, 0.2, 64, 70) }, takeAt (120)), tmp));
            juce::MidiFile back;
            juce::FileInputStream in (tmp);
            expect (back.readFrom (in));
            expectEquals ((int) back.getTimeFormat(), 960);
            std::vector<juce::MidiMessage> ons;
            for (int t = 0; t < back.getNumTracks(); ++t)
                for (auto& m : events (back, t))
                    if (m.isNoteOn()) ons.push_back (m);
            expectEquals ((int) ons.size(), 2);
            if (ons.size() == 2)
            {
                expectEquals (ons[0].getNoteNumber(), 60);
                expectEquals ((int) ons[0].getVelocity(), 90);
                expectEquals (ons[1].getNoteNumber(), 64);
                expectEquals ((int) ons[1].getVelocity(), 70);
            }
            tmp.deleteFile();
        }

        beginTest ("emptyNotes");
        {
            auto f = v2l::buildMidi ({}, takeAt (120));
            bool tempo = false;
            for (auto& m : events (f, 0)) tempo = tempo || m.isTempoMetaEvent();
            expect (tempo);
            auto tmp = juce::File::createTempFile (".mid");
            expect (v2l::writeMidiFile (f, tmp));
            tmp.deleteFile();
        }

        //== Performance clips ==========================================================================
        const auto prof = everyArticulation();
        auto perfOf = [] (std::vector<v2l::Note> ns, std::vector<v2l::Articulation> arts)
        {
            v2l::Performance p;
            for (size_t i = 0; i < ns.size(); ++i) { ns[i].articulation = arts[i]; ns[i].id = (int) i; }
            p.notes = ns;
            p.gestures.resize (ns.size());
            return p;
        };
        auto all = [&] (const juce::MidiFile& f)
        {
            std::vector<juce::MidiMessage> out;
            for (int t = 0; t < f.getNumTracks(); ++t)
                for (auto& m : events (f, t)) out.push_back (m);
            std::stable_sort (out.begin(), out.end(), [] (auto& a, auto& b) { return a.getTimeStamp() < b.getTimeStamp(); });
            return out;
        };
        auto isKs = [] (const juce::MidiMessage& m) { return m.isNoteOn() && m.getNoteNumber() < 24; };
        auto countKs = [&] (const juce::MidiFile& f) { int n = 0; for (auto& m : all (f)) n += isKs (m) ? 1 : 0; return n; };
        using A = v2l::Articulation;

        beginTest ("keyswitchBeforeNote");
        {
            auto ev = all (v2l::buildMidi (perfOf ({ note (1.0, 0.5, 60) }, { A::Vibrato }), takeAt (120), prof));
            int ksOn = -1, ksOff = -1, on = -1;
            for (auto& m : ev)
            {
                if (isKs (m)) { expectEquals (m.getNoteNumber(), 13); expectEquals ((int) m.getVelocity(), 100); ksOn = (int) m.getTimeStamp(); }
                else if (m.isNoteOff() && m.getNoteNumber() < 24) ksOff = (int) m.getTimeStamp();
                else if (m.isNoteOn()) on = (int) m.getTimeStamp();
            }
            expectEquals (on, 1920);
            expectEquals (ksOn, 1920 - 38);
            expect (ksOff >= ksOn && ksOff < on, "KS off " + juce::String (ksOff));
        }

        beginTest ("latchingSendsOncePerPhrase");
        {
            expectEquals (countKs (v2l::buildMidi (perfOf ({ note (0.1, 0.2, 60), note (0.35, 0.2, 62), note (0.6, 0.2, 64) }, { A::NonVibrato, A::NonVibrato, A::NonVibrato }), takeAt (120), prof)), 1);
            expectEquals (countKs (v2l::buildMidi (perfOf ({ note (0.1, 0.2, 60), note (0.35, 0.2, 62), note (1.0, 0.2, 64) }, { A::NonVibrato, A::NonVibrato, A::NonVibrato }), takeAt (120), prof)), 2);
            expectEquals (countKs (v2l::buildMidi (perfOf ({ note (0.1, 0.2, 60), note (0.35, 0.2, 62) }, { A::NonVibrato, A::Staccato }), takeAt (120), prof)), 2);
        }

        beginTest ("momentaryEveryNote");
        {
            auto q = prof;
            q.latching = false;
            expectEquals (countKs (v2l::buildMidi (perfOf ({ note (0.1, 0.2, 60), note (0.35, 0.2, 62), note (0.6, 0.2, 64) }, { A::NonVibrato, A::NonVibrato, A::NonVibrato }), takeAt (120), q)), 3);
        }

        beginTest ("keyswitchAtClipStartClamped");
        {
            auto ev = all (v2l::buildMidi (perfOf ({ note (0.0, 0.3, 60) }, { A::Staccato }), takeAt (120), prof));
            int ksIndex = -1, noteIndex = -1;
            for (int i = 0; i < (int) ev.size(); ++i)
            {
                if (isKs (ev[(size_t) i])) { ksIndex = i; expectEquals ((int) ev[(size_t) i].getTimeStamp(), 0); }
                else if (ev[(size_t) i].isNoteOn() && noteIndex < 0) noteIndex = i;
            }
            expect (ksIndex >= 0 && ksIndex < noteIndex, "KS first");
        }

        beginTest ("unavailableKeyswitchNotSent");
        {
            auto q = prof;
            q.keyswitch[(size_t) A::NonVibrato] = -1;
            expectEquals (countKs (v2l::buildMidi (perfOf ({ note (0.1, 0.2, 60) }, { A::NonVibrato }), takeAt (120), q)), 0);
        }

        beginTest ("dynamicsWrittenAsCC11");
        {
            auto p = perfOf ({ note (0.1, 0.5, 60) }, { A::NonVibrato });
            p.dynamics = { { 4800, 90 }, { 14400, 110 } };
            auto ev = all (v2l::buildMidi (p, takeAt (120), prof));
            int firstCc = -1, firstOn = -1, ccCount = 0;
            for (auto& m : ev)
            {
                if (m.isControllerOfType (11)) { ++ccCount; expectEquals (m.getChannel(), 1); if (firstCc < 0) firstCc = (int) m.getTimeStamp(); }
                if (m.isNoteOn() && m.getNoteNumber() >= 24 && firstOn < 0) firstOn = (int) m.getTimeStamp();
            }
            expect (ccCount >= 2);
            expect (firstCc >= 0 && firstCc <= firstOn);
        }

        beginTest ("swellNotesHoldTheirLevel"); // the FoPiCre sample does the fp<, so CC11 mustn't do it again
        {
            auto p = perfOf ({ note (0.0, 1.0, 60), note (1.2, 1.6, 62) }, { A::FoPiCre2Beat, A::NonVibrato });
            p.dynamics = { { 0, 60 }, { 2400, 120 }, { 19200, 40 }, { 43200, 110 }, { 60000, 70 } }; // 0.05 s loud, 0.4 s soft, 0.9 s loud, 1.25 s next note
            std::vector<int> values;
            int atNoteOn = -1;
            for (auto& m : all (v2l::buildMidi (p, takeAt (120), prof)))
            {
                if (m.isControllerOfType (11)) values.push_back (m.getControllerValue());
                if (m.isNoteOn() && m.getNoteNumber() == 60 && atNoteOn < 0) atNoteOn = values.empty() ? -1 : values.back();
            }
            expectEquals (atNoteOn, 120, "the level in effect when the swell note starts");
            expect (std::find (values.begin(), values.end(), 40) == values.end(), "no dip inside the swell");
            expect (std::find (values.begin(), values.end(), 110) == values.end(), "no rise inside the swell");
            expect (std::find (values.begin(), values.end(), 120) != values.end(), "held at the forte attack");
            expect (std::find (values.begin(), values.end(), 70) != values.end(), "the next note follows the voice again");
        }

        beginTest ("bendResetBeforeEachNote");
        {
            auto p = perfOf ({ note (0.1, 0.3, 60), note (0.4, 0.3, 62) }, { A::NonVibrato, A::NonVibrato });
            p.bend = { { 4800, -3000 }, { 9600, -1000 }, { 18000, -2000 } }; // left non-zero going into note 2
            auto ev = all (v2l::buildMidi (p, takeAt (120), prof));
            int lastBend = 8192, lastBendOverall = -1;
            for (auto& m : ev)
            {
                if (m.isPitchWheel()) { lastBend = m.getPitchWheelValue(); lastBendOverall = lastBend; }
                if (m.isNoteOn() && m.getNoteNumber() >= 24) expectEquals (lastBend, 8192, "centre before note-on");
            }
            expectEquals (lastBendOverall, 8192, "ends centred");
        }

        beginTest ("slurOverlap");
        {
            auto p = perfOf ({ note (0.1, 0.3, 60), note (0.4, 0.3, 62) }, { A::NonVibrato, A::NonVibrato });
            p.notes[1].slurredIn = true;
            int off60 = -1, on62 = -1;
            for (auto& m : all (v2l::buildMidi (p, takeAt (120), prof)))
            {
                if (m.isNoteOff() && m.getNoteNumber() == 60) off60 = (int) m.getTimeStamp();
                if (m.isNoteOn() && m.getNoteNumber() == 62) on62 = (int) m.getTimeStamp();
            }
            expectEquals (off60, on62 + 19);
        }

        beginTest ("samePitchSlurNoOverlap");
        {
            auto p = perfOf ({ note (0.5, 0.5, 50), note (1.0, 0.5, 50) }, { A::NonVibrato, A::NonVibrato });
            p.notes[1].slurredIn = true;
            std::vector<std::pair<int, bool>> ev; // (tick, isOn) for pitch 50
            for (auto& m : all (v2l::buildMidi (p, takeAt (120), prof)))
                if (m.isNoteOnOrOff() && m.getNoteNumber() == 50) ev.push_back ({ (int) m.getTimeStamp(), m.isNoteOn() });
            expectEquals ((int) ev.size(), 4);
            if (ev.size() == 4)
            {
                expect (ev[0] == std::pair { 960, true } && ev[1] == std::pair { 1920, false }, "first note whole");
                expect (ev[2] == std::pair { 1920, true } && ev[3] == std::pair { 2880, false }, "second note whole");
            }
        }

        beginTest ("notesOnlyStillPlain");
        {
            auto p = perfOf ({ note (0.1, 0.3, 60) }, { A::Vibrato });
            p.dynamics = { { 4800, 90 } };
            p.bend = { { 4800, -3000 } };
            v2l::ExportOptions o;
            o.notesOnly = true;
            for (auto& m : all (v2l::buildMidi (p, takeAt (120), prof, o)))
            {
                expect (! m.isController() && ! m.isPitchWheel());
                expect (! isKs (m));
            }
        }

        beginTest ("kontaktVelocityAndDoitsFalls");
        {
            auto p = perfOf ({ note (0.1, 0.3, 60) }, { A::Vibrato });
            p.dynamics = { { 4800, 90 } };
            p.bend = { { 4800, -3000 } };
            v2l::ExportOptions o;
            o.velocityDynamics = o.noPitchWheel = true;
            bool sawKs = false, sawNote = false;
            for (auto& m : all (v2l::buildMidi (p, takeAt (120), prof, o)))
            {
                expect (! m.isController() && ! m.isPitchWheel());
                sawKs = sawKs || isKs (m);
                sawNote = sawNote || (m.isNoteOn() && m.getNoteNumber() == 60);
            }
            expect (sawKs && sawNote, "keyswitches and notes still sent");
        }

        beginTest ("writeFailsForBadPath");
        expect (! v2l::writeMidiFile (v2l::buildMidi ({}, takeAt (120)), juce::File ("/nonexistent-dir/x/y.mid")));
    }
};

static MidiTest midiTest;
