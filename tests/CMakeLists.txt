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

# Processor-level tests: link the plugin's shared code (which already contains the JUCE modules).
add_executable(v2l_plugin_tests PluginTestMain.cpp ProcessorTest.cpp LookTest.cpp)
target_include_directories(v2l_plugin_tests PRIVATE $<TARGET_PROPERTY:Voice2Lead,INCLUDE_DIRECTORIES>)
target_compile_definitions(v2l_plugin_tests PRIVATE $<TARGET_PROPERTY:Voice2Lead,COMPILE_DEFINITIONS>)
target_link_libraries(v2l_plugin_tests PRIVATE Voice2Lead)
add_test(NAME v2l_plugin_tests COMMAND v2l_plugin_tests)
target_sources(v2l_tests PRIVATE ProfileTest.cpp)
target_sources(v2l_tests PRIVATE GestureTest.cpp)
target_sources(v2l_tests PRIVATE MappingTest.cpp)
target_sources(v2l_tests PRIVATE CurveTest.cpp)
target_sources(v2l_tests PRIVATE SnapTest.cpp)
target_sources(v2l_tests PRIVATE EditTest.cpp)
target_sources(v2l_tests PRIVATE StoreTest.cpp)
target_compile_definitions(v2l_plugin_tests PRIVATE V2L_FIXTURES="${CMAKE_CURRENT_SOURCE_DIR}/fixtures")
target_sources(v2l_tests PRIVATE FeelTest.cpp)
target_sources(v2l_tests PRIVATE PreviewTest.cpp)
target_sources(v2l_tests PRIVATE MusicXmlTest.cpp)
target_sources(v2l_tests PRIVATE SyllableTest.cpp)
target_sources(v2l_tests PRIVATE DrumTest.cpp)
