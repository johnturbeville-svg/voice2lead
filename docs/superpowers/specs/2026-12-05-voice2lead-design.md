# Voice2Lead (VR.FX): design

Date: 2026-12-05. Owner: John. Status: draft for approval.
Source blueprint: *Voice to Instrument: VST3 product requirements and development blueprint* (December 2026). This document narrows that blueprint to what John actually wants built first. Where the two disagree, this document wins.

## 1. Intent

John produces music in FL Studio and is building his own DAW, PADLAB. He wants to sing, hum or scat a short melodic line and get back a **MIDI clip of a convincing tenor sax performance**: notes plus the articulation data that makes a sampled sax sound played, not typed in. He plays that clip through **Native Instruments Session Horns Pro** (Kontakt, which he owns) and bounces audio in the host.

The plugin is for John's own music. It is not a commercial product.

**Success test (John's words, condensed):** a 4-second voice recording becomes a realistic, convincing tenor sax performance, rendered at 24-bit / 192 kHz, with MIDI to match. The plugin's job is the MIDI. The host makes the 24/192 WAV by bouncing Session Horns Pro.

## 2. Goals, non-goals, anti-goals

**Goals (v1)**
- Record a monophonic voice line inside FL Studio, in sync with the song, or load a WAV/AIFF in the standalone app.
- Convert it offline into notes, articulation keyswitches, velocity, CC11 dynamics and small pitch bends, aimed at the Session Horns Pro **Solo Tenor Sax** patch.
- Let John check and fix the result: wrong notes, wrong articulations, split/merge, octave shift.
- Deliver the result as a standard MIDI file, by drag-and-drop onto an FL channel/playlist and by "Save .mid". The same file must work in PADLAB.
- Work at any host sample rate from 44.1 to 192 kHz.

**Non-goals (v1)** (blueprint items deliberately left out)
- Making sound inside the plugin, hosting Kontakt or any other plugin, internal WAV rendering.
- Sending live MIDI from the plugin to another FL channel (inter-plugin routing).
- ~~Style presets beyond Original~~: added 2026-12-08 at John's request: Original, Modern Jazz, 50s Jazz, Blues, Latin, Reggae. Each sets feel grid, strength, swing and snap in one click and leans the articulation choices (`stylePreset` / `leanFor` in `core/mapping/Mapper.cpp`). Added 2026-12-10: Delta Blues, Afro-Cuban, Salsa, Reggaeton, Funk and Big Band (horn idioms: rips, stabs, shout-chorus vibrato). Each style also fills in the Triggers panel.
- ~~Instruments beyond tenor sax~~: added 2026-12-08: the Session Horns Pro solo horns (Trumpet, Mute Trumpet, Flugelhorn, Tenor Trombone, Bass Trombone, Tuba), each with its own profile file, set from the in-plugin Keyswitches panel. Their ranges are textbook values until John confirms them from Kontakt. Trumpet 2 added 2026-12-10, completing Session Horns Pro's ten solo horns. An **Octave** menu (Auto by default) moves the sung line by whole octaves into the horn's comfortable register. Session Horns Pro has no soprano sax. John's focus (2026-12-10) is brass and saxophones; flute and guitars are not planned.
- SWAM support, Basic Pitch / ML transcription, Dubler, macOS, installers, signing, licensing work.
- Harmony, chords, real-time conversion.

**Anti-goals** (would make it a failure even if it "works")
- Robotic output: every note the same velocity, no articulation changes, quantized stiff. Preserving John's timing and phrasing is the point.
- Wrong notes John has to hunt for. Uncertain notes must be visibly flagged, not silently guessed.
- A clip that doesn't line up with the bar it was sung over.
- Keyswitch data that doesn't match John's Kontakt patch, so the wrong articulations fire.
- Over-built code. The Ponytail rules apply (section 6).

## 3. Constraints

- Windows 11 x64. FL Studio is the primary host. PADLAB will host VST3s later. Built by John in **Visual Studio 2026** with **JUCE + CMake**, like his other VR.FX plugins (GLITCHBOX, HALO SUBS, CONGA LINE).
- Formats: **VST3 and Standalone** from one JUCE project.
- Plugin type: **audio effect** with mono and stereo input. Audio passes through unchanged at unity gain with no added latency.
- Sound source: Session Horns Pro, Solo Tenor Sax .nki, in Kontakt / Kontakt Player. Known facts, which the builder must verify on John's install:
  - Articulation keyswitches sit in the lowest octave, labelled **C-1** in Kontakt. Kontakt's octave naming differs from FL's, so the profile stores raw MIDI note numbers.
  - Dynamics follow **CC11 (Expression)** when that option is selected in the patch's Control page.
  - The pitch wheel works in **Normal** mode (±2 semitones) or in Doits/Falls modes. v1 assumes **Normal mode, ±2 semitones**.
  - The library's articulations include Non Vibrato, Vibrato, Marcato Long/Medium, Staccato, Staccatissimo, Rips, Grace, Grace Vibrato, Growl, Growl Vibrato, FoPiCre, falls and shakes. Which of them the Solo patch exposes on keyswitches, and on which keys, must be read from John's Kontakt.
- Personal use only, so no third-party redistribution issues.

## 4. Approaches considered

1. **VST3 effect plugin that also builds as a standalone app (chosen).** Records in sync with the host. John checks the result in the plugin's editor, then drags the MIDI out or saves it. JUCE builds the standalone from the same code. It works in FL now and in PADLAB once PADLAB hosts VST3. *Chosen because* it covers both DAWs, keeps clips aligned to the song, and the standalone costs nothing extra.
2. **Standalone app only.** Slightly less code, but no tempo or position sync, so every clip is lined up by hand.
3. **Build it into PADLAB.** Tight integration, but FL can't use it, and it waits on PADLAB.

The blueprint's "render path" choice is settled: Session Horns Pro, played by the host. No SWAM in v1.

## 5. What John decided (as he decided it)

- It is for him and his own music creation.
- Success = 4-second voice take → realistic, convincing tenor sax, 24-bit/192 kHz, with matching MIDI.
- Sound source = Session Horns Pro (which he owns).
- Main outputs = **MIDI notes and articulation**, used in PADLAB or FL Studio.
- Approach 1.
- Use Ponytail (`DietrichGebert/ponytail`, MIT) to save time. It is a coding-assistant ruleset, not an audio plugin, so it governs how the code is written.

## 6. Design (Claude's calls, open to John's correction)

### 6.1 Workflow
1. Insert Voice2Lead on the vocal mixer insert in FL.
2. Press the big **Record** button and sing; press **Stop** when done (revised 2026-12-08: John found Arm-then-play-in-FL not obvious). Record works with FL's song stopped (the clip keeps the project tempo and starts on its own beat 1) or playing (the clip lines up with the bar Record was pressed in). Only Stop, or the 30 s cap, ends the take. No click or count-in (John's call). **Wait for Play** (the old Arm) still records one pass of the song, from FL's Play to Stop. In the standalone app, **Load** opens WAV/AIFF/MP3.
3. On stop, analysis runs on a worker thread and the editor shows the result.
4. John fixes anything flagged, then drags the **MIDI clip handle** onto the Session Horns channel or playlist, or clicks **Save .mid**.

### 6.2 Capture
- Mono capture (stereo is downmixed, or a channel is chosen in a menu) at the host sample rate. A preallocated buffer is filled on the audio thread and handed off lock-free. No disk I/O and no allocation on the audio thread.
- At capture start, store the host sample rate, the PPQ position, BPM and time signature (from `AudioPlayHead`). Without host position (e.g. the standalone), the clip starts at 0.
- Take length cap: **60 s**. Overflow stops capture with a visible message.
- **Live singing vs recorded vocal clips (Claude's call: support both).** If a recorded vocal clip is played back from FL's playlist, FL already lines it up with the playhead. If John sings live into the insert, his voice arrives late by the audio interface's input latency, which the plugin can't read from FL. So there's a **Capture offset (ms)** control (default 0, saved with the project) that shifts the take earlier, plus a whole-clip **nudge** in the editor. The FL test checks both cases.
- **Looping (Claude's call).** If the host playhead jumps backward while capturing (FL pattern loop), that ends the take. Each pass replaces the previous take. v1 keeps one take per plugin instance. Choosing among several takes is a later feature.
- Input meter plus written status messages: silence, clipping, no pitch found.

### 6.3 Analysis (offline)
- Downmix and resample to a fixed analysis rate (e.g. 16 kHz). Timing is still reported in original-rate samples.
- Pitch: a YIN-family estimator (pYIN-style voicing probability is preferred) on overlapping frames, giving f0 + confidence per frame.
- Onsets: spectral flux plus energy rise, used to split repeated same-pitch notes and to tell tongued attacks from slurs.
- Envelope: RMS per frame, normalised per take (robust percentiles, not the peak).
- Segmentation: confidence, onset evidence and hysteresis separate reattacks, slides and vibrato. Short voicing gaps are bridged when the surrounding frames support it. Unpitched consonants are ignored by default. A **Sensitivity** control re-runs segmentation only, without re-analysing.
- Each note: start/end (samples), MIDI pitch (median of stable frames), confidence, a cents-deviation curve, an envelope curve, vibrato rate/depth if present, attack type (tongued / slurred), and an articulation (6.4). Low-confidence notes are flagged.

### 6.4 Articulation mapping (instrument profile)
A **profile** is a small JSON file (Solo Tenor Sax shipped as the default) holding:
- concert-pitch playable range (tenor ≈ A♭2–E5) and comfortable range;
- keyswitch MIDI note number for each articulation the patch exposes;
- pitch-bend range (2 semitones);
- dynamics CC (11) and curve;
- keyswitch lead time (default 20 ms before the note-on) and minimum note length per articulation;
- **keyswitch behaviour**: latching (the usual Kontakt behaviour, and the default) or momentary. Latching sends a KS only when the articulation changes, and at the start of every phrase, so a clip dropped mid-song still starts on the right articulation. Momentary sends a KS before every note;
- **legato method**: note overlap (default), a CC (e.g. sustain CC64), or none. This must be confirmed with open item 1.

Mapping rules for v1 (each rule is a small, testable function):

| Voice gesture | Output |
|---|---|
| Held note, no vibrato | Non Vibrato KS |
| Held note, vibrato detected (≈4–7 Hz, depth over threshold) | Vibrato KS. The voice's own vibrato is **not** also sent as pitch bend (no double vibrato). |
| Very short, detached note | Staccato or Staccatissimo by length |
| Hard, loud onset on a medium/long note | Marcato Medium / Long |
| Scoop up into the note, larger than the bend range | Rips (or Grace for ~1 semitone scoops), if the patch has them |
| Scoop or fall within ±2 st | Pitch bend curve, reset to 0 before the next note |
| Drop-off at note end larger than the bend range | Fall articulation, if the patch exposes one. Otherwise flag it. |
| Slurred connection between notes | Slight note overlap (legato), no new KS if the articulation is unchanged |

- **Velocity** comes from attack energy relative to the take. **CC11** follows the envelope, thinned to a sensible density (e.g. one event per 10–20 ms, only when it changes), with an initial value sent before each phrase.
- Out-of-range notes are flagged with an **Octave ±** suggestion. Nothing is moved automatically unless John enables it.
- Timing is preserved by default. Optional **Quantize** has a grid and a strength (0–100%), off by default.

### 6.5 Editor
- **Compact view**: VR.FX logo bar, Arm/Record, Convert (re-run), status line, input meter, Sensitivity, MIDI drag handle, Save .mid, Expand.
- **Expanded view**: one shared timeline showing the waveform, the detected pitch contour, note blocks on a piano strip (labelled with articulation, low-confidence notes outlined), and a CC11 lane underneath.
- **Edits (v1)**: select, drag a note up/down a semitone, delete, split at the playhead, merge, change articulation (right-click menu), octave shift for the selection or the whole take, undo/redo, **Restore detected take**.
- **Audition**: play the original voice for a selection (loopable) inside the plugin. Hearing the sax happens in the host after dropping the clip in. No sax audition in v1.
- **Look**: the VR.FX house style: mirror chrome against satin finishes and shiny black glass, with the "tile bar" logo lockup (chrome bar, the man's head and shoulders on the left, large "VR.FX" with a real period on black glass on the right). John wants text easy to read: larger, bolder fonts and shaded panels behind text on busy backgrounds. Keyboard navigation and visible focus.

### 6.6 MIDI output
- Standard MIDI File, format 1, 960 PPQ, tempo + time signature from capture (default 120 BPM 4/4 if unknown).
- Track 1 holds everything on channel 1: notes, keyswitch notes (short, velocity 100, ending before the next KS), CC11, pitch bend.
- **Notes-only** export option: no keyswitches, CC or bend.
- Clip time zero = the capture start position, so dropping it at the bar where recording began lines it up. The drag uses a temp .mid file via JUCE's external drag-and-drop. FL accepts dropped .mid files.
- Prepend a pitch-bend reset and an initial CC11 value at time zero. End with a bend reset.

### 6.7 State
- Plugin state (versioned) holds parameters, the profile ID, the take's analysis, John's edits as reconstructable layers (analysis → edits), and the captured audio itself (float, mono, ≤60 s). Embedding the audio means FL projects reopen with the take intact and no separate media management (a Ponytail call: takes are short, so the simplest storage wins).

### 6.8a Snap to key (John, 2026-12-06)
- A **Key** menu (C..B) and a **Snap** menu: Off (default), Major, Minor, Major Pentatonic, Minor Pentatonic and Blues scales, plus chord tones for Major, Minor, 7, Maj7, m7, m7b5, dim, dim7, aug, sus2, sus4, 7sus4, 6, m6, add9, 9, Maj9, m9, 11 and 13.
- Each note moves to the nearest allowed pitch. An exact tie goes toward the side the voice was on. Only pitches change; timing, articulations, bends and dynamics stay as sung. Off restores the sung pitches.

### 6.8b Additions decided 2026-12-07 (John's choices; details are Claude's calls)
- **Recording:** up to **30 s mono**, stored in the project as **16-bit / 44.1 kHz** (about 2.6 MB at most). Captured at the host rate, converted when the take ends. This replaces the 60 s float storage of §6.2/§6.7.
- **Import:** WAV, AIFF and **MP3**, by Load... or drag-and-drop onto the plugin. Voice only. Files up to **5 minutes** are accepted; only the **first 30 s** is used and stored (16-bit / 44.1 kHz); longer files are refused with a message.
- **Keep your feel:** grid (Off, 1/8, 1/16, 1/8T, 1/16T), strength 0–100%, swing 0–100% (100% = full triplet shuffle). Applied to the clip, the preview and the lead sheet. The note view shows timing as sung.
- **Preview:** a built-in, simple reed-like voice plays the clip inside the plugin. It follows the notes, CC11, bend and vibrato, and ignores keyswitches.
- **Lead sheet:** MusicXML in concert pitch or for B♭ tenor (written a major 9th up). Key signature from Key/Snap. Marks staccato, staccatissimo, accents, scoops (rip/grace) and falls.
- **Round 2 (separate plan):** scat syllables → articulation (including a new Growl), beatbox → drums mode with an editable drum map, and comping across up to 8 kept takes.

### 6.8 Code shape
- Pure C++ core with no JUCE GUI dependency (`analysis/`, `mapping/`, `midi/`) so it is unit-testable and reusable in PADLAB. JUCE plugin wrapper + editor on top.
- CMake with JUCE pinned to one version (9.0.6, the current release as of 2026-12-06) via FetchContent or a submodule. Visual Studio 2026 generator on Windows. Claude also compiles the core and tests on Linux to catch errors before John builds.
- Ponytail's `AGENTS.md` is placed at the repo root. No dependencies beyond JUCE unless a measured need appears.

## 7. Testing and acceptance

- Unit tests (core): pitch estimate on synthetic sines and glides (±10 cents), onset detection on synthetic tongued vs slurred tones, each mapping rule, MIDI writer round-trip (parse back with JUCE `MidiFile`).
- A small corpus of John's own takes (hum, sing, scat; 4–10 s each) with his notes on what the right result is. Use it to tune thresholds.
- Host checks in FL Studio: 44.1/48/96/192 kHz, buffer sizes 64–1024, arm/record/stop, project save and reload, drag-and-drop into channel and playlist, alignment at the capture bar.
- `pluginval` on the VST3.
- **Acceptance**: John sings a 4-second phrase. The dropped clip plays through Session Horns Pro Solo Tenor with the right notes, articulations that fit his phrasing, and timing that lines up. After bouncing at 24/192, John judges it convincing.

### 7.1 How the work is split (Claude's call)
- Claude writes all code and builds and tests the C++ core on Linux, so every milestone that reaches John compiles and its tests pass.
- John builds the VST3/standalone in Visual Studio 2026 and tests in FL at each milestone: (1) capture + note detection + MIDI drag-out (notes only), (2) articulation mapping with the real profile, (3) editor edits, (4) look and polish. Each milestone is usable on its own.
- John records 5–10 tuning takes with milestone 1 itself (the plugin's own Record), saves them as WAVs, and shares them along with what he expected. Thresholds are tuned against those.

## 8. Left to the builder

- Exact YIN/pYIN variant, frame sizes, thresholds and the analysis rate.
- CC thinning density and smoothing.
- Internal data structures, file layout, test framework (Catch2 or JUCE UnitTest).
- Precise visual layout within the house style.
- Default keyswitch numbers in the shipped profile. The builder must confirm the real mapping with John before calling the profile done (see open item 1).

## 9. Open items to confirm with John

1. ~~The Solo Tenor patch's keyswitch layout, articulation list and latching~~: confirmed from John's screenshots on 2026-12-08 (see `SoloTenorSax.json` defaults in `core/mapping/Profile.cpp`: C-1 Non Vibrato, C#-1 Vibrato, D-1 FoPiCre 2Beat, D#-1 Grace, E-1 Grace Vibrato, F-1 Growl, F#-1 Staccato, G-1 Rips, G#-1 Marcato Medium; Kontakt C-1 = MIDI 12; latching). Still open: how legato is triggered (Control page).
2. That CC11 dynamics mode and Normal pitch-wheel mode are acceptable patch settings (saved as his default Kontakt preset).
