#pragma once

#include "PluginProcessor.h"

class Voice2LeadEditor : public juce::AudioProcessorEditor
{
public:
    explicit Voice2LeadEditor (Voice2LeadProcessor&);
    void paint (juce::Graphics&) override;

private:
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Voice2LeadEditor)
};
