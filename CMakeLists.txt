cmake_minimum_required (VERSION 3.22)
project (FragmentsX VERSION 0.4.0 LANGUAGES C CXX)
set (CMAKE_CXX_STANDARD 20)
set (CMAKE_CXX_STANDARD_REQUIRED ON)
set (CMAKE_CXX_EXTENSIONS OFF)
set (CMAKE_POSITION_INDEPENDENT_CODE ON)
if (NOT DEFINED CMAKE_MSVC_RUNTIME_LIBRARY)
  set (CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>") # Windows: no Visual C++ redistributable needed
endif()
if (NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set (CMAKE_BUILD_TYPE Release)
endif()
option (FX_BUILD_PLUGIN "Build the JUCE plug-in (VST3 / AU / Standalone)" ON)
option (FX_BUILD_TESTS "Build tests and the offline renderer" ON)
option (FX_LINUX_MINIMAL "Linux: build without ALSA/JACK/Xrandr/Xinerama/Xcursor headers" OFF)
set (FX_JUCE_PATH "" CACHE PATH "Existing JUCE checkout; downloaded when empty")
set (FX_JUCE_TAG "9.0.7" CACHE STRING "JUCE version to download")

# ---- Portable DSP core: no framework, independently testable
add_library (fragments_core STATIC
  Core/Parameters.cpp Core/Voice.cpp Core/Instrument.cpp Core/State.cpp Core/FactoryPresets.cpp Core/FactoryRecipes.cpp Core/Designer.cpp DSP/Wavetables.cpp DSP/Reverb.cpp DSP/Insert.cpp Modulation/Modulation.cpp
  Engines/Engines.cpp Engines/ImpactEngine.cpp Engines/ResonatorEngine.cpp Engines/GranularEngine.cpp
  Engines/NoiseGlitchEngine.cpp Engines/SynthPercussionEngine.cpp Engines/TextureEngine.cpp
  Sequencer/Patterns.cpp Sequencer/Sequencer.cpp)
target_include_directories (fragments_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
if (MSVC)
  target_compile_options (fragments_core PRIVATE /W3 /wd4244 /wd4267 /wd4305 /utf-8)
  target_compile_definitions (fragments_core PUBLIC NOMINMAX _USE_MATH_DEFINES)
else()
  target_compile_options (fragments_core PRIVATE -Wall -Wextra $<$<CONFIG:Release>:-O3>)
  # SSE4.1 baseline (every x64 CPU since 2008). Not applied to macOS universal builds.
  if (CMAKE_SYSTEM_PROCESSOR MATCHES "x86_64|AMD64" AND NOT APPLE)
    target_compile_options (fragments_core PRIVATE -msse4.1)
  endif()
endif()

if (FX_BUILD_TESTS)
  find_package (Threads REQUIRED)
  enable_testing()
  add_executable (fragments_tests Tests/main.cpp Tests/DSPTests.cpp Tests/InstrumentTests.cpp Tests/SequencerTests.cpp Tests/EffectTests.cpp Tests/ModulationTests.cpp Tests/DesignTests.cpp)
  target_link_libraries (fragments_tests PRIVATE fragments_core Threads::Threads)
  foreach (g dsp engines effects modulation morph routing master design params voices stability sequencer presets)
    add_test (NAME ${g} COMMAND fragments_tests ${g})
  endforeach()
  add_executable (fragments_render Tools/Render.cpp)
  target_link_libraries (fragments_render PRIVATE fragments_core)
  add_executable (fragments_curate Tools/Curate.cpp)
  target_link_libraries (fragments_curate PRIVATE fragments_core)
endif()

# ---- Plug-in
if (FX_BUILD_PLUGIN)
  if (FX_JUCE_PATH)
    add_subdirectory (${FX_JUCE_PATH} ${CMAKE_BINARY_DIR}/JUCE EXCLUDE_FROM_ALL)
  else()
    include (FetchContent)
    FetchContent_Declare (JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG ${FX_JUCE_TAG} GIT_SHALLOW ON)
    FetchContent_MakeAvailable (JUCE)
  endif()
  set (FX_FORMATS VST3 Standalone)
  if (APPLE)
    list (APPEND FX_FORMATS AU)
  endif()
  # Change COMPANY_NAME, BUNDLE_ID and the two 4-character codes to your own before release,
  # then never change them again: hosts identify the plug-in by them.
  juce_add_plugin (FragmentsX
    PRODUCT_NAME "FRAGMENTS X" COMPANY_NAME "Fragments X" BUNDLE_ID com.fragmentsx.instrument
    PLUGIN_MANUFACTURER_CODE FrgX PLUGIN_CODE Frx1 FORMATS ${FX_FORMATS}
    IS_SYNTH TRUE NEEDS_MIDI_INPUT TRUE NEEDS_MIDI_OUTPUT FALSE IS_MIDI_EFFECT FALSE
    VST3_CATEGORIES Instrument Drum Synth AU_MAIN_TYPE kAudioUnitType_MusicDevice COPY_PLUGIN_AFTER_BUILD FALSE)
  set (FX_PLUGIN_SOURCES Plugin/PluginProcessor.cpp Plugin/PluginEditor.cpp Plugin/Look.cpp Plugin/MainAndEnginePages.cpp Plugin/SequencerPage.cpp Plugin/ModulationPages.cpp Plugin/DesignPages.cpp)
  set (FX_DEFS JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_REPORT_APP_USAGE=0)
  if (FX_LINUX_MINIMAL)
    list (APPEND FX_DEFS JUCE_ALSA=0 JUCE_JACK=0 JUCE_USE_XRANDR=0 JUCE_USE_XINERAMA=0 JUCE_USE_XCURSOR=0 JUCE_USE_XINPUT=0)
  endif()
  target_sources (FragmentsX PRIVATE ${FX_PLUGIN_SOURCES})
  target_compile_definitions (FragmentsX PUBLIC ${FX_DEFS})
  target_link_libraries (FragmentsX PRIVATE fragments_core juce::juce_audio_utils PUBLIC juce::juce_recommended_config_flags)
  if (FX_BUILD_TESTS)
    juce_add_console_app (fragments_plugin_check PRODUCT_NAME "fragments_plugin_check")
    target_sources (fragments_plugin_check PRIVATE Tests/PluginCheck.cpp ${FX_PLUGIN_SOURCES})
    target_compile_definitions (fragments_plugin_check PRIVATE ${FX_DEFS} JUCE_MODAL_LOOPS_PERMITTED=1 JucePlugin_Name="FRAGMENTS X")
    target_link_libraries (fragments_plugin_check PRIVATE fragments_core juce::juce_audio_utils juce::juce_recommended_config_flags)
  endif()
endif()
