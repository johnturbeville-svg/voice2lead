#pragma once

#include "PluginProcessor.h"
#include "NoteStrip.h"
#include "MidiDragHandle.h"

class Voice2LeadEditor : public juce::AudioProcessorEditor, public juce::FileDragAndDropTarget, private juce::Timer
{
public:
    explicit Voice2LeadEditor (Voice2LeadProcessor&);
    ~Voice2LeadEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void filesDropped (const juce::StringArray& files, int, int) override;

private:
    void timerCallback() override;
    void refreshFromResult();
    void chooseFileToLoad();
    void chooseFileToSave();

    Voice2LeadProcessor& proc;
    using Attach = juce::AudioProcessorValueTreeState;

    juce::ToggleButton armButton { "Arm" };
    juce::TextButton recordButton { "Record" };
    juce::TextButton loadButton { "Load..." };
    juce::TextButton saveButton { "Save .mid..." };
    juce::TextButton profileButton { "Profile..." };
    juce::TextButton undoButton { "Undo" }, redoButton { "Redo" }, restoreButton { "Restore" };
    juce::ToggleButton notesOnlyButton { "Notes only" };
    juce::ComboBox keyBox, snapBox;
    juce::Label keyLabel { {}, "Key" }, snapLabel { {}, "Snap" };
    juce::Slider sensitivity { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow };
    juce::Slider offset { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow };
    juce::Label sensitivityLabel { {}, "Sensitivity" }, offsetLabel { {}, "Offset ms" };
    juce::Label status;
    NoteStrip noteStrip;
    MidiDragHandle dragHandle;

    std::unique_ptr<Attach::ButtonAttachment> armAttach, notesOnlyAttach;
    std::unique_ptr<Attach::ComboBoxAttachment> keyAttach, snapAttach;
    std::unique_ptr<Attach::SliderAttachment> sensitivityAttach, offsetAttach;
    std::unique_ptr<juce::FileChooser> chooser;

    juce::TooltipWindow tooltips { this, 600 };
    juce::Rectangle<int> meterArea;
    float meterLevel = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Voice2LeadEditor)
};
