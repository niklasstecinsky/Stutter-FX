cmake_minimum_required(VERSION 3.22)
project(StutterFX VERSION 2.1.0)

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

juce_add_plugin(StutterFX
    COMPANY_NAME "MyPlugins"
    PLUGIN_MANUFACTURER_CODE Mypl
    PLUGIN_CODE Stfx
    FORMATS VST3
    PRODUCT_NAME "StutterFX"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Fx)

target_sources(StutterFX PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

target_compile_definitions(StutterFX PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_VST3_EMULATE_MIDI_CC_WITH_PARAMETERS=0)  # sonst 2080 versteckte CC-Parameter in FL

target_link_libraries(StutterFX
    PRIVATE juce::juce_audio_utils
    PUBLIC juce::juce_recommended_config_flags
           juce::juce_recommended_lto_flags
           juce::juce_recommended_warning_flags)

# Optionale Tests:
#  StutterTest     - prüft jede Funktion einzeln und rendert Demo-WAVs nach ./renders
#  StutterValidate - lädt die gebaute StutterFX.vst3 wie eine DAW und macht einen Stresstest
option(STUTTER_BUILD_TESTS "Build test tools" OFF)
if(STUTTER_BUILD_TESTS)
    juce_add_console_app(StutterTest PRODUCT_NAME "StutterTest")
    target_sources(StutterTest PRIVATE Tests/RenderTest.cpp)
    target_link_libraries(StutterTest PRIVATE StutterFX juce::juce_audio_formats)

    juce_add_console_app(StutterValidate PRODUCT_NAME "StutterValidate")
    target_sources(StutterValidate PRIVATE Tests/HostValidate.cpp)
    target_compile_definitions(StutterValidate PRIVATE
        JUCE_PLUGINHOST_VST3=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    target_link_libraries(StutterValidate PRIVATE juce::juce_audio_processors
        juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
endif()
