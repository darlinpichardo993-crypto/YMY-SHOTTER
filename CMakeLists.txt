cmake_minimum_required(VERSION 3.22)
project(ToneDraw VERSION 1.0.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(MSVC)
    add_compile_options(/utf-8)
endif()
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
option(TONEDRAW_TESTS "Build engine tests and UI snapshot tool" ON)

include(FetchContent)
FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.4 GIT_SHALLOW ON)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(ToneDraw
    PRODUCT_NAME "ToneDraw"
    COMPANY_NAME "YMY Records"
    PLUGIN_MANUFACTURER_CODE Ymyr
    PLUGIN_CODE Tndw
    BUNDLE_ID com.ymyrecords.tonedraw
    FORMATS VST3 Standalone
    VST3_CATEGORIES Fx Delay
    COPY_PLUGIN_AFTER_BUILD FALSE)

set(ENGINE Source/Engine/AudioEngine.cpp Source/Engine/EffectDSP.cpp Source/Engine/EffectManager.cpp
           Source/Engine/RegionManager.cpp Source/Engine/StateManager.cpp)
target_sources(ToneDraw PRIVATE Source/PluginProcessor.cpp Source/PluginEditor.cpp
               Source/UI/Timeline.cpp Source/UI/SidePanel.cpp ${ENGINE})
target_compile_definitions(ToneDraw PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0)
target_link_libraries(ToneDraw PRIVATE juce::juce_audio_utils juce::juce_dsp
                      PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)

if(TONEDRAW_TESTS)
    enable_testing()
    foreach(tool ToneDrawTests ToneDrawSnapshot)
        add_executable(${tool} Tools/${tool}.cpp)
        target_link_libraries(${tool} PRIVATE ToneDraw)
        target_include_directories(${tool} PRIVATE Source $<TARGET_PROPERTY:ToneDraw,INCLUDE_DIRECTORIES>)
        target_compile_definitions(${tool} PRIVATE $<TARGET_PROPERTY:ToneDraw,COMPILE_DEFINITIONS>)
    endforeach()
    add_test(NAME engine COMMAND ToneDrawTests)
endif()
