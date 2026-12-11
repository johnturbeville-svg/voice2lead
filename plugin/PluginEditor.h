#pragma once

#include "PluginProcessor.h"
#include "NoteStrip.h"
#include "MidiDragHandle.h"
#include "VrfxLook.h"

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
    void chooseWavToSave();
    void saveLeadSheet (bool tenorBb);

    Voice2LeadProcessor& proc;
    VrfxLookAndFeel look; // before the controls: it outlives them
    LogoBar logoBar;
    using Attach = juce::AudioProcessorValueTreeState;

    juce::ToggleButton armButton { "Wait for Play" };
    juce::TextButton recordButton { juce::String::fromUTF8 ("\xe2\x97\x8f Record") };
    juce::TextButton loadButton { "Load..." };
    juce::TextButton saveButton { "Save..." };
    juce::TextButton copyButton { "Copy MIDI" };
    juce::TextButton profileButton { "Keyswitches..." };
    juce::TextButton triggersButton { "Triggers..." };
    juce::TextButton undoButton { "Undo" }, redoButton { "Redo" }, restoreButton { "Restore" };
    juce::TextButton previewButton { "Preview" };
    juce::TextButton leadSheetButton { "Lead sheet..." };
    juce::ToggleButton notesOnlyButton { "Notes only" }, keepTakesButton { "Keep takes" };
    juce::ComboBox keyBox, snapBox, feelBox, modeBox, instrumentBox, styleBox, octaveBox;
    juce::Slider strengthSlider { juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight };
    juce::Slider swingSlider { juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight };
    juce::Label feelLabel { {}, "Feel" }, strengthLabel { {}, "Strength" }, swingLabel { {}, "Swing" };
    juce::Label keyLabel { {}, "Key" }, snapLabel { {}, "Snap" }, styleLabel { {}, "Style" }, octaveLabel { {}, "Octave" };
    juce::Slider sensitivity { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow };
    juce::Slider offset { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow };
    juce::Label sensitivityLabel { {}, "Sensitivity" }, offsetLabel { {}, "Offset ms" };
    juce::Label status;
    NoteStrip noteStrip;
    MidiDragHandle dragHandle;

    std::unique_ptr<Attach::ButtonAttachment> armAttach, notesOnlyAttach, keepTakesAttach;
    std::unique_ptr<Attach::ComboBoxAttachment> keyAttach, snapAttach, feelAttach, modeAttach, instrumentAttach, octaveAttach;
    std::unique_ptr<Attach::SliderAttachment> strengthAttach, swingAttach;
    std::unique_ptr<Attach::SliderAttachment> sensitivityAttach, offsetAttach;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::Component::SafePointer<juce::CallOutBox> keyswitchBox, triggersBox;
    juce::Component::SafePointer<juce::Component> triggersPanel; // its parameter links are cut when the editor closes

    juce::TooltipWindow tooltips { this, 600 };
    juce::Rectangle<int> meterArea;
    std::vector<juce::Rectangle<int>> panels;
    float meterLevel = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Voice2LeadEditor)
};
