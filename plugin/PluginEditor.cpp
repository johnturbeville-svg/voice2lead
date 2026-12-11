#include "PluginEditor.h"
#include "midi/MidiExport.h"
#include "MidiClipboard.h"
#include <tuple>

namespace
{
const juce::Colour panel (0xff1b2026);

juce::FontOptions labelFont (float size = 17.0f) { return juce::FontOptions (size, juce::Font::bold); }

/** Mirrors Kontakt's Session Horns KEYSWITCHES panel: 3 x 3 slots, C-1 to G#-1, each with the same menu as Kontakt. */
class KeyswitchPanel : public juce::Component
{
public:
    explicit KeyswitchPanel (Voice2LeadProcessor& p) : proc (p)
    {
        using A = v2l::Articulation;
        // Kontakt's menu order. Fall isn't a Session Horns articulation (Voice2Lead bends it instead).
        const A order[] = { A::NonVibrato, A::Vibrato, A::MarcatoLong, A::MarcatoMedium, A::Staccato, A::Staccatissimo, A::Rip, A::Grace,
                            A::GraceVibrato, A::FoPiCre2Beat, A::FoPiCre4Beat, A::Growl, A::GrowlVibrato, A::TrillSemi, A::TrillWhole };
        addAndMakeVisible (title);
        title.setFont (labelFont (17.0f));
        title.setJustificationType (juce::Justification::centredLeft);
        for (int s = 0; s < v2l::numSlots; ++s)
        {
            auto& slot = slots[(size_t) s];
            slot.note.setText (juce::MidiMessage::getMidiNoteName (v2l::firstSlotNote + s, true, true, 3), juce::dontSendNotification); // Kontakt names: C-1
            slot.note.setFont (labelFont (16.0f));
            for (auto a : order) slot.box.addItem (v2l::articulationLabel (a), (int) a + 1);
            slot.box.addItem ("Empty", emptyId);
            const auto current = proc.getSlot (s);
            slot.box.setSelectedId (current < A::Count ? (int) current + 1 : emptyId, juce::dontSendNotification);
            slot.box.setTitle ("Keyswitch " + slot.note.getText());
            slot.box.onChange = [this, s]
            {
                const int id = slots[(size_t) s].box.getSelectedId();
                proc.setSlot (s, id == emptyId ? A::Count : (A) (id - 1));
                for (int k = 0; k < v2l::numSlots; ++k) // an articulation can only be on one slot: show where it moved from
                {
                    const auto a = proc.getSlot (k);
                    slots[(size_t) k].box.setSelectedId (a < A::Count ? (int) a + 1 : emptyId, juce::dontSendNotification);
                }
            };
            addAndMakeVisible (slot.note);
            addAndMakeVisible (slot.box);
        }
        addAndMakeVisible (fileButton);
        fileButton.onClick = [this] { proc.currentProfileFile().revealToUser(); };
        // Kontakt's CONTROL tab, saved with this project.
        for (auto [box, label, id] : { std::tuple { &dynamicsBox, &dynamicsLabel, "kontaktDynamics" }, std::tuple { &wheelBox, &wheelLabel, "kontaktWheel" } })
        {
            const auto* choice = dynamic_cast<juce::AudioParameterChoice*> (proc.params.getParameter (id));
            box->addItemList (choice->choices, 1);
            box->setSelectedItemIndex (choice->getIndex(), juce::dontSendNotification);
            // No attachment: this call-out can outlive the processor by a moment when the editor closes.
            box->onChange = [this, box, id]
            {
                if (auto* c = dynamic_cast<juce::AudioParameterChoice*> (proc.params.getParameter (id))) *c = box->getSelectedItemIndex(); // tells FL too
            };
            box->setTitle (choice->name);
            label->setText (choice->name.fromFirstOccurrenceOf ("Kontakt ", false, false), juce::dontSendNotification);
            label->setFont (labelFont (16.0f));
            addAndMakeVisible (*label);
            addAndMakeVisible (*box);
        }
        dynamicsBox.setTooltip ("Kontakt CONTROL tab, Dynamic Control. Velocity: Voice2Lead sends no CC11. Midi CC11: the sax swells with your voice");
        wheelBox.setTooltip ("Kontakt CONTROL tab, Pitch Wheel. Doits/Falls: Voice2Lead sends no pitch bend, or it would trigger falls");
        title.setText (juce::String (v2l::instrumentName (proc.getInstrument())) + ": set these the same as Kontakt's KEYSWITCHES panel and CONTROL tab",
                       juce::dontSendNotification);
        setSize (3 * 250 + 20, 40 + 3 * 44 + 50 + 44);
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced (10);
        title.setBounds (r.removeFromTop (34));
        fileButton.setBounds (r.removeFromBottom (40).removeFromRight (170).reduced (2));
        auto control = r.removeFromBottom (44).reduced (4);
        for (auto [label, box] : { std::pair { &dynamicsLabel, &dynamicsBox }, std::pair { &wheelLabel, &wheelBox } })
        {
            auto half = control.removeFromLeft (r.getWidth() / 2);
            label->setBounds (half.removeFromLeft (170));
            box->setBounds (half.reduced (4, 0));
        }
        const int colW = r.getWidth() / 3;
        for (int s = 0; s < v2l::numSlots; ++s) // Kontakt fills columns top to bottom
        {
            auto cell = juce::Rectangle<int> (r.getX() + (s / 3) * colW, r.getY() + (s % 3) * 44, colW, 44).reduced (4, 4);
            slots[(size_t) s].note.setBounds (cell.removeFromLeft (52));
            slots[(size_t) s].box.setBounds (cell);
        }
    }

private:
    static constexpr int emptyId = 1000;
    struct Slot { juce::Label note; juce::ComboBox box; };
    Voice2LeadProcessor& proc;
    juce::Label title;
    std::array<Slot, (size_t) v2l::numSlots> slots;
    juce::TextButton fileButton { "Show profile file" };
    juce::Label dynamicsLabel, wheelLabel;
    juce::ComboBox dynamicsBox, wheelBox;
};
/** When each articulation plays, in two columns. Every control is a plug-in parameter, so FL saves it with the project. */
class TriggersPanel : public juce::Component
{
public:
    explicit TriggersPanel (Voice2LeadProcessor& p)
    {
        using Attach = juce::AudioProcessorValueTreeState;
        addAndMakeVisible (title);
        title.setFont (labelFont (17.0f));
        title.setText ("When each articulation plays. Picking a Style sets these; then change any.", juce::dontSendNotification);
        const std::pair<const char*, const char*> entries[] = { // left column, then right
            { "trigStaccatissimo", "Staccatissimo: detached notes under" }, { "trigStaccato", "Staccato: detached notes under" },
            { "trigMarcato", "Marcato: hard attacks from" }, { "trigGrace", "Grace: scoops of at least" }, { "trigRip", "Rip: scoops over" },
            { "trigVibratoMin", "Vibrato (sung): notes from" }, { "trigAddVibrato", "Add vibrato: notes held over" },
            { "trigGrowl", "Growl" }, { "ornaments", "Turns & trills: notes under" }, { "maxNote", "Max note length" } };
        for (auto [id, text] : entries)
        {
            auto& r = *rows.emplace_back (std::make_unique<Row>());
            r.label.setText (text, juce::dontSendNotification);
            r.label.setFont (labelFont (16.0f));
            addAndMakeVisible (r.label);
            const juce::String pid (id);
            if (pid == "trigGrowl")
            {
                if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (p.params.getParameter (id))) r.box.addItemList (choice->choices, 1);
                r.box.setTitle (text);
                r.boxAttach = std::make_unique<Attach::ComboBoxAttachment> (p.params, id, r.box);
                addAndMakeVisible (r.box);
                continue;
            }
            if (pid == "ornaments") // an on/off switch, then the "very short" length
            {
                r.toggle.setButtonText ("On");
                r.toggleAttach = std::make_unique<Attach::ButtonAttachment> (p.params, id, r.toggle);
                addAndMakeVisible (r.toggle);
                id = "trigOrnament";
            }
            r.slider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 86, 24);
            r.slider.setWantsKeyboardFocus (true);
            r.slider.setTitle (text);
            r.sliderAttach = std::make_unique<Attach::SliderAttachment> (p.params, id, r.slider);
            addAndMakeVisible (r.slider);
        }
        rows[1]->label.setTooltip ("Short notes with a gap after them. Staccatissimo is checked first.");
        rows[5]->label.setTooltip ("Vibrato you sang plays only on notes at least this long.");
        rows[6]->label.setTooltip ("Off: only sung vibrato. Otherwise every note held this long gets vibrato.");
        rows[7]->label.setTooltip ("Off, only where you growled, or also on long hard attacks.");
        rows[8]->label.setTooltip ("Runs of very short notes stepping back and forth become an even trill or turn "
                                   "(one Sax Trill note if a keyswitch slot has Sax Trill).");
        rows[9]->label.setTooltip ("Notes longer than this are cut short: stops a wobbly held note running on. Off = as sung.");
        setSize (2 * colWidth + 30, 44 + 5 * rowHeight + 14);
    }

    /** Unlinks every control from the parameters. The call-out box is deleted later, asynchronously, and by then
        the plugin (and its parameters) may be gone. */
    void detach()
    {
        for (auto& r : rows) { r->sliderAttach.reset(); r->toggleAttach.reset(); r->boxAttach.reset(); }
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced (10);
        title.setBounds (r.removeFromTop (34));
        for (size_t i = 0; i < rows.size(); ++i)
        {
            auto& row = *rows[i];
            auto line = juce::Rectangle<int> (r.getX() + (int) (i / 5) * (colWidth + 10), r.getY() + (int) (i % 5) * rowHeight, colWidth, rowHeight)
                            .reduced (0, 3);
            row.label.setBounds (line.removeFromLeft (276));
            if (row.toggle.isVisible()) row.toggle.setBounds (line.removeFromLeft (62));
            if (row.box.isVisible()) row.box.setBounds (line);
            else row.slider.setBounds (line);
        }
    }

private:
    static constexpr int colWidth = 560, rowHeight = 38;
    struct Row
    {
        juce::Label label;
        juce::Slider slider { juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight };
        juce::ToggleButton toggle;
        juce::ComboBox box;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> sliderAttach;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> toggleAttach;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> boxAttach;
    };
    juce::Label title;
    std::vector<std::unique_ptr<Row>> rows;
};
} // namespace

Voice2LeadEditor::Voice2LeadEditor (Voice2LeadProcessor& p) : AudioProcessorEditor (p), proc (p)
{
    setLookAndFeel (&look);
    for (auto* s : { &sensitivity, &offset, &strengthSlider, &swingSlider })
        s->setWantsKeyboardFocus (true); // Tab reaches them; the arrow keys turn them

    // Tab goes panel by panel, top to bottom inside each; a mouse click doesn't leave a focus ring behind.
    int order = 1;
    for (juce::Component* c : std::initializer_list<juce::Component*> {
             &recordButton, &armButton, &loadButton, &instrumentBox, &modeBox, &sensitivity, &offset, &styleBox, &keyBox, &snapBox, &octaveBox,
             &notesOnlyButton, &profileButton, &triggersButton, &keepTakesButton, &feelBox, &strengthSlider, &swingSlider, &noteStrip,
             &previewButton, &undoButton, &redoButton, &restoreButton, &copyButton, &saveButton, &leadSheetButton })
    {
        c->setExplicitFocusOrder (order++);
        if (c != &noteStrip) c->setMouseClickGrabsKeyboardFocus (false);
    }
    addAndMakeVisible (logoBar);
    armButton.setColour (juce::ToggleButton::tickColourId, vrfx::ledRec);
    recordButton.setColour (juce::TextButton::buttonOnColourId, vrfx::ledRec);
    recordButton.setColour (juce::TextButton::textColourOffId, juce::Colour (0xff9a0f0f)); // deep red on chrome: reads as "record"

    // Record works in FL and in the standalone app: sing now, with the song playing or stopped.
    addAndMakeVisible (recordButton);
    recordButton.setTooltip ("Record your voice now, with the song playing or stopped. Press Stop when you're done.");
    recordButton.onClick = [this]
    {
        if (proc.isRecording()) proc.stopManualRecord();
        else proc.startManualRecord();
    };
    if (! proc.isStandalone()) // the old Arm: one pass of the song, from Play to Stop
    {
        addAndMakeVisible (armButton);
        armAttach = std::make_unique<Attach::ButtonAttachment> (proc.params, "armed", armButton);
        armButton.setTooltip ("Start recording when you press Play in FL, and stop when FL stops");
    }

    addAndMakeVisible (instrumentBox);
    if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (proc.params.getParameter ("instrument")))
        instrumentBox.addItemList (choice->choices, 1);
    instrumentAttach = std::make_unique<Attach::ComboBoxAttachment> (proc.params, "instrument", instrumentBox);
    instrumentBox.setTooltip ("Which Session Horns Pro solo instrument plays the clip: sets its keyswitches and range");

    addAndMakeVisible (modeBox);
    modeBox.addItemList ({ "Lead", "Drums" }, 1);
    modeAttach = std::make_unique<Attach::ComboBoxAttachment> (proc.params, "mode", modeBox);
    modeBox.setTooltip ("Lead: sing a melody. Drums: beatbox kick, snare and hi-hat (notes from DrumMap.json)");

    for (auto* b : { &loadButton, &saveButton }) addAndMakeVisible (b);
    loadButton.onClick = [this] { chooseFileToLoad(); };
    saveButton.onClick = [this]
    {
        juce::PopupMenu m;
        m.addItem ("MIDI clip (.mid)...", [this] { chooseFileToSave(); });
        m.addItem ("Voice take (.wav), for tuning...", [this] { chooseWavToSave(); });
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&saveButton));
    };

    for (auto* s : { &sensitivity, &offset })
    {
        addAndMakeVisible (s);
        s->setTextBoxStyle (juce::Slider::TextBoxBelow, false, 64, 22);
    }
    sensitivityAttach = std::make_unique<Attach::SliderAttachment> (proc.params, "sensitivity", sensitivity);
    offsetAttach = std::make_unique<Attach::SliderAttachment> (proc.params, "captureOffsetMs", offset);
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
    status.setColour (juce::Label::backgroundColourId, juce::Colours::transparentBlack); // glass drawn behind it
    status.setColour (juce::Label::textColourId, juce::Colours::white);

    // Snap to key: the processor re-runs the analysis whenever Key or Snap changes.
    for (auto [box, label, id] : { std::tuple { &keyBox, &keyLabel, "snapRoot" }, std::tuple { &snapBox, &snapLabel, "snapType" },
                                   std::tuple { &octaveBox, &octaveLabel, "octave" } })
    {
        addAndMakeVisible (box);
        addAndMakeVisible (label);
        label->setFont (labelFont (16.0f));
        if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (proc.params.getParameter (id)))
            box->addItemList (choice->choices, 1);
    }
    // Style: not attached, so reopening a project never re-applies a preset over your own Feel and Snap settings.
    addAndMakeVisible (styleBox);
    addAndMakeVisible (styleLabel);
    styleLabel.setFont (labelFont (16.0f));
    for (int i = 0; i < (int) v2l::Style::Count; ++i) styleBox.addItem (v2l::styleName ((v2l::Style) i), i + 1);
    styleBox.setSelectedId ((int) proc.getStyle() + 1, juce::dontSendNotification);
    styleBox.setTitle ("Style");
    styleBox.setTooltip ("One click sets the feel, swing and snap scale for the style, and how notes are articulated. Set Key yourself.");
    styleBox.onChange = [this] { proc.applyStyle ((v2l::Style) (styleBox.getSelectedId() - 1)); };
    keyAttach = std::make_unique<Attach::ComboBoxAttachment> (proc.params, "snapRoot", keyBox);
    snapAttach = std::make_unique<Attach::ComboBoxAttachment> (proc.params, "snapType", snapBox);
    octaveAttach = std::make_unique<Attach::ComboBoxAttachment> (proc.params, "octave", octaveBox);
    octaveBox.setTooltip ("Auto moves your line up or down whole octaves to sit in the horn's range (trumpet up, tuba down). Or pick it yourself.");
    snapBox.setTooltip ("Pull every note onto a scale or onto a chord's tones (Off = exactly what you sang)");

    // Keep your feel: applied to the dragged clip, the preview and the lead sheet (the note view shows timing as sung).
    addAndMakeVisible (feelBox);
    if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (proc.params.getParameter ("feelGrid")))
        feelBox.addItemList (choice->choices, 1);
    feelAttach = std::make_unique<Attach::ComboBoxAttachment> (proc.params, "feelGrid", feelBox);
    feelBox.setTooltip ("Quantize grid for the clip (Off = exactly as sung)");
    for (auto* s : { &strengthSlider, &swingSlider })
    {
        addAndMakeVisible (s);
        s->setTextBoxStyle (juce::Slider::TextBoxRight, false, 52, 22);
        s->setTextValueSuffix ("%");
    }
    strengthAttach = std::make_unique<Attach::SliderAttachment> (proc.params, "feelStrength", strengthSlider);
    swingAttach = std::make_unique<Attach::SliderAttachment> (proc.params, "swing", swingSlider);
    strengthSlider.setTooltip ("How far notes move toward the grid (100% = exactly on it)");
    swingSlider.setTooltip ("Delays off-beats (100% = full triplet shuffle)");
    for (auto* l : { &feelLabel, &strengthLabel, &swingLabel })
    {
        addAndMakeVisible (l);
        l->setFont (labelFont (16.0f));
    }

    addAndMakeVisible (keepTakesButton);
    keepTakesAttach = std::make_unique<Attach::ButtonAttachment> (proc.params, "keepTakes", keepTakesButton);
    keepTakesButton.setTooltip ("Keep up to 8 passes; right-click a note to use that phrase from an earlier take");

    addAndMakeVisible (notesOnlyButton);
    notesOnlyAttach = std::make_unique<Attach::ButtonAttachment> (proc.params, "notesOnly", notesOnlyButton);
    notesOnlyButton.setTooltip ("Drag plain notes only: no keyswitches, dynamics or bends");
    addAndMakeVisible (profileButton);
    profileButton.setTooltip ("Match Voice2Lead to your Session Horns Pro keyswitch panel and CONTROL tab");
    profileButton.onClick = [this]
    {
        // Inside the plugin window, so it inherits the look and goes away with the editor.
        keyswitchBox = &juce::CallOutBox::launchAsynchronously (std::make_unique<KeyswitchPanel> (proc),
                                                                getLocalArea (&profileButton, profileButton.getLocalBounds()), this);
    };

    addAndMakeVisible (triggersButton);
    triggersButton.setTooltip ("Choose when each articulation plays, turns and trills, and the longest note");
    triggersButton.onClick = [this]
    {
        auto panel = std::make_unique<TriggersPanel> (proc);
        triggersPanel = panel.get();
        triggersBox = &juce::CallOutBox::launchAsynchronously (std::move (panel), getLocalArea (&triggersButton, triggersButton.getLocalBounds()), this);
    };

    addAndMakeVisible (noteStrip);
    noteStrip.onEdit = [this] (v2l::Notes n) { proc.applyEdit (std::move (n)); };
    noteStrip.onUndo = [this] { proc.undo(); };
    noteStrip.onRedo = [this] { proc.redo(); };
    noteStrip.onUseTake = [this] (int note, int takeIndex) { proc.useTakeForPhrase (note, takeIndex); };
    for (auto* b : { &undoButton, &redoButton, &restoreButton, &previewButton }) addAndMakeVisible (b);
    previewButton.onClick = [this] { if (proc.isPreviewing()) proc.stopPreview(); else proc.startPreview(); };
    addAndMakeVisible (leadSheetButton);
    leadSheetButton.setTooltip ("Save the part as sheet music (MusicXML) for MuseScore, Finale or Sibelius");
    leadSheetButton.onClick = [this]
    {
        juce::PopupMenu m;
        m.addItem (1, "Concert pitch");
        m.addItem (2, juce::String::fromUTF8 ("Tenor sax in B\xe2\x99\xad (written a 9th up)"));
        m.setLookAndFeel (&look);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&leadSheetButton),
                         [safe = juce::Component::SafePointer<Voice2LeadEditor> (this)] (int choice)
                         {
                             if (safe != nullptr && choice > 0) safe->saveLeadSheet (choice == 2);
                         });
    };
    previewButton.setTooltip ("Hear the clip with a simple built-in sax-like sound (keyswitches are silent)");
    undoButton.onClick = [this] { proc.undo(); };
    redoButton.onClick = [this] { proc.redo(); };
    restoreButton.onClick = [this] { proc.restoreDetected(); };
    undoButton.setTooltip ("Undo (Ctrl+Z)");
    redoButton.setTooltip ("Redo (Ctrl+Y)");
    restoreButton.setTooltip ("Put back the notes exactly as detected (undoable)");
    noteStrip.setTooltip ("Click to select (Shift/Ctrl adds), drag up/down to move, right-click for more. Delete removes; arrow keys move.");
    addAndMakeVisible (dragHandle);
    dragHandle.makeMidi = [this] { return proc.makeClip(); };
    addAndMakeVisible (copyButton);
    copyButton.setTooltip ("Copy the clip. In FL's piano roll press Shift+Ctrl+V (Paste from MIDI clipboard): plain Ctrl+V only pastes FL's own notes");
    copyButton.onClick = [this]
    {
        auto* peer = getPeer();
        const bool ok = copyMidiToClipboard (proc.makeClip(), peer != nullptr ? peer->getNativeHandle() : nullptr);
        copyButton.setButtonText (ok ? juce::String::fromUTF8 ("Copied \xe2\x9c\x93") : juce::String ("Copy failed"));
        juce::Timer::callAfterDelay (2500, [safe = juce::Component::SafePointer<Voice2LeadEditor> (this)]
        {
            if (safe != nullptr) safe->copyButton.setButtonText ("Copy MIDI");
        });
    };

    proc.onNotesChanged = [this] { refreshFromResult(); };
    refreshFromResult();

    setResizable (true, true);
    setResizeLimits (1190, 380, 2000, 1000);
    setSize (1210, 440);
    startTimerHz (30);
}

Voice2LeadEditor::~Voice2LeadEditor()
{
    juce::PopupMenu::dismissAllActiveMenus(); // open menus use our look: close them before it goes
    if (keyswitchBox != nullptr) keyswitchBox->dismiss();
    if (auto* panel = dynamic_cast<TriggersPanel*> (triggersPanel.getComponent())) panel->detach();
    if (triggersBox != nullptr) triggersBox->dismiss();
    setLookAndFeel (nullptr);
    proc.onNotesChanged = nullptr;
}

void Voice2LeadEditor::refreshFromResult()
{
    noteStrip.setDrumLabels (proc.isDrumsMode() ? &proc.getDrumMap() : nullptr);
    noteStrip.numTakes = proc.getNumTakes();
    noteStrip.lowNote = proc.getProfile().lowNote;
    noteStrip.highNote = proc.getProfile().highNote;
    noteStrip.setNotes (proc.getTake(), proc.getPerformance().notes, proc.getTakeId());
    const bool hasNotes = ! proc.getPerformance().notes.empty();
    dragHandle.setEnabled (hasNotes);
    copyButton.setEnabled (hasNotes);
    saveButton.setEnabled (hasNotes);
    dragHandle.repaint();
}

void Voice2LeadEditor::timerCallback()
{
    status.setText (proc.getStatus(), juce::dontSendNotification);
    recordButton.setButtonText (proc.isRecording() ? juce::String::fromUTF8 ("\xe2\x96\xa0 Stop") : juce::String::fromUTF8 ("\xe2\x97\x8f Record"));
    recordButton.setToggleState (proc.isRecording(), juce::dontSendNotification);
    meterLevel = proc.getInputPeak();
    styleBox.setSelectedId ((int) proc.getStyle() + 1, juce::dontSendNotification); // follows automation and project reloads
    undoButton.setEnabled (proc.canUndo());
    redoButton.setEnabled (proc.canRedo());
    restoreButton.setEnabled (! proc.getTake().audio.empty());
    previewButton.setEnabled (! proc.getPerformance().notes.empty());
    const bool drums = proc.isDrumsMode();
    leadSheetButton.setEnabled (! drums && ! proc.getPerformance().notes.empty());
    for (auto* c : { (juce::Component*) &keyBox, (juce::Component*) &snapBox, (juce::Component*) &notesOnlyButton, (juce::Component*) &instrumentBox,
                     (juce::Component*) &styleBox, (juce::Component*) &triggersButton })
        c->setEnabled (! drums);
    previewButton.setToggleState (proc.isPreviewing(), juce::dontSendNotification);
    previewButton.setButtonText (proc.isPreviewing() ? juce::String::fromUTF8 ("\xe2\x96\xa0 Stop") : juce::String::fromUTF8 ("\xe2\x96\xb6 Preview"));
    repaint (meterArea);
}

bool Voice2LeadEditor::isInterestedInFileDrag (const juce::StringArray& files)
{
    return files.size() == 1 && juce::File (files[0]).hasFileExtension ("wav;aif;aiff;mp3");
}

void Voice2LeadEditor::filesDropped (const juce::StringArray& files, int, int)
{
    if (isInterestedInFileDrag (files)) proc.loadAudioFile (juce::File (files[0]));
}

void Voice2LeadEditor::chooseFileToLoad()
{
    chooser = std::make_unique<juce::FileChooser> ("Load a voice recording", juce::File(), "*.wav;*.aif;*.aiff;*.mp3");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [this] (const juce::FileChooser& fc)
                          {
                              if (fc.getResult().existsAsFile()) proc.loadAudioFile (fc.getResult());
                          });
}

void Voice2LeadEditor::chooseWavToSave()
{
    chooser = std::make_unique<juce::FileChooser> ("Save voice take",
                                                   juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Voice2Lead take.wav"), "*.wav");
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                              | juce::FileBrowserComponent::warnAboutOverwriting,
                          [this] (const juce::FileChooser& fc)
                          {
                              const auto f = fc.getResult();
                              if (f != juce::File() && ! proc.saveTakeWav (f.withFileExtension ("wav")))
                                  juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Voice2Lead",
                                                                          "Couldn't save the take to " + f.getFullPathName());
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
                              if (! v2l::writeMidiFile (proc.makeClip(), f))
                                  juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Couldn't save",
                                                                          "Voice2Lead couldn't write " + f.getFullPathName());
                          });
}

void Voice2LeadEditor::saveLeadSheet (bool tenorBb)
{
    chooser = std::make_unique<juce::FileChooser> ("Save lead sheet",
        juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile (tenorBb ? "Voice2Lead tenor.musicxml" : "Voice2Lead.musicxml"),
        "*.musicxml");
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                              | juce::FileBrowserComponent::warnAboutOverwriting,
                          [this, tenorBb] (const juce::FileChooser& fc)
                          {
                              auto f = fc.getResult();
                              if (f == juce::File()) return;
                              if (! f.hasFileExtension ("musicxml")) f = f.withFileExtension ("musicxml");
                              if (! f.replaceWithText (proc.makeLeadSheet (tenorBb)))
                                  juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Couldn't save",
                                                                          "Voice2Lead couldn't write " + f.getFullPathName());
                          });
}

void Voice2LeadEditor::paint (juce::Graphics& g)
{
    vrfx::fillSatin (g, getLocalBounds());
    for (auto& p : panels) // shaded panels behind each control group
    {
        g.setColour (juce::Colour (0xc00a0c0f));
        g.fillRoundedRectangle (p.toFloat(), 8.0f);
        g.setColour (juce::Colour (0xff3d444c));
        g.drawRoundedRectangle (p.toFloat().reduced (0.5f), 8.0f, 1.0f);
    }
    vrfx::fillGlass (g, status.getBounds().toFloat(), 5.0f);

    // Input meter.
    vrfx::fillGlass (g, meterArea.toFloat(), 4.0f);
    const float level = juce::jlimit (0.0f, 1.0f, meterLevel);
    auto fill = meterArea.toFloat().reduced (3.0f);
    fill = fill.removeFromBottom (fill.getHeight() * level);
    g.setColour (level > 0.95f ? vrfx::ledRec : vrfx::ledOn);
    g.fillRoundedRectangle (fill, 2.0f);
}

void Voice2LeadEditor::resized()
{
    logoBar.setBounds (getLocalBounds().removeFromTop (74).reduced (8, 6));
    auto r = getLocalBounds().reduced (12);
    r.removeFromTop (64);

    // Control groups, each on its own shaded panel so the labels stay easy to read.
    panels.clear();
    auto controls = r.removeFromTop (128);
    auto group = [&] (int width)
    {
        auto g = controls.removeFromLeft (width + 16);
        controls.removeFromLeft (8);
        panels.push_back (g);
        return g.reduced (8, 8);
    };

    auto input = group (502);
    auto recordCol = input.removeFromLeft (130);
    if (! proc.isStandalone()) armButton.setBounds (recordCol.removeFromBottom (40).reduced (0, 3));
    recordButton.setBounds (recordCol.reduced (0, 2)); // the big one: what you press first
    input.removeFromLeft (8);
    auto first = input.removeFromLeft (140);
    loadButton.setBounds (first.removeFromTop (38).reduced (0, 2));
    instrumentBox.setBounds (first.removeFromTop (37).reduced (0, 3));
    modeBox.setBounds (first.removeFromTop (37).reduced (0, 3));
    input.removeFromLeft (12);
    for (auto [s, l] : { std::pair { &sensitivity, &sensitivityLabel }, std::pair { &offset, &offsetLabel } })
    {
        auto col = input.removeFromLeft (100);
        l->setBounds (col.removeFromTop (20));
        s->setBounds (col);
    }
    meterArea = input.removeFromLeft (22).withTrimmedLeft (4).reduced (0, 4);

    auto keyCol = group (190);
    for (auto [box, label] : { std::pair { &styleBox, &styleLabel }, std::pair { &keyBox, &keyLabel }, std::pair { &snapBox, &snapLabel },
                               std::pair { &octaveBox, &octaveLabel } })
    {
        auto row = keyCol.removeFromTop (28).reduced (0, 1);
        label->setBounds (row.removeFromLeft (62));
        box->setBounds (row);
    }

    auto lastCol = group (130);
    notesOnlyButton.setBounds (lastCol.removeFromTop (28));
    profileButton.setBounds (lastCol.removeFromTop (28).reduced (0, 1));
    triggersButton.setBounds (lastCol.removeFromTop (28).reduced (0, 1));
    keepTakesButton.setBounds (lastCol.removeFromTop (28));

    auto feelCol = group (230);
    for (auto [comp, label] : { std::pair<juce::Component*, juce::Label*> { &feelBox, &feelLabel },
                                std::pair<juce::Component*, juce::Label*> { &strengthSlider, &strengthLabel },
                                std::pair<juce::Component*, juce::Label*> { &swingSlider, &swingLabel } })
    {
        auto row = feelCol.removeFromTop (36).reduced (0, 3);
        label->setBounds (row.removeFromLeft (76));
        comp->setBounds (row);
    }
    r.removeFromTop (8);

    auto bottom = r.removeFromBottom (40);
    leadSheetButton.setBounds (bottom.removeFromRight (130).reduced (2));
    saveButton.setBounds (bottom.removeFromRight (130).reduced (2));
    copyButton.setBounds (bottom.removeFromRight (120).reduced (2));
    dragHandle.setBounds (bottom.removeFromRight (140).reduced (2));
    bottom.removeFromRight (8);
    restoreButton.setBounds (bottom.removeFromRight (90).reduced (2));
    previewButton.setBounds (bottom.removeFromLeft (120).reduced (2));
    bottom.removeFromLeft (8);
    redoButton.setBounds (bottom.removeFromRight (70).reduced (2));
    undoButton.setBounds (bottom.removeFromRight (70).reduced (2));
    bottom.removeFromRight (8);
    status.setBounds (bottom.reduced (0, 2));
    status.setBorderSize ({ 1, 10, 1, 10 });

    r.removeFromBottom (6);
    noteStrip.setBounds (r);
}
