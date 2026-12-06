#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
constexpr double maxTakeSeconds = 60.0;

juce::AudioProcessorValueTreeState::ParameterLayout makeLayout()
{
    using namespace juce;
    return { std::make_unique<AudioParameterBool> (ParameterID { "armed", 1 }, "Armed", false),
             std::make_unique<AudioParameterFloat> (ParameterID { "captureOffsetMs", 1 }, "Capture offset (ms)",
                                                    NormalisableRange<float> (0.0f, 500.0f, 1.0f), 0.0f),
             std::make_unique<AudioParameterFloat> (ParameterID { "sensitivity", 1 }, "Sensitivity",
                                                    NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.5f),
             std::make_unique<AudioParameterChoice> (ParameterID { "inputChannel", 1 }, "Input",
                                                     StringArray { "Mix", "Left", "Right" }, 0) };
}
} // namespace

Voice2LeadProcessor::Voice2LeadProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      params (*this, nullptr, "Params", makeLayout())
{
}

Voice2LeadProcessor::~Voice2LeadProcessor()
{
    cancelPendingUpdate();
    pool.removeAllJobs (true, 10000);
}

void Voice2LeadProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    if (! capture.isCapturing())
        capture.prepare (sampleRate, maxTakeSeconds);
    mono.assign ((size_t) juce::jmax (samplesPerBlock, 512), 0.0f);
}

bool Voice2LeadProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet();
    return in == layouts.getMainOutputChannelSet()
        && (in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo());
}

void Voice2LeadProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    // Audio passes through untouched; we only listen.
    const int numCh = getTotalNumInputChannels();
    const int n = buffer.getNumSamples();
    if (numCh == 0 || n == 0 || mono.empty()) return;

    const float peak = buffer.getMagnitude (0, n);
    inputPeak = juce::jmax (peak, inputPeak.load() * 0.9f);
    if (peak >= 0.99f) clipping = true;

    // Decide whether this block starts, continues or ends a take.
    bool record = false;
    v2l::HostPosition pos;
    if (isStandalone())
    {
        record = manualRecord.load();
    }
    else
    {
        bool playing = false;
        double ppq = 0;
        if (auto* ph = getPlayHead())
            if (auto p = ph->getPosition())
            {
                playing = p->getIsPlaying();
                if (auto q = p->getPpqPosition())
                {
                    ppq = *q;
                    pos.valid = true;
                    pos.ppqAtStart = ppq;
                }
                if (auto b = p->getBpm()) pos.bpm = *b;
                if (auto ts = p->getTimeSignature()) { pos.tsNum = ts->numerator; pos.tsDen = ts->denominator; }
            }

        const bool armed = params.getRawParameterValue ("armed")->load() > 0.5f;
        const bool jumped = pos.valid && v2l::playheadJumpedBack (lastPpq, ppq);
        if (capture.isCapturing())
            record = armed && playing && ! jumped; // stop, disarm, loop wrap or seek ends the take
        else
            record = armed && playing && ! wasPlaying; // a take starts only when the transport starts
        wasPlaying = playing;
        lastPpq = ppq;
    }

    if (! record)
    {
        if (capture.isCapturing()) finishCapture();
        return;
    }
    if (! capture.isCapturing())
    {
        if (takePending) return; // previous take not collected yet
        capture.start (pos);
    }

    const int choice = (int) params.getRawParameterValue ("inputChannel")->load();
    for (int start = 0; start < n; start += (int) mono.size())
    {
        const int len = juce::jmin ((int) mono.size(), n - start);
        for (int i = 0; i < len; ++i)
        {
            const float l = buffer.getSample (0, start + i);
            const float r = numCh > 1 ? buffer.getSample (1, start + i) : l;
            mono[(size_t) i] = choice == 1 ? l : choice == 2 ? r : 0.5f * (l + r);
        }
        if (! capture.append (mono.data(), len))
        {
            finishCapture(); // 60 s cap reached
            return;
        }
    }
}

void Voice2LeadProcessor::finishCapture()
{
    capture.stop();
    takePending = true;
    triggerAsyncUpdate();
}

void Voice2LeadProcessor::handleAsyncUpdate()
{
    if (! takePending) return;
    const auto rate = getSampleRate() > 0 ? getSampleRate() : 48000.0;
    const int trim = (int) std::lround (params.getRawParameterValue ("captureOffsetMs")->load() * rate / 1000.0);
    auto t = capture.takeSnapshot (trim);
    const bool wasFull = capture.overflowed();
    takePending = false;
    if (isStandalone()) manualRecord = false;
    startAnalysis (std::move (t), true);
    if (wasFull) lastStatus = "Take full (60 s): recording stopped. " + lastStatus;
}

void Voice2LeadProcessor::startAnalysis (v2l::Take t, bool fullReanalysis)
{
    if (t.audio.size() < (size_t) (0.05 * t.sampleRate))
    {
        lastStatus = "Take too short: sing for at least a second";
        return;
    }

    const float sensitivity = params.getRawParameterValue ("sensitivity")->load();
    const int gen = ++generation;
    analyzing = true;
    v2l::AnalysisResult previous;
    {
        const juce::ScopedLock sl (dataLock);
        take = t;
        previous = result;
    }

    pool.addJob ([weak = juce::WeakReference<Voice2LeadProcessor> (this), t = std::move (t), previous = std::move (previous),
                  fullReanalysis, sensitivity, gen]() mutable
    {
        v2l::AnalysisResult r;
        if (fullReanalysis)
            r = v2l::analyzeTake (t, sensitivity);
        else
        {
            r = std::move (previous);
            r.notes = v2l::resegment (r, t, sensitivity);
        }
        juce::MessageManager::callAsync ([weak, gen, r = std::move (r)]() mutable
        {
            if (auto* p = weak.get()) p->applyResult (gen, std::move (r));
        });
    });
}

void Voice2LeadProcessor::applyResult (int gen, v2l::AnalysisResult r)
{
    if (gen != generation) return; // a newer take or setting superseded this one
    int flagged = 0;
    for (auto& n : r.notes) flagged += n.lowConfidence ? 1 : 0;
    {
        const juce::ScopedLock sl (dataLock);
        result = std::move (r);
    }
    analyzing = false;
    const auto count = (int) result.notes.size();
    lastStatus = count == 0 ? juce::String ("No pitch found: try singing closer to the mic")
                            : juce::String (count) + (count == 1 ? " note" : " notes")
                                  + (flagged > 0 ? " (" + juce::String (flagged) + " to check)" : juce::String());
    if (onAnalysisDone) onAnalysisDone();
}

void Voice2LeadProcessor::reanalyzeNotes()
{
    if (! result.frames.empty()) startAnalysis (take, false);
}

bool Voice2LeadProcessor::loadAudioFile (const juce::File& file)
{
    juce::AudioFormatManager fm;
    fm.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader (fm.createReaderFor (file));
    if (reader == nullptr || reader->sampleRate <= 0)
    {
        lastStatus = "Couldn't open " + file.getFileName();
        return false;
    }

    const auto maxLen = (juce::int64) (reader->sampleRate * maxTakeSeconds);
    const auto len = (int) juce::jmin (reader->lengthInSamples, maxLen);
    juce::AudioBuffer<float> buf ((int) reader->numChannels, len);
    reader->read (&buf, 0, len, 0, true, true);

    v2l::Take t;
    t.sampleRate = reader->sampleRate;
    t.audio.assign ((size_t) len, 0.0f);
    for (int ch = 0; ch < buf.getNumChannels(); ++ch)
        for (int i = 0; i < len; ++i)
            t.audio[(size_t) i] += buf.getSample (ch, i) / (float) buf.getNumChannels();

    startAnalysis (std::move (t), true);
    if (reader->lengthInSamples > maxLen) lastStatus = "File longer than 60 s: using the first 60 s. " + lastStatus;
    return true;
}

juce::String Voice2LeadProcessor::getStatus() const
{
    juce::String s;
    if (capture.isCapturing()) s = "Recording...";
    else if (analyzing) s = "Analyzing...";
    else if (lastStatus.isNotEmpty()) s = lastStatus;
    else s = isStandalone() ? "Press Record and sing, or Load a WAV"
                            : "Arm, press play in FL and sing";
    if (clipping) s << "  |  Input is clipping: turn the mic gain down";
    return s;
}

void Voice2LeadProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    juce::ValueTree state ("Voice2LeadState");
    state.setProperty ("version", 1, nullptr);
    state.appendChild (params.copyState(), nullptr);
    {
        const juce::ScopedLock sl (dataLock);
        state.setProperty ("sampleRate", take.sampleRate, nullptr);
        state.setProperty ("posValid", take.pos.valid, nullptr);
        state.setProperty ("ppq", take.pos.ppqAtStart, nullptr);
        state.setProperty ("bpm", take.pos.bpm, nullptr);
        state.setProperty ("tsNum", take.pos.tsNum, nullptr);
        state.setProperty ("tsDen", take.pos.tsDen, nullptr);
        state.setProperty ("audio", juce::MemoryBlock (take.audio.data(), take.audio.size() * sizeof (float)), nullptr);
    }
    juce::MemoryOutputStream out (dest, false);
    state.writeToStream (out);
}

void Voice2LeadProcessor::setStateInformation (const void* data, int size)
{
    const auto state = juce::ValueTree::readFromData (data, (size_t) size);
    if (! state.hasType ("Voice2LeadState")) return;

    const auto p = state.getChildWithName (params.state.getType());
    if (p.isValid()) params.replaceState (p);

    v2l::Take t;
    t.sampleRate = state.getProperty ("sampleRate", 48000.0);
    t.pos.valid = state.getProperty ("posValid", false);
    t.pos.ppqAtStart = state.getProperty ("ppq", 0.0);
    t.pos.bpm = state.getProperty ("bpm", 120.0);
    t.pos.tsNum = state.getProperty ("tsNum", 4);
    t.pos.tsDen = state.getProperty ("tsDen", 4);
    if (auto* mb = state.getProperty ("audio").getBinaryData())
    {
        t.audio.resize (mb->getSize() / sizeof (float));
        mb->copyTo (t.audio.data(), 0, t.audio.size() * sizeof (float));
    }
    if (! t.audio.empty()) startAnalysis (std::move (t), true);
}

juce::AudioProcessorEditor* Voice2LeadProcessor::createEditor()
{
    return new Voice2LeadEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new Voice2LeadProcessor();
}
