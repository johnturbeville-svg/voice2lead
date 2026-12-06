# Voice2Lead Milestone 3 Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Let John fix the detected performance without re-singing: select notes, drag them up or down, delete, split, merge, change articulation, shift octaves, Undo/Redo, and Restore detected take. Edits survive saving the FL project.

**Architecture:**
- Pure edit functions over `std::vector<Note>` (`core/edit/NoteEdits`), plus a capped `NoteHistory` (undo stack of note lists).
- The processor owns the history. Every edit, and every re-analysis of the same take (Sensitivity, Key, Snap), is one undoable step.
- `NoteStrip` becomes interactive. The editor gains Undo / Redo / Restore buttons.
- `slurredIn` moves onto `Note`, so the clip writer no longer depends on a gestures vector that edits would misalign.

**Tech Stack:** as before (C++20, JUCE 9.0.6, `juce::UnitTest`, CTest).

**Spec:** `docs/superpowers/specs/2026-12-05-voice2lead-design.md` §6.5 (Edits v1, Restore detected take), §6.7 (state: edits as layers on top of the analysis)

## Global Constraints

- Everything in the M1/M2 constraints still holds.
- Undo history is capped at **100** steps. A new take clears it. A re-analysis of the same take is an undoable step.
- Pitches stay within **0..127**. After every edit, notes are sorted by start and renumbered (`id` = index).
- A split needs both halves ≥ **30 ms**. A merge only applies to **2+ selected notes** and spans from the earliest start to the latest end, keeping the pitch of the longest selected note and the articulation of the first.
- Edited notes are saved in the plugin state (version 2) and restored on load on top of the re-analysis. Undo then goes back to what was detected.
- Mouse: click selects, Shift/Ctrl-click adds to the selection, drag up/down moves the selection by semitones (one undo step per drag). Right-click opens a menu: Articulation ▸, Split here, Merge selected, Octave up, Octave down, Delete. Keys: Delete/Backspace, Ctrl+Z, Ctrl+Y / Ctrl+Shift+Z, Up/Down (semitone), Shift+Up/Down (octave). Buttons are provided too, because FL can swallow plugin key presses.

## Review Focus

1. **Editing while an analysis is running** (Sensitivity was just moved). Expected: the edit applies to the notes on screen, and the arriving re-analysis becomes a new undo step, so the edit is never lost. Test in Task 3 (`editDuringAnalysisIsUndoable`).
2. **Dragging notes above 127 or below 0.** Expected: clamped, never wrapped or dropped. Test in Task 1 (`transposeClamps`).
3. **Splitting very short notes or at their edges.** Expected: no zero-length or sub-30 ms notes; the split is refused and the notes are unchanged. Test in Task 1 (`splitRefusesTinyHalves`).
4. **Reloading a project saved with edits, then changing Sensitivity.** Expected: the edits load, and the re-analysis is undoable back to them. Test in Task 3 (`editsSurviveSaveAndReload`).
5. **Selection pointing at notes that no longer exist** after an undo or re-analysis. Expected: the selection is cleared and nothing crashes. This is UI-only; the guard is in `NoteStrip::setNotes`, which drops indices ≥ size.

---

### Task 1: Edit operations and history (core)

**Files:** Modify `core/V2LTypes.h` (Note gains `bool slurredIn = false;` as the last member). Create `core/edit/NoteEdits.h/.cpp`, `core/edit/NoteHistory.h` (header-only), `tests/EditTest.cpp`.

**Interfaces (produces):**
```cpp
namespace v2l {
using Notes = std::vector<Note>;
using Selection = std::vector<int>; // note indices
Notes transpose (Notes n, const Selection& s, int semitones);
Notes removeNotes (Notes n, const Selection& s);
Notes splitAt (Notes n, int index, int64_t sample, int64_t minSamples); // unchanged if either half < minSamples
Notes mergeNotes (Notes n, const Selection& s);                          // unchanged if fewer than 2 selected
Notes setArticulation (Notes n, const Selection& s, Articulation a);
class NoteHistory {
public:
  void reset (Notes n); void push (Notes n);
  bool undo(); bool redo(); bool canUndo() const; bool canRedo() const;
  const Notes& current() const; const Notes& first() const; // first = after the last reset
  static constexpr size_t cap = 100;
};
}
```
All operations sort by `startSample` and renumber ids. Out-of-range indices are ignored. The second half of a split is `slurredIn = true`.

- [ ] **Step 1: Failing tests** (UnitTest "Edit"):
  - `transposeSelected`
  - `transposeClamps` (126 +5 → 127; 2 −5 → 0)
  - `removeAndRenumber`
  - `splitInMiddle` (both halves keep pitch and articulation; the second is slurredIn; total span unchanged)
  - `splitRefusesTinyHalves`
  - `mergeSpansAndKeepsLongestPitch`
  - `mergeNeedsTwo`
  - `setArticulationOnSelection`
  - `ignoresBadIndices`
  - `historyUndoRedo` (reset A, push B, push C → undo B, undo A, undo fails, redo B; a push after undo drops the redo branch)
  - `historyCapped` (105 pushes → 100 undos max, `first()` still the reset list)
- [ ] **Step 2:** Run the tests. Expected: FAIL. **Step 3:** Implement. **Step 4:** Run the tests. Expected: PASS. Commit `feat(core): note edit operations and undo history`.

### Task 2: slurredIn on the note

**Files:** Modify `core/mapping/Mapper.cpp` (`mapPerformance` copies `gestures[i].slurredIn` into `notes[i].slurredIn`), `core/midi/MidiExport.cpp` (overlap reads `perf.notes[i + 1].slurredIn`), `tests/MidiTest.cpp` (the slur tests set the note flag).

- [ ] **Step 1:** Change `slurOverlap` and `samePitchSlurNoOverlap` to set `p.notes[1].slurredIn = true`, leaving gestures default. Add `mapPerformanceCopiesSlur` to "Curves" (two back-to-back notes → `notes[1].slurredIn`).
- [ ] **Step 2:** Run the tests. Expected: FAIL. **Step 3:** Implement. **Step 4:** Run the tests. Expected: PASS. Commit `refactor: legato flag lives on the note`.

### Task 3: Processor history, edits, saved edits

**Files:** Modify `plugin/PluginProcessor.h/.cpp`, `tests/ProcessorTest.cpp`.

**Interfaces (produces) on `Voice2LeadProcessor` (message thread):**
`void applyEdit (v2l::Notes edited); bool undo(); bool redo(); bool canUndo() const; bool canRedo() const; void restoreDetected();`

- `performance.notes` always equals `history.current()`.
- `applyResult` calls `history.reset` for a new take and `history.push` for a re-analysis of the same take.
- `startAnalysis (Take, bool newTake)` tells the two apart.
- State v2 adds a `notes` child (one `note` child per note: start, end, pitch, vel, art, slur, low). On load, the saved notes are pushed on top of the first analysis result.

- [ ] **Step 1: Failing tests** (UnitTest "Edits", category v2l-plugin):
  - `editThenUndo`
  - `reanalysisIsUndoable` (edit → change Sensitivity → settle → undo gives the edited notes)
  - `editDuringAnalysisIsUndoable`
  - `newTakeClearsHistory`
  - `restoreDetected`
  - `editsSurviveSaveAndReload` (record, transpose +2, getState → a new processor `setStateInformation` → settle → same pitches; undo → the detected pitches)
  - `clipUsesEditedNotes`
- [ ] **Step 2:** Run the tests. Expected: FAIL. **Step 3:** Implement. **Step 4:** Run the tests. Expected: PASS. Commit `feat(plugin): undoable edits saved with the project`.

### Task 4: Interactive note view and editor buttons

**Files:** Modify `plugin/NoteStrip.h/.cpp`, `plugin/PluginEditor.h/.cpp`, `docs/testing/` (add `milestone3-checklist.md`).

**Interfaces (produces):** `NoteStrip::onEdit` (`std::function<void (v2l::Notes)>`), `NoteStrip::setNotes (const v2l::Take&, const v2l::Notes&)`, which keeps the selection only if it is still valid.

- [ ] **Step 1:** Implement the mouse, menu and key behaviour from the Global Constraints, calling the Task 1 operations and then `onEdit`. While dragging, show a preview offset and commit one transpose on mouse-up. Selected notes are drawn with a chrome outline.
- [ ] **Step 2:** Editor: Undo / Redo / Restore buttons (enabled from `canUndo` / `canRedo`); `onEdit` → `proc.applyEdit`; refresh after every change.
- [ ] **Step 3:** Build the VST3 + Standalone with no warnings in our sources; screenshot check; both suites pass. Write the checklist. Commit `feat(plugin): note editor - select, drag, split, merge, articulation, undo`.
