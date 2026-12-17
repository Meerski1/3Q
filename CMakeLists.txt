cmake_minimum_required(VERSION 3.22)
project(ThreeQ VERSION 1.0.0 LANGUAGES C CXX)

if(APPLE)
    enable_language(OBJC OBJCXX)
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "" FORCE)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "" FORCE)
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Download JUCE automatically
include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.4
    GIT_SHALLOW ON)
FetchContent_MakeAvailable(JUCE)

set(THREEQ_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND THREEQ_FORMATS AU)
endif()

juce_add_plugin(ThreeQ
    COMPANY_NAME "3Q"
    BUNDLE_ID "com.threeq.eq"
    PLUGIN_MANUFACTURER_CODE ThQq
    PLUGIN_CODE Th3q
    FORMATS ${THREEQ_FORMATS}
    PRODUCT_NAME "3Q"
    ICON_BIG "Resources/icon.png"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Fx EQ
    AU_MAIN_TYPE kAudioUnitType_Effect)

# Bubbly Fredoka font, built into the plugin
juce_add_binary_data(ThreeQData SOURCES
    Resources/Fredoka-SemiBold.ttf
    Resources/Fredoka-Bold.ttf)

target_sources(ThreeQ PRIVATE
    Source/UiFonts.cpp
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/Media.cpp
    Source/Presets.cpp
    Source/Views3D.cpp)

# Background video playback uses each OS's built-in video engine
if(WIN32)
    target_sources(ThreeQ PRIVATE Source/VideoDecoderWin.cpp)
    target_link_libraries(ThreeQ PRIVATE mfplat mfreadwrite mfuuid ole32)
elseif(APPLE)
    target_sources(ThreeQ PRIVATE Source/VideoDecoderMac.mm)
    target_link_libraries(ThreeQ PRIVATE "-framework AVFoundation" "-framework CoreMedia" "-framework CoreVideo")
else()
    target_sources(ThreeQ PRIVATE Source/VideoDecoderNone.cpp)
endif()

target_compile_definitions(ThreeQ PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(ThreeQ
    PRIVATE
        ThreeQData
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)
