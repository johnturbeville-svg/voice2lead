#include "MidiDragHandle.h"
#include "VrfxLook.h"
#include "midi/MidiExport.h"

void MidiDragHandle::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (1.0f);
    const bool on = isEnabled();
    vrfx::fillChrome (g, r, 5.0f);
    if (on) // the main action: a lit band, like a latched button
    {
        g.setColour (vrfx::ledOn.withAlpha (0.85f));
        g.fillRoundedRectangle (r.withTop (r.getBottom() - 5.0f).reduced (6.0f, 1.0f), 2.0f);
    }
    else
    {
        g.setColour (juce::Colour (0xff1a1d21).withAlpha (0.55f));
        g.fillRoundedRectangle (r, 5.0f);
    }
    g.setColour (vrfx::textOnChrome.withMultipliedAlpha (on ? 1.0f : 0.6f));
    g.setFont (vrfx::bold (17.0f));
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
