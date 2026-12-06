#include "MidiDragHandle.h"
#include "midi/MidiExport.h"

void MidiDragHandle::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (1.0f);
    const bool on = isEnabled();
    g.setColour (on ? juce::Colour (0xffc9d1d9) : juce::Colour (0xff3a3f44));
    g.fillRoundedRectangle (r, 6.0f);
    g.setColour (on ? juce::Colours::black : juce::Colours::grey);
    g.setFont (juce::FontOptions (17.0f, juce::Font::bold));
    g.drawText (juce::CharPointer_UTF8 ("\xe2\x87\xb2 Drag MIDI"), r, juce::Justification::centred);
}

void MidiDragHandle::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging || ! isEnabled() || ! makeMidi || e.getDistanceFromDragStart() < 6) return;
    dragging = true;

    const auto file = juce::File::getSpecialLocation (juce::File::tempDirectory)
                          .getChildFile ("Voice2Lead_" + juce::Time::getCurrentTime().formatted ("%Y%m%d_%H%M%S") + ".mid");
    if (v2l::writeMidiFile (makeMidi(), file))
        juce::DragAndDropContainer::performExternalDragDropOfFiles ({ file.getFullPathName() }, false, this);
}
