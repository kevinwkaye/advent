cmake_minimum_required(VERSION 3.22)
project(YuletideRig VERSION 1.0.0)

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

# The rig runs the month's real plugins inside it, so it compiles their sources too.
set(SUBS tantrum krampus tinsel rewind snowglobe stocking)
set(SUB_SOURCES "")
foreach(s ${SUBS})
  set(P ${CMAKE_CURRENT_SOURCE_DIR}/../${s}/Source/PluginProcessor.cpp)
  set(E ${CMAKE_CURRENT_SOURCE_DIR}/../${s}/Source/PluginEditor.cpp)
  set_source_files_properties(${P} PROPERTIES COMPILE_DEFINITIONS "createPluginFilter=createPluginFilter_${s}")
  list(APPEND SUB_SOURCES ${P} ${E})
endforeach()

juce_add_plugin(YuletideRig
  COMPANY_NAME "Advent Workshop"
  PLUGIN_MANUFACTURER_CODE Advt
  PLUGIN_CODE Yule
  FORMATS VST3 Standalone
  PRODUCT_NAME "YuletideRig"
  IS_SYNTH FALSE
  NEEDS_MIDI_INPUT TRUE
  NEEDS_MIDI_OUTPUT FALSE
  VST3_CATEGORIES Fx
  COPY_PLUGIN_AFTER_BUILD FALSE)

target_sources(YuletideRig PRIVATE Source/RigProcessor.cpp Source/RigEditor.cpp ${SUB_SOURCES})

target_compile_definitions(YuletideRig PUBLIC
  JUCE_WEB_BROWSER=0
  JUCE_USE_CURL=0
  JUCE_VST3_CAN_REPLACE_VST2=0
  JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(YuletideRig
  PRIVATE juce::juce_audio_utils juce::juce_dsp
  PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)

option(YULETIDE_TESTS "Build the offline render test" OFF)
if(YULETIDE_TESTS)
  juce_add_console_app(YuletideRender PRODUCT_NAME "YuletideRender")
  target_sources(YuletideRender PRIVATE tests/render.cpp Source/RigProcessor.cpp Source/RigEditor.cpp ${SUB_SOURCES})
  target_compile_definitions(YuletideRender PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JucePlugin_Name="YuletideRig" JUCE_STANDALONE_APPLICATION=0)
  target_link_libraries(YuletideRender PRIVATE juce::juce_audio_utils juce::juce_dsp juce::juce_audio_formats juce::juce_recommended_config_flags)
endif()
