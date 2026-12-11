#include <juce_audio_formats/juce_audio_formats.h>
#include "PluginProcessor.h"
#include "Synth.h"
#include "mapping/Snap.h"
#include "edit/NoteEdits.h"

namespace
{
struct FakePlayHead : juce::AudioPlayHead
{
    bool playing = false;
    double ppq = 0, bpm = 120.0;
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo info;
        info.setIsPlaying (playing);
        info.setPpqPosition (ppq);
        info.setPpqPositionOfLastBarStart (std::floor (ppq / 4.0) * 4.0);
        info.setBpm (bpm);
        info.setTimeSignature (juce::AudioPlayHead::TimeSignature { 4, 4 });
        return info;
    }
};

struct Rig
{
    Voice2LeadProcessor proc;
    FakePlayHead head;
    juce::MidiBuffer midi;
    double phase = 0;

    Rig()
    {
        proc.setPlayHead (&head);
        proc.setRateAndBufferSizeDetails (48000, 512);
        proc.prepareToPlay (48000, 512);
    }

    void setArmed (bool on) { proc.params.getParameter ("armed")->setValueNotifyingHost (on ? 1.0f : 0.0f); }
    bool armed() { return proc.params.getRawParameterValue ("armed")->load() > 0.5f; }

    double hz = 220.0;

    void setParam (const char* id, float plainValue)
    {
        auto* prm = proc.params.getParameter (id);
        prm->setValueNotifyingHost (prm->convertTo0to1 (plainValue));
    }

    float block (float amp = 0.5f) // returns the output peak
    {
        juce::AudioBuffer<float> buf (2, 512);
        for (int i = 0; i < 512; ++i)
        {
            const float s = amp * (float) std::sin (phase);
            phase += synth::twoPi * hz / 48000.0;
            buf.setSample (0, i, s);
            buf.setSample (1, i, s);
        }
        proc.processBlock (buf, midi);
        if (head.playing) head.ppq += 512.0 / 48000.0 * head.bpm / 60.0;
        return buf.getMagnitude (0, 512);
    }

    float amp = 0.5f, ampStep = 1.0f; // per block: ampStep < 1 fades the take out

    void recordTake (int blocks)
    {
        setArmed (true);
        head.playing = true;
        float a = amp;
        for (int i = 0; i < blocks; ++i) { block (a); a *= ampStep; }
        head.playing = false;
        block();
    }

    /** Delivers async updates until analysis has finished (or 10 s pass). */
    void settle()
    {
        for (int i = 0; i < 1000; ++i)
        {
            proc.handleUpdateNowIfNeeded();
            if (! proc.getStatus().startsWith ("Analyzing") && ! proc.getStatus().startsWith ("Recording")) return;
            juce::Thread::sleep (10);
        }
    }
};
} // namespace

struct ProcessorTest : juce::UnitTest
{
    ProcessorTest() : juce::UnitTest ("Processor", "v2l-plugin") {}

    void runTest() override
    {
        beginTest ("recordsATakeAndFindsTheNote");
        {
            Rig rig;
            rig.recordTake (100); // ~1 s
            rig.settle();
            expect (! rig.proc.getTake().audio.empty());
            expectEquals ((int) rig.proc.getResult().notes.size(), 1);
            if (! rig.proc.getResult().notes.empty()) expectEquals (rig.proc.getResult().notes[0].midiPitch, 57);
        }

        beginTest ("recordButtonWorksWithTheSongStopped");
        {
            Rig rig;
            rig.head.bpm = 90.0;
            rig.head.ppq = 37.0; // FL's song position marker: ignored when the song isn't playing
            rig.proc.startManualRecord();
            for (int i = 0; i < 100; ++i) rig.block();
            expect (rig.proc.isRecording());
            rig.proc.stopManualRecord();
            rig.block();
            rig.settle();
            expectEquals ((int) rig.proc.getResult().notes.size(), 1);
            const auto& pos = rig.proc.getTake().pos;
            expect (pos.valid, "keeps the project tempo");
            expectEquals (pos.bpm, 90.0);
            expectEquals (pos.ppqAtStart, 0.0);
        }

        beginTest ("recordButtonKeepsGoingWhenTheSongStops");
        {
            Rig rig;
            rig.head.playing = true;
            rig.head.ppq = 8.5;
            rig.proc.startManualRecord();
            for (int i = 0; i < 40; ++i) rig.block();
            rig.head.playing = false; // FL stopped, or looped back: only Stop ends the take
            for (int i = 0; i < 40; ++i) rig.block();
            expect (rig.proc.isRecording());
            rig.proc.stopManualRecord();
            rig.block();
            rig.settle();
            expect (! rig.proc.isRecording());
            expectEquals (rig.proc.getTake().pos.ppqAtStart, 8.5, "lines up with the bar it was sung over");
            expect (rig.proc.getTake().audio.size() > 35000, "both halves kept: " + juce::String ((int) rig.proc.getTake().audio.size()));
        }

        beginTest ("stopEndsAWaitForPlayTake");
        {
            Rig rig;
            rig.setArmed (true);
            rig.head.playing = true;
            for (int i = 0; i < 40; ++i) rig.block();
            expect (rig.proc.isRecording());
            rig.proc.stopManualRecord();
            rig.block();
            expect (! rig.proc.isRecording());
        }

        beginTest ("instrumentSwitchLoadsItsRangeAndFlagsNotes");
        {
            Rig rig;
            rig.hz = 110.0; // A2: fine on tenor sax, below a trumpet
            rig.setParam ("octave", 3.0f); // "0": as sung, so the low note is flagged
            rig.recordTake (100);
            rig.settle();
            expectEquals (rig.proc.countOutOfRange(), 0);
            rig.setParam ("instrument", (float) (int) v2l::Instrument::Trumpet);
            rig.settle();
            expect (rig.proc.getProfile().name == "Trumpet", rig.proc.getProfile().name);
            expectEquals (rig.proc.countOutOfRange(), 1);
            expect (rig.proc.getStatus().contains ("outside the Trumpet range"), rig.proc.getStatus());
            expect (rig.proc.currentProfileFile().getFileName() == "Trumpet.json");
            rig.setParam ("instrument", (float) (int) v2l::Instrument::TenorSax);
            rig.settle();
            expectEquals (rig.proc.countOutOfRange(), 0);
            expect (rig.proc.getProfile().confirmed, "back on John's checked tenor keyswitches");
        }

        beginTest ("styleSetsFeelAndSnap");
        {
            Rig rig;
            rig.proc.applyStyle (v2l::Style::Blues);
            auto plain = [&] (const char* id) { return rig.proc.params.getRawParameterValue (id)->load(); };
            expect (rig.proc.getStyle() == v2l::Style::Blues);
            expectEquals ((int) plain ("snapType"), (int) v2l::SnapType::Blues);
            expectEquals ((int) plain ("feelGrid"), (int) v2l::FeelGrid::EighthTriplet);
            expectEquals (plain ("feelStrength"), 50.0f);
            expectEquals ((int) plain ("trigGrowl"), 2, "blues growls on accents");
            expectEquals (plain ("trigGrace"), 50.0f);
            rig.proc.applyStyle (v2l::Style::Original);
            expectEquals ((int) plain ("snapType"), 0);
            expectEquals ((int) plain ("feelGrid"), 0);
            expectEquals ((int) plain ("trigGrowl"), 1);
        }

        beginTest ("projectSavedBeforeTriggersKeepsItsStyleLeaning");
        {
            juce::ValueTree params ("Params");
            juce::ValueTree style ("PARAM");
            style.setProperty ("id", "style", nullptr).setProperty ("value", (int) v2l::Style::Latin, nullptr);
            params.appendChild (style, nullptr);
            juce::ValueTree state ("Voice2LeadState");
            state.appendChild (params, nullptr);
            juce::MemoryOutputStream out;
            state.writeToStream (out);
            Rig rig;
            rig.proc.setStateInformation (out.getData(), (int) out.getDataSize());
            expectEquals (rig.proc.params.getRawParameterValue ("trigStaccato")->load(), 250.0f, "Latin's staccato");
        }

        beginTest ("silentTakeSaysWhatToFixInFL");
        {
            Rig rig;
            rig.amp = 0.0f; // FL's "Monitor external input: When armed" hands the plugin silence
            rig.recordTake (200);
            rig.settle();
            expect (rig.proc.getStatus().contains ("Monitor external input"), rig.proc.getStatus());
            rig.amp = 0.5f;
            rig.recordTake (100);
            rig.settle();
            expect (! rig.proc.getStatus().contains ("Monitor external input"), rig.proc.getStatus());
        }

        beginTest ("autoOctaveLiftsTheLineForTrumpet");
        {
            Rig rig; // sings A3 (57)
            rig.setParam ("instrument", (float) (int) v2l::Instrument::Trumpet);
            rig.recordTake (100);
            rig.settle();
            expect (! rig.proc.getPerformance().notes.empty() && rig.proc.getPerformance().notes[0].midiPitch == 69, "up an octave");
            expect (rig.proc.getStatus().contains ("up 1 octave for the Trumpet"), rig.proc.getStatus());
            rig.setParam ("octave", 3.0f); // "0": exactly as sung
            rig.settle();
            expectEquals (rig.proc.getPerformance().notes[0].midiPitch, 57);
        }

        beginTest ("takeSavesAsWav");
        {
            Rig rig;
            rig.recordTake (100);
            rig.settle();
            const auto f = juce::File::createTempFile (".wav");
            expect (rig.proc.saveTakeWav (f));
            juce::AudioFormatManager fm;
            fm.registerBasicFormats();
            std::unique_ptr<juce::AudioFormatReader> r (fm.createReaderFor (f));
            expect (r != nullptr && r->numChannels == 1 && r->bitsPerSample == 16
                    && (int) r->lengthInSamples == (int) rig.proc.getTake().audio.size());
            r.reset();
            f.deleteFile();
        }

        beginTest ("triggerChangeRemapsTheNotes");
        {
            Rig rig;
            rig.recordTake (100); // about 1 s
            rig.settle();
            expectEquals ((int) rig.proc.getPerformance().notes.size(), 1);
            rig.setParam ("maxNote", 0.5f);
            rig.settle();
            const auto& n = rig.proc.getPerformance().notes[0];
            expectWithinAbsoluteError ((double) (n.endSample - n.startSample) / rig.proc.getTake().sampleRate, 0.5, 0.001);
        }

        beginTest ("disarmsAfterATakeSoPlaybackDoesNotOverwriteIt");
        {
            Rig rig;
            rig.recordTake (100);
            rig.settle();
            expect (! rig.armed(), "armed is switched off after a take");
            const auto len = rig.proc.getTake().audio.size();
            rig.head.playing = true;
            for (int i = 0; i < 50; ++i) rig.block (0.0f);
            expect (! rig.proc.isRecording());
            expectEquals ((int) rig.proc.getTake().audio.size(), (int) len);
        }

        beginTest ("prepareToPlayBeforeCollectionKeepsTheTake");
        {
            Rig rig;
            rig.recordTake (50);
            rig.proc.prepareToPlay (48000, 512); // host re-activates before the take is collected
            rig.settle();
            expect (rig.proc.getTake().audio.size() > 20000, "take kept: " + juce::String ((int) rig.proc.getTake().audio.size()));
        }

        beginTest ("clippingWarningClearsOnTheNextTake");
        {
            Rig rig;
            rig.block (1.0f); // a clip while disarmed
            expect (rig.proc.getStatus().contains ("clipping"));
            rig.recordTake (20);
            expect (! rig.proc.getStatus().contains ("clipping"), rig.proc.getStatus());
        }

        beginTest ("longFileNoticeSurvivesAnalysis");
        {
            Rig rig;
            auto wav = juce::File::createTempFile (".wav");
            {
                const double sr = 8000;
                auto sig = synth::sine (220, 61.0, sr);
                juce::WavAudioFormat fmt;
                std::unique_ptr<juce::AudioFormatWriter> w (fmt.createWriterFor (new juce::FileOutputStream (wav), sr, 1, 16, {}, 0));
                const float* chans[] = { sig.data() };
                w->writeFromFloatArrays (chans, 1, (int) sig.size());
            }
            expect (rig.proc.loadAudioFile (wav));
            rig.settle();
            expect (rig.proc.getStatus().contains ("first 30 s"), rig.proc.getStatus());
            wav.deleteFile();
        }
    }
};

struct ClipTest : juce::UnitTest
{
    ClipTest() : juce::UnitTest ("Clip", "v2l-plugin") {}

    static std::vector<juce::MidiMessage> events (const juce::MidiFile& f)
    {
        std::vector<juce::MidiMessage> out;
        for (int t = 0; t < f.getNumTracks(); ++t)
            for (auto* e : *f.getTrack (t)) out.push_back (e->message);
        return out;
    }

    void runTest() override
    {
        beginTest ("profileWrittenWhenMissing");
        {
            Rig rig;
            expect (rig.proc.getProfileFile().existsAsFile(), rig.proc.getProfileFile().getFullPathName());
        }

        beginTest ("clipCarriesKeyswitches");
        {
            Rig rig;
            rig.setParam ("kontaktDynamics", 0.0f); // Midi CC11
            rig.recordTake (100);
            rig.settle();
            const int ks = rig.proc.getProfile().keyswitch[(size_t) rig.proc.getPerformance().notes.at (0).articulation];
            bool sawKs = false, sawCc = false;
            for (auto& m : events (rig.proc.makeClip()))
            {
                sawKs = sawKs || (m.isNoteOn() && m.getNoteNumber() == ks);
                sawCc = sawCc || m.isControllerOfType (rig.proc.getProfile().dynamicsCC);
            }
            expect (sawKs, "keyswitch " + juce::String (ks));
            expect (sawCc, "dynamics");
        }

        beginTest ("kontaktFactorySettingsByDefault");
        {
            Rig rig; // Velocity + Doits/Falls on note: no CC dynamics, no pitch wheel, keyswitches still sent
            rig.recordTake (100);
            rig.settle();
            bool sawKs = false;
            const int ks = rig.proc.getProfile().keyswitch[(size_t) rig.proc.getPerformance().notes.at (0).articulation];
            for (auto& m : events (rig.proc.makeClip()))
            {
                expect (! m.isController() && ! m.isPitchWheel());
                sawKs = sawKs || (m.isNoteOn() && m.getNoteNumber() == ks);
            }
            expect (sawKs, "keyswitch " + juce::String (ks));
        }

        beginTest ("notesOnlyParameterStripsExtras");
        {
            Rig rig;
            rig.setParam ("notesOnly", 1.0f);
            rig.recordTake (100);
            rig.settle();
            int notes = 0, programs = 0;
            const auto clip = rig.proc.makeClip();
            for (auto& m : events (clip))
            {
                expect (! m.isController() && ! m.isPitchWheel());
                notes += m.isNoteOn() ? 1 : 0;
                if (m.isProgramChange()) { ++programs; expectEquals (m.getProgramChangeNumber(), 66, "GM Tenor Sax, for PADLAB"); }
            }
            expectEquals (notes, 1);
            expectEquals (programs, 1);
            if (auto dir = juce::SystemStats::getEnvironmentVariable ("V2L_SNAPSHOT", {}); dir.isNotEmpty()) // for checking in PADLAB
                v2l::writeMidiFile (clip, juce::File (dir).getChildFile ("notes-only.mid"));
        }

        beginTest ("snapAppliesToClip");
        {
            Rig rig;
            rig.hz = 440.0 * std::pow (2.0, (61.4 - 69.0) / 12.0); // C#4, 40 cents sharp
            rig.setParam ("snapRoot", 0.0f);                      // C
            rig.setParam ("snapType", (float) v2l::SnapType::Major);
            rig.recordTake (100);
            rig.settle();
            expect (! rig.proc.getPerformance().notes.empty() && rig.proc.getPerformance().notes[0].midiPitch == 62, "snapped to D");

            rig.setParam ("snapType", (float) v2l::SnapType::Off); // changing the menu re-runs the analysis
            rig.settle();
            expect (! rig.proc.getPerformance().notes.empty() && rig.proc.getPerformance().notes[0].midiPitch == 61, "back to C#");
        }
    }
};

struct EditsTest : juce::UnitTest
{
    EditsTest() : juce::UnitTest ("Edits", "v2l-plugin") {}

    static int pitch0 (Rig& rig) { return rig.proc.getPerformance().notes.empty() ? -1 : rig.proc.getPerformance().notes[0].midiPitch; }

    static void bump (Rig& rig, int semis = 2)
    {
        rig.proc.applyEdit (v2l::transpose (rig.proc.getPerformance().notes, { 0 }, semis));
    }

    void runTest() override
    {
        beginTest ("editThenUndo");
        {
            Rig rig;
            rig.recordTake (100);
            rig.settle();
            expectEquals (pitch0 (rig), 57);
            expect (! rig.proc.canUndo());
            bump (rig);
            expectEquals (pitch0 (rig), 59);
            expect (rig.proc.canUndo() && rig.proc.undo());
            expectEquals (pitch0 (rig), 57);
            expect (rig.proc.redo());
            expectEquals (pitch0 (rig), 59);
        }

        beginTest ("reanalysisIsUndoable");
        {
            Rig rig;
            rig.recordTake (100);
            rig.settle();
            bump (rig);
            rig.setParam ("sensitivity", 0.6f);
            rig.settle();
            expectEquals (pitch0 (rig), 57, "re-analysis shows the detected notes");
            expect (rig.proc.undo());
            expectEquals (pitch0 (rig), 59, "undo brings the edit back");
        }

        beginTest ("editDuringAnalysisIsUndoable");
        {
            Rig rig;
            rig.recordTake (100);
            rig.settle();
            rig.setParam ("sensitivity", 0.7f);
            rig.proc.handleUpdateNowIfNeeded(); // re-analysis starts on the worker
            bump (rig);                          // edit while it runs
            expectEquals (pitch0 (rig), 59);
            rig.settle();
            expect (rig.proc.undo());
            expectEquals (pitch0 (rig), 59, "the edit is one undo away");
        }

        beginTest ("newTakeClearsHistory");
        {
            Rig rig;
            rig.recordTake (100);
            rig.settle();
            bump (rig);
            rig.recordTake (100);
            rig.settle();
            expect (! rig.proc.canUndo());
            expectEquals (pitch0 (rig), 57);
        }

        beginTest ("restoreDetected");
        {
            Rig rig;
            rig.recordTake (100);
            rig.settle();
            bump (rig);
            rig.proc.applyEdit (v2l::removeNotes (rig.proc.getPerformance().notes, { 0 }));
            expect (rig.proc.getPerformance().notes.empty());
            rig.proc.restoreDetected();
            expectEquals (pitch0 (rig), 57);
            expect (rig.proc.undo() && rig.proc.getPerformance().notes.empty(), "restore is undoable");
        }

        beginTest ("editsSurviveSaveAndReload");
        {
            juce::MemoryBlock state;
            {
                Rig rig;
                rig.recordTake (100);
                rig.settle();
                bump (rig);
                rig.proc.getStateInformation (state);
            }
            Rig rig2;
            rig2.proc.setStateInformation (state.getData(), (int) state.getSize());
            rig2.settle();
            expectEquals (pitch0 (rig2), 59, "edited pitch restored");
            expect (rig2.proc.undo());
            expectEquals (pitch0 (rig2), 57, "undo goes back to the detection");
        }

        beginTest ("saveDuringReloadKeepsEdits");
        {
            juce::MemoryBlock first, second;
            {
                Rig rig;
                rig.recordTake (100);
                rig.settle();
                bump (rig);
                rig.proc.getStateInformation (first);
            }
            {
                Rig rig; // FL loads the project and saves again before the analysis finishes
                rig.proc.setStateInformation (first.getData(), (int) first.getSize());
                rig.proc.getStateInformation (second);
                rig.settle();
            }
            Rig rig3;
            rig3.proc.setStateInformation (second.getData(), (int) second.getSize());
            rig3.settle();
            expectEquals (pitch0 (rig3), 59, "edits survive an early save");
        }

        beginTest ("saveDuringNewTakeAnalysisDoesNotCarryEdits");
        {
            juce::MemoryBlock state;
            {
                Rig rig;
                rig.recordTake (100);
                rig.settle();
                bump (rig, 5); // take A edited to 62
                rig.hz = 330.0; // take B is an E4 (64)
                rig.recordTake (100);
                rig.proc.handleUpdateNowIfNeeded(); // take B's analysis is running
                rig.proc.getStateInformation (state);
                rig.settle();
            }
            Rig rig2;
            rig2.proc.setStateInformation (state.getData(), (int) state.getSize());
            rig2.settle();
            expectEquals (pitch0 (rig2), 64, "take B's own notes, not take A's edits");
        }

        beginTest ("newTakeDropsPendingProjectEdits");
        {
            juce::MemoryBlock state;
            {
                Rig rig;
                rig.recordTake (100);
                rig.settle();
                bump (rig, 5);
                rig.proc.getStateInformation (state);
            }
            Rig rig2;
            rig2.proc.setStateInformation (state.getData(), (int) state.getSize());
            rig2.hz = 330.0;
            rig2.recordTake (100); // a new take before the project's analysis lands
            rig2.settle();
            expectEquals (pitch0 (rig2), 64, "the new take's notes");
            expect (! rig2.proc.canUndo());
        }

        beginTest ("takeIdChangesPerTake");
        {
            Rig rig;
            rig.recordTake (50);
            rig.settle();
            const int first = rig.proc.getTakeId();
            bump (rig);
            expectEquals (rig.proc.getTakeId(), first, "edits keep the take");
            rig.recordTake (50);
            rig.settle();
            expect (rig.proc.getTakeId() != first, "a new take gets a new id");
        }

        beginTest ("clipUsesEditedNotes");
        {
            Rig rig;
            rig.setParam ("notesOnly", 1.0f);
            rig.recordTake (100);
            rig.settle();
            bump (rig);
            int pitch = -1;
            const auto clip = rig.proc.makeClip();
            for (int t = 0; t < clip.getNumTracks(); ++t)
                for (auto* e : *clip.getTrack (t))
                    if (e->message.isNoteOn()) pitch = e->message.getNoteNumber();
            expectEquals (pitch, 59);
        }
    }
};

namespace
{
juce::File writeWav (const synth::Sig& sig, double sr)
{
    auto wav = juce::File::createTempFile (".wav");
    juce::WavAudioFormat fmt;
    std::unique_ptr<juce::AudioFormatWriter> w (fmt.createWriterFor (new juce::FileOutputStream (wav), sr, 1, 16, {}, 0));
    const float* chans[] = { sig.data() };
    w->writeFromFloatArrays (chans, 1, (int) sig.size());
    return wav;
}
} // namespace

struct StorageTest : juce::UnitTest
{
    StorageTest() : juce::UnitTest ("Storage", "v2l-plugin") {}

    void runTest() override
    {
        beginTest ("recordCapsAtThirtySeconds");
        {
            Rig rig;
            rig.setArmed (true);
            rig.head.playing = true;
            for (int i = 0; i < 31 * 48000 / 512; ++i) rig.block();
            rig.settle();
            expectEquals ((int) rig.proc.getTake().audio.size(), 30 * 44100);
            expect (rig.proc.getStatus().contains ("30 s"), rig.proc.getStatus());
        }

        beginTest ("recordedTakeIs44k16bit");
        {
            Rig rig;
            rig.recordTake (50);
            rig.settle();
            const auto& t = rig.proc.getTake();
            expectEquals (t.sampleRate, 44100.0);
            bool onGrid = ! t.audio.empty();
            for (float x : t.audio) onGrid = onGrid && std::abs (x * 32767.0 - std::round (x * 32767.0)) < 1e-3;
            expect (onGrid);
        }

        beginTest ("importLongFileUsesFirst30s");
        {
            Rig rig;
            auto wav = writeWav (synth::sine (220, 40.0, 8000), 8000);
            expect (rig.proc.loadAudioFile (wav));
            rig.settle();
            expectEquals ((int) rig.proc.getTake().audio.size(), 30 * 44100);
            expect (rig.proc.getStatus().contains ("first 30 s of a 0:40 file"), rig.proc.getStatus());
            wav.deleteFile();
        }

        beginTest ("importRejectsOverFiveMinutes");
        {
            Rig rig;
            auto wav = writeWav (synth::Sig ((size_t) (301 * 8000), 0.0f), 8000);
            expect (! rig.proc.loadAudioFile (wav));
            expect (rig.proc.getStatus().contains ("5 minutes"), rig.proc.getStatus());
            expect (rig.proc.getTake().audio.empty(), "nothing loaded");
            wav.deleteFile();
        }

        beginTest ("stateSizeFor30sTake");
        {
            Rig rig;
            auto wav = writeWav (synth::sine (220, 30.0, 44100), 44100);
            rig.proc.loadAudioFile (wav);
            rig.settle();
            juce::MemoryBlock state;
            rig.proc.getStateInformation (state);
            expect (state.getSize() < 3 * 1024 * 1024, juce::String ((int) state.getSize()) + " bytes");
            wav.deleteFile();
        }

        beginTest ("oldFloatStateStillLoads");
        {
            auto audio = synth::sine (220, 1.0, 48000);
            juce::ValueTree state ("Voice2LeadState");
            state.setProperty ("version", 2, nullptr);
            state.setProperty ("sampleRate", 48000.0, nullptr);
            state.setProperty ("audio", juce::MemoryBlock (audio.data(), audio.size() * sizeof (float)), nullptr);
            juce::MemoryOutputStream out;
            state.writeToStream (out);
            Rig rig;
            rig.proc.setStateInformation (out.getData(), (int) out.getDataSize());
            rig.settle();
            expect (! rig.proc.getPerformance().notes.empty() && rig.proc.getPerformance().notes[0].midiPitch == 57);
        }

        beginTest ("feelSettingsReachTheClip");
        {
            Rig rig;
            auto wav = writeWav (synth::concat ({ synth::silence (0.26, 44100), synth::sine (220, 0.5, 44100) }), 44100);
            rig.proc.loadAudioFile (wav);
            rig.settle();
            rig.setParam ("notesOnly", 1.0f);
            auto firstOn = [&]
            {
                const auto clip = rig.proc.makeClip();
                for (auto* e : *clip.getTrack (1)) if (e->message.isNoteOn()) return (int) e->message.getTimeStamp();
                return -1;
            };
            const int asSung = firstOn();
            rig.setParam ("feelGrid", (float) v2l::FeelGrid::Eighth);
            rig.setParam ("feelStrength", 100.0f);
            expect (asSung != 480 && firstOn() == 480, juce::String (asSung) + " -> " + juce::String (firstOn()));
            wav.deleteFile();
        }

        beginTest ("previewAudioReachesOutput");
        {
            Rig rig;
            rig.recordTake (100);
            rig.settle();
            rig.proc.startPreview();
            expect (rig.proc.isPreviewing());
            float loudest = 0;
            for (int i = 0; i < 60; ++i) loudest = std::max (loudest, rig.block (0.0f));
            expect (loudest > 0.01f, "preview is heard: " + juce::String (loudest));
            rig.proc.stopPreview();
            rig.block (0.0f);
            expectEquals (rig.block (0.0f), 0.0f, "silent after stop");
        }

        beginTest ("newTakeStopsPreview");
        {
            Rig rig;
            rig.recordTake (100);
            rig.settle();
            rig.proc.startPreview();
            rig.recordTake (100);
            rig.settle();
            expect (! rig.proc.isPreviewing());
        }

        beginTest ("leadSheetFromTake");
        {
            Rig rig;
            rig.recordTake (100); // A3 (220 Hz) concert
            rig.settle();
            const auto concert = rig.proc.makeLeadSheet (false), tenor = rig.proc.makeLeadSheet (true);
            expect (concert.contains ("<score-partwise") && concert.contains ("<step>A</step><alter>") == false && concert.contains ("<step>A</step>"));
            expect (tenor.contains ("Tenor Sax") && tenor.contains ("<step>B</step>"), "A3 concert is written B4 for tenor");
        }

        beginTest ("drumsModeClipIsDrumNotes");
        {
            auto decay = [] (synth::Sig s, double tau) { for (size_t i = 0; i < s.size(); ++i) s[i] *= (float) std::exp (-(double) i / 44100 / tau); return s; };
            auto kick = decay (synth::sine (60, 0.25, 44100, 0.8f), 0.08);
            auto hat = synth::noise (0.1, 44100, 0.6f);
            float lp = 0;
            for (auto& x : hat) { lp += 0.2f * (x - lp); x -= lp; }
            hat = decay (hat, 0.02);
            auto wav = writeWav (synth::concat ({ synth::silence (0.05, 44100), kick, synth::silence (0.15, 44100), hat, synth::silence (0.2, 44100) }), 44100);
            Rig rig;
            rig.setParam ("mode", 1.0f); // Drums
            rig.proc.loadAudioFile (wav);
            rig.settle();
            std::vector<int> pitches;
            bool extras = false;
            const auto clip = rig.proc.makeClip();
            for (auto* e : *clip.getTrack (1))
            {
                if (e->message.isNoteOn()) pitches.push_back (e->message.getNoteNumber());
                extras = extras || e->message.isController() || e->message.isPitchWheel();
            }
            expect (pitches == std::vector<int> { 36, 42 }, "kick then hat");
            expect (! extras, "drum clips are plain notes");
            expect (rig.proc.makeLeadSheet (false).isEmpty(), "no lead sheet for drums");
            wav.deleteFile();
        }

        beginTest ("modeSwitchReanalyses");
        {
            Rig rig;
            rig.recordTake (100);
            rig.settle();
            expectEquals (rig.proc.getPerformance().notes.at (0).midiPitch, 57);
            rig.setParam ("mode", 1.0f);
            rig.settle();
            for (auto& n : rig.proc.getPerformance().notes) expect (n.midiPitch == 36 || n.midiPitch == 38 || n.midiPitch == 42);
            rig.setParam ("mode", 0.0f);
            rig.settle();
            expectEquals (rig.proc.getPerformance().notes.at (0).midiPitch, 57);
        }

        beginTest ("growlNoteGetsGrowlKeyswitch");
        {
            auto s = synth::sine (220, 0.8, 44100, 0.5f);
            for (size_t i = 0; i < s.size(); ++i) s[i] *= (float) ((1.0 + 0.6 * std::sin (synth::twoPi * 30.0 * (double) i / 44100)) / 1.6);
            auto wav = writeWav (s, 44100);
            Rig rig;
            rig.proc.loadAudioFile (wav);
            rig.settle();
            expect (! rig.proc.getPerformance().notes.empty() && rig.proc.getPerformance().notes[0].articulation == v2l::Articulation::Growl);
            const int ks = rig.proc.getProfile().keyswitch[(size_t) v2l::Articulation::Growl];
            bool sawKs = false;
            const auto clip = rig.proc.makeClip();
            for (auto* e : *clip.getTrack (1)) sawKs = sawKs || (e->message.isNoteOn() && e->message.getNoteNumber() == ks);
            expect (sawKs, "growl keyswitch " + juce::String (ks));
            wav.deleteFile();
        }

        beginTest ("importsMp3");
        {
            Rig rig;
            expect (rig.proc.loadAudioFile (juce::File (V2L_FIXTURES).getChildFile ("a4_sine.mp3")), rig.proc.getStatus());
            rig.settle();
            expect (! rig.proc.getPerformance().notes.empty() && rig.proc.getPerformance().notes[0].midiPitch == 69, rig.proc.getStatus());
        }
    }
};

static StorageTest storageTest;
struct CompTest : juce::UnitTest
{
    CompTest() : juce::UnitTest ("Comping", "v2l-plugin") {}

    static void take (Rig& rig, double hz)
    {
        rig.hz = hz;
        rig.head.ppq = 0; // each pass records the same bars
        rig.recordTake (100);
        rig.settle();
    }

    static int pitch0 (Rig& rig) { return rig.proc.getPerformance().notes.empty() ? -1 : rig.proc.getPerformance().notes[0].midiPitch; }

    void runTest() override
    {
        beginTest ("offReplacesAsBefore");
        {
            Rig rig;
            take (rig, 220);
            take (rig, 330);
            expectEquals (rig.proc.getNumTakes(), 1);
        }

        beginTest ("keepsTakesWhenOn");
        {
            Rig rig;
            rig.setParam ("keepTakes", 1.0f);
            take (rig, 220);
            take (rig, 330);
            expectEquals (rig.proc.getNumTakes(), 2);
            expectEquals (pitch0 (rig), 64, "the newest take is current");
            expect (rig.proc.getStatus().contains ("take 2 of 2"), rig.proc.getStatus());
        }

        beginTest ("savingDuringAnalysisKeepsEveryTake");
        {
            Rig rig;
            rig.setParam ("keepTakes", 1.0f);
            take (rig, 220);
            take (rig, 330);
            rig.hz = 262; rig.head.ppq = 0;
            rig.recordTake (100);
            rig.proc.handleUpdateNowIfNeeded(); // the third take's analysis starts; its result isn't in yet
            juce::MemoryBlock saved;
            rig.proc.getStateInformation (saved);

            Rig loaded;
            loaded.setParam ("keepTakes", 1.0f);
            loaded.proc.setStateInformation (saved.getData(), (int) saved.getSize());
            juce::MemoryBlock again; // the host asks for state again before the reload's analysis lands
            loaded.proc.getStateInformation (again);
            loaded.settle();
            expectEquals (loaded.proc.getNumTakes(), 3, "saved mid-analysis");

            Rig third;
            third.proc.setStateInformation (again.getData(), (int) again.getSize());
            third.settle();
            expectEquals (third.proc.getNumTakes(), 3, "saved before the reload's analysis landed");
        }

        beginTest ("olderTakesFollowTheSnap");
        {
            Rig rig;
            rig.setParam ("keepTakes", 1.0f);
            take (rig, 220); // A3
            take (rig, 330); // E4
            rig.setParam ("snapRoot", 0.0f);
            rig.setParam ("snapType", (float) (int) v2l::SnapType::ChordMajor); // C E G
            rig.settle();
            for (int i = 0; i < 300 && rig.proc.getStatus().contains ("Analyzing"); ++i) { juce::Thread::sleep (10); rig.settle(); }
            juce::Thread::sleep (300); // older takes are refreshed after the current one
            rig.settle();
            rig.proc.handleUpdateNowIfNeeded();
            rig.proc.useTakeForPhrase (0, 0);
            const int p = pitch0 (rig);
            expect (p >= 0 && (p % 12 == 0 || p % 12 == 4 || p % 12 == 7), "take 1's A3 snapped into C major: " + juce::String (p));
        }

        beginTest ("compedPhraseBorrowsItsTakesDynamics");
        {
            Rig rig;
            rig.setParam ("keepTakes", 1.0f);
            rig.ampStep = 0.97f;
            take (rig, 220); // fades out over the take
            rig.ampStep = 1.0f;
            take (rig, 220); // steady
            auto minDynamics = [&rig]
            {
                auto& p = rig.proc.getPerformance();
                int lo = 127;
                if (p.notes.empty()) return -1;
                for (auto& c : p.dynamics)
                    if (c.sample >= p.notes.front().startSample && c.sample < p.notes.back().endSample) lo = std::min (lo, c.value);
                return lo;
            };
            const int before = minDynamics();
            rig.proc.useTakeForPhrase (0, 0);
            const int after = minDynamics();
            expect (before > 110 && after < 100, "steady " + juce::String (before) + ", borrowed fade " + juce::String (after));
            rig.proc.undo();
            expect (minDynamics() > 110, "undo restores the current take's dynamics");
        }

        beginTest ("drumsStatusCountsHits");
        {
            Rig rig;
            rig.setParam ("mode", 1.0f);
            rig.recordTake (100);
            rig.settle();
            const auto st = rig.proc.getStatus();
            expect (st.contains ("hit") && ! st.contains ("No pitch") && ! st.contains ("keyswitches"), st);
        }

        beginTest ("keepsAtMostEightTakes");
        {
            Rig rig;
            rig.setParam ("keepTakes", 1.0f);
            for (int i = 0; i < 9; ++i) take (rig, 220);
            expectEquals (rig.proc.getNumTakes(), 8);
        }

        beginTest ("useTakeForPhraseIsUndoable");
        {
            Rig rig;
            rig.setParam ("keepTakes", 1.0f);
            take (rig, 220); // take 1: A3 (57)
            take (rig, 330); // take 2: E4 (64), current
            rig.proc.useTakeForPhrase (0, 0);
            expectEquals (pitch0 (rig), 57, "phrase taken from take 1");
            expect (rig.proc.undo());
            expectEquals (pitch0 (rig), 64);
        }

        beginTest ("takesSurviveSaveAndReload");
        {
            juce::MemoryBlock state;
            {
                Rig rig;
                rig.setParam ("keepTakes", 1.0f);
                take (rig, 220);
                take (rig, 330);
                rig.proc.getStateInformation (state);
            }
            Rig rig2;
            rig2.proc.setStateInformation (state.getData(), (int) state.getSize());
            rig2.settle();
            expectEquals (rig2.proc.getNumTakes(), 2);
            expectEquals (pitch0 (rig2), 64);
            rig2.proc.useTakeForPhrase (0, 0);
            expectEquals (pitch0 (rig2), 57, "older take's notes reloaded");
        }
    }
};

static ProcessorTest processorTest;
static CompTest compTest;
static EditsTest editsTest;
static ClipTest clipTest;
