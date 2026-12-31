juce_add_plugin(MatZip
    PRODUCT_NAME "mat.zip"
    COMPANY_NAME "mat.mp3"
    BUNDLE_ID com.matmp3.matzip
    PLUGIN_MANUFACTURER_CODE Matm
    PLUGIN_CODE Mzip
    FORMATS VST3
    VST3_CATEGORIES Fx Dynamics
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE)

target_sources(MatZip PRIVATE
    source/PluginProcessor.cpp
    source/PluginEditor.cpp)

target_include_directories(MatZip PRIVATE ../../shared)

target_compile_definitions(MatZip PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(MatZip
    PRIVATE juce::juce_audio_utils
    PUBLIC  juce::juce_recommended_config_flags
            juce::juce_recommended_lto_flags
            juce::juce_recommended_warning_flags)

# Prueba del procesamiento de audio (no depende de JUCE).
add_executable(matzip_dsp_test tests/DspTest.cpp)
target_include_directories(matzip_dsp_test PRIVATE ../../shared)
add_test(NAME matzip_dsp COMMAND matzip_dsp_test)
