cmake_minimum_required(VERSION 3.22)
project(EchoFX VERSION 1.0.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# JUCE: lokalen Ordner "JUCE" nutzen, falls vorhanden, sonst automatisch herunterladen
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/JUCE/CMakeLists.txt")
    add_subdirectory(JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.4
        GIT_SHALLOW ON)
    FetchContent_MakeAvailable(JUCE)
endif()

juce_add_plugin(EchoFX
    COMPANY_NAME "MyPlugins"
    PLUGIN_MANUFACTURER_CODE Mypl
    PLUGIN_CODE Echf
    FORMATS VST3
    PRODUCT_NAME "EchoFX"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Fx Delay)

target_sources(EchoFX PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

target_compile_definitions(EchoFX PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(EchoFX
    PRIVATE juce::juce_audio_utils
    PUBLIC juce::juce_recommended_config_flags
           juce::juce_recommended_lto_flags
           juce::juce_recommended_warning_flags)

# Optionale Tests:
#  EchoTest     - prüft jede Funktion einzeln und rendert Demo-WAVs nach ./renders
#  EchoValidate - lädt die gebaute EchoFX.vst3 wie eine DAW und macht einen Stresstest
option(ECHO_BUILD_TESTS "Build test tools" OFF)
if(ECHO_BUILD_TESTS)
    juce_add_console_app(EchoTest PRODUCT_NAME "EchoTest")
    target_sources(EchoTest PRIVATE Tests/RenderTest.cpp)
    target_link_libraries(EchoTest PRIVATE EchoFX juce::juce_audio_formats)

    juce_add_console_app(EchoValidate PRODUCT_NAME "EchoValidate")
    target_sources(EchoValidate PRIVATE Tests/HostValidate.cpp)
    target_compile_definitions(EchoValidate PRIVATE
        JUCE_PLUGINHOST_VST3=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    target_link_libraries(EchoValidate PRIVATE juce::juce_audio_processors
        juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
endif()
