# SPDX-License-Identifier: AGPL-3.0-or-later
cmake_minimum_required(VERSION 3.22)
project(Throng VERSION 0.1.0)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")      # everything it needs is inside: nothing else to install
set_property(GLOBAL PROPERTY USE_FOLDERS ON)

if(NOT WIN32)
    message(FATAL_ERROR "Throng talks to the graphics card through DirectX 12, so it is Windows only")
endif()

# --- shaders: .hlsl -> a header with the compiled kernel in it, using the compiler from the Windows SDK
file(GLOB DXC_FOUND "C:/Program Files (x86)/Windows Kits/10/bin/10.*/x64/dxc.exe")
if(NOT DXC_FOUND)
    message(FATAL_ERROR "No dxc.exe: install the Windows 10 or 11 SDK")
endif()
list(SORT DXC_FOUND COMPARE NATURAL ORDER DESCENDING)
list(GET DXC_FOUND 0 DXC)
set(SHADER_OUT ${CMAKE_BINARY_DIR}/shaders)
file(MAKE_DIRECTORY ${SHADER_OUT})
file(GLOB INCS ${CMAKE_SOURCE_DIR}/shared/*.hlsli ${CMAKE_SOURCE_DIR}/throng/*.hlsli)
foreach(name tg_mouth tg_sing tg_talk tg_look tg_view)
    set(out ${SHADER_OUT}/${name}.h)
    add_custom_command(OUTPUT ${out}
        COMMAND ${DXC} -nologo -T cs_6_0 -E main -O3 -Vn g_${name} -Fh ${out} ${CMAKE_SOURCE_DIR}/throng/${name}.hlsl
        DEPENDS ${CMAKE_SOURCE_DIR}/throng/${name}.hlsl ${INCS}
        COMMENT "kernel ${name}" VERBATIM)
    list(APPEND KERNELS ${out})
endforeach()
add_custom_target(Throng_kernels DEPENDS ${KERNELS})

if(MSVC)
    add_compile_options(/MP /wd4324)
    add_compile_definitions(_CRT_SECURE_NO_WARNINGS)
endif()

include(FetchContent)
FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.4 GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

add_library(gpu STATIC shared/Gpu.cpp)

# the mouths Throng sings with, made by throat/Bake.cpp
juce_add_binary_data(ThrongThroats NAMESPACE throats HEADER_NAME ThrongThroats.h SOURCES throng/throats.bin)
target_compile_definitions(ThrongThroats PRIVATE _CRT_SECURE_NO_WARNINGS)

set(PARTS throng/Plugin.cpp throng/Engine.cpp shared/Ui.cpp)

# the maker's name and the two codes are how a song finds its plugin again: leave them as they are
juce_add_plugin(Throng
    COMPANY_NAME "Thousandfold" PRODUCT_NAME "Throng"
    PLUGIN_MANUFACTURER_CODE Thsf PLUGIN_CODE Thrg
    FORMATS VST3 Standalone
    IS_SYNTH TRUE NEEDS_MIDI_INPUT TRUE NEEDS_MIDI_OUTPUT FALSE IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Instrument Synth)
target_sources(Throng PRIVATE ${PARTS})
target_include_directories(Throng PRIVATE ${SHADER_OUT})
target_compile_definitions(Throng PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(Throng PRIVATE gpu ThrongThroats juce::juce_audio_utils PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
add_dependencies(Throng Throng_kernels)

# the pretend host, for checks and pictures without a real one
juce_add_console_app(ThrongHost PRODUCT_NAME "ThrongHost")
target_sources(ThrongHost PRIVATE tools/Host.cpp ${PARTS})
target_include_directories(ThrongHost PRIVATE ${SHADER_OUT})
target_compile_definitions(ThrongHost PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_MODAL_LOOPS_PERMITTED=1 JucePlugin_Name="Throng"
    PLUGIN_HEADER="../throng/Plugin.h" PLUGIN_SPACE=tg PLUGIN_SYNTH=1 PLUGIN_TITLE="Throng")
target_link_libraries(ThrongHost PRIVATE gpu ThrongThroats juce::juce_audio_utils PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
add_dependencies(ThrongHost Throng_kernels)
target_link_options(ThrongHost PRIVATE /STACK:33554432)      # it keeps many whole plugins on its stack

# --- the engine without a plugin around it
foreach(tool TgTest TgSing TgSay)
    add_executable(${tool} tools/${tool}.cpp throng/Engine.cpp)
    target_include_directories(${tool} PRIVATE ${SHADER_OUT})
    target_link_libraries(${tool} PRIVATE gpu)
    add_dependencies(${tool} Throng_kernels)
endforeach()
target_compile_definitions(TgSing PRIVATE TG_MOST=88 TG_THROATS="${CMAKE_SOURCE_DIR}/throng/throats.bin")
target_compile_definitions(TgSay PRIVATE TG_MOST=88)

# --- what the throats are made with, and the slow and exact original they were checked against. Only the processor
foreach(tool Bake Say Rings)
    add_executable(${tool} EXCLUDE_FROM_ALL throat/${tool}.cpp)
    target_compile_options(${tool} PRIVATE /O2 /arch:AVX2 /fp:fast /openmp:llvm /EHsc)
endforeach()
