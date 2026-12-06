#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_basics/juce_audio_basics.h>

/** Drag this onto an FL channel or the playlist: it writes the clip to a temp .mid and drags the file. */
class MidiDragHandle : public juce::Component
{
public:
    std::function<juce::MidiFile()> makeMidi;

    void paint (juce::Graphics&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override { dragging = false; } // a Windows OS drag can swallow mouseUp
    void mouseUp (const juce::MouseEvent&) override { dragging = false; }

private:
    bool dragging = false;
};
