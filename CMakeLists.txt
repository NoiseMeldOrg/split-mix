cmake_minimum_required(VERSION 3.22)

# The version lives in one place: the VERSION file at the repo root.
file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/VERSION" SPLIT_MIX_VERSION LIMIT_COUNT 1)

# Mac: Apple silicon and Intel in one file, from macOS 11 up.
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Oldest macOS Split Mix runs on")
if(APPLE AND NOT CMAKE_OSX_ARCHITECTURES)
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "Mac chips to build for")
endif()

project(SplitMix VERSION ${SPLIT_MIX_VERSION} LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

# Use ccache when it is installed, to make rebuilds fast, unless the build asked for another
# launcher (the Windows build on GitHub passes sccache; a ccache on its path must not win).
find_program(CCACHE_PROGRAM ccache)
if(CCACHE_PROGRAM AND NOT CMAKE_CXX_COMPILER_LAUNCHER)
    set(CMAKE_C_COMPILER_LAUNCHER "${CCACHE_PROGRAM}")
    set(CMAKE_CXX_COMPILER_LAUNCHER "${CCACHE_PROGRAM}")
endif()

# Windows: stop windows.h defining min and max as macros (they break std::min in NAM's resampler).
if(WIN32)
    add_compile_definitions(NOMINMAX)
endif()

add_subdirectory(libs/JUCE)
add_subdirectory(libs/clap-juce-extensions EXCLUDE_FROM_ALL)

set(SPLIT_MIX_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND SPLIT_MIX_FORMATS AU)
endif()
if(UNIX AND NOT APPLE)
    list(APPEND SPLIT_MIX_FORMATS LV2)
endif()

# The identity below must never change after phase 1.
# Saved projects in every DAW find the plugin by these codes and ids.
juce_add_plugin(SplitMix
    PRODUCT_NAME "Split Mix"
    COMPANY_NAME "Noise Meld"
    COMPANY_WEBSITE "https://noisemeld.com"
    BUNDLE_ID "com.noisemeld.splitmix"
    PLUGIN_MANUFACTURER_CODE Nmld
    PLUGIN_CODE Spmx
    DESCRIPTION "One synth, played clean, through an amp and through a room"
    FORMATS ${SPLIT_MIX_FORMATS}
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT TRUE          # for MIDI learn (phase 5); makes the AU a music effect from day one
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    AU_MAIN_TYPE kAudioUnitType_MusicEffect
    VST3_CATEGORIES Fx Distortion Reverb
    LV2URI "https://noisemeld.com/plugins/split-mix"
    MICROPHONE_PERMISSION_ENABLED TRUE
    MICROPHONE_PERMISSION_TEXT "Split Mix plays the sound from your audio interface through its amp and room."
    COPY_PLUGIN_AFTER_BUILD FALSE)

clap_juce_extensions_plugin(TARGET SplitMix
    CLAP_ID "com.noisemeld.splitmix"
    CLAP_FEATURES audio-effect distortion reverb stereo mono)

juce_add_binary_data(SplitMixAssets
    HEADER_NAME SplitMixAssets.h
    NAMESPACE SplitMixAssets
    SOURCES
        resources/images/noise-meld-logo.png
        resources/fonts/Outfit-Light.ttf
        resources/fonts/Outfit-Regular.ttf
        resources/fonts/Outfit-Medium.ttf
        resources/fonts/Outfit-SemiBold.ttf
        resources/fonts/Unbounded-Light.ttf)

# The test sounds made in house (tools/test-sounds). Replaced by the final sounds in phase 5.
juce_add_binary_data(SplitMixSounds
    HEADER_NAME SplitMixSounds.h
    NAMESPACE SplitMixSounds
    SOURCES
        resources/sounds/test/test-amp-clean.nam
        resources/sounds/test/test-amp-crunch.nam
        resources/sounds/test/test-room-small.wav
        resources/sounds/test/test-room-hall.wav
        resources/sounds/test/test-cab-1x12.wav
        resources/sounds/test/test-cab-2x12.wav
        resources/sounds/test/test-cab-4x12.wav)

# The sound engine and Neural Amp Modeler Core. Added to each target that needs them (the
# plugin, the tests, the renderer). NAM's model types register themselves from static
# objects, so its sources go straight into each target, never into a static library.
set(NAM_DIR "${CMAKE_CURRENT_SOURCE_DIR}/libs/NeuralAmpModelerCore")
file(GLOB NAM_SOURCES CONFIGURE_DEPENDS "${NAM_DIR}/NAM/*.cpp" "${NAM_DIR}/NAM/*/*.cpp")
set_source_files_properties(${NAM_SOURCES} PROPERTIES COMPILE_OPTIONS "$<IF:$<CXX_COMPILER_ID:MSVC>,/w,-w>")

set(SPLIT_MIX_ENGINE_SOURCES
    src/engine/AmpCurve.cpp
    src/engine/AmpStage.cpp
    src/engine/BuiltInSounds.cpp
    src/engine/Engine.cpp
    src/engine/LevelMatch.cpp
    src/engine/RoomStage.cpp
    src/engine/UserSounds.cpp)

function(split_mix_add_engine target)
    target_sources(${target} PRIVATE ${SPLIT_MIX_ENGINE_SOURCES} ${NAM_SOURCES})
    target_include_directories(${target} SYSTEM PRIVATE
        "${NAM_DIR}"
        "${NAM_DIR}/Dependencies/eigen"
        "${NAM_DIR}/Dependencies/nlohmann"
        "${NAM_DIR}/Dependencies/AudioDSPTools/dsp")
    target_include_directories(${target} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
    target_compile_definitions(${target} PRIVATE NAM_SAMPLE_FLOAT NAM_ENABLE_A2_FAST)
    if(MSVC)
        target_compile_options(${target} PRIVATE /bigobj)
    endif()
    target_link_libraries(${target} PRIVATE SplitMixSounds juce::juce_dsp juce::juce_audio_formats)
endfunction()

# The plugin's own code: the parameters, the processor and the screen (src/ui).
set(SPLIT_MIX_PLUGIN_SOURCES
    src/Parameters.cpp
    src/PluginProcessor.cpp
    src/PluginEditor.cpp
    src/StateReader.cpp
    src/ui/Devices.cpp
    src/ui/Help.cpp
    src/ui/Icons.cpp
    src/ui/LocalSettings.cpp
    src/ui/MixBars.cpp
    src/ui/Screen.cpp
    src/ui/Shadows.cpp
    src/ui/Sheets.cpp
    src/ui/Theme.cpp
    src/ui/Ui.cpp
    src/ui/Widgets.cpp)

target_sources(SplitMix PRIVATE ${SPLIT_MIX_PLUGIN_SOURCES})
split_mix_add_engine(SplitMix)

target_compile_definitions(SplitMix
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0                    # the plugin never goes online
        JUCE_VST3_CAN_REPLACE_VST2=0
        # Audio files: only WAV and AIFF (JUCE's own code). Each format turned on later
        # needs its license in THIRD_PARTY.md first.
        JUCE_USE_FLAC=0
        JUCE_USE_OGGVORBIS=0
        JUCE_USE_OPUS=0
        JUCE_USE_MP3AUDIOFORMAT=0
        JUCE_USE_WINDOWS_MEDIA_FORMAT=0
        SPLIT_MIX_VERSION_STRING="${SPLIT_MIX_VERSION}")

target_link_libraries(SplitMix
    PRIVATE
        SplitMixAssets
        juce::juce_audio_utils
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# A test that guards the DAW parameter list. Run with: ctest --test-dir <build folder>
option(SPLIT_MIX_TESTS "Build the Split Mix tests" ON)
if(SPLIT_MIX_TESTS)
    enable_testing()

    juce_add_console_app(SplitMixParameterTest PRODUCT_NAME "SplitMixParameterTest")
    target_sources(SplitMixParameterTest PRIVATE tests/ParameterListTest.cpp src/Parameters.cpp)
    target_compile_definitions(SplitMixParameterTest PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    target_link_libraries(SplitMixParameterTest
        PRIVATE
            juce::juce_audio_processors
        PUBLIC
            juce::juce_recommended_config_flags
            juce::juce_recommended_warning_flags)

    # The sound engine: timing, Level match, Mute and Solo, bypass, state, no memory while playing.
    juce_add_console_app(SplitMixEngineTests PRODUCT_NAME "SplitMixEngineTests")
    target_sources(SplitMixEngineTests PRIVATE tests/EngineTests.cpp src/StateReader.cpp)
    split_mix_add_engine(SplitMixEngineTests)
    target_compile_definitions(SplitMixEngineTests PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0
        JUCE_USE_FLAC=0 JUCE_USE_OGGVORBIS=0 JUCE_USE_OPUS=0 JUCE_USE_MP3AUDIOFORMAT=0 JUCE_USE_WINDOWS_MEDIA_FORMAT=0)
    target_link_libraries(SplitMixEngineTests
        PRIVATE
            juce::juce_audio_basics
            juce::juce_data_structures
        PUBLIC
            juce::juce_recommended_config_flags
            juce::juce_recommended_warning_flags)
    add_test(NAME engine COMMAND SplitMixEngineTests)

    # The screen: touches on the bars and tiles, every control, Help mode, the sheets.
    # With "--shots <folder>" it also saves pictures of the screen; with "--cost" it times the drawing.
    juce_add_console_app(SplitMixUiTests PRODUCT_NAME "SplitMixUiTests")
    target_sources(SplitMixUiTests PRIVATE tests/UiTests.cpp ${SPLIT_MIX_PLUGIN_SOURCES})
    split_mix_add_engine(SplitMixUiTests)
    target_compile_definitions(SplitMixUiTests PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0
        JUCE_USE_FLAC=0 JUCE_USE_OGGVORBIS=0 JUCE_USE_OPUS=0 JUCE_USE_MP3AUDIOFORMAT=0 JUCE_USE_WINDOWS_MEDIA_FORMAT=0
        JUCE_MODAL_LOOPS_PERMITTED=1
        JucePlugin_Name="Split Mix"
        SPLIT_MIX_VERSION_STRING="${SPLIT_MIX_VERSION}")
    target_link_libraries(SplitMixUiTests
        PRIVATE
            SplitMixAssets
            juce::juce_audio_utils
        PUBLIC
            juce::juce_recommended_config_flags
            juce::juce_recommended_warning_flags)
    add_test(NAME ui COMMAND SplitMixUiTests)

    # Renders a WAV file through the engine. Used for the aliasing measurement.
    juce_add_console_app(SplitMixRender PRODUCT_NAME "SplitMixRender")
    target_sources(SplitMixRender PRIVATE tools/render/Render.cpp)
    split_mix_add_engine(SplitMixRender)
    target_compile_definitions(SplitMixRender PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0
        JUCE_USE_FLAC=0 JUCE_USE_OGGVORBIS=0 JUCE_USE_OPUS=0 JUCE_USE_MP3AUDIOFORMAT=0 JUCE_USE_WINDOWS_MEDIA_FORMAT=0)
    target_link_libraries(SplitMixRender
        PUBLIC
            juce::juce_recommended_config_flags
            juce::juce_recommended_warning_flags)

    add_test(NAME parameter_list
             COMMAND SplitMixParameterTest "${CMAKE_CURRENT_SOURCE_DIR}/tests/parameters.golden.txt"
                                           "${CMAKE_CURRENT_SOURCE_DIR}/tests/au-order.golden.txt")
endif()
