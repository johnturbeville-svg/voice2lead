# Pure analysis/MIDI core: no GUI, unit-testable, reusable in PADLAB.
# INTERFACE library: each final target (plugin, tests) compiles these sources itself and links the
# JUCE modules once, which avoids JUCE module code being compiled into two libraries.
add_library(v2l_core INTERFACE)
target_include_directories(v2l_core INTERFACE ${CMAKE_CURRENT_SOURCE_DIR})
target_sources(v2l_core INTERFACE
    ${CMAKE_CURRENT_SOURCE_DIR}/V2LTypes.h
    ${CMAKE_CURRENT_SOURCE_DIR}/analysis/Resample.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/analysis/Pitch.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/analysis/Onsets.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/analysis/Segment.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Analyzer.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/midi/MidiExport.cpp)
target_sources(v2l_core INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/mapping/Profile.cpp)
target_sources(v2l_core INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/analysis/Gestures.cpp)
target_sources(v2l_core INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/mapping/Mapper.cpp)
target_sources(v2l_core INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/mapping/Snap.cpp)
target_sources(v2l_core INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/edit/NoteEdits.cpp)
target_sources(v2l_core INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/StoredTake.cpp)
target_sources(v2l_core INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/midi/Feel.cpp)
target_sources(v2l_core INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/preview/PreviewSynth.cpp)
target_sources(v2l_core INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/notation/MusicXml.cpp)
target_sources(v2l_core INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/drums/Drums.cpp)
