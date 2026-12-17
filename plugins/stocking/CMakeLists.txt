cmake_minimum_required(VERSION 3.22)
project(Stocking VERSION 1.0.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Use a local JUCE checkout with -DJUCE_PATH=..., otherwise fetch it.
if(DEFINED JUCE_PATH)
  add_subdirectory(${JUCE_PATH} JUCE)
else()
  include(FetchContent)
  FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.4
    GIT_SHALLOW TRUE)
  FetchContent_MakeAvailable(JUCE)
endif()

juce_add_plugin(Stocking
  COMPANY_NAME "Advent Workshop"
  PLUGIN_MANUFACTURER_CODE Advt
  PLUGIN_CODE Stkg
  FORMATS VST3 Standalone
  PRODUCT_NAME "Stocking"
  IS_SYNTH FALSE
  NEEDS_MIDI_INPUT TRUE
  NEEDS_MIDI_OUTPUT FALSE
  VST3_CATEGORIES Fx
  COPY_PLUGIN_AFTER_BUILD FALSE)

target_sources(Stocking PRIVATE
  Source/PluginProcessor.cpp
  Source/PluginEditor.cpp)

target_compile_definitions(Stocking PUBLIC
  JUCE_WEB_BROWSER=0
  JUCE_USE_CURL=0
  JUCE_VST3_CAN_REPLACE_VST2=0
  JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(Stocking
  PRIVATE juce::juce_audio_utils juce::juce_dsp
  PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)

option(STOCKING_TESTS "Build the offline render test" OFF)
if(STOCKING_TESTS)
  juce_add_console_app(StockingRender PRODUCT_NAME "StockingRender")
  target_sources(StockingRender PRIVATE tests/render.cpp Source/PluginProcessor.cpp Source/PluginEditor.cpp)
  target_compile_definitions(StockingRender PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JucePlugin_Name="Stocking" JUCE_STANDALONE_APPLICATION=0)
  target_link_libraries(StockingRender PRIVATE juce::juce_audio_utils juce::juce_dsp juce::juce_audio_formats juce::juce_recommended_config_flags)
endif()
