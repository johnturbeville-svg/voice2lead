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

        beginTest ("writeFailsForBadPath");
        expect (! v2l::writeMidiFile (v2l::buildMidi ({}, takeAt (120)), juce::File ("/nonexistent-dir/x/y.mid")));
    }
};

static MidiTest midiTest;
