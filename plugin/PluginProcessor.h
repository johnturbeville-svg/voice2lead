#pragma once

#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include "Analyzer.h"
#include "mapping/Mapper.h"
#include "mapping/Snap.h"
#include "midi/MidiExport.h"
#include "edit/NoteHistory.h"
#include "preview/PreviewSynth.h"
#include "notation/MusicXml.h"
#include "drums/Drums.h"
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
    // The Record button. Both switch Wait for Play off, so Stop always ends the take.
    void startManualRecord() { disarm(); manualRecord = true; }
    void stopManualRecord() { manualRecord = false; disarm(); }
    bool isRecording() const { return capture.isCapturing(); }

    /** The current take as a 16-bit mono WAV (for tuning takes). False if there is no take or it can't be written. */
    bool saveTakeWav (const juce::File& dest) const;
    bool loadAudioFile (const juce::File&);
    void reanalyzeNotes(); // re-run note splitting with the current Sensitivity

    std::function<void()> onNotesChanged; // after an analysis, an edit, undo or redo

    // Editing (message thread). Every call is one undoable step.
    void applyEdit (v2l::Notes edited);
    bool undo();
    bool redo();
    bool canUndo() const { return history.canUndo(); }
    bool canRedo() const { return history.canRedo(); }
    void restoreDetected();

    // Comping (message thread): with Keep takes on, every take is kept (max 8; the newest is current).
    int getNumTakes() const { return (int) kept.size(); }
    void useTakeForPhrase (int noteIndex, int takeIndex); // one undoable edit
    const v2l::AnalysisResult& getResult() const { return result; }
    const v2l::Performance& getPerformance() const { return performance; }
    const v2l::InstrumentProfile& getProfile() const { return profile; }
    static juce::File getProfileFile (v2l::Instrument = v2l::Instrument::TenorSax);
    juce::File currentProfileFile() const { return getProfileFile (loadedInstrument); }
    v2l::Instrument getInstrument() const { return loadedInstrument; }
    int countOutOfRange() const; // notes the current instrument can't play (message thread)
    /** Kontakt's keyswitch panel, slot 0..8 = C-1..G#-1. Setting one saves the profile file and re-maps every take. */
    v2l::Articulation getSlot (int slot) const { return v2l::slotArticulation (profile, slot); }
    void setSlot (int slot, v2l::Articulation a);
    /** One click: the style's articulation leaning, plus its feel grid, strength, swing and snap (message thread). */
    void applyStyle (v2l::Style);
    v2l::Style getStyle() const { return (v2l::Style) juce::jlimit (0, (int) v2l::Style::Count - 1, (int) params.getRawParameterValue ("style")->load()); }
    static juce::File getDrumMapFile() { return getProfileFile().getSiblingFile ("DrumMap.json"); }
    const v2l::DrumMap& getDrumMap() const { return drumMap; }
    bool isDrumsMode() const { return params.getRawParameterValue ("mode")->load() > 0.5f; }
    juce::MidiFile makeClip() const; // what Drag MIDI and Save .mid write
    juce::String makeLeadSheet (bool tenorBb) const; // MusicXML, with the same feel as the clip
    v2l::ExportOptions exportOptions() const;

    // Built-in preview voice (message thread).
    void startPreview();
    void stopPreview() { preview.stop(); }
    bool isPreviewing() const { return preview.isPlaying(); }
    const v2l::Take& getTake() const { return take; }
    int getTakeId() const { return takeId; } // changes with every new take (not with edits)
    float getInputPeak() const { return inputPeak.load(); }
    juce::String getStatus() const;

    void handleAsyncUpdate() override;

private:
    struct Settings // what a take's notes were made with
    {
        float sensitivity = -1; int root = 0, snap = 0; bool drums = false; int profileVersion = 0, style = 0;
        v2l::Triggers triggers;
        int octave = 0; // the Octave menu: 0 = Auto, else 1..5 = -2..+2
        bool operator== (const Settings& o) const { return juce::exactlyEqual (sensitivity, o.sensitivity) && root == o.root && snap == o.snap && drums == o.drums
                                                           && profileVersion == o.profileVersion && style == o.style && triggers == o.triggers && octave == o.octave; }
    };
    Settings currentSettings() const;
    v2l::Triggers currentTriggers() const;
    void setStyleTriggers (v2l::Style);
    juce::String noSoundHint() const; // what to fix when a take came in silent

    struct Finished { v2l::AnalysisResult result; v2l::Performance performance; Settings settings; bool newTake = true; };
    struct Refreshed { int id; v2l::AnalysisResult result; Settings settings; v2l::Performance perf; };
    void applyRefreshed();
    void refreshCurves(); // caller holds dataLock

    void disarm() { params.getParameter ("armed")->setValueNotifyingHost (0.0f); }
    void parameterChanged (const juce::String& id, float) override;
    void loadProfile();
    void startAnalysis (v2l::Take t, bool newTake);
    void notesChanged();
    void mixPreview (juce::AudioBuffer<float>& buffer); // audio thread
    void applyResult (Finished f);
    void finishCapture();

    v2l::CaptureBuffer capture;
    std::vector<float> mono, previewBuf;
    v2l::PreviewSynth preview;
    juce::SpinLock previewLock; // setSequence (message thread) vs render (audio thread)
    std::atomic<float> inputPeak { 0.0f }, takePeak { 1.0f }; // takePeak: loudest sample of the take being recorded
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
    v2l::DrumMap drumMap;
    // Kept takes: written under dataLock on the message thread (applyResult, applyRefreshed, setStateInformation),
    // so message-thread reads need no lock; getStateInformation (any thread) locks.
    struct KeptTake { v2l::Take take; v2l::AnalysisResult result; Settings settings; v2l::Performance perf; int id = 0; };
    std::vector<KeptTake> kept;
    std::vector<Refreshed> refreshed;       // older takes re-mapped by the worker (guarded by dataLock)
    std::vector<v2l::CurvePoint> ownDynamics, ownBend; // the current take's own curves, before borrowing
    bool restoringTakes = false;
    int nextKeptId = 1;
    std::optional<int> restoringCurrentId;  // the reloaded current take's id, until its analysis lands
    std::atomic<int> latestJob { 0 };
    v2l::NoteHistory history;              // performance.notes always mirrors history.current()
    v2l::Notes detectedNotes;              // the latest analysis, for "Restore detected take"
    std::optional<v2l::Notes> savedNotes;  // edited notes from a loaded project, applied on the first result
    bool pendingNewTake = false;          // savedNotes and pendingNewTake are guarded by dataLock
    int takeId = 0;
    std::atomic<bool> reanalyseRequested { false };
    int generation = 0, finishedGeneration = 0;
    bool analyzing = false;
    juce::String lastStatus, notice; // notice: one-off warning about the current take (e.g. cut at 60 s)
    juce::String profileNotice;
    int profileVersion = 0; // bumped when the keyswitches change, so kept takes are re-mapped too
    v2l::Instrument loadedInstrument = v2l::Instrument::TenorSax;
    v2l::Instrument selectedInstrument() const;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Voice2LeadProcessor)
};
