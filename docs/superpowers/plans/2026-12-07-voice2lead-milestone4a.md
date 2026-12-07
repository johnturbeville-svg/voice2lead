# Voice2Lead Milestone 4a Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Small, lossless-enough takes (30 s, 16-bit / 44.1 kHz), MP3 and drag-and-drop import (5 min max, first 30 s used), keep-your-feel quantize and swing, a built-in preview voice, and MusicXML lead-sheet export.

**Architecture:** New core pieces, each pure and testable:
- `storeTake` (resample to 44.1 kHz + 16-bit quantise + truncate)
- `feelTick` and a shared `clipNotes` (notes in ticks after feel), used by both the MIDI writer and MusicXML
- `PreviewSynth` (renders a seconds-timed MIDI sequence)
- `toMusicXml`

The processor and editor wire them in.

**Spec:** `docs/superpowers/specs/2026-12-05-voice2lead-design.md` §6.8b

## Global Constraints
- Recording max **30 s**. Import accepts ≤ **300 s**; uses and stores the first **30 s**. Stored takes are **44 100 Hz**, values on the 16-bit grid (k / 32767). State v3 stores audio as int16. v1/v2 float states still load.
- MP3 via `JUCE_USE_MP3AUDIOFORMAT=1`. Drag-and-drop accepts .wav .aif .aiff .mp3.
- Feel: grid ticks at 960 PPQ: 1/8 = 480, 1/16 = 240, 1/8T = 320, 1/16T = 160. Strength 0..1 moves the note-on toward its target. Swing 0..1 moves odd (off-beat) grid points of straight grids later by swing × grid / 3. Note length is kept. Keyswitches follow the moved note-on. CC/bend are not moved.
- Preview: mono reed-like voice (band-limited saw, level-following low-pass), −12 dB into the plugin output, keyswitch notes silent, ±2 st bend, 5.5 Hz vibrato on Vibrato notes.
- MusicXML 4.0 partwise, divisions = 4 per quarter (16th grid). Ties across barlines; rests fill gaps. Tenor: written = concert + 14 semitones, with `<transpose><diatonic>-8</diatonic><chromatic>-14</chromatic></transpose>`. Key signature from the Key/Snap root and mode (major/minor scales; otherwise the root as major). Flats for flat keys, sharps otherwise.

## Review Focus
1. **Stereo or 96 kHz imports and MP3s with odd lengths.** Expected: mono downmix, 44.1 kHz, exactly ≤ 30 s. Test in Task 1 (`storeTakeResamplesAndTruncates`), Task 2 (`importLongFileUsesFirst30s`).
2. **Old projects saved as float (v1/v2).** Expected: they still load. Test in Task 2 (`oldFloatStateStillLoads`).
3. **Feel at strength 0 or grid Off.** Expected: output identical to before. Test in Task 3 (`feelOffIsIdentity`).
4. **Notes that would cross the barline or the next note after quantising.** Expected: never negative length; note-on order kept. Test in Task 3 (`feelKeepsLengthAndOrder`).
5. **Preview pressed with no notes, or a new take arriving mid-preview.** Expected: silence / clean stop, no crash. Test in Task 4 (`previewEmptyIsSilent`) + processor test (`newTakeStopsPreview`).

### Task 1: storeTake (core)
`Take storeTake (const std::vector<float>& mono, double rate, double maxSeconds, HostPosition pos);` in `core/StoredTake.h/.cpp`.
- Tests "Store":
  - `storeTakeResamplesAndTruncates` (48 kHz 40 s → 44 100 × 30 samples, rate 44100)
  - `quantisedTo16Bit` (every value × 32767 is an integer ±1e-3)
  - `passThroughAt44k` (44.1 kHz input is not resampled, and a sine keeps its pitch)
  - `clipsOverRange` (|x| > 1 → ±1)

### Task 2: Processor recording/import/state v3 + drag-and-drop
- Capture max 30 s at the host rate. `handleAsyncUpdate` → `storeTake`.
- `loadAudioFile`: refuse > 300 s ("File is longer than 5 minutes"). Read the first 30 s, mixed to mono, then `storeTake`. Notice "Using the first 30 s of a m:ss file" when longer.
- State v3: `audio16` (int16 MemoryBlock) + `sampleRate`. Load `audio16`, else the old `audio` floats.
- Editor implements `FileDragAndDropTarget`.
- Processor tests:
  - `recordCapsAtThirtySeconds`
  - `recordedTakeIs44k16bit`
  - `importLongFileUsesFirst30s` (40 s WAV)
  - `importRejectsOverFiveMinutes` (301 s, 8 kHz)
  - `stateSizeFor30sTake` (< 3 MB)
  - `oldFloatStateStillLoads`
  - `importsMp3` (only if `ffmpeg` or `lame` can make a fixture at build time; otherwise ledger it as a manual check)

### Task 3: Feel (core + export + params)
- `double feelTick (double tick, int ppq, FeelGrid g, float strength, float swing);` in `core/midi/Feel.h`.
- `ExportOptions` gains `FeelGrid grid = FeelGrid::Off; float strength = 0, swing = 0;`.
- The performance MIDI writer applies feel to each note-on (the KS follows), and shifts the note-off by the same amount.
- Parameters `feelGrid`, `feelStrength` (0–100 %), `swing` (0–100 %).
- Tests "Feel":
  - `feelOffIsIdentity`
  - `fullStrengthSnaps` (1/16: 250 → 240)
  - `halfStrength` (250 → 245)
  - `swingMovesOffbeats` (1/8, swing 1: 480 → 640, 960 → 960)
  - `tripletGrid`
  - `feelKeepsLengthAndOrder` (MIDI writer)

### Task 4: PreviewSynth (core) + processor/editor
- `class PreviewSynth { void setSequence (juce::MidiMessageSequence secondsTimed, std::vector<int> keyswitchNotes, int vibratoKs); void start(); void stop(); bool isPlaying() const; void render (float* out, int n, double sr); };` in `core/preview/PreviewSynth.h/.cpp`.
- Processor: `startPreview()` / `stopPreview()` / `isPreviewing()`. The sequence comes from `makeClip()` converted to seconds, handed to the audio thread under a `juce::SpinLock` (try-lock on the audio side). A new take stops the preview.
- The editor gets a ▶ Preview / ■ Stop button.
- Tests "Preview":
  - `previewEmptyIsSilent`
  - `previewPitchMatchesNote` (A4 → `trackPitch` within 15 cents)
  - `keyswitchNotesAreSilent`
  - `bendRaisesPitch` (+8191 → about +200 cents)
  - `stopsAtEnd`
- Processor test: `newTakeStopsPreview`.

### Task 5: MusicXML lead sheet (core) + editor
- `struct TickNote { double on, off; int pitch; Articulation art; };`
- `std::vector<TickNote> clipNotes (const Performance&, const Take&, const ExportOptions&);` This is the same timing as the MIDI writer, which is refactored to use it.
- `juce::String toMusicXml (const std::vector<TickNote>& notes, const Take& take, const LeadSheetOptions& o);` with `struct LeadSheetOptions { bool tenorBb = false; int keyRoot = 0; bool minorKey = false; juce::String title = "Voice2Lead"; };`.
- Editor: a "Lead sheet..." button → a menu (Concert pitch / Tenor sax in B♭) → save `.musicxml`.
- Tests "MusicXml":
  - `quarterNoteAndRests`
  - `tieAcrossBarline`
  - `tenorTransposes` (concert C4 → written D5 + transpose element)
  - `articulationMarks`
  - `keySignatureFromSnap` (F major → fifths −1; B♭ spelled as B♭)
  - `isWellFormedXml` (`juce::XmlDocument::parse` non-null)
