#include <juce_audio_formats/juce_audio_formats.h>
#include "PluginProcessor.h"
#include "Synth.h"

namespace
{
struct FakePlayHead : juce::AudioPlayHead
{
    bool playing = false;
    double ppq = 0;
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo info;
        info.setIsPlaying (playing);
        info.setPpqPosition (ppq);
        info.setPpqPositionOfLastBarStart (std::floor (ppq / 4.0) * 4.0);
        info.setBpm (120.0);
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

    void block (float amp = 0.5f)
    {
        juce::AudioBuffer<float> buf (2, 512);
        for (int i = 0; i < 512; ++i)
        {
            const float s = amp * (float) std::sin (phase);
            phase += synth::twoPi * 220.0 / 48000.0;
            buf.setSample (0, i, s);
            buf.setSample (1, i, s);
        }
        proc.processBlock (buf, midi);
        if (head.playing) head.ppq += 512.0 / 48000.0 * 2.0; // 120 BPM
    }

    void recordTake (int blocks)
    {
        setArmed (true);
        head.playing = true;
        for (int i = 0; i < blocks; ++i) block();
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
            expect (rig.proc.getStatus().contains ("60 s"), rig.proc.getStatus());
            wav.deleteFile();
        }
    }
};

static ProcessorTest processorTest;
