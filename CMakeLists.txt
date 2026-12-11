cmake_minimum_required(VERSION 3.22)

if(APPLE)
  set(CMAKE_OSX_DEPLOYMENT_TARGET "10.15" CACHE STRING "")
  if(NOT CMAKE_OSX_ARCHITECTURES)
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "")
  endif()
endif()
if(MSVC)
  set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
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
  PRODUCT_NAME "UPIC"
  IS_SYNTH TRUE
  NEEDS_MIDI_INPUT TRUE
  MICROPHONE_PERMISSION_ENABLED FALSE
  AU_MAIN_TYPE kAudioUnitType_MusicDevice)

# MP3 encoding: the bundled shine encoder (LGPL-2). Built on macOS only for now.
if(APPLE)
  file(GLOB SHINE_SOURCES third_party/shine/*.c)
  add_library(shine STATIC ${SHINE_SOURCES})
  target_compile_options(shine PRIVATE -fsigned-char -O2 -w)
  set(UPIC_MP3 1)
else()
  set(UPIC_MP3 0)
endif()

set(UPIC_SOURCES
  Source/Recorder.cpp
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
if(APPLE)
  list(APPEND UPIC_SOURCES Source/MacWindowStyle.mm)
endif()

target_sources(UPICNative PRIVATE ${UPIC_SOURCES})

target_compile_definitions(UPICNative PUBLIC
  JUCE_WEB_BROWSER=0
  JUCE_USE_CURL=0
  JUCE_VST3_CAN_REPLACE_VST2=0
  UPIC_HAVE_MP3=${UPIC_MP3})

if(UPIC_MP3)
  target_link_libraries(UPICNative PRIVATE shine)
endif()

target_link_libraries(UPICNative
  PRIVATE juce::juce_audio_utils juce::juce_dsp
  PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)

# macOS: every standalone build is also assembled as dist/UPIC/UPIC.app (ad-hoc signed)
# with a UPIC.zip beside it, ready to send.
if(APPLE)
  set(UPIC_DIST "${CMAKE_SOURCE_DIR}/dist")
  if(NOT EXISTS "${UPIC_DIST}/UPIC/README.txt")
    file(WRITE "${UPIC_DIST}/UPIC/README.txt"
"UPIC

1. Double-click UPIC.app.
2. If macOS says it can't be opened: right-click UPIC.app, choose Open, then Open again. You only need to do this once.
   Still blocked? Open System Settings > Privacy & Security, scroll down, click \"Open Anyway\".

Draw on the page with the mouse. Press space to play. Keys 1-8 switch pages.
The rec button (top right) saves a wav or mp3 to Music/UPIC Recordings.
Audio device settings are in the UPIC menu in the menu bar.
Turn the volume down first.
")
  endif()
  add_custom_command(TARGET UPICNative_Standalone POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E rm -rf "${UPIC_DIST}/UPIC/UPIC.app"
    COMMAND ${CMAKE_COMMAND} -E copy_directory "$<TARGET_BUNDLE_DIR:UPICNative_Standalone>" "${UPIC_DIST}/UPIC/UPIC.app"
    COMMAND codesign --force --deep -s - "${UPIC_DIST}/UPIC/UPIC.app"
    COMMAND ${CMAKE_COMMAND} -E rm -f "${UPIC_DIST}/UPIC.zip"
    COMMAND ditto -c -k --sequesterRsrc --keepParent "${UPIC_DIST}/UPIC" "${UPIC_DIST}/UPIC.zip"
    COMMENT "Packaging dist/UPIC/UPIC.app and dist/UPIC.zip"
    VERBATIM)
endif()

# Developer tool, not part of the default build: renders the editor with a demo score to
# PNG files for the README.   cmake --build build --target UPICScreens
juce_add_gui_app(UPICScreens PRODUCT_NAME "UPICScreens")
set_target_properties(UPICScreens PROPERTIES EXCLUDE_FROM_ALL TRUE)
target_sources(UPICScreens PRIVATE tools/screenshot/main.cpp ${UPIC_SOURCES})
target_compile_definitions(UPICScreens PRIVATE
  JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_MODAL_LOOPS_PERMITTED=1 UPIC_HAVE_MP3=${UPIC_MP3})
target_link_libraries(UPICScreens PRIVATE
  juce::juce_audio_utils juce::juce_dsp juce::juce_recommended_config_flags)
if(UPIC_MP3)
  target_link_libraries(UPICScreens PRIVATE shine)
endif()
