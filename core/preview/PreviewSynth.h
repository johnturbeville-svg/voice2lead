#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <atomic>
#include <array>
#include <vector>

namespace v2l
{
/** A simple monophonic reed-like voice that plays a clip so you can hear it inside the plugin.
    Follows note-ons/offs, CC11 (level and brightness), pitch bend (+/-2 semitones) and vibrato after
    the Vibrato keyswitch. Keyswitch notes make no sound.
    Threading: setSequence/start/stop on the message thread; render on the audio thread. The caller
    keeps setSequence and render apart (the processor uses a SpinLock). */
class PreviewSynth
{
public:
    /** secondsTimed: one merged sequence with timestamps in seconds from the clip start. */
    void setSequence (juce::MidiMessageSequence secondsTimed, std::vector<int> keyswitchNotes, int vibratoKeyswitch);
    /** Notes that play simple drum sounds instead of the reed voice (-1 = none). */
    void setDrumNotes (int kick, int snare, int hihat) { drums = { kick, snare, hihat }; }
    void start();
    void stop() { playing = false; }
    bool isPlaying() const { return playing; }

    /** Adds n samples of output to out (mono). */
    void render (float* out, int n, double sampleRate);

private:
    void handle (const juce::MidiMessage& m);

    juce::MidiMessageSequence seq;
    std::vector<int> keyswitches;
    int vibratoKs = -1;
    std::atomic<bool> playing { false }, restart { false };

    // Voice state (audio thread only).
    double time = 0, phase = 0, vibPhase = 0, lowpass = 0, env = 0;
    int next = 0, currentNote = -1, lastKs = -1;
    bool gate = false;
    std::array<int, 3> drums { -1, -1, -1 };
    int drumKind = -1;           // 0 kick, 1 snare, 2 hat
    double drumTime = 1e9, drumVel = 0, drumHp = 0;
    uint32_t noiseState = 22222;
    float level = 100.0f / 127.0f, bendSemis = 0.0f, velocity = 0.8f;
};
} // namespace v2l
