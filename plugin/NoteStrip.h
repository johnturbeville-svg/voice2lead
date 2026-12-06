#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include "Analyzer.h"

/** Waveform outline plus detected notes on a pitch axis. Low-confidence notes are outlined in amber. */
class NoteStrip : public juce::Component
{
public:
    void setData (const v2l::Take& take, const std::vector<v2l::Note>& notesToShow);
    void paint (juce::Graphics&) override;
    void resized() override { buildPeaks(); }

private:
    void buildPeaks();

    std::vector<float> audio; // shortcut: copies the take (≤ 60 s); fine for M1, share it if memory matters
    double sampleRate = 48000;
    std::vector<v2l::Note> notes;
    std::vector<std::pair<float, float>> peaks;
};
