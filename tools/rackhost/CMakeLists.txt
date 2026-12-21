cmake_minimum_required(VERSION 3.22)
project(RackHost VERSION 1.0.0)
set(CMAKE_CXX_STANDARD 17)
add_subdirectory(${JUCE_PATH} JUCE)
juce_add_console_app(RackHost PRODUCT_NAME "rackhost")
target_sources(RackHost PRIVATE main.cpp)
target_compile_definitions(RackHost PRIVATE JUCE_PLUGINHOST_VST3=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_DISPLAY_SPLASH_SCREEN=0)
target_link_libraries(RackHost PRIVATE juce::juce_audio_processors juce::juce_audio_formats juce::juce_audio_utils
  juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
