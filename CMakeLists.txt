cmake_minimum_required(VERSION 3.22)

project(UTILITYZER VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Visual Studio: build the C/C++ runtime into the plug-in (/MT). Otherwise UTILITYZER.vst3 needs the
# "Microsoft Visual C++ Redistributable" (MSVCP140.dll, VCRUNTIME140.dll), and a DAW on a PC without
# it can't load the plug-in. Set before JUCE and every target, so all the code uses the same runtime.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

# ---------------------------------------------------------------------------
# JUCE
#   Default: downloaded automatically (needs git + internet on first configure).
#   Offline / custom: cmake -DAUDIOCOLOR_JUCE_DIR=/path/to/JUCE ...
# ---------------------------------------------------------------------------
set(AUDIOCOLOR_JUCE_DIR "" CACHE PATH "Path to a local JUCE checkout (optional)")
set(AUDIOCOLOR_JUCE_TAG "8.0.4" CACHE STRING "JUCE git tag to download when no local checkout is given")

# One small fix to JUCE's VST3 wrapper (patches/): a host sending more samples than it announced
# (outside the VST3 contract) overflowed a buffer inside JUCE; with the patch the buffer grows.
set(AUDIOCOLOR_JUCE_PATCH ${CMAKE_CURRENT_SOURCE_DIR}/patches/juce-vst3-oversized-blocks.patch)

if(AUDIOCOLOR_JUCE_DIR)
    execute_process(COMMAND ${CMAKE_COMMAND} -DPATCH=${AUDIOCOLOR_JUCE_PATCH} -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/ApplyPatch.cmake
                    WORKING_DIRECTORY ${AUDIOCOLOR_JUCE_DIR})
    add_subdirectory(${AUDIOCOLOR_JUCE_DIR} ${CMAKE_BINARY_DIR}/JUCE EXCLUDE_FROM_ALL)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG        ${AUDIOCOLOR_JUCE_TAG}
        GIT_SHALLOW    ON
        PATCH_COMMAND  ${CMAKE_COMMAND} -DPATCH=${AUDIOCOLOR_JUCE_PATCH} -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/ApplyPatch.cmake
        UPDATE_DISCONNECTED ON)
    FetchContent_MakeAvailable(JUCE)
endif()

# Embedded fonts (SIL Open Font License, see Resources/Fonts/OFL-*.txt) and the genre library
file(GLOB AUDIOCOLOR_GENRE_FILES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/Resources/Genres/genres_*.txt)
list(SORT AUDIOCOLOR_GENRE_FILES)
juce_add_binary_data(AudioColorAssets
    HEADER_NAME AudioColorAssets.h
    NAMESPACE   AudioColorAssets
    SOURCES
        Resources/Fonts/ChakraPetch-SemiBold.ttf
        Resources/Fonts/ChakraPetch-Bold.ttf
        Resources/Fonts/Oxanium-SemiBold.ttf
        ${AUDIOCOLOR_GENRE_FILES})

option(AUDIOCOLOR_BUILD_TESTS "Build the DSP unit tests and snapshot tool" ON)

# ---------------------------------------------------------------------------
# Plugin
# ---------------------------------------------------------------------------
# The VST3 moduleinfo.json helper must run on the build machine; skip it when cross-compiling
# with MinGW (the file is optional for hosts).
if(MINGW OR CMAKE_CROSSCOMPILING)
    set(AUDIOCOLOR_VST3_MANIFEST FALSE)
else()
    set(AUDIOCOLOR_VST3_MANIFEST TRUE)
endif()

# Reference-song lookups (oEmbed / iTunes lookup over HTTPS): WinINet on Windows, NSURLSession on
# macOS, libcurl on Linux when its development package is installed (otherwise lookups are skipped).
# On Linux libcurl isn't linked: JUCE opens it when a lookup runs (JUCE_LOAD_CURL_SYMBOLS_LAZILY),
# so the plug-in loads on systems without libcurl.so.4 (a fresh Ubuntu desktop may only have
# libcurl-gnutls) and with any distribution's libcurl build. Only the headers are needed to build.
set(AUDIOCOLOR_USE_CURL 0)
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    find_package(PkgConfig QUIET)
    if(PkgConfig_FOUND)
        pkg_check_modules(AUDIOCOLOR_CURL QUIET libcurl)
        if(AUDIOCOLOR_CURL_FOUND)
            set(AUDIOCOLOR_USE_CURL 1)
        endif()
    endif()
endif()

# UTILITYZER by AudioColor. The manufacturer and plug-in codes are those of the pre-release builds
# (named AudioColor): they make the VST3 class ID, so sessions saved with those builds still load.
juce_add_plugin(UTILITYZER
    VERSION                     ${PROJECT_VERSION}
    COMPANY_NAME                "AudioColor"
    COMPANY_COPYRIGHT           "Copyright (c) 2026 AudioColor"
    COMPANY_WEBSITE             "https://github.com/BlueFrozen/UTILITYZER"
    BUNDLE_ID                   "com.audiocolor.utilityzer"
    DESCRIPTION                 "Master-bus analyzer and utility"
    PLUGIN_MANUFACTURER_CODE    Aclr
    PLUGIN_CODE                 Acan
    FORMATS                     VST3 Standalone
    PRODUCT_NAME                "UTILITYZER"              # UTILITYZER.vst3
    PLUGIN_NAME                 "UTILITYZER"              # the name your DAW shows (vendor: AudioColor)
    IS_SYNTH                    FALSE
    NEEDS_MIDI_INPUT            FALSE
    NEEDS_MIDI_OUTPUT           FALSE
    IS_MIDI_EFFECT              FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD     FALSE
    VST3_CATEGORIES             Fx Analyzer
    VST3_AUTO_MANIFEST          ${AUDIOCOLOR_VST3_MANIFEST})

set(AUDIOCOLOR_SOURCES
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/gui/AnalysisHub.cpp
    Source/gui/SpectrumView.cpp
    Source/gui/ScopeView.cpp
    Source/gui/LoudnessPanel.cpp
    Source/gui/BandStrip.cpp
    Source/gui/BassPanel.cpp
    Source/gui/CoachPanel.cpp
    Source/gui/PreviewPanel.cpp
    Source/gui/UtilityPanel.cpp
    Source/gui/WidthPanel.cpp
    Source/gui/VectorScope.cpp
    Source/gui/ChainPanel.cpp
    Source/gui/DeltaPanel.cpp
    Source/gui/ReferenceDialog.cpp
    Source/gui/GenreBrowser.cpp
    Source/gui/ConfirmBox.cpp
    Source/gui/ABPanel.cpp
    Source/gui/SystemPanel.cpp
    Source/gui/HelpTexts.cpp
    Source/gui/HelpBubble.cpp
    Source/gui/ScalePanel.cpp
    Source/coach/ReferenceSession.cpp
    Source/coach/GenreTaxonomy.cpp
    Source/coach/ReferencePlayer.cpp
    Source/system/SystemSecurity.cpp)

target_sources(UTILITYZER PRIVATE ${AUDIOCOLOR_SOURCES})
target_include_directories(UTILITYZER PRIVATE Source)
if(AUDIOCOLOR_USE_CURL)
    target_include_directories(UTILITYZER PRIVATE ${AUDIOCOLOR_CURL_INCLUDE_DIRS})
endif()

set(AUDIOCOLOR_DEFINITIONS
    AUDIOCOLOR_VERSION="${PROJECT_VERSION}"
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=${AUDIOCOLOR_USE_CURL}
    JUCE_LOAD_CURL_SYMBOLS_LAZILY=1
    JUCE_USE_MP3AUDIOFORMAT=1
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_REPORT_APP_USAGE=0)

target_compile_definitions(UTILITYZER PUBLIC ${AUDIOCOLOR_DEFINITIONS})

target_link_libraries(UTILITYZER
    PRIVATE
        AudioColorAssets
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

if(MINGW)
    # Self-contained DLL: no libstdc++/libgcc/winpthread runtime DLLs needed on the user's machine
    target_link_options(UTILITYZER PUBLIC -static -static-libgcc -static-libstdc++)
    # Windows exploit mitigations GNU ld can set: ASLR (64-bit high entropy) + DEP
    target_link_options(UTILITYZER PUBLIC -Wl,--dynamicbase -Wl,--high-entropy-va -Wl,--nxcompat)
endif()

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    # Release binaries carry nothing about the build machine: source paths relative, and (Windows /
    # Linux) no symbol table or debug sections - smaller files, same code
    target_compile_options(UTILITYZER PUBLIC -ffile-prefix-map=${CMAKE_SOURCE_DIR}=.)
    if(NOT APPLE)
        target_link_options(UTILITYZER PUBLIC $<$<CONFIG:Release>:-s>)
    endif()
endif()

if(MSVC)
    # Windows security hardening (official MSVC builds). UTILITYZER is a user-mode plug-in DLL with no
    # drivers, so it already runs with Memory integrity (HVCI) and TPM 2.0 machines; these flags add the
    # user-mode mitigations Windows Security checks for:
    #   /guard:cf      Control Flow Guard
    #   /CETCOMPAT     compatible with hardware-enforced stack protection (Intel CET / AMD shadow stack)
    #   /DYNAMICBASE + /HIGHENTROPYVA  ASLR,  /NXCOMPAT  DEP
    target_compile_options(UTILITYZER PUBLIC /guard:cf)
    target_link_options(UTILITYZER PUBLIC /guard:cf /CETCOMPAT /DYNAMICBASE /HIGHENTROPYVA /NXCOMPAT)
endif()

# ---------------------------------------------------------------------------
# Tests + headless snapshot renderer (developer tools, not shipped). A MinGW cross-build makes them
# as Windows executables too, to run the Windows code under Wine.
# ---------------------------------------------------------------------------
if(AUDIOCOLOR_BUILD_TESTS AND (NOT CMAKE_CROSSCOMPILING OR MINGW))
    juce_add_console_app(AudioColorTests PRODUCT_NAME "AudioColorTests")
    target_sources(AudioColorTests PRIVATE Tests/DspTests.cpp Source/coach/ReferenceSession.cpp Source/coach/GenreTaxonomy.cpp
                   Source/coach/ReferencePlayer.cpp Source/system/SystemSecurity.cpp)
    target_include_directories(AudioColorTests PRIVATE Source)
    target_compile_definitions(AudioColorTests PRIVATE ${AUDIOCOLOR_DEFINITIONS})
    target_link_libraries(AudioColorTests PRIVATE AudioColorAssets juce::juce_audio_basics juce::juce_audio_formats juce::juce_dsp
                          juce::juce_data_structures
                          PUBLIC juce::juce_recommended_config_flags)

    juce_add_console_app(AudioColorHostTest PRODUCT_NAME "AudioColorHostTest")
    target_sources(AudioColorHostTest PRIVATE Tests/HostTest.cpp)
    target_compile_definitions(AudioColorHostTest PRIVATE ${AUDIOCOLOR_DEFINITIONS}
        JUCE_PLUGINHOST_VST3=1 JUCE_MODAL_LOOPS_PERMITTED=1)
    target_link_libraries(AudioColorHostTest PRIVATE juce::juce_audio_processors juce::juce_gui_basics
                          PUBLIC juce::juce_recommended_config_flags)

    juce_add_gui_app(AudioColorSnapshot PRODUCT_NAME "AudioColorSnapshot")
    target_sources(AudioColorSnapshot PRIVATE Tests/RenderSnapshot.cpp Tests/ProcessorTests.cpp Tests/BrowserTests.cpp Tests/MonkeyTest.cpp ${AUDIOCOLOR_SOURCES})
    target_include_directories(AudioColorSnapshot PRIVATE Source)
    target_compile_definitions(AudioColorSnapshot PRIVATE ${AUDIOCOLOR_DEFINITIONS}
        JucePlugin_Name="UTILITYZER" AUDIOCOLOR_SNAPSHOT_TOOL=1 JUCE_MODAL_LOOPS_PERMITTED=1)
    target_link_libraries(AudioColorSnapshot PRIVATE AudioColorAssets juce::juce_audio_utils juce::juce_dsp
                          PUBLIC juce::juce_recommended_config_flags)

    if(AUDIOCOLOR_USE_CURL)
        foreach(tool AudioColorTests AudioColorHostTest AudioColorSnapshot)
            target_include_directories(${tool} PRIVATE ${AUDIOCOLOR_CURL_INCLUDE_DIRS})
        endforeach()
    endif()
    if(MINGW)
        foreach(tool AudioColorTests AudioColorHostTest AudioColorSnapshot)
            target_link_options(${tool} PRIVATE -static -static-libgcc -static-libstdc++)
        endforeach()
    endif()
    if(WIN32)
        # a console program on Windows too: test output goes to the console and the shell waits for it
        set_target_properties(AudioColorSnapshot PROPERTIES WIN32_EXECUTABLE FALSE)
        target_compile_definitions(AudioColorSnapshot PRIVATE _CONSOLE)
    endif()
endif()
