#include "NoteStrip.h"

void NoteStrip::setData (const v2l::Take& take, const std::vector<v2l::Note>& notesToShow)
{
    audio = take.audio;
    sampleRate = take.sampleRate;
    notes = notesToShow;
    buildPeaks();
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
        auto [lo, hi] = std::minmax_element (audio.begin() + (long) a, audio.begin() + (long) b);
        peaks[(size_t) x] = { *lo, *hi };
    }
}

void NoteStrip::paint (juce::Graphics& g)
{
    auto area = getLocalBounds().toFloat();
    g.setColour (juce::Colour (0xff101418));
    g.fillRoundedRectangle (area, 6.0f);

    if (audio.empty())
    {
        g.setColour (juce::Colours::grey);
        g.setFont (juce::FontOptions (18.0f, juce::Font::bold));
        g.drawText ("Your notes will appear here", getLocalBounds(), juce::Justification::centred);
        return;
    }

    const auto axis = area.removeFromBottom (20.0f);
    const float midY = area.getCentreY(), halfH = area.getHeight() * 0.45f;

    // Waveform outline.
    g.setColour (juce::Colour (0xff2c3a44));
    for (size_t x = 0; x < peaks.size(); ++x)
        g.drawVerticalLine ((int) x, midY - peaks[x].second * halfH, midY - peaks[x].first * halfH);

    const double totalSec = (double) audio.size() / sampleRate;
    auto xFor = [&] (int64_t sample) { return (float) ((double) sample / sampleRate / totalSec) * area.getWidth(); };

    // Time axis, one tick per second.
    g.setColour (juce::Colours::lightgrey);
    g.setFont (juce::FontOptions (14.0f));
    for (int s = 0; s <= (int) totalSec; ++s)
    {
        const float x = (float) (s / totalSec) * area.getWidth();
        g.drawVerticalLine ((int) x, axis.getY(), axis.getY() + 5.0f);
        g.drawText (juce::String (s) + "s", juce::Rectangle<float> (x + 2.0f, axis.getY(), 40.0f, axis.getHeight()), juce::Justification::centredLeft);
    }

    if (notes.empty()) return;

    int lo = 127, hi = 0;
    for (auto& n : notes) { lo = std::min (lo, n.midiPitch); hi = std::max (hi, n.midiPitch); }
    lo -= 2;
    hi += 2;
    const float rowH = area.getHeight() / (float) (hi - lo + 1);

    g.setFont (juce::FontOptions (16.0f, juce::Font::bold));
    for (auto& n : notes)
    {
        const float y = area.getY() + (float) (hi - n.midiPitch) * rowH;
        juce::Rectangle<float> r (xFor (n.startSample), y, std::max (3.0f, xFor (n.endSample) - xFor (n.startSample)), std::max (rowH, 18.0f));
        g.setColour (juce::Colour (0xffd8dde2));
        g.fillRoundedRectangle (r, 3.0f);
        if (n.lowConfidence)
        {
            g.setColour (juce::Colour (0xffffb020));
            g.drawRoundedRectangle (r, 3.0f, 2.5f);
        }
        g.setColour (juce::Colours::black);
        juce::String label = juce::MidiMessage::getMidiNoteName (n.midiPitch, true, true, 4);
        if (const juce::String tag = v2l::articulationTag (n.articulation); tag.isNotEmpty()) label << " " << tag;
        g.drawText (label, r.reduced (3.0f, 0.0f), juce::Justification::centredLeft, false);
    }
}
