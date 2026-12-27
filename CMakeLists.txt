cmake_minimum_required(VERSION 3.22)
project(DrowzyAntiHarsh VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
# Runtime estático: el VST3 no exige instalar el redistribuible de Visual C++
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
if(MSVC)
  add_compile_options(/utf-8)
endif()

option(DAH_LTO "Optimización en tiempo de enlace" ON)
set(JUCE_PATH "" CACHE PATH "Carpeta local de JUCE (opcional)")

include(FetchContent)
if(JUCE_PATH)
  add_subdirectory(${JUCE_PATH} JUCE)
else()
  FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 9.0.7
    GIT_SHALLOW TRUE)
  FetchContent_MakeAvailable(JUCE)
endif()

# Motor DSP sin dependencias de JUCE
add_library(pffft STATIC third_party/pffft/pffft.c third_party/pffft/pffft_common.c)
target_include_directories(pffft PUBLIC third_party/pffft PRIVATE third_party/pffft/pffft)
# Imprescindible en Windows: sin esto PFFFT se declara como importada de una DLL y Visual Studio falla
target_compile_definitions(pffft PUBLIC PFFFT_STATIC_DEFINE PRIVATE _USE_MATH_DEFINES)
if(MSVC)
  target_compile_options(pffft PRIVATE /FImalloc.h)   # _alloca
endif()
if(NOT MSVC)
  target_link_libraries(pffft PUBLIC m)
endif()

add_library(dah_dsp STATIC Source/dsp/Engine.cpp Source/dsp/Detector.cpp)
target_include_directories(dah_dsp PUBLIC Source)
target_link_libraries(dah_dsp PUBLIC pffft)

juce_add_binary_data(DahAssets SOURCES
  Assets/mascot.png
  Assets/Rajdhani-Bold.ttf
  Assets/Rajdhani-SemiBold.ttf)

juce_add_plugin(DrowzyAntiHarsh
  COMPANY_NAME "Drowzy The Producer"
  BUNDLE_ID com.drowzytheproducer.antiharsh
  PLUGIN_MANUFACTURER_CODE Drwz
  PLUGIN_CODE Dahr
  FORMATS VST3
  PRODUCT_NAME "Drowzy Anti-Harsh"
  VST3_CATEGORIES Fx EQ Dynamics
  IS_SYNTH FALSE
  NEEDS_MIDI_INPUT FALSE
  COPY_PLUGIN_AFTER_BUILD FALSE)

target_sources(DrowzyAntiHarsh PRIVATE
  Source/PluginProcessor.cpp
  Source/PluginEditor.cpp
  Source/ui/Analyzer.cpp)

target_compile_definitions(DrowzyAntiHarsh PUBLIC
  JUCE_WEB_BROWSER=0
  JUCE_USE_CURL=0
  JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(DrowzyAntiHarsh
  PRIVATE DahAssets juce::juce_audio_utils
  PUBLIC dah_dsp juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
if(DAH_LTO)
  target_link_libraries(DrowzyAntiHarsh PUBLIC juce::juce_recommended_lto_flags)
endif()

# Pruebas
enable_testing()
add_executable(dsp_tests Tests/dsp_tests.cpp)
target_link_libraries(dsp_tests PRIVATE dah_dsp)
add_test(NAME dsp COMMAND dsp_tests)

add_executable(plugin_tests Tests/plugin_tests.cpp)
# Reutiliza el código ya compilado del plugin (sin recompilar los módulos de JUCE)
target_link_libraries(plugin_tests PRIVATE DrowzyAntiHarsh DahAssets)
target_compile_definitions(plugin_tests PRIVATE $<TARGET_PROPERTY:DrowzyAntiHarsh,COMPILE_DEFINITIONS>)
target_include_directories(plugin_tests PRIVATE $<TARGET_PROPERTY:DrowzyAntiHarsh,INCLUDE_DIRECTORIES>)
add_test(NAME plugin COMMAND plugin_tests ${CMAKE_BINARY_DIR}/captura-interfaz.png)
