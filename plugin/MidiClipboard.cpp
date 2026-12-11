#include "MidiClipboard.h"
#include "midi/MidiExport.h"
#include <juce_gui_basics/juce_gui_basics.h>

#if JUCE_WINDOWS
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #include <windows.h>
 #include <shlobj.h>
 #include <cstring>
#endif

bool copyMidiToClipboard (const juce::MidiFile& midi, void* nativeWindow)
{
    juce::MemoryOutputStream smf;
    if (! midi.writeTo (smf)) return false;
    const auto file = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("Voice2Lead_clip.mid");
    const bool haveFile = v2l::writeMidiFile (midi, file);

   #if JUCE_WINDOWS
    auto put = [] (UINT format, const void* data, size_t size)
    {
        if (format == 0) return false;
        HGLOBAL h = GlobalAlloc (GMEM_MOVEABLE, size);
        if (h == nullptr) return false;
        std::memcpy (GlobalLock (h), data, size);
        GlobalUnlock (h);
        if (SetClipboardData (format, h) != nullptr) return true; // the clipboard owns h now
        GlobalFree (h);
        return false;
    };
    if (! OpenClipboard ((HWND) nativeWindow)) return false;
    EmptyClipboard();
    bool ok = false;
    // shortcut: FL documents a "MIDI clipboard format" but not its name, so the clip goes out under the names
    // DAWs use for SMF data; keep only the one FL reads once a test in FL shows which.
    for (auto* name : { L"Standard MIDI File", L"MIDI", L"audio/midi", L"MIDI Clipboard" })
        ok = put (RegisterClipboardFormatW (name), smf.getData(), smf.getDataSize()) || ok;
    if (haveFile) // CF_HDROP: a file list, so Ctrl+V pastes the .mid into Explorer or FL's browser
    {
        const auto path = file.getFullPathName();
        const size_t chars = (size_t) path.length() + 2; // the path, its NUL, and the list's closing NUL
        juce::HeapBlock<char> drop (sizeof (DROPFILES) + chars * sizeof (wchar_t), true);
        auto* df = reinterpret_cast<DROPFILES*> (drop.get());
        df->pFiles = sizeof (DROPFILES);
        df->fWide = TRUE;
        std::memcpy (drop.get() + sizeof (DROPFILES), path.toWideCharPointer(), (size_t) path.length() * sizeof (wchar_t));
        ok = put (CF_HDROP, drop.get(), sizeof (DROPFILES) + chars * sizeof (wchar_t)) || ok;
    }
    CloseClipboard();
    return ok;
   #else
    juce::ignoreUnused (nativeWindow);
    if (haveFile) juce::SystemClipboard::copyTextToClipboard (file.getFullPathName()); // shortcut: no MIDI clipboard off Windows; the file path instead
    return haveFile;
   #endif
}
