# The panel as a picture, headless (Linux):  cmake -S tools/render -B build-render -DTZ_JUCE_DIR=/path/to/JUCE
cmake_minimum_required(VERSION 3.22)
project(TZRender VERSION 1.0.0 LANGUAGES C CXX)
set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()
set(TZ_JUCE_DIR "" CACHE PATH "a JUCE checkout (empty: from GitHub)")
if(TZ_JUCE_DIR)
    add_subdirectory(${TZ_JUCE_DIR} juce)
else()
    include(FetchContent)
    FetchContent_Declare(juce GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.9 GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(juce)
endif()
set(R ${CMAKE_CURRENT_SOURCE_DIR}/../..)
file(STRINGS ${R}/VERSION TZ_VERSION LIMIT_COUNT 1)
set(TZ_SOURCES ${R}/src/PluginProcessor.cpp ${R}/src/PluginEditor.cpp ${R}/src/Metal.cpp ${R}/dsp/timezone.c ${R}/dsp/params.c ${R}/dsp/presets.c)
file(GLOB TZ_FEET CONFIGURE_DEPENDS ${R}/art/feet/*.png)
juce_add_binary_data(TZRenderData SOURCES ${R}/fonts/SpaceGrotesk-Medium.ttf ${R}/fonts/SpaceGrotesk-Bold.ttf ${R}/fonts/JetBrainsMono-Bold.ttf
    ${R}/art/klar.jpg ${R}/art/neon.jpg ${R}/art/konfetti.jpg ${R}/art/chrom.jpg ${R}/art/sternstaub.jpg ${TZ_FEET})
set(TZ_DEFS
    JucePlugin_Name="TIMEZONE" JucePlugin_VersionString="${TZ_VERSION}" JucePlugin_IsSynth=0 JucePlugin_WantsMidiInput=1
    JucePlugin_ProducesMidiOutput=0 JucePlugin_IsMidiEffect=0 JucePlugin_EditorRequiresKeyboardFocus=0
    JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_ALSA=0 JUCE_JACK=0 JUCE_DISPLAY_SPLASH_SCREEN=0 JUCE_REPORT_APP_USAGE=0
    JUCE_USE_XRANDR=0 JUCE_USE_XINERAMA=0 JUCE_USE_XSHM=0 JUCE_USE_XRENDER=0 JUCE_USE_XCURSOR=0
    JUCE_MODAL_LOOPS_PERMITTED=0)

foreach(tool tz_render tz_ui_test tz_teaser tz_clip tz_metal_test tz_era_bench tz_feet)
    string(REPLACE "tz_" "" src ${tool})
    if(src STREQUAL "ui_test")
        set(src ui_test)
    endif()
    juce_add_console_app(${tool} PRODUCT_NAME "${tool}")
    target_sources(${tool} PRIVATE ${src}.cpp ${TZ_SOURCES})
    target_include_directories(${tool} PRIVATE ${R}/dsp ${R}/src)
    target_compile_definitions(${tool} PRIVATE ${TZ_DEFS})
    target_link_libraries(${tool} PRIVATE TZRenderData juce::juce_audio_utils juce::juce_recommended_config_flags)
endforeach()
