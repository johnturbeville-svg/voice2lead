# Voice2Lead Milestone 1 Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** A working VST3 + Standalone plugin that records a sung line (in FL, in sync with the song) or loads a WAV, detects its notes, and hands John a **notes-only MIDI clip** by drag-and-drop or Save .mid. This is design milestone 1. Milestones 2–4 (articulations, note editing, VR.FX look) each get their own plan.

**Architecture:** There's a JUCE-based C++ core (`core/`) with no GUI code: pitch tracking (YIN), onset detection, note segmentation and MIDI file building. It depends only on `juce_core` + `juce_audio_basics`, so it unit-tests headlessly on Linux and can be reused in PADLAB. A thin JUCE plugin (`plugin/`) captures audio, runs the core on a worker thread, and shows a compact editor.

**Tech Stack:** C++20, JUCE 9.0.6 (fetched by CMake), CMake ≥ 3.25, Visual Studio 2026 on Windows (John), GCC 13 + Ninja on Linux (Claude's compile and test checks). Tests use `juce::UnitTest` in a console app run by CTest.

**Spec:** `docs/superpowers/specs/2026-12-05-voice2lead-design.md`

## Global Constraints

- Plugin name **Voice2Lead**, company **VR.FX**, manufacturer code `Vrfx`, plugin code `V2Ld`. Formats: **VST3 and Standalone**.
- Audio effect, mono or stereo input. Audio passes through **unchanged at unity gain, no added latency**.
- Host sample rates **44.1–192 kHz**. Analysis runs at a fixed **16 kHz**. All note times are stored in **original-rate samples**.
- Take length cap **60 s**. Overflow stops capture with a visible message.
- No allocation, locks or disk I/O on the audio thread.
- MIDI: Standard MIDI File format 1, **960 PPQ**, channel **1**, tempo + time signature from capture. Without host position, use **120 BPM, 4/4**. Clip time zero = capture start.
- Milestone 1 exports **notes only** (no keyswitches, CC or pitch bend).
- Timing is preserved exactly (no quantize in M1).
- Dependencies: JUCE only. Follow `AGENTS.md` (Ponytail): the smallest complete change, with one small test for any logic.
- Readable UI: fonts ≥ 16 px, bold labels, status text on a shaded panel.

## Review Focus

1. **Breath and consonant noise before or between notes** ("t", "s", breaths). Expected: no notes made from noise. Test in Task 4 (`noiseMakesNoNotes`).
2. **Octave errors on a rich, buzzy voice** (strong harmonics). Expected: the fundamental, not an octave up. Test in Task 2 (`sawtoothFundamental`).
3. **Very quiet takes** (singer far from the mic, −40 dBFS). Expected: notes are still found, because levels are normalised per take. Test in Task 4 (`quietTakeStillDetected`).
4. **192 kHz and 44.1 kHz projects.** Expected: the same notes and the same timing in seconds as at 48 kHz. Test in Task 4 (`sameNotesAcrossRates`).
5. **Transport stops or the loop jumps mid-note.** Expected: the take ends cleanly, and the last note is closed at the end of the take and kept. Tests in Task 4 (`noteRunningToEndIsClosed`) and Task 6 (`captureStopsOnBackwardJump`, `captureCapsAtSixtySeconds`).

---

### Task 1: Project scaffold, test runner, build instructions

**Files:**
- Create: `CMakeLists.txt`, `core/CMakeLists.txt`, `plugin/CMakeLists.txt`, `tests/CMakeLists.txt`
- Create: `core/V2LTypes.h`, `tests/TestMain.cpp`, `tests/SmokeTest.cpp`
- Create: `plugin/PluginProcessor.h/.cpp`, `plugin/PluginEditor.h/.cpp` (pass-through stubs)
- Create: `BUILDING.md`
- Modify: `README.md` (link BUILDING.md)

**Interfaces:**
- Produces: CMake targets `v2l_core` (static library linking `juce::juce_core`, `juce::juce_audio_basics`), `Voice2Lead` (juce_add_plugin), `v2l_tests` (console app, registered with CTest as `v2l_tests`).
- Produces `core/V2LTypes.h` (namespace `v2l`):
```cpp
struct HostPosition { bool valid = false; double ppqAtStart = 0; double bpm = 120; int tsNum = 4, tsDen = 4; };
struct Take { double sampleRate = 48000; std::vector<float> audio; HostPosition pos; };
struct PitchFrame { double timeSec; float f0Hz; float confidence; float rmsDb; }; // f0Hz = 0 when unvoiced
struct Note { int id; int64_t startSample, endSample; int midiPitch; float confidence; int velocity; bool lowConfidence; };
```

- [ ] **Step 1:** Root `CMakeLists.txt`: `cmake_minimum_required(VERSION 3.25)`, C++20, `FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 9.0.6 GIT_SHALLOW ON)`, `add_subdirectory` core/plugin/tests, `enable_testing()`. In the core and tests, set `JUCE_USE_CURL=0`, `JUCE_WEB_BROWSER=0`.
- [ ] **Step 2:** Plugin target: `juce_add_plugin(Voice2Lead COMPANY_NAME "VR.FX" PLUGIN_MANUFACTURER_CODE Vrfx PLUGIN_CODE V2Ld FORMATS VST3 Standalone PRODUCT_NAME "Voice2Lead" IS_SYNTH FALSE NEEDS_MIDI_INPUT FALSE NEEDS_MIDI_OUTPUT FALSE COPY_PLUGIN_AFTER_BUILD FALSE)`, linking `v2l_core`, `juce_audio_utils`, `juce_audio_formats`. Buses: stereo in/out, with mono allowed in `isBusesLayoutSupported` (in == out, mono or stereo). `processBlock` does nothing (pass-through).
- [ ] **Step 3:** Write `tests/SmokeTest.cpp`, a `juce::UnitTest` named "Smoke" that checks `v2l::Take{}.sampleRate == 48000`. `TestMain.cpp` runs `juce::UnitTestRunner` over all tests and returns non-zero on any failure.
- [ ] **Step 4:** Configure and build on Linux: `cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release && cmake --build build --target v2l_tests && ctest --test-dir build --output-on-failure`. Expected: `100% tests passed`. Then `cmake --build build --target Voice2Lead_VST3 Voice2Lead_Standalone`. Expected: builds, after installing JUCE's Linux deps (`libasound2-dev libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libfreetype-dev libfontconfig1-dev libgl-dev`).
- [ ] **Step 5:** `BUILDING.md`, Windows steps for John: install Visual Studio 2026 with "Desktop development with C++" (it includes CMake). Use File → Open → Folder on the repo, and wait for CMake to configure (the first run downloads JUCE). Pick the `Voice2Lead_VST3` or `Voice2Lead_Standalone` target, then Build. The VST3 is in `out/build/<preset>/plugin/Voice2Lead_artefacts/Release/VST3/Voice2Lead.vst3`. Copy it to `C:\Program Files\Common Files\VST3\`, then FL → Plugin Manager → Find plugins.
- [ ] **Step 6:** Commit: `git add -A && git commit -m "build: scaffold JUCE 9 plugin, core library and test runner"`

### Task 2: Resampling and YIN pitch tracking

**Files:**
- Create: `core/analysis/Resample.h/.cpp`, `core/analysis/Pitch.h/.cpp`
- Create: `tests/Synth.h` (test signal helpers), `tests/PitchTest.cpp`

**Interfaces:**
- Consumes: `PitchFrame` (Task 1).
- Produces:
```cpp
namespace v2l {
std::vector<float> toAnalysisRate(const std::vector<float>& in, double inRate, double outRate = 16000.0);
struct PitchParams { double rate = 16000; int hop = 160; int window = 1024; float minHz = 70, maxHz = 1000; float threshold = 0.15f; };
std::vector<PitchFrame> trackPitch(const std::vector<float>& x, const PitchParams& p = {});
}
```
- `tests/Synth.h` (header-only, namespace `synth`): `sine(hz, sec, sr, amp=0.5f)`, `saw(hz, sec, sr, amp)` (band-limited by summing harmonics < sr/2), `noise(sec, sr, amp)` (fixed seed), `silence(sec, sr)`, `glide(hzFrom, hzTo, sec, sr, amp)`, `vibrato(hz, sec, sr, amp, rateHz, depthCents)`, `concat({...})`, and `centsOff(a, b) = 1200*log2(a/b)`.

- [ ] **Step 1: Write failing tests** in `PitchTest.cpp` (UnitTest "Pitch"):
  - `sinesWithinTenCents`: for 110, 220, 440 and 880 Hz, a 0.5 s sine at 16 kHz gives median f0 of the voiced frames with `|centsOff| < 10`, and over 90% of frames voiced.
  - `sawtoothFundamental`: a 110 Hz saw gives median f0 within 10 cents of 110 (not 220).
  - `noiseIsUnvoiced`: 0.5 s of noise gives under 10% of frames with `f0Hz > 0`.
  - `resampleKeepsPitch`: a 440 Hz sine at 48 kHz → `toAnalysisRate` → output length = in.size()/3 ± 2, and `trackPitch` median within 10 cents of 440. The same at 192 kHz (ratio 12) and 44.1 kHz.
  - `frameTimes`: frame *i* has `timeSec == i*hop/rate` (centre-of-window convention documented in the header).
- [ ] **Step 2:** Run `cmake --build build --target v2l_tests && ctest --test-dir build --output-on-failure`. Expected: FAIL (link errors or failing checks).
- [ ] **Step 3:** Implement `toAnalysisRate`: low-pass at `0.45*outRate` with two cascaded `juce::IIRFilter` (`IIRCoefficients::makeLowPass`), then `juce::LagrangeInterpolator`. Implement `trackPitch` with the YIN difference function, cumulative mean normalised difference, absolute threshold `p.threshold` (falling back to the global minimum), and parabolic interpolation. Set `confidence = 1 - cmndf(τ)` clamped to [0,1], and `rmsDb` = frame RMS in dBFS. A frame is unvoiced (`f0Hz = 0`) if no dip is below 0.35 or f0 is outside [minHz, maxHz].
- [ ] **Step 4:** Run the tests. Expected: all Pitch tests PASS.
- [ ] **Step 5:** Commit: `git commit -am "feat(core): resample to 16 kHz and YIN pitch tracking"` (add the new files first).

### Task 3: Onset detection

**Files:**
- Create: `core/analysis/Onsets.h/.cpp`, `tests/OnsetTest.cpp`

**Interfaces:**
- Consumes: `std::vector<PitchFrame>` from `trackPitch` (its `rmsDb`, `timeSec`).
- Produces: `std::vector<double> detectOnsets(const std::vector<PitchFrame>& frames, float riseDb = 6.0f, double minGapSec = 0.06);` returns onset times in seconds, ascending.

- [ ] **Step 1: Write failing tests** (UnitTest "Onsets"):
  - `twoBurstsSamePitch`: 300 ms 220 Hz + 40 ms at −30 dB relative + 300 ms 220 Hz gives exactly 2 onsets, at ≈0.0 s and ≈0.34 s (±20 ms).
  - `steadyToneOneOnset`: a 1 s tone gives exactly 1 onset.
  - `vibratoNoExtraOnsets`: a 1 s vibrato tone (5.5 Hz, ±40 cents) gives exactly 1 onset.
- [ ] **Step 2:** Run the tests. Expected: FAIL.
- [ ] **Step 3:** Implement: an onset where `rmsDb` rises ≥ `riseDb` within 3 frames of a local minimum and the frame is above the take's gate (the 20th-percentile `rmsDb` + 6 dB), with no onset within `minGapSec` of the previous one. The first sounding frame of the take is an onset.
- [ ] **Step 4:** Run the tests. Expected: PASS.
- [ ] **Step 5:** Commit: `git commit -m "feat(core): energy-based onset detection"`

### Task 4: Note segmentation and the analyzer entry point

**Files:**
- Create: `core/analysis/Segment.h/.cpp`, `core/Analyzer.h/.cpp`, `tests/SegmentTest.cpp`

**Interfaces:**
- Consumes: `toAnalysisRate`, `trackPitch`, `detectOnsets`, `Take`, `Note`.
- Produces:
```cpp
namespace v2l {
struct SegmentParams { float sensitivity = 0.5f; }; // 0 = fewer, longer notes; 1 = more, shorter notes
std::vector<Note> segmentNotes(const std::vector<PitchFrame>& frames, const std::vector<double>& onsets,
                               double originalRate, int64_t takeLength, const SegmentParams& p);
struct AnalysisResult { std::vector<PitchFrame> frames; std::vector<double> onsets; std::vector<Note> notes; };
AnalysisResult analyzeTake(const Take& take, float sensitivity = 0.5f);
std::vector<Note> resegment(const AnalysisResult& r, const Take& take, float sensitivity); // no re-analysis
}
```

- [ ] **Step 1: Write failing tests** (UnitTest "Segment"). Each one builds a `Take` at 48 kHz unless stated and calls `analyzeTake`:
  - `threeNotes`: C4, D4, E4 sines, 300 ms each, back to back, give 3 notes with pitches 60, 62, 64, starts within ±20 ms of 0/0.3/0.6 s, ends within ±30 ms.
  - `repeatedPitchSplitsOnDip`: 220 Hz, 40 ms −30 dB dip, 220 Hz gives 2 notes, both pitch 57.
  - `vibratoIsOneNote`: A4 with vibrato (5.5 Hz, ±40 cents), 1 s, gives 1 note, pitch 69.
  - `glideIsNotStaircase`: a 400 ms glide 220→247 Hz followed by 400 ms at 247 Hz gives ≤ 2 notes, the last with pitch 59.
  - `silenceMakesNoNotes`: 1 s of silence gives 0 notes.
  - `noiseMakesNoNotes`: 200 ms of noise at −30 dBFS, then C4 for 300 ms, gives 1 note (pitch 60) starting ≥ 0.18 s.
  - `quietTakeStillDetected`: the threeNotes signal scaled to −40 dBFS peak gives the same 3 pitches.
  - `sameNotesAcrossRates`: threeNotes at 44.1, 96 and 192 kHz gives the same pitches. Start times in seconds (`startSample/rate`) are within ±20 ms of the 48 kHz result.
  - `noteRunningToEndIsClosed`: a 300 ms tone with no silence after it gives 1 note with `endSample == take.audio.size()` (±1 hop in samples).
  - `sensitivityChangesSplitting`: the repeatedPitch signal with a −8 dB (not −30 dB) dip gives 1 note at sensitivity 0.0 and 2 notes at 1.0.
  - `velocityFollowsLoudness`: two C4 notes, the second 12 dB quieter, give `velocity[0] > velocity[1]`, both within [30, 127].
- [ ] **Step 2:** Run the tests. Expected: FAIL.
- [ ] **Step 3:** Implement `segmentNotes`. A frame is voiced if `f0Hz > 0`, `confidence ≥ 0.6` and `rmsDb ≥ gate` (gate as in Task 3). Convert to MIDI-float and median-filter over 5 frames. Start a new note at an onset, or when pitch has moved > 0.6 semitone from the current note's running median for ≥ `lerp(5, 2, sensitivity)` frames. Bridge unvoiced gaps ≤ 50 ms when the pitch is the same on both sides. Drop notes shorter than `lerp(90, 30, sensitivity)` ms. Sensitivity also scales the onset `riseDb` (`lerp(12, 4, sensitivity)`) by re-running `detectOnsets` inside `resegment`. Note pitch = rounded median of its voiced frames. `lowConfidence` = mean confidence < 0.75 or voiced fraction < 0.7. Velocity = the max `rmsDb` in the first 50 ms, mapped from [take 95th-percentile − 30 dB, 95th percentile] to [30, 127]. Convert times to original-rate samples. A note open at the end of the frames ends at `takeLength`. IDs run 0..n−1.
- [ ] **Step 4:** Implement `analyzeTake`: `toAnalysisRate` → `trackPitch` → `detectOnsets(frames, lerp(12, 4, sensitivity))` → `segmentNotes`. Run the tests. Expected: all Segment tests PASS.
- [ ] **Step 5:** Commit: `git commit -m "feat(core): note segmentation and analyzeTake"`

### Task 5: Notes-only MIDI file

**Files:**
- Create: `core/midi/MidiExport.h/.cpp`, `tests/MidiTest.cpp`

**Interfaces:**
- Consumes: `Note`, `Take` (`sampleRate`, `pos`).
- Produces:
```cpp
namespace v2l {
struct ExportOptions { int ppq = 960; int channel = 1; bool notesOnly = true; };
juce::MidiFile buildMidi(const std::vector<Note>& notes, const Take& take, const ExportOptions& o = {});
bool writeMidiFile(const juce::MidiFile& f, const juce::File& dest); // true on success
}
```

- [ ] **Step 1: Write failing tests** (UnitTest "Midi"):
  - `tickConversionAt120`: a note starting at 0.5 s at 48 kHz, bpm 120 (pos valid) gives note-on at tick 960. A 0.25 s note gives note-off at tick 1440.
  - `tickConversionAt90`: bpm 90, a note at 1.0 s gives tick 1440.
  - `unknownTempoDefaults`: `pos.valid = false` gives a tempo meta-event of 500000 µs/quarter (120 BPM) and a 4/4 time signature at tick 0.
  - `notesOnlyHasNoControllers`: the file contains no CC, pitch-bend or program events, and every note event is on channel 1.
  - `roundTrip`: `writeMidiFile` to a temp file, read it back with `juce::MidiFile::readFrom`, then same note count, pitches, velocities and `getTimeFormat() == 960`.
  - `emptyNotes`: zero notes still gives a valid file with a tempo track.
- [ ] **Step 2:** Run the tests. Expected: FAIL.
- [ ] **Step 3:** Implement: ticks = `round(sec * bpm / 60 * ppq)`. Track 0 holds tempo + time signature. Track 1 holds the notes (`MidiMessage::noteOn/noteOff`), with `updateMatchedPairs()`. `writeMidiFile` uses `FileOutputStream` and `MidiFile::writeTo`, and fails if the stream fails.
- [ ] **Step 4:** Run the tests. Expected: PASS.
- [ ] **Step 5:** Commit: `git commit -m "feat(core): notes-only Standard MIDI File export"`

### Task 6: Capture in the processor, worker-thread analysis, saved state

**Files:**
- Create: `plugin/CaptureBuffer.h` (header-only), `tests/CaptureTest.cpp`
- Modify: `plugin/PluginProcessor.h/.cpp`; `tests/CMakeLists.txt` (add `plugin/` to the test include path)

**Interfaces:**
- Consumes: `Take`, `HostPosition`, `analyzeTake`, `resegment`, `AnalysisResult`.
- Produces `CaptureBuffer` (namespace `v2l`), audio-thread-safe with no allocation after `prepare`:
```cpp
class CaptureBuffer {
public:
  void prepare(double sampleRate, double maxSeconds = 60.0);   // message thread, allocates
  void start(const HostPosition& pos);                         // audio thread
  bool append(const float* mono, int n);                       // audio thread; false once full (capture stops)
  void stop();                                                 // audio thread
  bool isCapturing() const; bool overflowed() const;
  Take takeSnapshot(int trimStartSamples) const;               // message thread, only when !isCapturing()
};
```
- Produces on `Voice2LeadProcessor`:
  - parameters `armed` (bool), `captureOffsetMs` (0–500, default 0), `sensitivity` (0–1, default 0.5), `inputChannel` (choice: Mix, Left, Right)
  - `void startManualRecord(); void stopManualRecord();` (standalone)
  - `bool loadAudioFile(const juce::File&);`
  - `std::function<void()> onAnalysisDone;` (called on the message thread)
  - `const AnalysisResult& getResult() const; const Take& getTake() const;`
  - `float getInputPeak() const;` (atomic, for the meter)
  - `juce::String getStatus() const;` (e.g. "Armed: press play in FL and sing", "Recording…", "Analyzing…", "12 notes (2 to check)", "Take full (60 s): recording stopped", "No pitch found: try singing closer to the mic", "Input is clipping")
  - `void setSensitivity(float)` re-runs `resegment` on the worker.

- [ ] **Step 1: Write failing tests** (UnitTest "Capture", on `CaptureBuffer` only):
  - `capturesAndTrims`: prepare at 48 kHz, start, append 4800 samples of a ramp, stop. `takeSnapshot(480)` has 4320 samples, starting at ramp value index 480.
  - `captureCapsAtSixtySeconds`: prepare(48000, 60), append 61 s in 512-sample blocks. `append` returns false at the end, `overflowed()` is true, and the snapshot is 2,880,000 samples.
  - `captureStopsOnBackwardJump`: a test of the free function `bool playheadJumpedBack(double prevPpq, double nowPpq, double blockPpq)` (in CaptureBuffer.h). It returns true when `nowPpq < prevPpq - 0.001`, false for normal advance and for a tiny rounding jitter of −0.0005.
- [ ] **Step 2:** Run the tests. Expected: FAIL.
- [ ] **Step 3:** Implement `CaptureBuffer`: a `std::vector<float>` sized in `prepare`, a `std::atomic<int64_t>` length, and `std::atomic<bool>` capturing/overflow flags. Implement `playheadJumpedBack`.
- [ ] **Step 4:** Run the tests. Expected: PASS.
- [ ] **Step 5:** Implement the processor:
  - `prepareToPlay` calls `capture.prepare(sr)`.
  - `processBlock` (audio untouched): update the input peak, and mix down to a preallocated mono scratch buffer per `inputChannel`.
  - If running as a plugin and `armed`: on the playhead's not-playing→playing edge, `start` with the position from `getPlayHead()->getPosition()` (ppq, bpm, time sig). While playing, `append`. Stop when the transport stops, on `playheadJumpedBack`, or on overflow.
  - In the standalone, `startManualRecord`/`stopManualRecord` drive capture with `HostPosition{}`.
  - When capture ends, `triggerAsyncUpdate()`. `handleAsyncUpdate` snapshots the take (trim = `captureOffsetMs*sr/1000`) and runs `analyzeTake` on a `juce::ThreadPool(1)` job, then calls `onAnalysisDone` via `MessageManager::callAsync`.
  - `loadAudioFile`: `AudioFormatManager::registerBasicFormats`, read the file, downmix, and cap at 60 s. On overflow, keep the first 60 s and set the status. Then analyze as above.
  - State: `getStateInformation` writes a `ValueTree("Voice2LeadState", version=1)` with the APVTS state, `sampleRate`, the HostPosition fields, and the take audio as a `MemoryBlock` property. `setStateInformation` restores it and re-runs `analyzeTake` if audio is present.
- [ ] **Step 6:** Build `Voice2Lead_VST3` and `v2l_tests` on Linux, then run ctest. Expected: builds, all tests PASS.
- [ ] **Step 7:** Commit: `git commit -m "feat(plugin): synced capture, worker analysis and saved takes"`

### Task 7: Compact editor with MIDI drag-out and Save .mid

**Files:**
- Modify: `plugin/PluginEditor.h/.cpp`
- Create: `plugin/NoteStrip.h/.cpp` (draws notes), `plugin/MidiDragHandle.h/.cpp`
- Create: `docs/testing/milestone1-fl-checklist.md`

**Interfaces:**
- Consumes: the processor API from Task 6, plus `buildMidi` and `writeMidiFile` (Task 5).
- Produces `MidiDragHandle`: a component that on `mouseDrag` writes `buildMidi(...)` to `File::getSpecialLocation(tempDirectory)/Voice2Lead_<timestamp>.mid` and calls `DragAndDropContainer::performExternalDragDropOfFiles({path}, false)`. It is disabled when there are no notes.

- [ ] **Step 1:** Editor layout, 760 × 300, resizable down to 640 × 260:
  - Top bar with "Voice2Lead" plus a "VR.FX" wordmark (plain bold text; the logo comes in M4).
  - Row of controls: **Arm** toggle (plugin) or **Record/Stop** (standalone, chosen with `wrapperType`), **Load…**, **Sensitivity** knob, **Offset ms** knob, input meter.
  - `NoteStrip` showing the waveform outline plus note bars on a pitch axis (lowConfidence bars outlined in amber, with MIDI note names), with the time axis in seconds.
  - Bottom row: **status label** on a shaded panel, **Drag MIDI** handle, **Save .mid…** (`FileChooser`, default name `Voice2Lead.mid`).
  - Fonts ≥ 16 px bold for labels. Attach controls with `APVTS` attachments. A timer at 30 Hz updates the meter and status.
- [ ] **Step 2:** Build `Voice2Lead_Standalone` on Linux. Expected: compiles with no warnings at `-Wall` in our sources.
- [ ] **Step 3:** Write `docs/testing/milestone1-fl-checklist.md` for John, one checkbox each:
  - insert on a vocal mixer track
  - Arm, play, sing 4 s, stop: notes appear
  - drag the MIDI onto a Kontakt Session Horns Pro Solo Tenor channel's piano roll and onto the playlist at the bar where recording began: it lines up
  - live singing: set Offset ms until it lines up, and note the value
  - project at 48, 96 and 192 kHz
  - save, close and reopen the FL project: the take and notes come back
  - Save .mid opens in PADLAB or any DAW
  - Standalone: Load a WAV, Save .mid
  - record 5–10 tuning takes (hum, sing, scat) and save them as WAVs
- [ ] **Step 4:** Commit: `git commit -m "feat(plugin): compact editor, note view, MIDI drag-out and save"`
- [ ] **Step 5:** Push to `origin main` (needs the Claude GitHub App to have access to `johnturbeville-svg/voice2lead`).
