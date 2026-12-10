cmake_minimum_required(VERSION 3.22)
project(Xenochord VERSION 1.0.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_OSX_DEPLOYMENT_TARGET)
  set(CMAKE_OSX_DEPLOYMENT_TARGET "10.15" CACHE STRING "Minimum macOS version")
endif()

# JUCE location: XENOCHORD_JUCE_DIR, then ./JUCE, otherwise download JUCE 8.
# (JUCE 8 can't be built with MinGW; the Linux->Windows cross build uses JUCE 7.0.12.)
set(XENOCHORD_JUCE_DIR "" CACHE PATH "Path to a JUCE checkout")
if(XENOCHORD_JUCE_DIR)
  add_subdirectory(${XENOCHORD_JUCE_DIR} ${CMAKE_BINARY_DIR}/JUCE)
elseif(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/JUCE/CMakeLists.txt")
  add_subdirectory(JUCE)
else()
  include(FetchContent)
  FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.4 GIT_SHALLOW TRUE)
  FetchContent_MakeAvailable(JUCE)
endif()

option(XENOCHORD_BUILD_TOOLS "Build the headless render/test tool" OFF)

# The VST3 manifest helper can't run on the build machine when cross-compiling.
set(XENOCHORD_VST3_MANIFEST TRUE)
if(CMAKE_CROSSCOMPILING)
  set(XENOCHORD_VST3_MANIFEST FALSE)
endif()

set(XENOCHORD_FORMATS VST3 Standalone)
if(APPLE)
  list(APPEND XENOCHORD_FORMATS AU)   # Audio Unit for Logic / Live / etc. on macOS
endif()

juce_add_plugin(Xenochord
  COMPANY_NAME "Xenochord"
  PRODUCT_NAME "Xenochord"
  PLUGIN_MANUFACTURER_CODE Xnch
  PLUGIN_CODE Xnc1
  FORMATS ${XENOCHORD_FORMATS}
  BUNDLE_ID com.xenochord.xenochord
  AU_MAIN_TYPE kAudioUnitType_MusicDevice
  IS_SYNTH TRUE
  NEEDS_MIDI_INPUT TRUE
  NEEDS_MIDI_OUTPUT TRUE
  IS_MIDI_EFFECT FALSE
  EDITOR_WANTS_KEYBOARD_FOCUS FALSE
  COPY_PLUGIN_AFTER_BUILD FALSE
  VST3_CATEGORIES Instrument Synth
  VST3_AUTO_MANIFEST ${XENOCHORD_VST3_MANIFEST})

target_sources(Xenochord PRIVATE Source/PluginProcessor.cpp Source/PluginEditor.cpp Source/StepSeqView.cpp ThirdParty/MTS-ESP/libMTSMaster.cpp)

target_compile_definitions(Xenochord PUBLIC
  JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(Xenochord
  PRIVATE juce::juce_audio_utils juce::juce_dsp
  PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)

if(MSVC)
  target_compile_options(Xenochord PRIVATE /bigobj)
endif()
if(UNIX AND NOT APPLE)
  target_link_libraries(Xenochord PRIVATE ${CMAKE_DL_LIBS})
endif()
if(MINGW)
  target_compile_options(Xenochord PRIVATE -Wa,-mbig-obj)
  # Self-contained binaries: no MinGW runtime DLLs needed on the user's PC
  foreach(t Xenochord_VST3 Xenochord_Standalone)
    target_link_options(${t} PRIVATE -static -static-libgcc -static-libstdc++ -s)
  endforeach()
endif()

if(XENOCHORD_BUILD_TOOLS)
  juce_add_console_app(XenoRender PRODUCT_NAME "XenoRender")
  target_sources(XenoRender PRIVATE tools/RenderDemo.cpp Source/PluginProcessor.cpp Source/PluginEditor.cpp Source/StepSeqView.cpp ThirdParty/MTS-ESP/libMTSMaster.cpp)
  target_include_directories(XenoRender PRIVATE Source)
  target_compile_definitions(XenoRender PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JucePlugin_Build_Standalone=0 JUCE_MODAL_LOOPS_PERMITTED=1)
  target_link_libraries(XenoRender PRIVATE ${CMAKE_DL_LIBS} juce::juce_audio_utils juce::juce_dsp juce::juce_gui_basics
                        PUBLIC juce::juce_recommended_config_flags)
endif()
