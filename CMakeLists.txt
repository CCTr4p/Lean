cmake_minimum_required(VERSION 3.22)
project(Lean VERSION 1.0.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_OSX_DEPLOYMENT_TARGET "10.15" CACHE STRING "")

include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.15
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

set(LEAN_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND LEAN_FORMATS AU)
endif()

juce_add_plugin(Lean
    COMPANY_NAME "Lean"
    PLUGIN_MANUFACTURER_CODE LnAu
    PLUGIN_CODE Lean
    FORMATS ${LEAN_FORMATS}
    PRODUCT_NAME "Lean"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    VST3_CATEGORIES Fx
    AU_MAIN_TYPE kAudioUnitType_Effect
    COPY_PLUGIN_AFTER_BUILD FALSE)

juce_add_binary_data(LeanAssets SOURCES
    Assets/Syncopate-Bold.ttf
    Assets/Barlow-Medium.ttf
    Assets/Barlow-SemiBold.ttf)

target_sources(Lean PRIVATE
    Source/Params.cpp
    Source/Presets.cpp
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

target_include_directories(Lean PRIVATE Source)

target_compile_definitions(Lean PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_MODAL_LOOPS_PERMITTED=0)

if(MSVC)
    target_compile_options(Lean PRIVATE /utf-8)
endif()

target_link_libraries(Lean
    PRIVATE
        LeanAssets
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags)

option(LEAN_BUILD_TESTS "Build the headless DSP/GUI test" OFF)
if(LEAN_BUILD_TESTS)
    juce_add_console_app(LeanTest PRODUCT_NAME "LeanTest")
    target_sources(LeanTest PRIVATE
        Tests/LeanTest.cpp
        Source/Params.cpp Source/Presets.cpp Source/PluginProcessor.cpp Source/PluginEditor.cpp)
    target_include_directories(LeanTest PRIVATE Source)
    target_compile_definitions(LeanTest PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_MODAL_LOOPS_PERMITTED=1
        JUCE_STANDALONE_APPLICATION=1)
    target_link_libraries(LeanTest PRIVATE LeanAssets juce::juce_audio_utils juce::juce_dsp
        PUBLIC juce::juce_recommended_config_flags)
endif()
