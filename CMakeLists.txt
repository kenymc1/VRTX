cmake_minimum_required(VERSION 3.22)

project(CKT VERSION 0.3.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS version")
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
if(MSVC)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

option(CKT_BUILD_TESTS "Build the tests" ON)
option(CKT_BUILD_PLUGIN "Build the plugin itself" ON)
set(JUCE_SOURCE_DIR "" CACHE PATH "Optional path to a local JUCE checkout. Leave empty to download JUCE 8 automatically.")

if(JUCE_SOURCE_DIR)
    add_subdirectory(${JUCE_SOURCE_DIR} JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.10
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

set(CKT_DSP_SOURCES Source/dsp/Engine.cpp)

if(CKT_BUILD_PLUGIN)
    set(CKT_FORMATS VST3 Standalone)
    if(APPLE)
        list(APPEND CKT_FORMATS AU)
    endif()

    juce_add_plugin(VRTX
        PRODUCT_NAME "VRTX"
        COMPANY_NAME "McEastlandAudio"
        BUNDLE_ID com.mceastlandmedia.ckt
        ICON_BIG Resources/icon/vrtx-icon-1024.png
        ICON_SMALL Resources/icon/vrtx-icon-256.png
        PLUGIN_MANUFACTURER_CODE McEm
        PLUGIN_CODE Ckt1
        FORMATS ${CKT_FORMATS}
        IS_SYNTH FALSE
        NEEDS_MIDI_INPUT TRUE
        NEEDS_MIDI_OUTPUT FALSE
        IS_MIDI_EFFECT FALSE
        EDITOR_WANTS_KEYBOARD_FOCUS FALSE
        VST3_CATEGORIES Fx Delay Reverb
        AU_MAIN_TYPE kAudioUnitType_Effect
        COPY_PLUGIN_AFTER_BUILD FALSE)

    # Inter typeface (SIL Open Font License, see Resources/fonts/OFL.txt), embedded so VRTX looks the same on every computer.
    juce_add_binary_data(CktFonts SOURCES
        Resources/fonts/Inter-Regular.otf
        Resources/fonts/Inter-Medium.otf
        Resources/fonts/Inter-Bold.otf
        Resources/fonts/Inter-ExtraBold.otf
        Resources/fonts/InterDisplay-Black.otf
        Resources/fonts/Inter-Light.otf)

    target_sources(VRTX PRIVATE
        ${CKT_DSP_SOURCES}
        Source/PluginProcessor.cpp
        Source/PluginEditor.cpp
        Source/gui/CktLookAndFeel.cpp
        Source/gui/Widgets.cpp
        Source/gui/TopDisplay.cpp
        Source/gui/Ring.cpp
        Source/gui/Panels.cpp
        Source/gui/PresetBar.cpp
        Source/gui/AboutSplash.cpp)

    target_include_directories(VRTX PRIVATE Source)

    target_compile_definitions(VRTX PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_DISPLAY_SPLASH_SCREEN=0)

    target_link_libraries(VRTX
        PRIVATE
            CktFonts
            juce::juce_audio_utils
            juce::juce_dsp
        PUBLIC
            juce::juce_recommended_config_flags
            juce::juce_recommended_lto_flags
            juce::juce_recommended_warning_flags)
endif()

if(CKT_BUILD_TESTS)
    enable_testing()
    juce_add_console_app(CktDspTests PRODUCT_NAME "CktDspTests")
    target_sources(CktDspTests PRIVATE Tests/DspTests.cpp ${CKT_DSP_SOURCES})
    target_include_directories(CktDspTests PRIVATE Source)
    target_compile_definitions(CktDspTests PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_STANDALONE_APPLICATION=1)
    target_link_libraries(CktDspTests PRIVATE juce::juce_audio_basics
        juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
    add_test(NAME CktDspTests COMMAND CktDspTests)

    if(CKT_BUILD_PLUGIN)
        # Loads the built VST3 the way a DAW does (scan, instantiate, process, automate, save/restore, open editor).
        juce_add_console_app(CktHostTest PRODUCT_NAME "CktHostTest")
        target_sources(CktHostTest PRIVATE Tests/HostTest.cpp)
        target_compile_definitions(CktHostTest PRIVATE JUCE_PLUGINHOST_VST3=1 JUCE_MODAL_LOOPS_PERMITTED=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
        target_link_libraries(CktHostTest PRIVATE juce::juce_audio_processors juce::juce_gui_basics
            juce::juce_recommended_config_flags)

        # Opens VRTX's own window and checks the About splash: the logo opens it, Esc or a click closes it. Linux only.
        if(NOT APPLE AND NOT WIN32)
            juce_add_console_app(CktAboutTest PRODUCT_NAME "CktAboutTest")
            target_sources(CktAboutTest PRIVATE Tests/AboutTest.cpp)
            target_include_directories(CktAboutTest PRIVATE Source $<TARGET_PROPERTY:VRTX,INCLUDE_DIRECTORIES>)
            target_compile_definitions(CktAboutTest PRIVATE $<TARGET_PROPERTY:VRTX,COMPILE_DEFINITIONS> ABOUT_PROCESSOR=CktAudioProcessor)
            target_link_libraries(CktAboutTest PRIVATE VRTX CktFonts juce::juce_recommended_config_flags)
        endif()

        # Drives the processor itself: MIDI learn start to finish, the macros, and the touches a DAW records. Linux only.
        if(NOT APPLE AND NOT WIN32)
            juce_add_console_app(CktProcessorTest PRODUCT_NAME "CktProcessorTest")
            target_sources(CktProcessorTest PRIVATE Tests/ProcessorTest.cpp)
            target_include_directories(CktProcessorTest PRIVATE Source $<TARGET_PROPERTY:VRTX,INCLUDE_DIRECTORIES>)
            target_compile_definitions(CktProcessorTest PRIVATE $<TARGET_PROPERTY:VRTX,COMPILE_DEFINITIONS>)
            target_link_libraries(CktProcessorTest PRIVATE VRTX CktFonts juce::juce_recommended_config_flags)
        endif()

        # Draws the app icon from the logo code (Resources/icon is made with it).
        juce_add_console_app(CktIconRender PRODUCT_NAME "CktIconRender")
        target_sources(CktIconRender PRIVATE Tests/IconRender.cpp Source/gui/CktLookAndFeel.cpp)
        target_include_directories(CktIconRender PRIVATE Source)
        target_compile_definitions(CktIconRender PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
        target_link_libraries(CktIconRender PRIVATE CktFonts juce::juce_gui_basics juce::juce_recommended_config_flags)

        # Opens VRTX in a window with a drum loop playing, to look at the screen without a DAW.
        juce_add_console_app(CktUiPreview PRODUCT_NAME "CktUiPreview")
        target_sources(CktUiPreview PRIVATE Tests/UiPreview.cpp)
        target_compile_definitions(CktUiPreview PRIVATE JUCE_PLUGINHOST_VST3=1 JUCE_MODAL_LOOPS_PERMITTED=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
        target_link_libraries(CktUiPreview PRIVATE juce::juce_audio_processors juce::juce_gui_basics
            juce::juce_recommended_config_flags)
    endif()
endif()
