#include "PluginProcessor.h"
#include "PluginEditor.h"

Voice2LeadProcessor::Voice2LeadProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true))
{
}

void Voice2LeadProcessor::prepareToPlay (double, int) {}

bool Voice2LeadProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet();
    return in == layouts.getMainOutputChannelSet()
        && (in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo());
}

void Voice2LeadProcessor::processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&)
{
    // Audio passes through untouched.
}

juce::AudioProcessorEditor* Voice2LeadProcessor::createEditor()
{
    return new Voice2LeadEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new Voice2LeadProcessor();
}
