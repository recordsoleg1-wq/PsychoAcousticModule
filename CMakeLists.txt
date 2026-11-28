cmake_minimum_required(VERSION 3.22)
project(PsychoAcousticModule VERSION 1.0.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_subdirectory(JUCE)

set(WEBVIEW2_FLAG "")
if(WIN32)
    set(WEBVIEW2_FLAG USE_WIN_WEBVIEW2_WITH_STATIC_LINKING TRUE)
endif()

juce_add_plugin(PsychoAcousticModule
    COMPANY_NAME "CustomAudio"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD TRUE
    PLUGIN_MANUFACTURER_CODE Cust
    PLUGIN_CODE PsAm
    FORMATS VST3 AU Standalone
    PRODUCT_NAME "Psycho Acoustic Module"
    ${WEBVIEW2_FLAG}
)

juce_add_binary_data(PsychoAcousticModuleData
    SOURCES
        Resources/index.html
)

target_sources(PsychoAcousticModule
    PRIVATE
        Source/PluginProcessor.cpp
        Source/PluginProcessor.h
        Source/PluginEditor.cpp
        Source/PluginEditor.h
)

target_compile_definitions(PsychoAcousticModule
    PUBLIC
        JUCE_WEB_BROWSER=1
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
)

target_link_libraries(PsychoAcousticModule
    PRIVATE
        PsychoAcousticModuleData
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_gui_extra
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)
