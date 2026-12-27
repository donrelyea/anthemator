cmake_minimum_required(VERSION 3.22)

if(APPLE)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS version" FORCE)
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "Universal binary architectures" FORCE)
endif()

project(Anthemator VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

find_program(CCACHE_PROGRAM ccache)
if(CCACHE_PROGRAM)
    set(CMAKE_C_COMPILER_LAUNCHER "${CCACHE_PROGRAM}")
    set(CMAKE_CXX_COMPILER_LAUNCHER "${CCACHE_PROGRAM}")
endif()

include(FetchContent)
FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        8.0.18-security
    GIT_SHALLOW    TRUE
)
FetchContent_MakeAvailable(JUCE)

set(ANTHEM_SOURCES
    Source/Parameters.cpp
    Source/Presets.cpp
    Source/dsp/StringVoice.cpp
    Source/dsp/GuitarEngine.cpp
    Source/dsp/RigChain.cpp
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
)

set(ANTHEM_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND ANTHEM_FORMATS AU)
endif()

juce_add_plugin(Anthemator
    COMPANY_NAME "Relyea"
    BUNDLE_ID com.relyea.anthemator
    PLUGIN_MANUFACTURER_CODE Rely
    PLUGIN_CODE Anth
    FORMATS ${ANTHEM_FORMATS}
    PRODUCT_NAME "Anthemator"
    PLUGIN_NAME "Anthemator"
    DESCRIPTION "Anthemator sustained wide-chord guitar instrument"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Instrument Synth
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    HARDENED_RUNTIME_ENABLED TRUE
    MICROPHONE_PERMISSION_ENABLED FALSE
)

target_sources(Anthemator PRIVATE ${ANTHEM_SOURCES})

target_compile_definitions(Anthemator
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_DISPLAY_SPLASH_SCREEN=0
        JUCE_REPORT_APP_USAGE=0
)

target_link_libraries(Anthemator
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)

juce_generate_juce_header(Anthemator)

enable_testing()

function(anthem_console_defs target)
    target_compile_definitions(${target}
        PRIVATE
            JUCE_WEB_BROWSER=0
            JUCE_USE_CURL=0
            JUCE_MODAL_LOOPS_PERMITTED=1
            JUCE_DISPLAY_SPLASH_SCREEN=0
            JUCE_REPORT_APP_USAGE=0
            JucePlugin_Name="Anthemator"
            JucePlugin_Desc="Anthemator"
            JucePlugin_Manufacturer="Relyea"
            JucePlugin_ManufacturerWebsite=""
            JucePlugin_ManufacturerEmail=""
            JucePlugin_ManufacturerCode=0x52656c79
            JucePlugin_PluginCode=0x416e7468
            JucePlugin_IsSynth=1
            JucePlugin_WantsMidiInput=1
            JucePlugin_ProducesMidiOutput=0
            JucePlugin_IsMidiEffect=0
            JucePlugin_EditorRequiresKeyboardFocus=1
            JucePlugin_Version=1.0.0
            JucePlugin_VersionCode=0x10000
            JucePlugin_VersionString="1.0.0"
            JucePlugin_VSTUniqueID=JucePlugin_PluginCode
            JucePlugin_VSTCategory=kPlugCategSynth
            JucePlugin_Vst3Category="Instrument|Synth"
            JucePlugin_AUMainType="'aumu'"
            JucePlugin_AUSubType=JucePlugin_PluginCode
            JucePlugin_AUExportPrefix=AnthematorAU
            JucePlugin_AUExportPrefixQuoted="AnthematorAU"
            JucePlugin_CFBundleIdentifier=com.relyea.anthemator
            JucePlugin_AAXIdentifier=com.relyea.anthemator
            JucePlugin_AAXManufacturerCode=JucePlugin_ManufacturerCode
            JucePlugin_AAXProductId=JucePlugin_PluginCode
            JucePlugin_AAXCategory=2048
            JucePlugin_AAXDisableBypass=0
            JucePlugin_AAXDisableMultiMono=0
            JucePlugin_IAAType=0x61696d75
            JucePlugin_IAASubType=JucePlugin_PluginCode
            JucePlugin_IAAName="Relyea: Anthemator"
            JucePlugin_VSTNumMidiInputs=16
            JucePlugin_VSTNumMidiOutputs=16
            JucePlugin_Enable_ARA=0
            JucePlugin_LV2URI="urn:relyea:anthemator"
    )
endfunction()

juce_add_console_app(AnthematorTests PRODUCT_NAME "Anthemator Tests")
juce_generate_juce_header(AnthematorTests)
target_sources(AnthematorTests PRIVATE Tests/PluginTests.cpp ${ANTHEM_SOURCES})
target_compile_definitions(AnthematorTests PRIVATE ANTHEM_TESTS=1)
anthem_console_defs(AnthematorTests)
target_link_libraries(AnthematorTests
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_gui_extra
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)
add_test(NAME AnthematorTests COMMAND AnthematorTests)
set_tests_properties(AnthematorTests PROPERTIES WORKING_DIRECTORY ${CMAKE_BINARY_DIR})

juce_add_console_app(AnthematorRender PRODUCT_NAME "Anthemator Render")
juce_generate_juce_header(AnthematorRender)
target_sources(AnthematorRender PRIVATE Tools/Render.cpp ${ANTHEM_SOURCES})
anthem_console_defs(AnthematorRender)
target_link_libraries(AnthematorRender
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)
