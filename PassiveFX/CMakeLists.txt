cmake_minimum_required(VERSION 3.22)
project(PassiveFX VERSION 1.1.0)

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

juce_add_plugin(PassiveFX
    COMPANY_NAME "MyPlugins"
    PLUGIN_MANUFACTURER_CODE Mypl
    PLUGIN_CODE Psvf
    FORMATS VST3
    PRODUCT_NAME "PassiveFX"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Fx EQ)

target_sources(PassiveFX PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

target_compile_definitions(PassiveFX PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

# Quelltexte sind UTF-8 (Umlaute in Hilfetexten)
if(MSVC)
    target_compile_options(PassiveFX PUBLIC /utf-8)
endif()

target_link_libraries(PassiveFX
    PRIVATE juce::juce_audio_utils juce::juce_dsp
    PUBLIC juce::juce_recommended_config_flags
           juce::juce_recommended_lto_flags
           juce::juce_recommended_warning_flags)

# Optionale Tests:
#  PassiveTest     - prüft jede Funktion einzeln und rendert Demo-WAVs nach ./renders
#  PassiveValidate - lädt die gebaute PassiveFX.vst3 wie eine DAW und macht einen Stresstest
option(PASSIVE_BUILD_TESTS "Build test tools" OFF)
if(PASSIVE_BUILD_TESTS)
    juce_add_console_app(PassiveTest PRODUCT_NAME "PassiveTest")
    target_sources(PassiveTest PRIVATE Tests/RenderTest.cpp)
    target_link_libraries(PassiveTest PRIVATE PassiveFX juce::juce_audio_formats)

    juce_add_console_app(PassiveValidate PRODUCT_NAME "PassiveValidate")
    target_sources(PassiveValidate PRIVATE Tests/HostValidate.cpp)
    target_compile_definitions(PassiveValidate PRIVATE
        JUCE_PLUGINHOST_VST3=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    target_link_libraries(PassiveValidate PRIVATE juce::juce_audio_processors
        juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
endif()
