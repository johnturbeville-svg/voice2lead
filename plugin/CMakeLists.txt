juce_add_plugin(Voice2Lead
    COMPANY_NAME "VR.FX"
    PLUGIN_MANUFACTURER_CODE Vrfx
    PLUGIN_CODE V2Ld
    FORMATS VST3 Standalone
    PRODUCT_NAME "Voice2Lead"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE)

target_sources(Voice2Lead PRIVATE
    PluginProcessor.cpp
    PluginEditor.cpp
    NoteStrip.cpp
    MidiDragHandle.cpp
    MidiClipboard.cpp
    VrfxLook.cpp)

juce_add_binary_data(v2l_assets SOURCES ${CMAKE_SOURCE_DIR}/assets/vrfx-portrait.png)
set_target_properties(v2l_assets PROPERTIES POSITION_INDEPENDENT_CODE ON)

target_include_directories(Voice2Lead PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})

target_compile_definitions(Voice2Lead PUBLIC
    JUCE_USE_CURL=0
    JUCE_WEB_BROWSER=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_USE_MP3AUDIOFORMAT=1)

target_link_libraries(Voice2Lead
    PRIVATE
        v2l_core
        v2l_assets
        juce::juce_audio_utils
        juce::juce_audio_formats
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)
