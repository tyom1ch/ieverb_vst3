cmake_minimum_required(VERSION 3.22)

project(InternetReverbExplorer VERSION 6.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

include(FetchContent)

# Pinned JUCE version: repeatable build, no manual SDK setup.
FetchContent_Declare(
    juce
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.15
    GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(juce)

juce_add_plugin(InternetReverbExplorer
    COMPANY_NAME "PTU Audio"
    BUNDLE_ID "com.ptuaudio.internetreverbexplorer"
    PLUGIN_MANUFACTURER_CODE PTUa
    PLUGIN_CODE IRX6
    FORMATS VST3 Standalone
    PRODUCT_NAME "Internet Reverb Explorer"
    DESCRIPTION "Multi-mode reverb in an Internet Explorer 6 window"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Fx Reverb Stereo
)

file(GLOB IRX_ASSETS CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/Assets/Banners/*.png"
    "${CMAKE_CURRENT_SOURCE_DIR}/Assets/Icons/*.png")
juce_add_binary_data(IRXAssets SOURCES ${IRX_ASSETS})

juce_generate_juce_header(InternetReverbExplorer)

# Pure C++ DSP (also built natively by the tests, no JUCE dependency).
add_library(irx_dsp STATIC
    Source/DSP/EngineFactory.cpp
    Source/DSP/RoomEngine.cpp
    Source/DSP/HallEngine.cpp
    Source/DSP/PlateEngine.cpp
    Source/DSP/VintageEngine.cpp
    Source/DSP/ShimmerEngine.cpp
    Source/DSP/InfiniteEngine.cpp
    Source/DSP/AmbientEngine.cpp
    Source/DSP/ExperimentalEngine.cpp)
target_include_directories(irx_dsp PUBLIC Source)
set_target_properties(irx_dsp PROPERTIES POSITION_INDEPENDENT_CODE ON)
if(MSVC)
    target_compile_options(irx_dsp PRIVATE /fp:fast /W4)
else()
    target_compile_options(irx_dsp PRIVATE -O2 -Wall -Wextra)
endif()

target_sources(InternetReverbExplorer PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginProcessor.h
    Source/PluginEditor.cpp
    Source/PluginEditor.h
    Source/Parameters.h
    Source/NavigationHistory.h
    Source/Presets/FactoryPresets.cpp
    Source/Presets/FactoryPresets.h
    Source/Presets/PresetManager.cpp
    Source/Presets/PresetManager.h
    Source/GUI/Layout.h
    Source/GUI/XPStyle.cpp
    Source/GUI/XPStyle.h
    Source/GUI/BrowserChrome.cpp
    Source/GUI/BrowserChrome.h
    Source/GUI/ExplorerBar.cpp
    Source/GUI/ExplorerBar.h
    Source/GUI/ReverbControls.cpp
    Source/GUI/ReverbControls.h
    Source/GUI/TailVisualizer.cpp
    Source/GUI/TailVisualizer.h
    Source/GUI/Dialogs.cpp
    Source/GUI/Dialogs.h
    Source/GUI/InternetOptions.cpp
    Source/GUI/InternetOptions.h
)

if(MSVC)
    target_compile_options(InternetReverbExplorer PRIVATE /utf-8)
endif()

target_compile_definitions(InternetReverbExplorer PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
)

target_link_libraries(InternetReverbExplorer PRIVATE
    irx_dsp
    IRXAssets
    juce::juce_audio_utils
    juce::juce_dsp
    PUBLIC
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags
    juce::juce_recommended_warning_flags
)

# Native DSP tests: cmake -DIRX_BUILD_TESTS=ON
option(IRX_BUILD_TESTS "Build native DSP tests" OFF)
if(IRX_BUILD_TESTS)
    enable_testing()
    add_executable(dsp_tests Tests/dsp_tests.cpp)
    target_link_libraries(dsp_tests PRIVATE irx_dsp)
    add_test(NAME dsp_tests COMMAND dsp_tests)
endif()
