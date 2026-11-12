# Native DSP tests: no JUCE needed (the DSP is plain C++).
#   cmake -S Tests -B build-tests -DCMAKE_BUILD_TYPE=Release
#   cmake --build build-tests
#   ctest --test-dir build-tests --output-on-failure
cmake_minimum_required(VERSION 3.22)
project(IRXDspTests LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
file(GLOB IRX_DSP_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/../Source/DSP/*.cpp)
add_executable(dsp_tests dsp_tests.cpp ${IRX_DSP_SOURCES})
target_include_directories(dsp_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../Source)
if(MSVC)
    target_compile_options(dsp_tests PRIVATE /O2 /W4)
else()
    target_compile_options(dsp_tests PRIVATE -O2 -Wall -Wextra)
endif()
enable_testing()
add_test(NAME dsp_tests COMMAND dsp_tests)
