cmake_minimum_required(VERSION 3.22)
set(CMAKE_OSX_DEPLOYMENT_TARGET "10.15" CACHE STRING "Oldest macOS that can load the plugin")
project(UNIT3P VERSION 0.1.3 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release)
endif()

# Use a local JUCE with -DUNIT3P_JUCE_DIR=/path/to/JUCE, otherwise it is downloaded.
set(UNIT3P_JUCE_DIR "" CACHE PATH "Local JUCE folder")
if(UNIT3P_JUCE_DIR)
  add_subdirectory(${UNIT3P_JUCE_DIR} ${CMAKE_BINARY_DIR}/JUCE EXCLUDE_FROM_ALL)
else()
  include(FetchContent)
  FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.18-security GIT_SHALLOW TRUE)
  FetchContent_MakeAvailable(JUCE)
endif()

set(UNIT3P_FORMATS VST3 Standalone)
if(APPLE)
  list(APPEND UNIT3P_FORMATS AU)
endif()

juce_add_plugin(UNIT3P
  PRODUCT_NAME "UNIT 3P"
  COMPANY_NAME "Transistor Labs"
  COMPANY_WEBSITE "https://ticcoross.gumroad.com/"
  COMPANY_EMAIL "ticcoross@gmail.com"
  BUNDLE_ID com.transistorlabs.unit3p
  PLUGIN_MANUFACTURER_CODE TrLb
  PLUGIN_CODE Un3P
  FORMATS ${UNIT3P_FORMATS}
  IS_SYNTH TRUE
  NEEDS_MIDI_INPUT TRUE
  NEEDS_MIDI_OUTPUT FALSE
  VST3_CATEGORIES Instrument Synth
  AU_MAIN_TYPE kAudioUnitType_MusicDevice
  COPY_PLUGIN_AFTER_BUILD FALSE)

file(GLOB UNIT3P_RES CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/Resources/*.png ${CMAKE_SOURCE_DIR}/Resources/*.ttf ${CMAKE_SOURCE_DIR}/Resources/*.otf ${CMAKE_SOURCE_DIR}/Resources/FactorySounds.txt)
juce_add_binary_data(UNIT3PData SOURCES ${UNIT3P_RES})

target_sources(UNIT3P PRIVATE Source/Processor.cpp Source/Presets.cpp Source/Editor.cpp Source/Lcd.cpp Source/SeqView.cpp Source/Look.cpp)
target_compile_definitions(UNIT3P PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0)
if(MSVC)
  target_compile_options(UNIT3P PRIVATE /fp:fast)
else()
  target_compile_options(UNIT3P PRIVATE -fno-math-errno -fno-trapping-math -fassociative-math -freciprocal-math -fno-signed-zeros $<$<CONFIG:Release>:-O3>)
endif()
target_link_libraries(UNIT3P
  PRIVATE UNIT3PData juce::juce_audio_utils juce::juce_audio_processors juce::juce_gui_basics
  PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags)

option(UNIT3P_TESTS "Build the test program" OFF)
if(UNIT3P_TESTS)
  juce_add_console_app(UNIT3PTests PRODUCT_NAME "UNIT3PTests")
  target_sources(UNIT3PTests PRIVATE Tests/Tests.cpp Source/Processor.cpp Source/Presets.cpp Source/Editor.cpp Source/Lcd.cpp Source/SeqView.cpp Source/Look.cpp)
  target_compile_definitions(UNIT3PTests PRIVATE UNIT3P_TESTING=1 JUCE_MODAL_LOOPS_PERMITTED=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0
    JucePlugin_Name="UNIT 3P" JucePlugin_VersionString="${PROJECT_VERSION}" JucePlugin_IsSynth=1 JucePlugin_WantsMidiInput=1 JucePlugin_ProducesMidiOutput=0 JucePlugin_IsMidiEffect=0)
  target_compile_options(UNIT3PTests PRIVATE "$<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-O3;-fno-math-errno;-fno-trapping-math;-fassociative-math;-freciprocal-math;-fno-signed-zeros>")
  if(MSVC)
    target_link_options(UNIT3PTests PRIVATE /STACK:33554432)   # the test program holds many plugins at once; Windows gives 1 MB by default
  endif()
  target_link_libraries(UNIT3PTests PRIVATE UNIT3PData juce::juce_audio_utils juce::juce_audio_processors juce::juce_gui_basics juce::juce_recommended_config_flags)
endif()
