cmake_minimum_required(VERSION 3.22)

project(sq10 VERSION 1.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Static MSVC runtime so the .vst3 has no VC++ redistributable dependency.
if(MSVC)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

option(SQ10_BUILD_TESTS "Build the sequencer engine tests" ON)
set(SQ10_JUCE_DIR "" CACHE PATH "Optional path to a local JUCE checkout (otherwise JUCE is downloaded)")

if(SQ10_JUCE_DIR)
    add_subdirectory(${SQ10_JUCE_DIR} JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG        8.0.12
        GIT_SHALLOW    TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

juce_add_plugin(sq10
    COMPANY_NAME                "byte"
    COMPANY_WEBSITE             "https://github.com/tcodenys-byte/sq10"
    BUNDLE_ID                   com.byte.sq10
    PLUGIN_MANUFACTURER_CODE    Byte
    PLUGIN_CODE                 Sq10
    PRODUCT_NAME                "sq10"
    DESCRIPTION                 "Three channel analog-style step sequencer"
    FORMATS                     VST3 Standalone
    IS_SYNTH                    TRUE
    NEEDS_MIDI_INPUT            TRUE
    NEEDS_MIDI_OUTPUT           TRUE
    IS_MIDI_EFFECT              FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD     FALSE
    VST3_CATEGORIES             Instrument Generator)

target_sources(sq10 PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

target_include_directories(sq10 PRIVATE Source)

target_compile_definitions(sq10 PUBLIC
    SQ10_VERSION="${PROJECT_VERSION}"
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(sq10
    PRIVATE
        juce::juce_audio_utils
        juce::juce_audio_processors
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

if(SQ10_BUILD_TESTS)
    enable_testing()
    juce_add_console_app(sq10_tests PRODUCT_NAME "sq10_tests")
    target_sources(sq10_tests PRIVATE tests/EngineTests.cpp)
    target_include_directories(sq10_tests PRIVATE Source)
    target_compile_definitions(sq10_tests PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    target_link_libraries(sq10_tests
        PRIVATE juce::juce_audio_basics juce::juce_core
        PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
    add_test(NAME sq10_engine COMMAND sq10_tests)
endif()

# Optional headless smoke test: runs the processor against a fake host clock and
# writes a PNG snapshot of the editor.  cmake -DSQ10_BUILD_SMOKETEST=ON
option(SQ10_BUILD_SMOKETEST "Build the headless processor/editor smoke test" OFF)
if(SQ10_BUILD_SMOKETEST)
    juce_add_gui_app(sq10_smoketest PRODUCT_NAME "sq10_smoketest")
    target_sources(sq10_smoketest PRIVATE tools/SmokeTest.cpp Source/PluginProcessor.cpp Source/PluginEditor.cpp)
    target_include_directories(sq10_smoketest PRIVATE Source)
    target_compile_definitions(sq10_smoketest PRIVATE SQ10_VERSION="${PROJECT_VERSION}" JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    target_link_libraries(sq10_smoketest PRIVATE juce::juce_audio_utils juce::juce_audio_processors
                          PUBLIC juce::juce_recommended_config_flags)
endif()
