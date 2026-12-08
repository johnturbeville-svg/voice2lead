# Voice2Lead Milestone 4b (Round 2) Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Scat syllables choose the articulation, and a gritty "rrr" gives a new **Growl**. A **Lead/Drums** mode turns beatboxing into kick/snare/hi-hat MIDI, using an editable drum map. **Keep takes** stores up to 8 passes, and a right-click can swap any phrase for the same phrase from another take.

**Spec:** `docs/superpowers/specs/2026-12-05-voice2lead-design.md` §6.8b (Round 2)

## Global Constraints
- `PitchFrame` gains `float zcr` (zero-crossings per sample over the 20 ms level window). `AnalysisResult` gains `std::vector<float> envelope` (RMS every 2 ms, linear).
- Onset kinds come from the 50 ms before a note's first voiced frame:
  - **Hard** ("t/k"): a loud unvoiced burst with zcr ≥ 0.25 → `accent`.
  - **Vowel** ("oo/ah"): no burst, and a level rise < 12 dB over the first 30 ms → `slurredIn` if the previous note ended ≤ 150 ms before.
  - **Soft** ("d/b"): everything else; no change.
- **Growl:** the amplitude envelope inside the note (first and last 50 ms skipped) carries a 15–60 Hz modulation, measured as the detrended (30 ms) envelope's std/mean ≥ 0.2 with a crossing rate in that band. It maps to `Articulation::Growl`, a new enum value placed **last** (so saved indices stay valid). Its default keyswitch is 21 and its tag "growl". Priority: after short notes and rip/grace, before vibrato.
- **Drum map** (`<appdata>/VR.FX/Voice2Lead/DrumMap.json`): `{"kick":36,"snare":38,"hihat":42}`, General MIDI by default; non-numbers are ignored with a warning.
- **Drums mode** (parameter `mode`: Lead/Drums): onsets give hits, each classified from its first 40 ms at 16 kHz:
  - **Kick:** low-band (< 200 Hz) energy ratio ≥ 0.5 and zcr < 0.1.
  - **Hi-hat:** zcr ≥ 0.3 and low ratio < 0.15.
  - **Snare:** everything else.
  
  Notes are 60 ms long (shorter if the next hit comes sooner), with velocity from the hit's level. The clip is notes-only (Feel applies). The preview plays simple drum voices. Lead sheet, Snap and Key are disabled in Drums mode.
- **Keep takes** (parameter `keepTakes`): each new take is added to a list (max **8**, oldest dropped); the newest is the current take.
  - Each take keeps its own detected notes.
  - Takes are aligned by song position: offset = (ppqAtStart_k − ppqAtStart_current) × 60 / bpm seconds, or 0 without host position.
  - A **phrase** is a run of the current notes with gaps < 300 ms between them.
  - "Use take N" replaces the current notes inside the phrase's span (±50 ms) with take N's aligned notes there. It is one undoable edit.
  - All takes are saved in the state (16-bit).

## Review Focus
1. **A vowel-started note right after a hard-tongued one.** Expected: only the vowel note is slurred. Test: `vowelAfterHardIsSlurOnlyThere`.
2. **Vibrato (frequency wobble) must not read as growl** (amplitude wobble). Test: `vibratoIsNotGrowl`.
3. **Drums mode on a sung melody (no percussion).** Expected: hits still come out (one per onset), with no crash. Test: `melodyInDrumsModeGivesHits`.
4. **Comping when the other take has no notes in that phrase.** Expected: the phrase becomes empty (undoable), and nothing else changes. Test: `compWithEmptyPhrase`.
5. **A 9th kept take, and saving or reloading 8 takes.** Expected: the oldest is dropped; all 8 load back with their notes. Tests: `keepsAtMostEightTakes`, `takesSurviveSaveAndReload`.

### Task 1: zcr + envelope, onset kinds and growl (core)
- Files: `core/V2LTypes.h` (zcr, Articulation::Growl), `core/analysis/Pitch.cpp`, `core/Analyzer.*` (envelope), `core/analysis/Gestures.*` (`enum class Onset { Soft, Hard, Vowel }`, `Gesture::onset`, `Gesture::growl`, and an `analyzeGestures (..., const std::vector<float>& envelope = {})` overload), `core/mapping/Mapper.*` (`mapPerformance (..., envelope)`, the growl rule, hard → accent, vowel slur), tests `tests/SyllableTest.cpp`.
- Tests:
  - `hardConsonantDetected` (15 ms white-noise burst then a tone → Hard, accent)
  - `vowelStartDetected` (tone with a 60 ms fade-in → Vowel)
  - `softConsonantDetected` (10 ms low-passed noise then a tone → Soft)
  - `vowelAfterHardIsSlurOnlyThere`
  - `growlDetected` (tone with 30 Hz AM, depth 0.6 → growl → Growl articulation)
  - `vibratoIsNotGrowl`
  - `plainToneNoGrowl`
  - `growlHasKeyswitch` (default 21, tag "growl", JSON key "Growl")

### Task 2: Drum detection and drum map (core)
- Files: `core/drums/Drums.h/.cpp` (`enum class DrumKind { Kick, Snare, HiHat }`, `struct DrumHit { int64_t sample; DrumKind kind; int velocity; }`, `std::vector<DrumHit> detectDrums (const Take&, const AnalysisResult&)`, `struct DrumMap { int kick = 36, snare = 38, hihat = 42; }`, `drumMapToJson`, `drumMapFromJson (json, out, warnings*)`, `Notes drumNotes (hits, map, rate)`), tests `tests/DrumTest.cpp`.
- Tests:
  - `kickSnareHatClassified` (a 60 Hz decaying sine thump; a noise burst with a 200 Hz body; a high-passed noise tick)
  - `velocityFollowsLevel`
  - `melodyInDrumsModeGivesHits`
  - `drumNotesShortAndMapped`
  - `drumMapJson` (round trip, partial, broken)

### Task 3: Plugin wiring — growl/syllables, Drums mode, drum preview voice
- Processor:
  - the `mode` parameter (re-analysis on change)
  - the drum map loaded and written like the profile
  - in Drums mode the worker builds drum notes (no mapping or snap)
  - `makeClip` is notes-only in Drums mode
  - `makeLeadSheet` is disabled in Drums mode
- `PreviewSynth::setDrumNotes (kick, snare, hihat)` gives simple drum voices (sine-sweep kick, noise snare, high-passed noise hat).
- Editor: a Lead/Drums selector. Key/Snap/Lead sheet are disabled in Drums mode.
- NoteStrip labels drum notes Kick/Snare/Hat.
- Tests:
  - processor: `drumsModeClipIsDrumNotes`, `modeSwitchReanalyses`, `growlNoteGetsGrowlKeyswitch`
  - core: `previewPlaysDrumHits` (audible, not pitched)

### Task 4: Comping (core + processor + menu)
- Core `Notes compPhrase (const Notes& current, int noteIndex, const Notes& other, int64_t otherOffset, int64_t marginSamples, int64_t phraseGapSamples)`.
- Processor:
  - `keepTakes` parameter
  - a takes list (max 8) of `{ Take, Notes detected }`
  - `int getNumTakes() const`
  - `void useTakeForPhrase (int noteIndex, int takeIndex)` (applyEdit)
  - state saves every take (audio16 + position) and reloads them, re-analysing each in the background
- NoteStrip menu: "Use take ▸ 1..N" (when N > 1).
- Editor: a Keep takes toggle; the status line shows "take k of N".
- Tests:
  - core: `compSwapsOnlyThatPhrase`, `compAlignsByOffset`, `compWithEmptyPhrase`
  - processor: `keepsTakesWhenOn`, `keepsAtMostEightTakes`, `useTakeForPhraseIsUndoable`, `takesSurviveSaveAndReload`, `offReplacesAsBefore`

### Task 5: Round 2 checklist + docs
