# mat_add_plugin(Target NAME "mat.x" CODE Mabc CORE XCore CATEGORY Dynamics)
# Espera XCore.h y Checks.h en la carpeta del plugin.
function(mat_add_plugin target)
    cmake_parse_arguments(A "" "NAME;CODE;CORE;CATEGORY" "" ${ARGN})
    string(TOLOWER ${target} lower)
    juce_add_plugin(${target}
        PRODUCT_NAME "${A_NAME}"
        COMPANY_NAME "mat.mp3"
        BUNDLE_ID com.matmp3.${lower}
        PLUGIN_MANUFACTURER_CODE Matm
        PLUGIN_CODE ${A_CODE}
        FORMATS VST3
        VST3_CATEGORIES Fx ${A_CATEGORY}
        IS_SYNTH FALSE
        NEEDS_MIDI_INPUT FALSE
        NEEDS_MIDI_OUTPUT FALSE
        COPY_PLUGIN_AFTER_BUILD FALSE)
    set(defs MAT_CORE=${A_CORE} MAT_CORE_HEADER="${A_CORE}.h" MAT_NAME="${A_NAME}")
    set(dirs ${PROJECT_SOURCE_DIR}/shared ${CMAKE_CURRENT_SOURCE_DIR})
    target_sources(${target} PRIVATE ${PROJECT_SOURCE_DIR}/shared/MatPlugin.cpp)
    target_include_directories(${target} PRIVATE ${dirs})
    target_compile_definitions(${target} PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 PRIVATE ${defs})
    target_link_libraries(${target} PRIVATE juce::juce_audio_utils
        PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)

    add_executable(${target}_test ${PROJECT_SOURCE_DIR}/shared/CoreTest.cpp)
    target_include_directories(${target}_test PRIVATE ${dirs})
    target_compile_definitions(${target}_test PRIVATE ${defs})
    if(MSVC)
        target_compile_options(${target} PRIVATE /utf-8)
        target_compile_options(${target}_test PRIVATE /utf-8)
    endif()
    add_test(NAME ${target} COMMAND ${target}_test)
endfunction()
