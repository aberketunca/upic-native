cmake_minimum_required(VERSION 3.22)

if(APPLE)
  set(CMAKE_OSX_DEPLOYMENT_TARGET "12.0" CACHE STRING "")
  if(NOT CMAKE_OSX_ARCHITECTURES)
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "")
  endif()
endif()
if(MSVC)
  set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

project(UPICNative VERSION 0.1.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)
FetchContent_Declare(JUCE
  GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
  GIT_TAG 8.0.4
  GIT_SHALLOW ON)
FetchContent_MakeAvailable(JUCE)

set(UPIC_FORMATS Standalone VST3)
if(APPLE)
  list(APPEND UPIC_FORMATS AU)
endif()

juce_add_plugin(UPICNative
  COMPANY_NAME "Upic"
  PLUGIN_MANUFACTURER_CODE Upic
  PLUGIN_CODE Upn1
  FORMATS ${UPIC_FORMATS}
  PRODUCT_NAME "UPIC Native"
  IS_SYNTH TRUE
  NEEDS_MIDI_INPUT FALSE
  MICROPHONE_PERMISSION_ENABLED FALSE
  AU_MAIN_TYPE kAudioUnitType_MusicDevice)

target_sources(UPICNative PRIVATE
  Source/PluginProcessor.cpp
  Source/PluginEditor.cpp
  Source/Model/ScoreDocument.cpp
  Source/DSP/VoiceManager.cpp
  Source/DSP/Wavetable.cpp
  Source/DSP/Stft.cpp
  Source/DSP/SpectralFilter.cpp
  Source/DSP/SketchEngine.cpp
  Source/DSP/GlitchFX.cpp
  Source/DSP/MasterFX.cpp
  Source/UI/DraftingCanvas.cpp
  Source/UI/PageSwitcherBar.cpp)

target_compile_definitions(UPICNative PUBLIC
  JUCE_WEB_BROWSER=0
  JUCE_USE_CURL=0
  JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(UPICNative
  PRIVATE juce::juce_audio_utils juce::juce_dsp
  PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
