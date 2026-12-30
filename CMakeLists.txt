cmake_minimum_required(VERSION 3.22)
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "")
project(Marleyverse001 VERSION 0.1.2 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

if(DEFINED JUCE_DIR_LOCAL)
  add_subdirectory(${JUCE_DIR_LOCAL} juce EXCLUDE_FROM_ALL)
else()
  include(FetchContent)
  FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 9.0.7 GIT_SHALLOW TRUE)
  FetchContent_MakeAvailable(JUCE)
endif()

set(MV_FORMATS VST3 Standalone)
if(APPLE)
  enable_language(OBJCXX)
  list(APPEND MV_FORMATS AU)
endif()

juce_add_plugin(Marleyverse001
  PRODUCT_NAME "Marleyverse-001"
  COMPANY_NAME "Marleyverse"
  BUNDLE_ID com.marleyverse.marleyverse001
  PLUGIN_MANUFACTURER_CODE Mrly
  PLUGIN_CODE Mv01
  FORMATS ${MV_FORMATS}
  IS_SYNTH TRUE
  NEEDS_MIDI_INPUT TRUE
  EDITOR_WANTS_KEYBOARD_FOCUS TRUE
  VST3_CATEGORIES Instrument Synth
  AU_MAIN_TYPE kAudioUnitType_MusicDevice
  COPY_PLUGIN_AFTER_BUILD FALSE)

juce_add_binary_data(MarleyverseAssets SOURCES
  Assets/VT323-Regular.ttf Assets/Poppins-Medium.ttf Assets/PressStart2P-Regular.ttf)

set(MV_SOURCES Source/Dx7Engine.cpp Source/PluginProcessor.cpp Source/PluginEditor.cpp Source/DreamScene.cpp)
set(MV_DEFS JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0 JUCE_USE_WINDOWS_MEDIA_FORMAT=0)
option(MV_ORIGINAL_VOICES "Use the 32 original voices even if FactoryVoices.h is present" OFF)
if(MV_ORIGINAL_VOICES)
  list(APPEND MV_DEFS MV_ORIGINAL_VOICES=1)
endif()
target_sources(Marleyverse001 PRIVATE ${MV_SOURCES})
target_compile_definitions(Marleyverse001 PUBLIC ${MV_DEFS})
target_link_libraries(Marleyverse001
  PRIVATE MarleyverseAssets juce::juce_audio_utils
  PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)

# Headless check: runs the processor and renders the interface to PNG files
option(MV_BUILD_CHECK "Build the headless check" OFF)
if(MV_BUILD_CHECK)
  juce_add_console_app(MarleyverseCheck PRODUCT_NAME "marleyverse-check")
  target_sources(MarleyverseCheck PRIVATE test/check.cpp ${MV_SOURCES})
  target_compile_definitions(MarleyverseCheck PRIVATE ${MV_DEFS} JucePlugin_Name="Marleyverse-001" JUCE_MODAL_LOOPS_PERMITTED=1)
  target_link_libraries(MarleyverseCheck PRIVATE MarleyverseAssets juce::juce_audio_utils juce::juce_recommended_config_flags)
endif()
