cmake_minimum_required(VERSION 3.22)

project(Type8A VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "macOS mínimo")

option(TYPE8A_BUILD_PLUGIN "Compilar o plugin (requer JUCE)" ON)
option(TYPE8A_BUILD_TESTS "Compilar os testes do modelo DSP" ON)

if(TYPE8A_BUILD_PLUGIN)
    # Use -DJUCE_DIR=/caminho/para/JUCE para uma cópia local; senão baixa a versão fixada.
    if(DEFINED JUCE_DIR)
        add_subdirectory(${JUCE_DIR} ${CMAKE_BINARY_DIR}/JUCE)
    else()
        include(FetchContent)
        FetchContent_Declare(JUCE
            GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
            GIT_TAG 8.0.4
            GIT_SHALLOW ON)
        FetchContent_MakeAvailable(JUCE)
    endif()

    set(TYPE8A_FORMATS VST3 Standalone)
    if(APPLE)
        list(APPEND TYPE8A_FORMATS AU)
    endif()

    juce_add_plugin(Type8A
        COMPANY_NAME "Derickgtwk"
        PRODUCT_NAME "Type 8A"
        BUNDLE_ID "com.derickgtwk.type8a"
        PLUGIN_MANUFACTURER_CODE Dgtw
        PLUGIN_CODE We8a
        FORMATS ${TYPE8A_FORMATS}
        IS_SYNTH FALSE
        NEEDS_MIDI_INPUT FALSE
        NEEDS_MIDI_OUTPUT FALSE
        IS_MIDI_EFFECT FALSE
        EDITOR_WANTS_KEYBOARD_FOCUS FALSE
        COPY_PLUGIN_AFTER_BUILD FALSE
        VST3_CATEGORIES Fx Distortion
        AU_MAIN_TYPE kAudioUnitType_Effect)

    target_sources(Type8A PRIVATE
        Source/PluginProcessor.cpp
        Source/PluginEditor.cpp
        Source/ui/Vintage.cpp)

    target_compile_definitions(Type8A PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_DISPLAY_SPLASH_SCREEN=0)

    if(MSVC)
        target_compile_options(Type8A PRIVATE /utf-8)
    endif()

    target_link_libraries(Type8A
        PRIVATE
            juce::juce_audio_utils
            juce::juce_dsp
        PUBLIC
            juce::juce_recommended_config_flags
            juce::juce_recommended_lto_flags
            juce::juce_recommended_warning_flags)

    # Saturador minimalista com o mesmo circuito
    juce_add_plugin(Type8ASat
        COMPANY_NAME "Derickgtwk"
        PRODUCT_NAME "Type 8A Sat"
        BUNDLE_ID "com.derickgtwk.type8asat"
        PLUGIN_MANUFACTURER_CODE Dgtw
        PLUGIN_CODE We8s
        FORMATS ${TYPE8A_FORMATS}
        IS_SYNTH FALSE
        NEEDS_MIDI_INPUT FALSE
        NEEDS_MIDI_OUTPUT FALSE
        IS_MIDI_EFFECT FALSE
        EDITOR_WANTS_KEYBOARD_FOCUS FALSE
        COPY_PLUGIN_AFTER_BUILD FALSE
        VST3_CATEGORIES Fx Distortion
        AU_MAIN_TYPE kAudioUnitType_Effect)

    target_sources(Type8ASat PRIVATE
        Source/Saturator/SatProcessor.cpp
        Source/Saturator/SatEditor.cpp
        Source/ui/Vintage.cpp)

    target_compile_definitions(Type8ASat PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_DISPLAY_SPLASH_SCREEN=0)

    if(MSVC)
        target_compile_options(Type8ASat PRIVATE /utf-8)
    endif()

    target_link_libraries(Type8ASat
        PRIVATE
            juce::juce_audio_utils
            juce::juce_dsp
        PUBLIC
            juce::juce_recommended_config_flags
            juce::juce_recommended_lto_flags
            juce::juce_recommended_warning_flags)
endif()

if(TYPE8A_BUILD_TESTS)
    enable_testing()
    add_executable(Type8AModelTests tests/ModelTests.cpp)
    if(MSVC)
        target_compile_options(Type8AModelTests PRIVATE /utf-8)
    endif()
    add_test(NAME modelo COMMAND Type8AModelTests)

    if(TYPE8A_BUILD_PLUGIN)
        # O processador completo (oversampling, parâmetros, estado), sem host.
        juce_add_console_app(Type8AProcessorTests PRODUCT_NAME "Type8AProcessorTests")
        target_sources(Type8AProcessorTests PRIVATE
            tests/ProcessorTests.cpp
            Source/PluginProcessor.cpp
            Source/PluginEditor.cpp
            Source/ui/Vintage.cpp
            Source/Saturator/SatProcessor.cpp
            Source/Saturator/SatEditor.cpp)
        target_compile_definitions(Type8AProcessorTests PRIVATE
            JucePlugin_Name="Type 8A"
            TYPE8A_NO_PLUGIN_ENTRY=1
            JUCE_WEB_BROWSER=0
            JUCE_USE_CURL=0)
        target_link_libraries(Type8AProcessorTests PRIVATE
            juce::juce_audio_utils
            juce::juce_dsp
            juce::juce_recommended_config_flags)
        if(MSVC)
            target_compile_options(Type8AProcessorTests PRIVATE /utf-8)
        endif()
        add_test(NAME processador COMMAND Type8AProcessorTests)
    endif()
endif()
