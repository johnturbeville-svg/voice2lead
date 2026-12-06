juce_add_console_app(v2l_tests PRODUCT_NAME "v2l_tests")

target_sources(v2l_tests PRIVATE
    TestMain.cpp
    SmokeTest.cpp
    PitchTest.cpp
    OnsetTest.cpp
    SegmentTest.cpp
    MidiTest.cpp
    CaptureTest.cpp)

target_include_directories(v2l_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_SOURCE_DIR}/plugin)

target_compile_definitions(v2l_tests PRIVATE
    JUCE_USE_CURL=0
    JUCE_WEB_BROWSER=0)

target_link_libraries(v2l_tests PRIVATE
    v2l_core
    juce::juce_core
    juce::juce_audio_basics
    juce::juce_recommended_config_flags
    juce::juce_recommended_warning_flags)

add_test(NAME v2l_tests COMMAND v2l_tests)
