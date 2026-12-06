#include "PluginEditor.h"

Voice2LeadEditor::Voice2LeadEditor (Voice2LeadProcessor& p) : AudioProcessorEditor (p)
{
    setSize (760, 300);
}

void Voice2LeadEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colours::black);
    g.setColour (juce::Colours::white);
    g.setFont (juce::FontOptions (22.0f, juce::Font::bold));
    g.drawText ("Voice2Lead  |  VR.FX", getLocalBounds(), juce::Justification::centred);
}
