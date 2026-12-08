#include "NoteStrip.h"
#include "VrfxLook.h"

namespace
{
constexpr double minSplitSec = 0.03;
} // namespace

namespace
{
bool sameNotes (const v2l::Notes& a, const v2l::Notes& b)
{
    return std::equal (a.begin(), a.end(), b.begin(), b.end(), [] (const v2l::Note& x, const v2l::Note& y)
    {
        return x.startSample == y.startSample && x.endSample == y.endSample && x.midiPitch == y.midiPitch && x.articulation == y.articulation;
    });
}
} // namespace

void NoteStrip::setNotes (const v2l::Take& take, const v2l::Notes& notesToShow, int takeId)
{
    const bool newTake = takeId != shownTakeId;
    if (newTake)
    {
        shownTakeId = takeId;
        audio = take.audio;
        sampleRate = take.sampleRate;
        buildPeaks();
    }

    // Indices only mean the same notes after our own edit; after an undo, re-analysis or new take, start over.
    if (newTake || ! sameNotes (notesToShow, lastEmitted))
    {
        selection.clear();
        dragging = false;
        dragSemitones = 0;
    }
    lastEmitted.clear();
    notes = notesToShow;

    if (! dragging && ! notes.empty())
    {
        lo = 127;
        hi = 0;
        for (auto& n : notes) { lo = std::min (lo, n.midiPitch); hi = std::max (hi, n.midiPitch); }
        lo = std::max (0, lo - 3);
        hi = std::min (127, hi + 3);
    }
    repaint();
}

void NoteStrip::buildPeaks()
{
    peaks.clear();
    const int w = getWidth();
    if (w <= 0 || audio.empty()) return;
    peaks.resize ((size_t) w, { 0.0f, 0.0f });
    const double perPixel = (double) audio.size() / w;
    for (int x = 0; x < w; ++x)
    {
        const auto a = (size_t) (x * perPixel), b = std::min (audio.size(), (size_t) ((x + 1) * perPixel) + 1);
        auto [lowest, highest] = std::minmax_element (audio.begin() + (long) a, audio.begin() + (long) b);
        peaks[(size_t) x] = { *lowest, *highest };
    }
}

juce::Rectangle<float> NoteStrip::noteRect (const v2l::Note& n, int pitchOffset) const
{
    const auto area = noteArea();
    const double total = audio.empty() ? 1.0 : (double) audio.size();
    auto x = [&] (int64_t s) { return area.getX() + (float) ((double) s / total) * area.getWidth(); };
    const int pitch = juce::jlimit (0, 127, n.midiPitch + pitchOffset);
    const float y = area.getY() + (float) (hi - pitch) * rowHeight();
    return { x (n.startSample), y, std::max (3.0f, x (n.endSample) - x (n.startSample)), std::max (rowHeight(), 18.0f) };
}

int NoteStrip::noteAt (juce::Point<float> p) const
{
    for (int i = (int) notes.size() - 1; i >= 0; --i)
        if (noteRect (notes[(size_t) i]).expanded (0.0f, 2.0f).contains (p)) return i;
    return -1;
}

int64_t NoteStrip::sampleAt (float x) const
{
    const auto area = noteArea();
    return (int64_t) ((double) (x - area.getX()) / area.getWidth() * (double) audio.size());
}

void NoteStrip::paint (juce::Graphics& g)
{
    auto area = getLocalBounds().toFloat();
    vrfx::fillGlass (g, area, 6.0f);
    if (hasKeyboardFocus (false)) vrfx::drawFocus (g, area, 6.0f);

    if (audio.empty())
    {
        g.setColour (juce::Colour (0xffaab2ba));
        g.setFont (vrfx::bold (20.0f));
        g.drawText ("Your notes will appear here", getLocalBounds(), juce::Justification::centred);
        return;
    }

    const auto notesArea = noteArea();
    const float midY = notesArea.getCentreY(), halfH = notesArea.getHeight() * 0.45f;
    g.setColour (juce::Colour (0xff2c3a44));
    for (size_t x = 0; x < peaks.size(); ++x)
        g.drawVerticalLine ((int) x, midY - peaks[x].second * halfH, midY - peaks[x].first * halfH);

    // Time axis, one tick per second.
    const double totalSec = (double) audio.size() / sampleRate;
    const auto axisY = notesArea.getBottom();
    g.setColour (juce::Colours::lightgrey);
    g.setFont (juce::FontOptions (14.0f));
    for (int s = 0; s <= (int) totalSec; ++s)
    {
        const float x = (float) (s / totalSec) * notesArea.getWidth();
        g.drawVerticalLine ((int) x, axisY, axisY + 5.0f);
        g.drawText (juce::String (s) + "s", juce::Rectangle<float> (x + 2.0f, axisY, 40.0f, 20.0f), juce::Justification::centredLeft);
    }

    g.setFont (juce::FontOptions (16.0f, juce::Font::bold));
    for (int i = 0; i < (int) notes.size(); ++i)
    {
        const auto& n = notes[(size_t) i];
        const bool sel = isSelected (i);
        const int offset = sel && dragging ? dragSemitones : 0;
        const auto r = noteRect (n, offset);
        const int pitch = n.midiPitch + offset;
        const bool outside = ! drumLabels && (pitch < lowNote || pitch > highNote);
        g.setColour (outside ? juce::Colour (0xffff9a9a) : sel ? juce::Colours::white : juce::Colour (0xffd8dde2));
        g.fillRoundedRectangle (r, 3.0f);
        if (n.lowConfidence)
        {
            g.setColour (juce::Colour (0xffffb020));
            g.drawRoundedRectangle (r, 3.0f, 2.5f);
        }
        if (sel)
        {
            g.setColour (juce::Colour (0xff4aa3df));
            g.drawRoundedRectangle (r.expanded (1.5f), 4.0f, 2.5f);
        }
        const int shown = juce::jlimit (0, 127, n.midiPitch + offset);
        juce::String label = juce::MidiMessage::getMidiNoteName (shown, true, true, 4);
        if (drumLabels) label = shown == drumLabels->kick ? "Kick" : shown == drumLabels->snare ? "Snare" : shown == drumLabels->hihat ? "Hat" : label;
        if (const juce::String tag = v2l::articulationTag (n.articulation); tag.isNotEmpty()) label << " " << tag;
        if (outside) label << (pitch < lowNote ? " too low" : " too high");
        g.setColour (juce::Colours::black);
        g.drawText (label, r.reduced (3.0f, 0.0f), juce::Justification::centredLeft, false);
    }
}

void NoteStrip::mouseDown (const juce::MouseEvent& e)
{
    grabKeyboardFocus();
    const int hit = noteAt (e.position);
    const bool adding = e.mods.isShiftDown() || e.mods.isCtrlDown() || e.mods.isCommandDown();

    if (e.mods.isPopupMenu())
    {
        if (hit >= 0 && ! isSelected (hit)) selection = { hit };
        repaint();
        showMenu (hit, sampleAt (e.position.x));
        return;
    }

    if (hit < 0)
    {
        if (! adding) selection.clear();
    }
    else if (adding)
    {
        if (isSelected (hit)) selection.erase (std::find (selection.begin(), selection.end(), hit));
        else selection.push_back (hit);
    }
    else if (! isSelected (hit))
    {
        selection = { hit };
    }

    dragging = hit >= 0 && isSelected (hit);
    dragSemitones = 0;
    repaint();
}

void NoteStrip::mouseDrag (const juce::MouseEvent& e)
{
    if (! dragging) return;
    const int semis = (int) std::lround (-e.getDistanceFromDragStartY() / rowHeight());
    if (semis != dragSemitones) { dragSemitones = semis; repaint(); }
}

void NoteStrip::mouseUp (const juce::MouseEvent&)
{
    const int semis = dragSemitones;
    dragging = false;
    dragSemitones = 0;
    if (semis != 0) edit (v2l::transpose (notes, selection, semis)); // the whole drag is one undo step
    repaint();
}

bool NoteStrip::keyPressed (const juce::KeyPress& key)
{
    const auto mods = key.getModifiers();
    const int code = key.getKeyCode();
    const bool cmd = mods.isCommandDown() || mods.isCtrlDown();

    if (cmd && (code == 'Z' || code == 'z'))
    {
        if (mods.isShiftDown()) { if (onRedo) onRedo(); }
        else if (onUndo) onUndo();
        return true;
    }
    if (cmd && (code == 'Y' || code == 'y')) { if (onRedo) onRedo(); return true; }
    if (selection.empty()) return false;

    if (code == juce::KeyPress::deleteKey || code == juce::KeyPress::backspaceKey)
    {
        auto edited = v2l::removeNotes (notes, selection);
        selection.clear();
        edit (std::move (edited));
        return true;
    }
    if (code == juce::KeyPress::upKey || code == juce::KeyPress::downKey)
    {
        const int step = mods.isShiftDown() ? 12 : 1;
        edit (v2l::transpose (notes, selection, code == juce::KeyPress::upKey ? step : -step));
        return true;
    }
    return false;
}

void NoteStrip::showMenu (int hit, int64_t sample)
{
    juce::PopupMenu articulations;
    for (int a = 0; a < (int) v2l::Articulation::Count; ++a)
        articulations.addItem (100 + a, v2l::articulationLabel ((v2l::Articulation) a), ! selection.empty());

    juce::PopupMenu takes;
    for (int k = 0; k + 1 < numTakes; ++k) takes.addItem (200 + k, "Take " + juce::String (k + 1));

    juce::PopupMenu m;
    m.addSubMenu ("Articulation", articulations, ! selection.empty());
    if (numTakes > 1) m.addSubMenu ("Use this phrase from", takes, hit >= 0);
    m.addItem (1, "Split here", hit >= 0);
    m.addItem (2, "Merge selected", selection.size() >= 2);
    m.addSeparator();
    m.addItem (3, "Octave up", ! selection.empty());
    m.addItem (4, "Octave down", ! selection.empty());
    m.addSeparator();
    m.addItem (5, "Delete", ! selection.empty());

    const auto minSamples = (int64_t) (minSplitSec * sampleRate);
    const auto hitStart = hit >= 0 ? notes[(size_t) hit].startSample : -1;
    m.setLookAndFeel (&getLookAndFeel());
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition(),
                     [safe = juce::Component::SafePointer<NoteStrip> (this), hit, hitStart, sample, minSamples] (int choice)
                     {
                         auto* self = safe.getComponent();
                         if (self == nullptr || choice == 0) return;
                         // The notes may have changed while the menu was open (analysis, undo): act only if still valid.
                         if (choice == 1 && (hit >= (int) self->notes.size() || self->notes[(size_t) hit].startSample != hitStart)) return;
                         const auto n = self->notes;
                         const auto sel = self->selection;
                         if (choice >= 200)
                         {
                             if (self->onUseTake && hit >= 0 && hit < (int) n.size() && n[(size_t) hit].startSample == hitStart)
                             {
                                 self->lastEmitted.clear(); // the processor builds this edit: start the selection over
                                 self->onUseTake (hit, choice - 200);
                             }
                         }
                         else if (choice >= 100) self->edit (v2l::setArticulation (n, sel, (v2l::Articulation) (choice - 100)));
                         else if (choice == 1) self->edit (v2l::splitAt (n, hit, sample, minSamples));
                         else if (choice == 2) { self->selection.clear(); self->edit (v2l::mergeNotes (n, sel)); }
                         else if (choice == 3) self->edit (v2l::transpose (n, sel, 12));
                         else if (choice == 4) self->edit (v2l::transpose (n, sel, -12));
                         else if (choice == 5) { self->selection.clear(); self->edit (v2l::removeNotes (n, sel)); }
                     });
}
