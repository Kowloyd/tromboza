cmake_minimum_required(VERSION 3.22)

# One build for Intel and Apple Silicon Macs. Must come before project().
set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "")
if(NOT CMAKE_OSX_ARCHITECTURES)      # ignored outside macOS
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "")
endif()

project(Tromboza VERSION 1.0.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()

option(TROMBOZA_BUILD_PLUGIN "Build the plugin (needs JUCE)" ON)
option(TROMBOZA_COPY "Copy the plugin into the system plugin folder after building" OFF)
set(JUCE_PATH "" CACHE PATH "Local JUCE checkout; when empty JUCE is downloaded")

# SuperSaw engine from MONOLITH, unchanged. Plain C++, no JUCE.
add_library(monolith_supersaw STATIC ThirdParty/Monolith/src/SuperSawEngine.cpp)
target_include_directories(monolith_supersaw PUBLIC ThirdParty/Monolith/include)
set_target_properties(monolith_supersaw PROPERTIES POSITION_INDEPENDENT_CODE ON CXX_VISIBILITY_PRESET hidden)

enable_testing()
add_executable(rig_test Tests/rig_test.cpp)
target_link_libraries(rig_test PRIVATE monolith_supersaw)
if(MSVC)      # the test keeps many whole instruments on the stack; Windows gives 1 MB by default
    target_link_options(rig_test PRIVATE /STACK:16777216)
endif()
add_test(NAME rig COMMAND rig_test)
add_executable(engine_test Tests/engine_test.cpp)
add_test(NAME engine COMMAND engine_test)
add_executable(calibrate EXCLUDE_FROM_ALL Tests/calibrate.cpp)

if(TROMBOZA_BUILD_PLUGIN)
    if(JUCE_PATH)
        add_subdirectory("${JUCE_PATH}" JUCE EXCLUDE_FROM_ALL)
    else()
        include(FetchContent)
        FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 9.0.7 GIT_SHALLOW ON)
        FetchContent_MakeAvailable(JUCE)
    endif()

    set(TROMBOZA_FORMATS VST3 Standalone)
    if(APPLE)
        list(APPEND TROMBOZA_FORMATS AU)
    endif()

    juce_add_plugin(Tromboza
        PRODUCT_NAME "TROMBOZA"
        COMPANY_NAME "Tromboza Audio"
        BUNDLE_ID com.trombozaaudio.tromboza
        PLUGIN_MANUFACTURER_CODE Trbz
        PLUGIN_CODE Trb1
        FORMATS ${TROMBOZA_FORMATS}
        IS_SYNTH TRUE
        NEEDS_MIDI_INPUT TRUE
        VST3_CATEGORIES Instrument Synth
        AU_MAIN_TYPE kAudioUnitType_MusicDevice
        COPY_PLUGIN_AFTER_BUILD ${TROMBOZA_COPY})

    target_sources(Tromboza PRIVATE Source/Processor.cpp Source/Editor.cpp)
    target_compile_definitions(Tromboza PUBLIC
        JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0)
    target_link_libraries(Tromboza
        PRIVATE juce::juce_audio_utils monolith_supersaw
        PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)

    # Loads the plugin class without a DAW: renders MIDI, checks state recall, draws the window to a PNG.
    option(TROMBOZA_PLUGIN_TEST "Build the headless plugin test" OFF)
    if(TROMBOZA_PLUGIN_TEST)
        add_executable(plugin_test Tests/plugin_test.cpp)
        target_link_libraries(plugin_test PRIVATE Tromboza monolith_supersaw)
        target_include_directories(plugin_test PRIVATE $<TARGET_PROPERTY:Tromboza,INCLUDE_DIRECTORIES>)
        target_compile_definitions(plugin_test PRIVATE $<TARGET_PROPERTY:Tromboza,COMPILE_DEFINITIONS>)
    endif()
endif()
