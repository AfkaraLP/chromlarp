cmake_minimum_required(VERSION 3.22)

project(PitchQuantizer
    VERSION 1.0.0
    DESCRIPTION "MIDI pitch quantizer audio plugin"
)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_subdirectory(third_party/JUCE)

if(WIN32)
    # The VST3 is exposed to hosts via a directory symlink in the system VST3
    # folder pointing at the build artefact (see install script). No copy needed.
endif()

juce_add_plugin(PitchQuantizer
    COMPANY_NAME            "AfkaraLP"
    BUNDLE_ID               "com.pitchquantizer.plugin"
    PLUGIN_MANUFACTURER_CODE PTQZ
    PLUGIN_CODE             PTQC
    FORMATS                 VST3 Standalone AU
    VST3_CATEGORIES         Fx "Pitch Shift"
    PRODUCT_NAME            "CHROMlArp"
    IS_SYNTH                FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
)

target_sources(PitchQuantizer PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/SpectralEngine.cpp
)

target_compile_definitions(PitchQuantizer PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
)

target_link_libraries(PitchQuantizer
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)
