#pragma once

#include <juce_audio_basics/juce_audio_basics.h>

/** Puts the clip on the system clipboard. Windows: Standard MIDI File data for FL's piano roll
    "Paste from MIDI clipboard" (Shift+Ctrl+V), plus the .mid file itself (Ctrl+V in Explorer).
    nativeWindow is the editor's HWND (Windows needs a clipboard owner). Returns false if nothing was copied. */
bool copyMidiToClipboard (const juce::MidiFile& midi, void* nativeWindow);
