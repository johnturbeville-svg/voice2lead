#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "StoredTake.h"

namespace
{
constexpr double maxTakeSeconds = 30.0;    // recordings, and the part of an import that is used
constexpr double maxImportSeconds = 300.0; // longest file accepted

juce::StringArray snapNames()
{
    juce::StringArray names;
    for (int i = 0; i < (int) v2l::SnapType::Count; ++i) names.add (v2l::snapTypeName ((v2l::SnapType) i));
    return names;
}

juce::StringArray feelNames()
{
    juce::StringArray names;
    for (int i = 0; i < (int) v2l::FeelGrid::Count; ++i) names.add (v2l::feelGridName ((v2l::FeelGrid) i));
    return names;
}

/** How a trigger reads in the panel and in FL's automation list: "120 ms", "0.5 s", "Off" at 0 when off means off. */
juce::AudioParameterFloatAttributes units (const char* suffix, int decimals, bool zeroIsOff = false)
{
    return juce::AudioParameterFloatAttributes().withStringFromValueFunction ([=] (float v, int)
        { return zeroIsOff && v <= 0.0f ? juce::String ("Off") : juce::String (v, decimals) + suffix; });
}

juce::AudioProcessorValueTreeState::ParameterLayout makeLayout()
{
    using namespace juce;
    return { std::make_unique<AudioParameterBool> (ParameterID { "armed", 1 }, "Armed", false),
             std::make_unique<AudioParameterFloat> (ParameterID { "captureOffsetMs", 1 }, "Capture offset (ms)",
                                                    NormalisableRange<float> (0.0f, 500.0f, 1.0f), 0.0f),
             std::make_unique<AudioParameterFloat> (ParameterID { "sensitivity", 1 }, "Sensitivity",
                                                    NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.5f),
             std::make_unique<AudioParameterChoice> (ParameterID { "inputChannel", 1 }, "Input",
                                                     StringArray { "Mix", "Left", "Right" }, 0),
             std::make_unique<AudioParameterBool> (ParameterID { "notesOnly", 1 }, "Notes only", false),
             std::make_unique<AudioParameterChoice> (ParameterID { "snapRoot", 1 }, "Key",
                                                     StringArray { "C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B" }, 0),
             std::make_unique<AudioParameterChoice> (ParameterID { "snapType", 1 }, "Snap", snapNames(), 0),
             std::make_unique<AudioParameterChoice> (ParameterID { "feelGrid", 1 }, "Feel grid", feelNames(), 0),
             std::make_unique<AudioParameterChoice> (ParameterID { "mode", 1 }, "Mode", StringArray { "Lead", "Drums" }, 0),
             std::make_unique<AudioParameterBool> (ParameterID { "keepTakes", 1 }, "Keep takes", false),
             std::make_unique<AudioParameterChoice> (ParameterID { "style", 1 }, "Style", [] {
                 StringArray names;
                 for (int i = 0; i < (int) v2l::Style::Count; ++i) names.add (v2l::styleName ((v2l::Style) i));
                 return names; }(), 0),
             std::make_unique<AudioParameterChoice> (ParameterID { "instrument", 1 }, "Instrument", [] {
                 StringArray names;
                 for (int i = 0; i < (int) v2l::Instrument::Count; ++i) names.add (v2l::instrumentName ((v2l::Instrument) i));
                 return names; }(), 0),
             std::make_unique<AudioParameterChoice> (ParameterID { "octave", 1 }, "Octave",
                                                     StringArray { "Auto", "-2", "-1", "0", "+1", "+2" }, 0), // Auto: fit the horn's range
             std::make_unique<AudioParameterFloat> (ParameterID { "feelStrength", 1 }, "Feel strength",
                                                    NormalisableRange<float> (0.0f, 100.0f, 1.0f), 75.0f),
             std::make_unique<AudioParameterFloat> (ParameterID { "swing", 1 }, "Swing",
                                                    NormalisableRange<float> (0.0f, 100.0f, 1.0f), 0.0f),
             // Triggers: when each articulation plays. Defaults = v2l::Triggers{}; a Style sets the first eight.
             std::make_unique<AudioParameterFloat> (ParameterID { "trigStaccatissimo", 1 }, "Staccatissimo under (ms)",
                                                    NormalisableRange<float> (0.0f, 300.0f, 5.0f), 80.0f, units (" ms", 0)),
             std::make_unique<AudioParameterFloat> (ParameterID { "trigStaccato", 1 }, "Staccato under (ms)",
                                                    NormalisableRange<float> (0.0f, 500.0f, 5.0f), 150.0f, units (" ms", 0)),
             std::make_unique<AudioParameterFloat> (ParameterID { "trigVibratoMin", 1 }, "Sung vibrato from (s)",
                                                    NormalisableRange<float> (0.0f, 2.0f, 0.05f), 0.0f, units (" s", 2)),
             std::make_unique<AudioParameterFloat> (ParameterID { "trigAddVibrato", 1 }, "Add vibrato after (s, 0 = off)",
                                                    NormalisableRange<float> (0.0f, 4.0f, 0.1f), 0.0f, units (" s", 1, true)),
             std::make_unique<AudioParameterFloat> (ParameterID { "trigGrace", 1 }, "Grace scoop from (cents)",
                                                    NormalisableRange<float> (20.0f, 200.0f, 5.0f), 80.0f, units (" cents", 0)),
             std::make_unique<AudioParameterFloat> (ParameterID { "trigRip", 1 }, "Rip scoop over (cents)",
                                                    NormalisableRange<float> (100.0f, 600.0f, 10.0f), 200.0f, units (" cents", 0)),
             std::make_unique<AudioParameterFloat> (ParameterID { "trigMarcato", 1 }, "Marcato accents from (s)",
                                                    NormalisableRange<float> (0.1f, 2.0f, 0.05f), 0.25f, units (" s", 2)),
             std::make_unique<AudioParameterChoice> (ParameterID { "trigGrowl", 1 }, "Growl",
                                                     StringArray { "Off", "When sung", "Sung + accents" }, 1),
             std::make_unique<AudioParameterBool> (ParameterID { "ornaments", 1 }, "Turns and trills", true),
             std::make_unique<AudioParameterFloat> (ParameterID { "trigOrnament", 1 }, "Ornament notes under (ms)",
                                                    NormalisableRange<float> (50.0f, 300.0f, 5.0f), 160.0f, units (" ms", 0)),
             std::make_unique<AudioParameterFloat> (ParameterID { "maxNote", 1 }, "Max note length (s, 0 = off)",
                                                    NormalisableRange<float> (0.0f, 8.0f, 0.1f), 0.0f, units (" s", 1, true)),
             // Set the same as Kontakt's Session Horns CONTROL tab in this project.
             std::make_unique<AudioParameterChoice> (ParameterID { "kontaktDynamics", 1 }, "Kontakt Dynamic Control",
                                                     StringArray { "Midi CC11", "Velocity" }, 1), // Kontakt's factory setting
             std::make_unique<AudioParameterChoice> (ParameterID { "kontaktWheel", 1 }, "Kontakt Pitch Wheel",
                                                     StringArray { "Normal", "Doits/Falls on note", "Doits/Falls on rel." }, 1) };
}

// Parameters whose change re-makes the notes.
const char* const reanalyseIds[] = { "sensitivity", "snapRoot", "snapType", "mode", "instrument", "style", "octave",
                                     "trigStaccatissimo", "trigStaccato", "trigVibratoMin", "trigAddVibrato", "trigGrace", "trigRip",
                                     "trigMarcato", "trigGrowl", "ornaments", "trigOrnament", "maxNote" };
constexpr float silentPeak = 0.001f; // -60 dBFS: below this a take is treated as "no sound came in"
} // namespace

Voice2LeadProcessor::Voice2LeadProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      params (*this, nullptr, "Params", makeLayout())
{
    loadProfile();
    for (auto* id : reanalyseIds) params.addParameterListener (id, this);
}

juce::File Voice2LeadProcessor::getProfileFile (v2l::Instrument i)
{
    const juce::String name = i == v2l::Instrument::TenorSax ? juce::String ("SoloTenorSax") // the original file name
                                                             : juce::String (v2l::instrumentName (i)).removeCharacters (" ");
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
        .getChildFile ("VR.FX").getChildFile ("Voice2Lead").getChildFile (name + ".json");
}

v2l::Instrument Voice2LeadProcessor::selectedInstrument() const
{
    return (v2l::Instrument) juce::jlimit (0, (int) v2l::Instrument::Count - 1, (int) params.getRawParameterValue ("instrument")->load());
}

int Voice2LeadProcessor::countOutOfRange() const
{
    if (isDrumsMode()) return 0;
    int n = 0;
    for (auto& note : performance.notes) n += note.midiPitch < profile.lowNote || note.midiPitch > profile.highNote ? 1 : 0;
    return n;
}

void Voice2LeadProcessor::loadProfile()
{
    loadedInstrument = selectedInstrument();
    profile = v2l::defaultProfile (loadedInstrument);
    profileNotice = {};
    const auto file = getProfileFile (loadedInstrument);
    if (! file.existsAsFile())
    {
        file.getParentDirectory().createDirectory();
        file.replaceWithText (v2l::profileToJson (profile)); // so John can edit the keyswitches
        return;
    }
    // The drum map lives next to the profile and works the same way.
    const auto drumFile = getDrumMapFile();
    juce::StringArray badDrums;
    if (! drumFile.existsAsFile()) drumFile.replaceWithText (v2l::drumMapToJson (drumMap));
    else if (! v2l::drumMapFromJson (drumFile.loadFileAsString(), drumMap, &badDrums)) profileNotice = "Drum map unreadable: using General MIDI.";
    else if (! badDrums.isEmpty()) profileNotice = "Drum map: ignored " + badDrums.joinIntoString (", ") + " (must be numbers).";

    juce::StringArray bad;
    if (! v2l::profileFromJson (file.loadFileAsString(), profile, &bad))
        profileNotice = "Profile file unreadable: using defaults.";
    else if (! profile.confirmed && v2l::defaultProfile (loadedInstrument).confirmed) // a placeholder from before John's Kontakt was read: replace it, keep a copy
    {
        file.copyFileTo (file.getSiblingFile (file.getFileNameWithoutExtension() + ".old.json"));
        profile = v2l::defaultProfile (loadedInstrument);
        file.replaceWithText (v2l::profileToJson (profile));
    }
    else if (! bad.isEmpty())
        profileNotice = "Profile: ignored " + bad.joinIntoString (", ") + " (must be numbers).";
}

void Voice2LeadProcessor::parameterChanged (const juce::String&, float)
{
    // Can arrive on any thread: hand over to the message thread.
    reanalyseRequested = true;
    triggerAsyncUpdate();
}

juce::MidiFile Voice2LeadProcessor::makeClip() const
{
    return v2l::buildMidi (performance, take, profile, exportOptions());
}

juce::String Voice2LeadProcessor::makeLeadSheet (bool tenorBb) const
{
    if (isDrumsMode()) return {}; // a lead sheet is for the melody
    using S = v2l::SnapType;
    const auto snap = (S) (int) params.getRawParameterValue ("snapType")->load();
    v2l::LeadSheetOptions o;
    o.tenorBb = tenorBb;
    o.keyRoot = (int) params.getRawParameterValue ("snapRoot")->load();
    o.minorKey = snap == S::Minor || snap == S::MinorPentatonic || snap == S::Blues || snap == S::ChordMinor
              || snap == S::ChordM7 || snap == S::ChordM6 || snap == S::ChordM9;
    return v2l::toMusicXml (v2l::clipNotes (performance, take, profile, exportOptions()), take, o);
}

v2l::ExportOptions Voice2LeadProcessor::exportOptions() const
{
    v2l::ExportOptions o;
    o.notesOnly = isDrumsMode() || params.getRawParameterValue ("notesOnly")->load() > 0.5f; // drums: plain hits
    if (o.notesOnly && ! isDrumsMode()) o.gmProgram = v2l::gmProgram (selectedInstrument()); // PADLAB / GM players pick the horn
    o.grid = (v2l::FeelGrid) (int) params.getRawParameterValue ("feelGrid")->load();
    o.strength = params.getRawParameterValue ("feelStrength")->load() / 100.0f;
    o.swing = params.getRawParameterValue ("swing")->load() / 100.0f;
    o.velocityDynamics = params.getRawParameterValue ("kontaktDynamics")->load() > 0.5f;
    o.noPitchWheel = params.getRawParameterValue ("kontaktWheel")->load() > 0.5f;
    return o;
}

Voice2LeadProcessor::~Voice2LeadProcessor()
{
    for (auto* id : reanalyseIds) params.removeParameterListener (id, this);
    pool.removeAllJobs (true, 30000); // the worker writes into this object; let it finish first
    cancelPendingUpdate();
}

void Voice2LeadProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    mono.assign ((size_t) juce::jmax (samplesPerBlock, 512), 0.0f);
    previewBuf.assign (mono.size(), 0.0f);
    if (capture.isCapturing()) finishCapture(); // re-prepared mid-take (e.g. rate change): keep what we have
    if (! takePending) capture.prepare (sampleRate, maxTakeSeconds); // otherwise handleAsyncUpdate re-prepares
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

    // The preview is mixed in when this function returns, after the voice has been captured.
    struct MixPreviewOnExit
    {
        Voice2LeadProcessor& p;
        juce::AudioBuffer<float>& b;
        ~MixPreviewOnExit() { p.mixPreview (b); }
    } mixOnExit { *this, buffer };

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
                    pos.barStartPpq = p->getPpqPositionOfLastBarStart().orFallback (ppq);
                }
                if (auto b = p->getBpm()) pos.bpm = *b;
                if (auto ts = p->getTimeSignature()) { pos.tsNum = ts->numerator; pos.tsDen = ts->denominator; }
            }

        const bool armed = params.getRawParameterValue ("armed")->load() > 0.5f;
        const bool manual = manualRecord.load();
        const bool jumped = pos.valid && v2l::playheadJumpedBack (lastPpq, ppq);
        if (manual && ! playing)
        {
            // Song stopped: no bar to line up with, so the clip starts at its own beat 1 but keeps the project tempo.
            pos.valid = true;
            pos.ppqAtStart = pos.barStartPpq = 0;
        }
        record = v2l::shouldRecord (capture.isCapturing(), manual, armed, playing, wasPlaying, jumped);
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
        clipping = false;
        takePeak = 0.0f;
        capture.start (pos);
    }
    takePeak = juce::jmax (takePeak.load(), peak);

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

void Voice2LeadProcessor::mixPreview (juce::AudioBuffer<float>& buffer)
{
    if (! preview.isPlaying() || previewBuf.empty()) return;
    const juce::SpinLock::ScopedTryLockType lock (previewLock);
    if (! lock.isLocked()) return; // the sequence is being swapped: skip one block
    const int n = buffer.getNumSamples();
    for (int start = 0; start < n; start += (int) previewBuf.size())
    {
        const int len = juce::jmin ((int) previewBuf.size(), n - start);
        std::fill (previewBuf.begin(), previewBuf.begin() + len, 0.0f);
        preview.render (previewBuf.data(), len, getSampleRate());
        for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
            buffer.addFrom (ch, start, previewBuf.data(), len);
    }
}

void Voice2LeadProcessor::startPreview()
{
    auto clip = makeClip();
    clip.convertTimestampTicksToSeconds();
    juce::MidiMessageSequence merged;
    for (int t = 0; t < clip.getNumTracks(); ++t) merged.addSequence (*clip.getTrack (t), 0.0);
    merged.updateMatchedPairs();

    std::vector<int> ks;
    for (int k : profile.keyswitch) if (k >= 0) ks.push_back (k);
    {
        const juce::SpinLock::ScopedLockType lock (previewLock);
        preview.setSequence (std::move (merged), std::move (ks), profile.keyswitch[(size_t) v2l::Articulation::Vibrato]);
        if (isDrumsMode()) preview.setDrumNotes (drumMap.kick, drumMap.snare, drumMap.hihat);
        else preview.setDrumNotes (-1, -1, -1);
    }
    preview.start();
}

void Voice2LeadProcessor::finishCapture()
{
    capture.stop();
    takePending = true;
    triggerAsyncUpdate();
}

void Voice2LeadProcessor::handleAsyncUpdate()
{
    if (takePending)
    {
        const auto takeRate = capture.getSampleRate();
        const int trim = (int) std::lround (params.getRawParameterValue ("captureOffsetMs")->load() * takeRate / 1000.0);
        const auto raw = capture.takeSnapshot (trim);
        auto t = v2l::storeTake (raw.audio, raw.sampleRate, maxTakeSeconds, raw.pos); // 16-bit / 44.1 kHz
        notice = capture.overflowed() ? "Take full (30 s): recording stopped." : "";
        if (takePeak < silentPeak) notice = noSoundHint();
        if (getSampleRate() > 0 && std::abs (getSampleRate() - takeRate) > 0.5)
            capture.prepare (getSampleRate(), maxTakeSeconds); // safe: the audio thread won't start while pending
        manualRecord = false;
        if (! isStandalone()) params.getParameter ("armed")->setValueNotifyingHost (0.0f); // so playback can't overwrite this take
        takePending = false;
        {
            const juce::ScopedLock sl (dataLock);
            savedNotes.reset(); // a new recording replaces the loaded project's take and its edits
        }
        startAnalysis (std::move (t), true);
    }

    if (reanalyseRequested.exchange (false))
    {
        if (selectedInstrument() != loadedInstrument) { loadProfile(); ++profileVersion; } // other horn: its own keyswitches and range
        reanalyzeNotes();
    }

    std::optional<Finished> done;
    {
        const juce::ScopedLock sl (dataLock);
        if (finished && finishedGeneration == generation) done = std::move (finished);
        finished.reset();
    }
    if (done) applyResult (std::move (*done));
    applyRefreshed();
}

void Voice2LeadProcessor::startAnalysis (v2l::Take t, bool newTake)
{
    if (t.audio.size() < (size_t) (0.05 * t.sampleRate))
    {
        lastStatus = "Take too short: sing for at least a second";
        return;
    }

    const int gen = ++generation;
    analyzing = true;
    if (newTake) { ++takeId; preview.stop(); }
    {
        const juce::ScopedLock sl (dataLock);
        take = t;
        pendingNewTake = pendingNewTake || newTake; // a superseded new-take analysis still starts a new history
    }

    const auto settings = currentSettings();
    latestJob = gen;

    // Older kept takes whose notes were made with other settings (or not yet, after a reload) are re-mapped too,
    // after the current take, so comping always brings back notes in the current key, snap and mode.
    std::vector<KeptTake> stale;
    {
        const juce::ScopedLock sl (dataLock);
        const bool keepOlder = ! newTake || params.getRawParameterValue ("keepTakes")->load() > 0.5f || restoringTakes;
        const size_t older = ! keepOlder ? 0 : newTake ? kept.size() : (kept.empty() ? 0 : kept.size() - 1);
        for (size_t i = 0; i < older; ++i)
            if (! (kept[i].settings == settings) || kept[i].result.frames.empty()) stale.push_back (kept[i]);
    }

    pool.addJob ([this, t = std::move (t), stale = std::move (stale), settings, gen, newTake, prof = profile, map = drumMap]
    {
        if (latestJob != gen) return; // superseded before it started: its result would be dropped anyway
        auto perform = [&] (const v2l::Take& tk, const v2l::AnalysisResult& r)
        {
            v2l::Performance p;
            if (settings.drums)
                p.notes = v2l::drumNotes (v2l::detectDrums (tk, r), map, tk.sampleRate); // beatbox → drum hits
            else
            {
                p = v2l::mapPerformance (r.notes, r.frames, tk, prof, r.envelope, settings.triggers);
                p.octaveShift = settings.octave == 0 ? v2l::bestOctaveShift (p.notes, prof.lowNote, prof.highNote) : settings.octave - 3;
                for (auto& n : p.notes) n.midiPitch += 12 * p.octaveShift;
                v2l::snapNotes (p.notes, settings.root, (v2l::SnapType) settings.snap); // after mapping: gestures and bends stay relative to the sung pitch
            }
            return p;
        };

        Finished f;
        f.newTake = newTake;
        f.settings = settings;
        f.result = v2l::analyzeTake (t, settings.sensitivity);
        f.performance = perform (t, f.result);
        {
            const juce::ScopedLock sl (dataLock);
            finished = std::move (f);
            finishedGeneration = gen;
        }
        triggerAsyncUpdate();

        for (auto& k : stale)
        {
            if (latestJob != gen) return; // settings changed again: a newer job will do it
            Refreshed r { k.id, k.result, settings, {} };
            if (r.result.frames.empty() || ! juce::exactlyEqual (k.settings.sensitivity, settings.sensitivity))
                r.result = v2l::analyzeTake (k.take, settings.sensitivity);
            r.perf = perform (k.take, r.result);
            {
                const juce::ScopedLock sl (dataLock);
                refreshed.push_back (std::move (r));
            }
            triggerAsyncUpdate();
        }
    });
}

void Voice2LeadProcessor::applyResult (Finished f)
{
    int flagged = 0;
    for (auto& n : f.performance.notes) flagged += n.lowConfidence ? 1 : 0;
    const bool drums = f.settings.drums;
    {
        const juce::ScopedLock sl (dataLock);
        detectedNotes = f.performance.notes;
        const bool isNewTake = f.newTake || pendingNewTake;
        if (isNewTake) history.reset (detectedNotes);
        else history.push (detectedNotes); // a re-analysis of the same take: undo returns to the edits

        if (isNewTake)
        {
            constexpr size_t maxKept = 8;
            KeptTake k { take, f.result, f.settings, f.performance, restoringCurrentId.value_or (nextKeptId) };
            nextKeptId = std::max (nextKeptId, k.id) + 1;
            restoringCurrentId.reset();
            if (params.getRawParameterValue ("keepTakes")->load() > 0.5f || restoringTakes) kept.push_back (std::move (k));
            else { kept.clear(); kept.push_back (std::move (k)); }
            while (kept.size() > maxKept) kept.erase (kept.begin()); // drop the oldest
            restoringTakes = false;
        }
        else if (! kept.empty())
        {
            kept.back().result = f.result;
            kept.back().settings = f.settings;
            kept.back().perf = f.performance;
        }
        pendingNewTake = false;
        if (savedNotes) { history.push (*savedNotes); savedNotes.reset(); } // project reload: edits on top
        result = std::move (f.result);
        ownDynamics = f.performance.dynamics;
        ownBend = f.performance.bend;
        performance = std::move (f.performance);
        performance.notes = history.current();
        refreshCurves();
    }
    analyzing = false;
    const auto count = (int) detectedNotes.size();
    if (drums)
        lastStatus = count == 0 ? juce::String ("No hits found: try beatboxing closer to the mic")
                                : juce::String (count) + (count == 1 ? " hit" : " hits");
    else
        lastStatus = count == 0 ? juce::String ("No pitch found: try singing closer to the mic")
                                : juce::String (count) + (count == 1 ? " note" : " notes")
                                      + (flagged > 0 ? " (" + juce::String (flagged) + " to check)" : juce::String())
                                      + (profile.confirmed ? juce::String() : juce::String (" | check the keyswitches (Keyswitches...)"));
    if (onNotesChanged) onNotesChanged();
}

Voice2LeadProcessor::Settings Voice2LeadProcessor::currentSettings() const
{
    return { params.getRawParameterValue ("sensitivity")->load(),
             (int) params.getRawParameterValue ("snapRoot")->load(),
             (int) params.getRawParameterValue ("snapType")->load(),
             isDrumsMode(), profileVersion, (int) getStyle(), currentTriggers(), (int) params.getRawParameterValue ("octave")->load() };
}

v2l::Triggers Voice2LeadProcessor::currentTriggers() const
{
    auto get = [this] (const char* id) { return params.getRawParameterValue (id)->load(); };
    v2l::Triggers t;
    t.staccatissimoMax = get ("trigStaccatissimo") / 1000.0;
    t.staccatoMax = get ("trigStaccato") / 1000.0;
    t.vibratoMinSec = get ("trigVibratoMin");
    t.addVibratoSec = get ("trigAddVibrato");
    t.graceMinCents = get ("trigGrace");
    t.ripMinCents = get ("trigRip");
    t.marcatoMinSec = get ("trigMarcato");
    t.growl = (v2l::Triggers::Growl) juce::jlimit (0, 2, (int) get ("trigGrowl"));
    t.ornaments = get ("ornaments") > 0.5f;
    t.ornamentMaxSec = get ("trigOrnament") / 1000.0;
    t.maxNoteSec = get ("maxNote");
    return t;
}

void Voice2LeadProcessor::setStyleTriggers (v2l::Style s)
{
    const auto t = v2l::triggersFor (s);
    auto set = [this] (const char* id, double plain)
    {
        auto* prm = params.getParameter (id);
        prm->setValueNotifyingHost (prm->convertTo0to1 ((float) plain));
    };
    set ("trigStaccatissimo", t.staccatissimoMax * 1000.0);
    set ("trigStaccato", t.staccatoMax * 1000.0);
    set ("trigVibratoMin", t.vibratoMinSec);
    set ("trigAddVibrato", t.addVibratoSec);
    set ("trigGrace", t.graceMinCents);
    set ("trigRip", t.ripMinCents);
    set ("trigMarcato", t.marcatoMinSec);
    set ("trigGrowl", (int) t.growl);
}

void Voice2LeadProcessor::applyStyle (v2l::Style s)
{
    const auto preset = v2l::stylePreset (s);
    auto set = [this] (const char* id, float plain)
    {
        auto* prm = params.getParameter (id);
        prm->setValueNotifyingHost (prm->convertTo0to1 (plain));
    };
    set ("style", (float) (int) s);
    set ("feelGrid", (float) (int) preset.grid);
    set ("feelStrength", preset.strength);
    set ("swing", preset.swing);
    set ("snapType", (float) (int) preset.snap);
    setStyleTriggers (s); // its articulation leaning; John can then change any of them
}

void Voice2LeadProcessor::setSlot (int slot, v2l::Articulation a)
{
    if (slot < 0 || slot >= v2l::numSlots) return;
    v2l::setSlotArticulation (profile, slot, a);
    const auto file = currentProfileFile();
    file.getParentDirectory().createDirectory();
    if (! file.replaceWithText (v2l::profileToJson (profile)))
        profileNotice = "Couldn't save the keyswitches to " + file.getFullPathName() + ".";
    ++profileVersion;
    reanalyzeNotes();
}

void Voice2LeadProcessor::refreshCurves()
{
    performance.dynamics = ownDynamics;
    performance.bend = ownBend;
    const auto& n = performance.notes;
    for (size_t a = 0; a < n.size();)
    {
        size_t b = a + 1;
        if (n[a].curveTake == 0) { a = b; continue; }
        while (b < n.size() && n[b].curveTake == n[a].curveTake && n[b].curveOffset == n[a].curveOffset) ++b;
        for (auto& k : kept)
            if (k.id == n[a].curveTake)
            {
                // The borrowed run plays its own take's curves up to the next note (or half a second past its end).
                const int64_t from = n[a].startSample;
                const int64_t to = b < n.size() ? n[b].startSample : n[b - 1].endSample + (int64_t) (0.5 * take.sampleRate);
                v2l::borrowCurve (performance.dynamics, from, to, k.perf.dynamics, n[a].curveOffset, 100);
                v2l::borrowCurve (performance.bend, from, to, k.perf.bend, n[a].curveOffset, 0);
                break;
            }
        a = b;
    }
}

void Voice2LeadProcessor::applyRefreshed()
{
    std::vector<Refreshed> fresh;
    {
        const juce::ScopedLock sl (dataLock);
        fresh.swap (refreshed);
        if (fresh.empty()) return;
        const auto now = currentSettings();
        for (auto& r : fresh)
            if (r.settings == now)
                for (auto& k : kept)
                    if (k.id == r.id) { k.result = std::move (r.result); k.settings = r.settings; k.perf = std::move (r.perf); }
        refreshCurves();
    }
    if (onNotesChanged) onNotesChanged();
}

void Voice2LeadProcessor::notesChanged()
{
    {
        const juce::ScopedLock sl (dataLock);
        performance.notes = history.current();
        refreshCurves();
    }
    if (onNotesChanged) onNotesChanged();
}

void Voice2LeadProcessor::applyEdit (v2l::Notes edited)
{
    history.push (std::move (edited));
    notesChanged();
}

bool Voice2LeadProcessor::undo()
{
    if (! history.undo()) return false;
    notesChanged();
    return true;
}

bool Voice2LeadProcessor::redo()
{
    if (! history.redo()) return false;
    notesChanged();
    return true;
}

void Voice2LeadProcessor::restoreDetected()
{
    applyEdit (detectedNotes);
}

void Voice2LeadProcessor::useTakeForPhrase (int noteIndex, int takeIndex)
{
    if (takeIndex < 0 || takeIndex + 1 >= (int) kept.size()) return; // only older takes; the newest is current
    const auto& other = kept[(size_t) takeIndex];
    // Line the takes up by song position: same bars, same timeline.
    int64_t offset = 0;
    if (other.take.pos.valid && take.pos.valid && take.pos.bpm > 0)
        offset = (int64_t) std::llround ((other.take.pos.ppqAtStart - take.pos.ppqAtStart) * 60.0 / take.pos.bpm * take.sampleRate);
    auto borrowed = other.perf.notes; // they bring their own take's dynamics and bends along
    for (auto& n : borrowed) { n.curveTake = other.id; n.curveOffset = offset; }
    applyEdit (v2l::compPhrase (performance.notes, noteIndex, borrowed, offset,
                                (int64_t) (0.05 * take.sampleRate), (int64_t) (0.3 * take.sampleRate)));
}

void Voice2LeadProcessor::reanalyzeNotes()
{
    if (! take.audio.empty()) startAnalysis (take, false); // full analysis: always matches the current take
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

    const double seconds = (double) reader->lengthInSamples / reader->sampleRate;
    const auto duration = juce::String ((int) seconds / 60) + ":" + juce::String ((int) seconds % 60).paddedLeft ('0', 2);
    if (seconds > maxImportSeconds)
    {
        lastStatus = "File is longer than 5 minutes (" + duration + "): trim it and try again";
        return false;
    }

    const auto len = (int) juce::jmin (reader->lengthInSamples, (juce::int64) std::ceil (reader->sampleRate * maxTakeSeconds));
    juce::AudioBuffer<float> buf ((int) reader->numChannels, len);
    reader->read (&buf, 0, len, 0, true, true);

    std::vector<float> downmix ((size_t) len, 0.0f);
    for (int ch = 0; ch < buf.getNumChannels(); ++ch)
        for (int i = 0; i < len; ++i)
            downmix[(size_t) i] += buf.getSample (ch, i) / (float) buf.getNumChannels();
    auto t = v2l::storeTake (downmix, reader->sampleRate, maxTakeSeconds); // 16-bit / 44.1 kHz

    notice = seconds > maxTakeSeconds ? "Using the first 30 s of a " + duration + " file." : "";
    {
        const juce::ScopedLock sl (dataLock);
        savedNotes.reset(); // a new file replaces the loaded project's take and its edits
    }
    startAnalysis (std::move (t), true);
    return true;
}

bool Voice2LeadProcessor::saveTakeWav (const juce::File& dest) const
{
    const auto& t = getTake();
    if (t.audio.empty()) return false;
    dest.deleteFile();
    auto file = std::make_unique<juce::FileOutputStream> (dest);
    if (file->failedToOpen()) return false;
    std::unique_ptr<juce::OutputStream> out = std::move (file);
    const auto options = juce::AudioFormatWriterOptions{}.withSampleRate (t.sampleRate).withNumChannels (1).withBitsPerSample (16);
    auto writer = juce::WavAudioFormat().createWriterFor (out, options);
    if (writer == nullptr) return false;
    const float* data = t.audio.data();
    return writer->writeFromFloatArrays (&data, 1, (int) t.audio.size());
}

juce::String Voice2LeadProcessor::noSoundHint() const
{
    return isStandalone() ? "No sound reached Voice2Lead: pick your mic under Options > Audio/MIDI Settings."
                          : "No sound reached Voice2Lead: in FL's Mixer, select this track, press Ctrl+Enter and set Monitor external input to On.";
}

juce::String Voice2LeadProcessor::getStatus() const
{
    juce::String s;
    if (capture.isCapturing())
        s = capture.size() > (int64_t) (1.5 * capture.getSampleRate()) && takePeak < silentPeak
                ? "Recording... " + noSoundHint()
                : juce::String ("Recording... press Stop when you're done");
    else if (analyzing) s = "Analyzing...";
    else if (lastStatus.isNotEmpty()) s = notice.isNotEmpty() ? notice + " " + lastStatus : lastStatus;
    else if (params.getRawParameterValue ("armed")->load() > 0.5f) s = "Waiting for Play: start the song in FL and sing";
    else s = "Press Record and sing, then drag the MIDI out";
    if (profileNotice.isNotEmpty()) s = profileNotice + " " + s;
    if (kept.size() > 1 && ! capture.isCapturing())
        s << "  |  take " << (int) kept.size() << " of " << (int) kept.size() << " (right-click a note to use an earlier take)";
    if (const int k = performance.octaveShift; k != 0 && ! capture.isCapturing() && ! isDrumsMode() && ! performance.notes.empty())
        s << "  |  " << (k > 0 ? "up " : "down ") << std::abs (k) << (std::abs (k) == 1 ? " octave" : " octaves") << " for the " << profile.name;
    if (const int out = countOutOfRange(); out > 0 && ! capture.isCapturing())
        s << "  |  " << out << (out == 1 ? " note is" : " notes are") << " outside the " << profile.name
          << " range (red): select, right-click, Octave up/down";
    if (clipping) s << "  |  Input is clipping: turn the mic gain down";
    return s;
}

namespace
{
void writeTake (juce::ValueTree& v, const v2l::Take& t)
{
    v.setProperty ("sampleRate", t.sampleRate, nullptr);
    v.setProperty ("posValid", t.pos.valid, nullptr);
    v.setProperty ("ppq", t.pos.ppqAtStart, nullptr);
    v.setProperty ("barPpq", t.pos.barStartPpq, nullptr);
    v.setProperty ("bpm", t.pos.bpm, nullptr);
    v.setProperty ("tsNum", t.pos.tsNum, nullptr);
    v.setProperty ("tsDen", t.pos.tsDen, nullptr);
    // v3: 16-bit samples (takes are stored on the 16-bit grid, so nothing is lost).
    juce::MemoryBlock pcm (t.audio.size() * sizeof (juce::int16));
    auto* dst = static_cast<juce::int16*> (pcm.getData());
    for (size_t i = 0; i < t.audio.size(); ++i) dst[i] = (juce::int16) std::lround (juce::jlimit (-1.0f, 1.0f, t.audio[i]) * 32767.0f);
    v.setProperty ("audio16", pcm, nullptr);
}

v2l::Take readTake (const juce::ValueTree& v)
{
    v2l::Take t;
    t.sampleRate = v.getProperty ("sampleRate", 48000.0);
    t.pos.valid = v.getProperty ("posValid", false);
    t.pos.ppqAtStart = v.getProperty ("ppq", 0.0);
    t.pos.barStartPpq = v.getProperty ("barPpq", t.pos.ppqAtStart);
    t.pos.bpm = v.getProperty ("bpm", 120.0);
    t.pos.tsNum = v.getProperty ("tsNum", 4);
    t.pos.tsDen = v.getProperty ("tsDen", 4);
    if (auto* pcm = v.getProperty ("audio16").getBinaryData())
    {
        const auto* src = static_cast<const juce::int16*> (pcm->getData());
        t.audio.resize (pcm->getSize() / sizeof (juce::int16));
        for (size_t i = 0; i < t.audio.size(); ++i) t.audio[i] = (float) src[i] / 32767.0f;
    }
    else if (auto* mb = v.getProperty ("audio").getBinaryData()) // v1/v2 projects: 32-bit float
    {
        t.audio.resize (mb->getSize() / sizeof (float));
        mb->copyTo (t.audio.data(), 0, t.audio.size() * sizeof (float));
    }
    return t;
}

juce::ValueTree writeNotes (const v2l::Notes& notes)
{
    juce::ValueTree list ("notes");
    for (auto& n : notes)
    {
        juce::ValueTree v ("note");
        v.setProperty ("start", (juce::int64) n.startSample, nullptr);
        v.setProperty ("end", (juce::int64) n.endSample, nullptr);
        v.setProperty ("pitch", n.midiPitch, nullptr);
        v.setProperty ("vel", n.velocity, nullptr);
        v.setProperty ("art", (int) n.articulation, nullptr);
        v.setProperty ("slur", n.slurredIn, nullptr);
        v.setProperty ("low", n.lowConfidence, nullptr);
        v.setProperty ("conf", n.confidence, nullptr);
        v.setProperty ("cents", n.centsOff, nullptr);
        if (n.curveTake != 0) { v.setProperty ("ct", n.curveTake, nullptr); v.setProperty ("co", (juce::int64) n.curveOffset, nullptr); }
        list.appendChild (v, nullptr);
    }
    return list;
}

v2l::Notes readNotes (const juce::ValueTree& list)
{
    v2l::Notes loaded;
    for (const auto& v : list)
    {
        v2l::Note n {};
        n.startSample = (juce::int64) v.getProperty ("start", 0);
        n.endSample = (juce::int64) v.getProperty ("end", 0);
        n.midiPitch = juce::jlimit (0, 127, (int) v.getProperty ("pitch", 60));
        n.velocity = juce::jlimit (1, 127, (int) v.getProperty ("vel", 100));
        n.articulation = (v2l::Articulation) juce::jlimit (0, (int) v2l::Articulation::Count - 1, (int) v.getProperty ("art", 0));
        n.slurredIn = v.getProperty ("slur", false);
        n.lowConfidence = v.getProperty ("low", false);
        n.confidence = v.getProperty ("conf", 1.0f);
        n.centsOff = v.getProperty ("cents", 0.0f);
        n.curveTake = v.getProperty ("ct", 0);
        n.curveOffset = (juce::int64) v.getProperty ("co", 0);
        if (n.endSample > n.startSample) loaded.push_back (n);
    }
    return v2l::transpose (std::move (loaded), {}, 0); // sorts and renumbers
}
} // namespace

void Voice2LeadProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    juce::ValueTree state ("Voice2LeadState");
    state.setProperty ("version", 3, nullptr);
    state.appendChild (params.copyState(), nullptr);
    {
        const juce::ScopedLock sl (dataLock);
        writeTake (state, take);

        // v2: the edited notes, applied on top of the re-analysis when the project loads. They must belong to
        // the saved take: while a loaded project is still analysing, its own saved notes; while a new take is
        // analysing, nothing (that take has no edits yet, and an empty list would mean "all notes deleted").
        if (savedNotes || ! pendingNewTake)
            state.appendChild (writeNotes (savedNotes ? *savedNotes : performance.notes), nullptr);

        // Kept takes (comping): every take but the current one, each with the notes detected for it. While the
        // current take is still analysing (a new recording, or a reload) it isn't in `kept` yet: every kept take
        // is an older one then, unless the new take will replace them (Keep takes off).
        const bool keepOn = params.getRawParameterValue ("keepTakes")->load() > 0.5f || restoringTakes;
        const size_t olderCount = pendingNewTake ? (keepOn ? kept.size() : 0) : (kept.empty() ? 0 : kept.size() - 1);
        juce::ValueTree older ("takes");
        for (size_t i = olderCount > 7 ? olderCount - 7 : 0; i < olderCount; ++i) // the newest 7, plus the current = 8
        {
            juce::ValueTree v ("take");
            v.setProperty ("id", kept[i].id, nullptr);
            writeTake (v, kept[i].take);
            v.appendChild (writeNotes (kept[i].perf.notes), nullptr);
            older.appendChild (v, nullptr);
        }
        if (older.getNumChildren() > 0) state.appendChild (older, nullptr);
        const int currentId = pendingNewTake ? restoringCurrentId.value_or (0) : (kept.empty() ? 0 : kept.back().id);
        if (currentId > 0) state.setProperty ("keptId", currentId, nullptr);
    }
    juce::MemoryOutputStream out (dest, false);
    state.writeToStream (out);
}

void Voice2LeadProcessor::setStateInformation (const void* data, int size)
{
    const auto state = juce::ValueTree::readFromData (data, (size_t) size);
    if (! state.hasType ("Voice2LeadState")) return;

    const auto p = state.getChildWithName (params.state.getType());
    const bool beforeTriggers = p.isValid() && ! p.getChildWithProperty ("id", "trigStaccato").isValid(); // checked first: replaceState adds it
    if (p.isValid()) params.replaceState (p);
    if (beforeTriggers) setStyleTriggers (getStyle()); // keep that project's style leaning

    auto t = readTake (state);
    std::optional<v2l::Notes> loadedNotes;
    if (const auto notes = state.getChildWithName ("notes"); notes.isValid() && ! t.audio.empty())
        loadedNotes = readNotes (notes);
    {
        const juce::ScopedLock sl (dataLock);
        savedNotes = std::move (loadedNotes);
        kept.clear();
        int maxId = 0;
        for (const auto& v : state.getChildWithName ("takes"))
        {
            KeptTake k;
            k.take = readTake (v);
            k.perf.notes = readNotes (v.getChildWithName ("notes")); // until the worker re-maps it
            k.id = v.getProperty ("id", 0);
            maxId = std::max (maxId, k.id);
            kept.push_back (std::move (k));
        }
        for (auto& k : kept) if (k.id <= 0) k.id = ++maxId; // projects saved before take ids
        int currentId = state.getProperty ("keptId", 0);
        if (currentId <= 0) currentId = ++maxId;
        restoringCurrentId = currentId;
        nextKeptId = std::max (maxId, currentId) + 1;
        restoringTakes = ! kept.empty(); // the current take joins them when its analysis lands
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
