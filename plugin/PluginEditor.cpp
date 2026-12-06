#include "PluginEditor.h"
#include "midi/MidiExport.h"

namespace
{
const juce::Colour background (0xff0b0d10), panel (0xff1b2026), chrome (0xffc9d1d9);

juce::FontOptions labelFont (float size = 17.0f) { return juce::FontOptions (size, juce::Font::bold); }
} // namespace

Voice2LeadEditor::Voice2LeadEditor (Voice2LeadProcessor& p) : AudioProcessorEditor (p), proc (p)
{
    auto& lf = getLookAndFeel();
    lf.setColour (juce::Slider::rotarySliderFillColourId, chrome);
    lf.setColour (juce::Slider::textBoxTextColourId, juce::Colours::white);
    lf.setColour (juce::TextButton::buttonColourId, panel);

    if (proc.isStandalone())
    {
        addAndMakeVisible (recordButton);
        recordButton.onClick = [this]
        {
            if (proc.isRecording()) proc.stopManualRecord();
            else proc.startManualRecord();
        };
    }
    else
    {
        addAndMakeVisible (armButton);
        armAttach = std::make_unique<Attach::ButtonAttachment> (proc.params, "armed", armButton);
    }

    for (auto* b : { &loadButton, &saveButton }) addAndMakeVisible (b);
    loadButton.onClick = [this] { chooseFileToLoad(); };
    saveButton.onClick = [this] { chooseFileToSave(); };

    for (auto* s : { &sensitivity, &offset })
    {
        addAndMakeVisible (s);
        s->setTextBoxStyle (juce::Slider::TextBoxBelow, false, 64, 22);
    }
    sensitivityAttach = std::make_unique<Attach::SliderAttachment> (proc.params, "sensitivity", sensitivity);
    offsetAttach = std::make_unique<Attach::SliderAttachment> (proc.params, "captureOffsetMs", offset);
    sensitivity.onDragEnd = [this] { proc.reanalyzeNotes(); };
    sensitivity.setTooltip ("Higher splits the take into more, shorter notes");
    offset.setTooltip ("If you sing live and the clip lands late, raise this until it lines up");

    for (auto* l : { &sensitivityLabel, &offsetLabel })
    {
        addAndMakeVisible (l);
        l->setFont (labelFont (16.0f));
        l->setJustificationType (juce::Justification::centred);
    }

    addAndMakeVisible (status);
    status.setFont (labelFont (17.0f));
    status.setColour (juce::Label::backgroundColourId, panel);
    status.setColour (juce::Label::textColourId, juce::Colours::white);

    addAndMakeVisible (noteStrip);
    addAndMakeVisible (dragHandle);
    dragHandle.makeMidi = [this] { return v2l::buildMidi (proc.getResult().notes, proc.getTake()); };

    proc.onAnalysisDone = [this] { refreshFromResult(); };
    refreshFromResult();

    setResizable (true, true);
    setResizeLimits (640, 300, 1600, 900);
    setSize (760, 340);
    startTimerHz (30);
}

Voice2LeadEditor::~Voice2LeadEditor()
{
    proc.onAnalysisDone = nullptr;
}

void Voice2LeadEditor::refreshFromResult()
{
    noteStrip.setData (proc.getTake(), proc.getResult());
    const bool hasNotes = ! proc.getResult().notes.empty();
    dragHandle.setEnabled (hasNotes);
    saveButton.setEnabled (hasNotes);
    dragHandle.repaint();
}

void Voice2LeadEditor::timerCallback()
{
    status.setText (proc.getStatus(), juce::dontSendNotification);
    if (proc.isStandalone())
        recordButton.setButtonText (proc.isRecording() ? "Stop" : "Record");
    meterLevel = proc.getInputPeak();
    repaint (meterArea);
}

void Voice2LeadEditor::chooseFileToLoad()
{
    chooser = std::make_unique<juce::FileChooser> ("Load a voice recording", juce::File(), "*.wav;*.aif;*.aiff");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [this] (const juce::FileChooser& fc)
                          {
                              if (fc.getResult().existsAsFile()) proc.loadAudioFile (fc.getResult());
                          });
}

void Voice2LeadEditor::chooseFileToSave()
{
    chooser = std::make_unique<juce::FileChooser> ("Save MIDI clip", juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Voice2Lead.mid"), "*.mid");
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                              | juce::FileBrowserComponent::warnAboutOverwriting,
                          [this] (const juce::FileChooser& fc)
                          {
                              auto f = fc.getResult();
                              if (f == juce::File()) return;
                              if (! f.hasFileExtension ("mid")) f = f.withFileExtension ("mid");
                              if (! v2l::writeMidiFile (v2l::buildMidi (proc.getResult().notes, proc.getTake()), f))
                                  juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Couldn't save",
                                                                          "Voice2Lead couldn't write " + f.getFullPathName());
                          });
}

void Voice2LeadEditor::paint (juce::Graphics& g)
{
    g.fillAll (background);

    // Top bar: product name and VR.FX wordmark (the full logo lockup comes in milestone 4).
    auto top = getLocalBounds().removeFromTop (40).reduced (12, 6);
    g.setColour (juce::Colours::white);
    g.setFont (labelFont (24.0f));
    g.drawText ("Voice2Lead", top, juce::Justification::centredLeft);
    g.setColour (chrome);
    g.drawText ("VR.FX", top, juce::Justification::centredRight);

    // Input meter.
    g.setColour (panel);
    g.fillRoundedRectangle (meterArea.toFloat(), 4.0f);
    const float level = juce::jlimit (0.0f, 1.0f, meterLevel);
    auto fill = meterArea.toFloat().reduced (3.0f);
    fill = fill.removeFromBottom (fill.getHeight() * level);
    g.setColour (level > 0.95f ? juce::Colours::red : juce::Colour (0xff5fd38d));
    g.fillRoundedRectangle (fill, 2.0f);
}

void Voice2LeadEditor::resized()
{
    auto r = getLocalBounds().reduced (12);
    r.removeFromTop (34);

    auto controls = r.removeFromTop (104);
    auto first = controls.removeFromLeft (110);
    (proc.isStandalone() ? static_cast<juce::Component&> (recordButton) : armButton).setBounds (first.removeFromTop (38).reduced (0, 2));
    loadButton.setBounds (first.removeFromTop (38).reduced (0, 2));
    controls.removeFromLeft (12);

    for (auto [s, l] : { std::pair { &sensitivity, &sensitivityLabel }, std::pair { &offset, &offsetLabel } })
    {
        auto col = controls.removeFromLeft (100);
        l->setBounds (col.removeFromTop (20));
        s->setBounds (col);
    }
    meterArea = controls.removeFromLeft (22).withTrimmedLeft (4).reduced (0, 4);

    auto bottom = r.removeFromBottom (40);
    saveButton.setBounds (bottom.removeFromRight (130).reduced (2));
    dragHandle.setBounds (bottom.removeFromRight (140).reduced (2));
    status.setBounds (bottom.reduced (0, 2));

    r.removeFromBottom (6);
    noteStrip.setBounds (r);
}
