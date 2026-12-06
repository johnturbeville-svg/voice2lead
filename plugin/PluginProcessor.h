#pragma once

#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include "Analyzer.h"
#include "CaptureBuffer.h"

class Voice2LeadProcessor : public juce::AudioProcessor, private juce::AsyncUpdater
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
    const v2l::Take& getTake() const { return take; }
    float getInputPeak() const { return inputPeak.load(); }
    juce::String getStatus() const;

private:
    void handleAsyncUpdate() override;
    void startAnalysis (v2l::Take t, bool fullReanalysis);
    void applyResult (int gen, v2l::AnalysisResult r);
    void finishCapture();

    v2l::CaptureBuffer capture;
    std::vector<float> mono;
    std::atomic<float> inputPeak { 0.0f };
    std::atomic<bool> manualRecord { false }, takePending { false }, clipping { false };
    bool wasPlaying = false;
    double lastPpq = 0;

    juce::ThreadPool pool { juce::ThreadPoolOptions{}.withNumberOfThreads (1) };
    juce::CriticalSection dataLock; // guards take + result between the message thread and state saving
    v2l::Take take;
    v2l::AnalysisResult result;
    int generation = 0;
    bool analyzing = false;
    juce::String lastStatus;

    JUCE_DECLARE_WEAK_REFERENCEABLE (Voice2LeadProcessor)
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Voice2LeadProcessor)
};
