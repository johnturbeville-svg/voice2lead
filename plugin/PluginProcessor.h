#pragma once

#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include "Analyzer.h"
#include "mapping/Mapper.h"
#include "mapping/Snap.h"
#include "midi/MidiExport.h"
#include "CaptureBuffer.h"
#include <optional>

class Voice2LeadProcessor : public juce::AudioProcessor,
                            public juce::AsyncUpdater, // async: takes and results arrive here
                            private juce::AudioProcessorValueTreeState::Listener
{
public:
    Voice2LeadProcessor();
    ~Voice2LeadProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    //== Voice2Lead API (message thread) ==========================================================
    juce::AudioProcessorValueTreeState params;

    bool isStandalone() const { return wrapperType == wrapperType_Standalone; }
    void startManualRecord() { manualRecord = true; }
    void stopManualRecord() { manualRecord = false; }
    bool isRecording() const { return capture.isCapturing(); }

    bool loadAudioFile (const juce::File&);
    void reanalyzeNotes(); // re-run note splitting with the current Sensitivity

    std::function<void()> onAnalysisDone;
    const v2l::AnalysisResult& getResult() const { return result; }
    const v2l::Performance& getPerformance() const { return performance; }
    const v2l::InstrumentProfile& getProfile() const { return profile; }
    static juce::File getProfileFile();
    juce::MidiFile makeClip() const; // what Drag MIDI and Save .mid write
    const v2l::Take& getTake() const { return take; }
    float getInputPeak() const { return inputPeak.load(); }
    juce::String getStatus() const;

    void handleAsyncUpdate() override;

private:
    struct Finished { v2l::AnalysisResult result; v2l::Performance performance; };

    void parameterChanged (const juce::String& id, float) override;
    void loadProfile();
    void startAnalysis (v2l::Take t);
    void applyResult (Finished f);
    void finishCapture();

    v2l::CaptureBuffer capture;
    std::vector<float> mono;
    std::atomic<float> inputPeak { 0.0f };
    std::atomic<bool> manualRecord { false }, takePending { false }, clipping { false };
    bool wasPlaying = false;
    double lastPpq = 0;

    juce::ThreadPool pool { juce::ThreadPoolOptions{}.withNumberOfThreads (1) };
    juce::CriticalSection dataLock; // guards take, result and the worker's finished result
    v2l::Take take;
    v2l::AnalysisResult result;
    v2l::Performance performance;
    std::optional<Finished> finished; // written by the worker, collected in handleAsyncUpdate
    v2l::InstrumentProfile profile;
    std::atomic<bool> reanalyseRequested { false };
    int generation = 0, finishedGeneration = 0;
    bool analyzing = false;
    juce::String lastStatus, notice; // notice: one-off warning about the current take (e.g. cut at 60 s)
    juce::String profileNotice;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Voice2LeadProcessor)
};
