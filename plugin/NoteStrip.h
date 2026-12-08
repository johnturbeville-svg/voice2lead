#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include "Analyzer.h"
#include "edit/NoteEdits.h"
#include "drums/Drums.h"
#include <optional>

/** Waveform outline plus the performance's notes on a pitch axis, editable with mouse, menu and keys.
    Low-confidence notes are outlined in amber, selected notes in blue. */
class NoteStrip : public juce::Component, public juce::SettableTooltipClient
{
public:
    void focusGained (FocusChangeType) override { repaint(); } // the focus ring follows focus
    void focusLost (FocusChangeType) override { repaint(); }
    NoteStrip() { setWantsKeyboardFocus (true); }

    /** takeId changes with every new take; the selection is kept only across this view's own edits. */
    void setNotes (const v2l::Take& take, const v2l::Notes& notesToShow, int takeId);

    std::function<void (v2l::Notes)> onEdit; // one undoable step
    std::function<void()> onUndo, onRedo;
    std::function<void (int noteIndex, int takeIndex)> onUseTake; // comping
    int numTakes = 1;                                             // kept takes; the newest is current
    int lowNote = 0, highNote = 127;                              // the instrument's range: notes outside it are drawn red

    /** Label notes as Kick/Snare/Hat (Drums mode), or nullptr for note names. */
    void setDrumLabels (const v2l::DrumMap* map) { drumLabels = map ? std::optional<v2l::DrumMap> (*map) : std::nullopt; repaint(); }

    void paint (juce::Graphics&) override;
    void resized() override { buildPeaks(); }
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    bool keyPressed (const juce::KeyPress&) override;

private:
    void buildPeaks();
    void edit (v2l::Notes n) { lastEmitted = n; if (onEdit) onEdit (std::move (n)); }
    void showMenu (int hit, int64_t sample);
    juce::Rectangle<float> noteArea() const { return getLocalBounds().toFloat().withTrimmedBottom (20.0f); }
    float rowHeight() const { return noteArea().getHeight() / (float) (hi - lo + 1); }
    juce::Rectangle<float> noteRect (const v2l::Note& n, int pitchOffset = 0) const;
    int noteAt (juce::Point<float> p) const;
    int64_t sampleAt (float x) const;
    bool isSelected (int i) const { return std::find (selection.begin(), selection.end(), i) != selection.end(); }

    std::vector<float> audio; // shortcut: copies the take (<= 60 s); fine for v1, share it if memory matters
    double sampleRate = 48000;
    v2l::Notes notes;
    v2l::Selection selection;
    v2l::Notes lastEmitted; // our own last edit, to tell it apart from undo/re-analysis
    int shownTakeId = -1;
    std::optional<v2l::DrumMap> drumLabels;
    int lo = 48, hi = 72;     // pitch range on screen, fixed while dragging
    bool dragging = false;
    int dragSemitones = 0;
    std::vector<std::pair<float, float>> peaks;
};
