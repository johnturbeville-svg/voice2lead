#pragma once

#include <cstdint>
#include <vector>

namespace v2l
{
/** Host transport info captured when recording starts. valid == false means none (standalone, file load). */
struct HostPosition
{
    bool valid = false;
    double ppqAtStart = 0;
    double barStartPpq = 0; // start of the bar the take began in, so the clip can be dropped on that bar
    double bpm = 120;
    int tsNum = 4, tsDen = 4;
};

/** One mono voice recording at its original sample rate. */
struct Take
{
    double sampleRate = 48000;
    std::vector<float> audio;
    HostPosition pos;
};

/** One analysis frame. f0Hz == 0 means unvoiced. */
struct PitchFrame
{
    double timeSec;
    float f0Hz;
    float confidence;
    float rmsDb;
};

/** A detected note. Times are in original-rate samples from the start of the take. */
struct Note
{
    int id;
    int64_t startSample, endSample;
    int midiPitch;
    float confidence;
    int velocity;
    bool lowConfidence;
};
} // namespace v2l
