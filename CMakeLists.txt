cmake_minimum_required(VERSION 3.22)
project(ExpressMIDI VERSION 1.0.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.6
    GIT_SHALLOW ON)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(ExpressMIDI
    COMPANY_NAME "nyxover"
    PLUGIN_MANUFACTURER_CODE Nyxo
    PLUGIN_CODE Exmi
    FORMATS VST3
    PRODUCT_NAME "ExpressMIDI"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT TRUE
    IS_MIDI_EFFECT FALSE
    VST3_CATEGORIES Instrument
    COPY_PLUGIN_AFTER_BUILD FALSE)

target_sources(ExpressMIDI PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginProcessor.h
    Source/ExpressionEngine.h)

target_compile_definitions(ExpressMIDI PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(ExpressMIDI PRIVATE
    juce::juce_audio_processors
    PUBLIC
    juce::juce_recommended_config_flags)
