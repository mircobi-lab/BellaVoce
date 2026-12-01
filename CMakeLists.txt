cmake_minimum_required(VERSION 3.22)

# MBStudio91 BellaVoce - modellazione della voce in sei blocchi, motore scritto da zero.
project(BellaVoce VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

if(APPLE)
    if(NOT CMAKE_OSX_ARCHITECTURES)
        set(CMAKE_OSX_ARCHITECTURES "x86_64;arm64" CACHE STRING "" FORCE)
    endif()
    if(NOT CMAKE_OSX_DEPLOYMENT_TARGET)
        set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "" FORCE)
    endif()
endif()

include(FetchContent)
set(JUCE_DIR "" CACHE PATH "Percorso di una copia locale di JUCE")
if(JUCE_DIR AND EXISTS "${JUCE_DIR}/CMakeLists.txt")
    add_subdirectory("${JUCE_DIR}" JUCE)
else()
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 9.0.5
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

# Motore senza JUCE: serve anche allo strumento di prova
add_library(bellavoce_engine STATIC Source/VoiceEngine.cpp)
target_include_directories(bellavoce_engine PUBLIC Source)
target_compile_definitions(bellavoce_engine PUBLIC _USE_MATH_DEFINES)

add_executable(bellavoce_render tools/render.cpp)
target_link_libraries(bellavoce_render PRIVATE bellavoce_engine)

set(BV_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND BV_FORMATS AU)
endif()

juce_add_plugin(BellaVoce
    COMPANY_NAME "MBStudio91"
    COMPANY_WEBSITE "https://mbstudio91.fun"
    BUNDLE_ID "fun.mbstudio91.bellavoce"
    PRODUCT_NAME "BellaVoce"
    VERSION ${PROJECT_VERSION}
    PLUGIN_MANUFACTURER_CODE Mbst
    PLUGIN_CODE Mbvc
    FORMATS ${BV_FORMATS}
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Fx Pitch Shift
    AU_MAIN_TYPE kAudioUnitType_Effect
    HARDENED_RUNTIME_ENABLED TRUE
    ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/Assets/brand/bellavoce_icon.png")

include(MBStudioUI/MBStudioUI.cmake)
mbstudio_ui_add(BellaVoce)

set(BV_SOURCES Source/PluginProcessor.cpp Source/PluginEditor.cpp)
target_sources(BellaVoce PRIVATE ${BV_SOURCES})

target_compile_definitions(BellaVoce PUBLIC
    JUCE_USE_MP3AUDIOFORMAT=1
    JUCE_USE_FLAC=1
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_JACK=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_REPORT_APP_USAGE=0)

target_link_libraries(BellaVoce
    PRIVATE
        bellavoce_engine
        juce::juce_audio_utils
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags)

# Prova del pannello senza DAW (solo per lo sviluppo)
option(BV_SNAPSHOT "Compila lo strumento di prova del pannello" OFF)
if(BV_SNAPSHOT)
    juce_add_gui_app(BellaVoceSnapshot PRODUCT_NAME "BellaVoce Snapshot")
    mbstudio_ui_add(BellaVoceSnapshot)
    target_sources(BellaVoceSnapshot PRIVATE tools/snapshot.cpp ${BV_SOURCES})
    target_compile_definitions(BellaVoceSnapshot PRIVATE JUCE_MODAL_LOOPS_PERMITTED=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0
        JUCE_USE_MP3AUDIOFORMAT=1 JUCE_USE_FLAC=1 JucePlugin_Name="BellaVoce" JucePlugin_IsSynth=0 JucePlugin_WantsMidiInput=0 JucePlugin_ProducesMidiOutput=0 JucePlugin_IsMidiEffect=0)
    target_link_libraries(BellaVoceSnapshot PRIVATE bellavoce_engine juce::juce_audio_utils)
endif()
