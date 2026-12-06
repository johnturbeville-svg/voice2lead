# Voice2Lead Milestone 2 Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Turn the notes-only clip into a performance. Each note gets a Session Horns Pro articulation keyswitch, a CC11 dynamics curve that follows the voice, and small pitch bends for scoops and falls. All of it is driven by an instrument profile that John can edit in a JSON file until the real keyswitch layout is confirmed from his Kontakt screenshots.

**Architecture:**
- New core modules: `analysis/Gestures` (per-note vibrato, scoop, fall, accent, slur), `mapping/Profile` (instrument profile + JSON), `mapping/Mapper` (articulation choice + CC11 and bend curves → `Performance`).
- `midi/MidiExport` gains a `Performance` overload that writes keyswitches, CC11 and pitch bend.
- The processor maps each analysis with the loaded profile. The editor shows an articulation tag on each note, a Notes-only toggle and a Profile button.

**Tech Stack:** as Milestone 1 (C++20, JUCE 9.0.6, `juce::UnitTest`, CTest).

**Spec:** `docs/superpowers/specs/2026-12-05-voice2lead-design.md` (§6.3 gesture data, §6.4 mapping and profile, §6.6 MIDI output)

## Global Constraints

- Everything in Milestone 1's Global Constraints still holds.
- Bend range **±2 semitones** (200 cents) in Normal pitch-wheel mode. Pitch-wheel values are in −8192..8191.
- Dynamics **CC11**, values in **20..127**, thinned to at most one event per **15 ms**, sent only on a change of ≥ 2.
- Keyswitch lead time **20 ms** before the note-on, KS velocity **100**, KS length = half the lead time. Latching by default: a KS is sent on each articulation change and at the start of every phrase (a phrase starts after a gap ≥ **300 ms**).
- Legato: notes joined by a slur overlap the next note by **10 ms** (profile `legato: "overlap"`). `"none"` disables it.
- The default profile is **Solo Tenor Sax**, playable concert range A♭2–E5 (MIDI 44–76). Keyswitches are provisional, MIDI **12–20** (Kontakt "C-1" octave) in the order NonVibrato, Vibrato, MarcatoLong, MarcatoMedium, Staccato, Staccatissimo, Rip, Grace, Fall, with `"confirmed": false`.
- The profile lives at `<userApplicationData>/VR.FX/Voice2Lead/SoloTenorSax.json`. The plugin writes the default there if it is missing. If the file is present but unreadable, the plugin uses the defaults and says so in the status line.
- The voice's own vibrato is sent as the Vibrato articulation, **never also as pitch bend**.

## Review Focus

1. **A note at the very start of the clip whose keyswitch would fall before tick 0.** Expected: the KS is clamped to tick 0 and still comes before the note. Test in Task 4 (`keyswitchAtClipStartClamped`).
2. **A profile with an articulation the patch lacks (keyswitch −1).** Expected: fall back to the nearest one that exists, ending at NonVibrato, never send note −1. Test in Task 2 (`fallsBackWhenUnavailable`).
3. **A hand-edited profile JSON with missing fields or typos.** Expected: missing fields keep their defaults, a broken file falls back to the defaults, and the status line says so. Tests in Task 1 (`partialJsonKeepsDefaults`, `brokenJsonRejected`).
4. **Bend curve overshoot on wild scoops (> 2 semitones).** Expected: no bend outside ±8191. A big scoop becomes a Rip, not a clipped bend. Test in Task 3 (`bendNeverExceedsRange`).
5. **Pitch bend left non-zero at a note boundary**, which would make the next note sound out of tune. Expected: bend is reset to 0 before every note-on and at clip end. Test in Task 4 (`bendResetBeforeEachNote`).

---

### Task 1: Types and instrument profile

**Files:** Modify `core/V2LTypes.h`. Create `core/mapping/Profile.h/.cpp`, `tests/ProfileTest.cpp`.

**Interfaces (produces):**
```cpp
// V2LTypes.h
enum class Articulation { NonVibrato, Vibrato, MarcatoLong, MarcatoMedium, Staccato, Staccatissimo, Rip, Grace, Fall, Count };
const char* articulationName (Articulation);   // "NonVibrato", ... (JSON keys)
const char* articulationTag (Articulation);    // short UI tag: "", "vib", "marc", "marc", "stac", "stacc", "rip", "grace", "fall"
struct CurvePoint { int64_t sample; int value; };
// Note gains: Articulation articulation = Articulation::NonVibrato;  (last member)

// mapping/Profile.h
struct InstrumentProfile {
  juce::String name = "Solo Tenor Sax"; bool confirmed = false;
  int lowNote = 44, highNote = 76, bendRangeSemitones = 2, dynamicsCC = 11, keyswitchLeadMs = 20;
  bool latching = true; bool legatoOverlap = true;
  std::array<int, (size_t) Articulation::Count> keyswitch;  // -1 = not available
};
InstrumentProfile soloTenorDefault();
juce::String profileToJson (const InstrumentProfile&);
bool profileFromJson (const juce::String& json, InstrumentProfile& out); // false = not valid JSON object; missing fields keep out's values
```

- [ ] **Step 1: Failing tests** (UnitTest "Profile"):
  - `defaultsAreProvisional`: `confirmed == false`, keyswitch[NonVibrato] = 12 … keyswitch[Fall] = 20, range 44–76.
  - `jsonRoundTrip`: change confirmed, two keyswitches and latching → toJson → fromJson into the defaults → equal.
  - `partialJsonKeepsDefaults`: `{"confirmed": true, "keyswitches": {"Vibrato": 30}}` changes only those two.
  - `brokenJsonRejected`: `"{not json"` returns false and leaves `out` unchanged.
  - `unavailableArticulation`: `"Rip": -1` loads as −1.
- [ ] **Step 2:** Run the tests. Expected: FAIL.
- [ ] **Step 3:** Implement with `juce::JSON::parse` / `juce::JSON::toString`. The JSON shape is `{name, confirmed, lowNote, highNote, bendRangeSemitones, dynamicsCC, keyswitchLeadMs, keyswitchMode: "latching"|"momentary", legato: "overlap"|"none", keyswitches: {<articulationName>: int}}`, plus a `"_help"` string explaining that MIDI note 12 = Kontakt C-1.
- [ ] **Step 4:** Run the tests. Expected: PASS. Commit `feat(core): instrument profile with editable JSON`.

### Task 2: Gesture analysis and articulation choice

**Files:** Create `core/analysis/Gestures.h/.cpp`, `core/mapping/Mapper.h/.cpp` (articulation part), `tests/GestureTest.cpp`, `tests/MappingTest.cpp`.

**Interfaces (produces):**
```cpp
struct Gesture { float scoopCents = 0, fallCents = 0; bool vibrato = false; float vibratoRateHz = 0, vibratoDepthCents = 0; bool accent = false, slurredIn = false; };
std::vector<Gesture> analyzeGestures (const std::vector<Note>& notes, const std::vector<PitchFrame>& frames, double originalRate);
Articulation chooseArticulation (const Note& n, const Gesture& g, double lengthSec, double gapAfterSec, const InstrumentProfile& p);
Articulation availableOrFallback (Articulation a, const InstrumentProfile& p);
```
- Deviation in cents per voiced frame = 100 × (midiFloat − note.midiPitch).
- Vibrato: on the detrended deviation (minus a 150 ms moving average), count zero crossings over a note ≥ 250 ms. Rate = crossings / 2 / duration, accepted in 4–7.5 Hz. Depth = (p90 − p10) / 2 ≥ 20 cents.
- Scoop = median deviation of the first 40 ms when it is < −40 cents and the pitch rises to within 30 cents of the target within the first 150 ms. Otherwise 0.
- Fall = median deviation of the last 40 ms when it is < −80 cents and the drop happens within the last 200 ms. Otherwise 0.
- Accent = max rmsDb in the first 40 ms ≥ the note's median rmsDb + 6 dB.
- slurredIn = the previous note ends ≤ 30 ms before this one starts and there is no onset (rmsDb rise ≥ 6 dB) within ±20 ms of the start.
- Choice order:
  1. length < 0.08 s and gapAfter ≥ 0.03 → Staccatissimo; length < 0.15 s and gapAfter ≥ 0.03 → Staccato.
  2. scoop < −200 → Rip; −150 ≤ scoop ≤ −80 → Grace.
  3. Vibrato → Vibrato.
  4. Accent and length ≥ 0.6 → MarcatoLong; accent and length ≥ 0.25 → MarcatoMedium.
  5. Fall < −200 → Fall.
  6. Otherwise NonVibrato.
  
  Then `availableOrFallback`: Staccatissimo→Staccato→NonVibrato, MarcatoLong↔MarcatoMedium→NonVibrato, Rip→Grace→NonVibrato, Grace→NonVibrato, Fall→NonVibrato, Vibrato→NonVibrato.

- [ ] **Step 1: Failing tests.**
  - "Gestures" (signals at 48 kHz through `analyzeTake` then `analyzeGestures`):
    - `vibratoDetected` (5.5 Hz ±40 cents, 1 s): vibrato, rate 4.5–6.5, depth 25–60.
    - `plainToneNoVibrato`
    - `scoopDetected` (glide from −150 cents over 100 ms then hold 500 ms): scoop in [−190, −100].
    - `fallDetected` (hold 500 ms then glide down 300 cents over 150 ms): fall ≤ −200.
    - `accentDetected` (first 40 ms at +10 dB): accent; steady: not.
    - `slurVsTongued`: C4→D4 back to back → note 2 slurredIn. With a 60 ms gap → not.
  - "Mapping" (`chooseArticulation` on hand-built Note/Gesture):
    - `shortNotes` (0.07 s → Staccatissimo, 0.12 s → Staccato, 0.12 s with gapAfter 0 → NonVibrato)
    - `vibratoNote`
    - `marcatoByLength` (0.4 → MarcatoMedium, 0.8 → MarcatoLong)
    - `ripAndGrace` (−300 → Rip, −100 → Grace, −60 → NonVibrato)
    - `fallNote`
    - `fallsBackWhenUnavailable` (Rip = −1 → Grace; Rip and Grace = −1 → NonVibrato; Staccatissimo = −1 → Staccato)
- [ ] **Step 2:** Run the tests. Expected: FAIL.
- [ ] **Step 3:** Implement as specified above.
- [ ] **Step 4:** Run the tests. Expected: PASS. Commit `feat(core): voice gesture analysis and articulation choice`.

### Task 3: Dynamics and bend curves, `mapPerformance`

**Files:** Modify `core/mapping/Mapper.h/.cpp`. Create `tests/CurveTest.cpp`.

**Interfaces (produces):**
```cpp
struct Performance { std::vector<Note> notes; std::vector<Gesture> gestures; std::vector<CurvePoint> dynamics, bend; };
std::vector<CurvePoint> dynamicsCurve (const std::vector<PitchFrame>& frames, double originalRate);
std::vector<CurvePoint> bendCurve (const std::vector<Note>& notes, const std::vector<Gesture>& g, const std::vector<PitchFrame>& frames, double originalRate, const InstrumentProfile& p);
Performance mapPerformance (const std::vector<Note>& notes, const std::vector<PitchFrame>& frames, const Take& take, const InstrumentProfile& p);
```
- **Dynamics:** rmsDb mapped from [p95 − 36 dB, p95] to [20, 127], smoothed over 30 ms, thinned (≥ 15 ms apart, change ≥ 2). Silent stretches hold the last value.
- **Bend:** only inside a note's first 150 ms when |scoop| ≤ 200 and the articulation isn't Rip/Grace, and its last 200 ms when |fall| ≤ 200 and the articulation isn't Fall. The value is round(dev / (100 × range) × 8191), clamped. Each bend region ends with a point at 0 at the region end. Vibrato notes get no bend.
- **mapPerformance:** gestures → articulations (lengthSec, gapAfterSec from the neighbours; the last note's gapAfter = ∞) → curves.

- [ ] **Step 1: Failing tests** (UnitTest "Curves"):
  - `dynamicsInRangeAndThinned`
  - `dynamicsFollowLoudness` (loud then quiet note → the mean value of the first > the second)
  - `scoopMakesNegativeBendThenZero` (first bend value < −3000, last = 0)
  - `vibratoNoteHasNoBend`
  - `bendNeverExceedsRange` (a −400 cent scoop → that note is a Rip, and every bend is within ±8191)
  - `mapPerformanceAssignsArticulations` (vibrato tone → its note is Vibrato)
- [ ] **Step 2:** Run the tests. Expected: FAIL.
- [ ] **Step 3:** Implement.
- [ ] **Step 4:** Run the tests. Expected: PASS. Commit `feat(core): CC11 dynamics, pitch bend and mapPerformance`.

### Task 4: MIDI with keyswitches, CC11 and bend

**Files:** Modify `core/midi/MidiExport.h/.cpp`, `tests/MidiTest.cpp`.

**Interfaces (produces):** `juce::MidiFile buildMidi (const Performance& perf, const Take& take, const InstrumentProfile& p, const ExportOptions& o = {});` With `o.notesOnly`, it is identical to the notes-only overload. The existing `buildMidi(notes, take, o)` stays.

- [ ] **Step 1: Failing tests** (append to "Midi"):
  - `keyswitchBeforeNote`: Vibrato note at 1.0 s, 120 BPM → note-on 12 (KS) at tick 1920−38 (20 ms = 38.4 ticks, rounded), KS off before the note-on, note-on at 1920.
  - `latchingSendsOncePerPhrase`: three NonVibrato notes with 50 ms gaps → 1 KS. Add a 400 ms gap before the 3rd → 2 KS.
  - `momentaryEveryNote`: latching = false → 3 KS.
  - `keyswitchAtClipStartClamped`: note at 0 s → KS at tick 0, ordered before the note-on.
  - `dynamicsWrittenAsCC11`: CC11 events present on channel 1, and the first event is at tick ≤ the first note-on.
  - `bendResetBeforeEachNote`: the last pitch-bend event before every note-on has value 8192 (centre), and the file ends with a centre bend.
  - `slurOverlap`: slurredIn second note → first note-off tick = second note-on tick + 19 (10 ms).
  - `notesOnlyStillPlain`: `o.notesOnly` → no KS, CC or bend.
- [ ] **Step 2:** Run the tests. Expected: FAIL.
- [ ] **Step 3:** Implement. KS notes come from the profile and go on the same channel. Write the initial CC11 and centre bend at tick 0 (before any KS). Insert events in order KS → bend reset → note-on, so the stable sort keeps them in that order at equal ticks.
- [ ] **Step 4:** Run the tests. Expected: PASS. Commit `feat(core): keyswitches, CC11 and pitch bend in the MIDI clip`.

### Task 5: Plugin wiring: profile file, performance, Notes-only, articulation tags

**Files:** Modify `plugin/PluginProcessor.h/.cpp`, `plugin/PluginEditor.h/.cpp`, `plugin/NoteStrip.h/.cpp`, `tests/ProcessorTest.cpp`, `docs/testing/milestone1-fl-checklist.md` → add `docs/testing/milestone2-checklist.md`.

**Interfaces (produces):**
- Processor: `const v2l::Performance& getPerformance() const; const v2l::InstrumentProfile& getProfile() const; juce::File getProfileFile() const; juce::MidiFile makeClip() const;` (uses the `notesOnly` parameter).
- New parameter `notesOnly` (bool, default false).
- The worker runs `mapPerformance` after `analyzeTake`. The profile is loaded in the constructor from `getProfileFile()`, written with the defaults if missing. If it is unreadable, a notice says "Profile file unreadable: using defaults". If `!confirmed`, the idle status ends with "(keyswitches not confirmed yet)".
- The editor drag handle and Save use `makeClip()`. It gets a "Notes only" toggle and a "Profile..." button (`getProfileFile().revealToUser()`).
- NoteStrip draws `articulationTag` on each bar.

- [ ] **Step 1: Failing processor tests:**
  - `clipCarriesKeyswitches`: record a 1 s tone; `makeClip()` contains a note-on with pitch 12 (NonVibrato KS) before the main note.
  - `notesOnlyParameterStripsExtras`: with notesOnly = 1, `makeClip()` has no CC or KS.
  - `profileWrittenWhenMissing`: after construction, `getProfileFile().existsAsFile()`.
- [ ] **Step 2:** Run the tests. Expected: FAIL.
- [ ] **Step 3:** Implement.
- [ ] **Step 4:** Run both suites, then build the VST3 + Standalone with no warnings in our sources. Commit `feat(plugin): articulations, dynamics and bends in the dragged clip`.

### Task 6: Snap to key (added at John's request, 2026-12-06)

**Files:** Modify `core/V2LTypes.h` (Note gains `float centsOff = 0;` = sung median minus midiPitch, in cents, set by `segmentNotes`), `core/analysis/Segment.cpp`. Create `core/mapping/Snap.h/.cpp`, `tests/SnapTest.cpp`. Modify the processor (params `snapRoot` choice C..B, `snapType` choice), the editor (two combo boxes) and the M2 checklist.

**Interfaces (produces):**
```cpp
enum class SnapType { Off, Major, Minor, MajorPentatonic, MinorPentatonic, Blues,
                      ChordMajor, ChordMinor, Chord7, ChordMaj7, ChordM7, ChordM7b5, ChordDim, ChordDim7, ChordAug,
                      ChordSus2, ChordSus4, Chord7Sus4, Chord6, ChordM6, ChordAdd9, Chord9, ChordMaj9, ChordM9, Chord11, Chord13, Count };
const char* snapTypeName (SnapType);              // UI text: "Off", "Major", ..., "m7b5", "13"
std::vector<int> snapIntervals (SnapType);         // semitones above the root, e.g. Major {0,2,4,5,7,9,11}; 9 → {0,2,4,7,10}
int snapPitch (float sungMidi, int root, SnapType); // nearest allowed pitch; exact tie → toward the sung side (up if sungMidi > midpoint), else up
void snapNotes (std::vector<Note>& notes, int root, SnapType); // midiPitch only; Off = unchanged
```
- Pitch classes, root 0 = C:
  - Scales:
    - Minor = natural minor {0,2,3,5,7,8,10}
    - MajorPentatonic {0,2,4,7,9}
    - MinorPentatonic {0,3,5,7,10}
    - Blues {0,3,5,6,7,10}
  - Chords:
    - maj {0,4,7}, min {0,3,7}
    - 7 {0,4,7,10}, maj7 {0,4,7,11}, m7 {0,3,7,10}, m7b5 {0,3,6,10}
    - dim {0,3,6}, dim7 {0,3,6,9}, aug {0,4,8}
    - sus2 {0,2,7}, sus4 {0,5,7}, 7sus4 {0,5,7,10}
    - 6 {0,4,7,9}, m6 {0,3,7,9}
    - add9 {0,2,4,7}, 9 {0,2,4,7,10}, maj9 {0,2,4,7,11}, m9 {0,2,3,7,10}
    - 11 {0,2,4,5,7,10}, 13 {0,2,4,7,9,10}
- Snapping happens **after** `mapPerformance` (gestures and bends are relative to the sung pitch, so they stay valid).

- [ ] **Step 1: Failing tests** (UnitTest "Snap"):
  - `offLeavesNotes`
  - `majorScale` (C major: C#4+0.3 → D4 (62); C#4−0.3 → C4 (60); F#4 → G4 on an exact tie sung sharp)
  - `minorPentatonicInA` (root A: E4 stays 64, F4 → E4 or G4 by side)
  - `chordArpeggio` (C maj7: 62 → 60 or 64 by side, 69 → 71 if sung sharp)
  - `everyTypeHasRootAndSortedIntervals`
  - `centsOffRecorded` (a sine at 50 cents sharp of A4 → note 69 with centsOff ≈ +50 ±10, or 70 with ≈ −50)
- [ ] **Step 2:** Run the tests. Expected: FAIL. **Step 3:** Implement. **Step 4:** Run the tests. Expected: PASS. Commit `feat: snap to key (scales and chord tones)`.
- [ ] **Step 5:** Processor/editor wiring with processor test `snapAppliesToClip` (sing 61.4 → C major snap gives a clip note 62; Off gives 61). Changing either menu re-runs analysis. Commit.
