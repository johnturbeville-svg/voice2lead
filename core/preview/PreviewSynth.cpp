#include "PreviewSynth.h"
#include <algorithm>
#include <cmath>

namespace v2l
{
void PreviewSynth::setSequence (juce::MidiMessageSequence s, std::vector<int> ks, int vib)
{
    seq = std::move (s);
    keyswitches = std::move (ks);
    vibratoKs = vib;
}

void PreviewSynth::start()
{
    restart = true; // the audio thread resets its own state
    playing = true;
}

void PreviewSynth::handle (const juce::MidiMessage& m)
{
    if (m.isNoteOn())
    {
        if (std::find (keyswitches.begin(), keyswitches.end(), m.getNoteNumber()) != keyswitches.end())
        {
            lastKs = m.getNoteNumber(); // articulation change: silent
            return;
        }
        currentNote = m.getNoteNumber();
        velocity = (float) m.getVelocity() / 127.0f;
        gate = true; // legato: an overlapping note just changes pitch
    }
    else if (m.isNoteOff() && m.getNoteNumber() == currentNote)
        gate = false;
    else if (m.isControllerOfType (11))
        level = (float) m.getControllerValue() / 127.0f;
    else if (m.isPitchWheel())
        bendSemis = (float) (m.getPitchWheelValue() - 8192) / 8192.0f * 2.0f;
}

void PreviewSynth::render (float* out, int n, double sr)
{
    if (! playing) return;
    if (restart.exchange (false))
    {
        time = phase = vibPhase = lowpass = env = 0;
        next = 0;
        currentNote = lastKs = -1;
        gate = false;
        level = 100.0f / 127.0f;
        bendSemis = 0;
    }

    const double attack = 1.0 / (0.015 * sr), release = 1.0 / (0.06 * sr);
    const double endTime = seq.getNumEvents() > 0 ? seq.getEndTime() + 0.25 : 0.0;
    for (int i = 0; i < n; ++i)
    {
        while (next < seq.getNumEvents() && seq.getEventTime (next) <= time)
            handle (seq.getEventPointer (next++)->message);

        env = gate ? std::min (1.0, env + attack) : std::max (0.0, env - release);
        if (currentNote >= 0 && env > 0.0)
        {
            const bool vib = lastKs >= 0 && lastKs == vibratoKs;
            vibPhase += 5.5 / sr;
            const double cents = vib ? 30.0 * std::sin (2.0 * juce::MathConstants<double>::pi * vibPhase) : 0.0;
            const double hz = 440.0 * std::pow (2.0, (currentNote + bendSemis + cents / 100.0 - 69.0) / 12.0);
            const double dt = hz / sr;
            phase += dt;
            if (phase >= 1.0) phase -= 1.0;

            // Band-limited saw (polyBLEP) through a level-following low-pass: louder = brighter, like a reed.
            double saw = 2.0 * phase - 1.0;
            if (phase < dt) { const double t = phase / dt; saw -= t + t - t * t - 1.0; }
            else if (phase > 1.0 - dt) { const double t = (phase - 1.0) / dt; saw -= t * t + t + t + 1.0; }
            const double cutoff = 500.0 + 3500.0 * level;
            lowpass += (1.0 - std::exp (-2.0 * juce::MathConstants<double>::pi * cutoff / sr)) * (saw - lowpass);
            out[i] += (float) (0.25 * env * level * velocity * lowpass); // about -12 dB
        }
        time += 1.0 / sr;
        if (time >= endTime && env <= 0.0) { playing = false; return; }
    }
}
} // namespace v2l
