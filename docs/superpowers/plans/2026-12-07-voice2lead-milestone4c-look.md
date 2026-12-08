# Voice2Lead Milestone 4c: the VR.FX look — Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:executing-plans to implement this plan task-by-task.

**Goal:** Give the plugin the VR.FX house style from spec §6.5 "Look": the tile-bar logo lockup, mirror chrome / satin / black glass controls, larger bolder text on shaded panels, keyboard navigation with visible focus.

**Architecture:** One `VrfxLookAndFeel` (plugin/VrfxLook.h/.cpp) draws every control; the logo lockup is a small `LogoBar` component; John's portrait is embedded with `juce_add_binary_data`. Layout stays as it is, with control groups drawn on shaded glass panels.

**Tech Stack:** JUCE 9 (LookAndFeel_V4 subclass, BinaryData), CMake.

**Spec:** docs/superpowers/specs/2026-12-05-voice2lead-design.md (§6.5 Look)

## Global Constraints
- Logo lockup: chrome bar, the man's head and shoulders on the left, large "VR.FX" with a real period on black glass on the right.
- Text easy to read: larger, bolder fonts (body ≥ 16 px bold, buttons ≥ 17 px bold) and shaded panels behind text.
- Keyboard navigation: every button, box and slider takes keyboard focus; the focused control shows a clearly visible outline.
- The portrait is `assets/vrfx-portrait.png` (160×160, from John).

## Review Focus
1. **The plugin window resized to its minimum (1100×330) and maximum (2000×1000).** Expected: the logo bar and panels scale without overlapping controls. Test: `editorPaintsAtMinAndMaxSize`.
2. **The portrait missing or unreadable.** Expected: the bar still draws (a chrome tile, no crash). Test: `logoBarWithoutPortrait`.
3. **Tab order.** Expected: Tab walks every control left to right, top to bottom. Test: `everyControlTakesKeyboardFocus`.
4. **Disabled controls in Drums mode.** Expected: greyed out but still readable. Covered by the snapshot check in the checklist.
5. **Hi-DPI (125–200% Windows scaling).** Expected: the portrait is drawn smoothly (high-quality resampling), text stays sharp. Checklist item.

### Task 1: Logo bar, portrait asset, house LookAndFeel
- Files: `assets/vrfx-portrait.png`, `plugin/CMakeLists.txt` (`juce_add_binary_data (v2l_assets ...)`), `plugin/VrfxLook.h/.cpp` (`class VrfxLookAndFeel : public juce::LookAndFeel_V4`, `juce::Image vrfxPortrait()`, `class LogoBar : public juce::Component` with `void setPortrait (juce::Image)`), `plugin/PluginEditor.*`, tests `tests/LookTest.cpp` (plugin suite).
- Tests: `portraitLoads` (160×160), `logoBarDrawsChromeAndGlass` (left of the bar is light chrome, right end is dark glass), `logoBarWithoutPortrait`, `editorPaintsAtMinAndMaxSize`.

### Task 2: Shaded panels, fonts, keyboard focus, note view colours
- Files: `plugin/PluginEditor.cpp`, `plugin/VrfxLook.cpp`, `plugin/NoteStrip.cpp`, tests in `tests/LookTest.cpp`.
- Tests: `everyControlTakesKeyboardFocus` (every Button, ComboBox and Slider in the editor wants keyboard focus, and Tab reaches each one), `focusIsVisible` (a focused button paints differently from an unfocused one).

### Task 3: Checklist and docs
- `docs/testing/look-checklist.md`, README status.
