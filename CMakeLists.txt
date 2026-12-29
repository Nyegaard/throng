# SPDX-License-Identifier: AGPL-3.0-or-later
cmake_minimum_required(VERSION 3.22)
if(NOT CMAKE_OSX_DEPLOYMENT_TARGET)
    set(CMAKE_OSX_DEPLOYMENT_TARGET 13.0 CACHE STRING "The oldest macOS it runs on")
endif()
if(NOT CMAKE_OSX_ARCHITECTURES)
    set(CMAKE_OSX_ARCHITECTURES arm64 CACHE STRING "Apple's own chips. The graphics in Intel Macs are not what this was made for")
endif()
project(Throng VERSION 0.3.0)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")      # everything it needs is inside: nothing else to install
set_property(GLOBAL PROPERTY USE_FOLDERS ON)

if(APPLE)
    enable_language(OBJC OBJCXX)
elseif(NOT WIN32)
    message(FATAL_ERROR "Throng talks to the graphics card through DirectX 12 or Metal, so it is for Windows and Macs only")
endif()

set(SHADER_OUT ${CMAKE_BINARY_DIR}/shaders)
file(MAKE_DIRECTORY ${SHADER_OUT})
set(KERNEL_NAMES tg_mouth tg_sing tg_talk tg_look tg_view)

if(APPLE)
# --- shaders on a Mac: the same .hlsl, turned into Metal's language by tools/mac/metal.sh -> a header with that text in it. The Mac's own driver compiles it, once
set(THRONG_METAL "" CACHE PATH "Folder with the .metal files that tools/mac/metal.sh made. Empty: make them now, which takes a dxc that can do SPIR-V, and spirv-cross")
if(NOT THRONG_METAL)
    find_program(DXC dxc REQUIRED)
    find_program(SPIRV_CROSS spirv-cross REQUIRED)
    set(METAL_FROM ${CMAKE_BINARY_DIR}/metal)
    execute_process(COMMAND sh tools/mac/metal.sh ${DXC} ${SPIRV_CROSS} ${METAL_FROM} WORKING_DIRECTORY ${CMAKE_SOURCE_DIR} COMMAND_ERROR_IS_FATAL ANY)
else()
    get_filename_component(METAL_FROM ${THRONG_METAL} ABSOLUTE)
endif()
foreach(name ${KERNEL_NAMES})
    file(READ ${METAL_FROM}/${name}.metal bytes HEX)
    string(REGEX REPLACE "(..)" "0x\\1," bytes "${bytes}")
    file(CONFIGURE OUTPUT ${SHADER_OUT}/${name}.h CONTENT "static const unsigned char g_${name}[] = { ${bytes} };\n" @ONLY)
endforeach()
add_custom_target(Throng_kernels)
else()
# --- shaders: .hlsl -> a header with the compiled kernel in it, using the compiler from the Windows SDK
file(GLOB DXC_FOUND "C:/Program Files (x86)/Windows Kits/10/bin/10.*/x64/dxc.exe")
if(NOT DXC_FOUND)
    message(FATAL_ERROR "No dxc.exe: install the Windows 10 or 11 SDK")
endif()
list(SORT DXC_FOUND COMPARE NATURAL ORDER DESCENDING)
list(GET DXC_FOUND 0 DXC)
file(GLOB INCS ${CMAKE_SOURCE_DIR}/shared/*.hlsli ${CMAKE_SOURCE_DIR}/throng/*.hlsli)
foreach(name ${KERNEL_NAMES})
    set(out ${SHADER_OUT}/${name}.h)
    add_custom_command(OUTPUT ${out}
        COMMAND ${DXC} -nologo -T cs_6_0 -E main -O3 -Vn g_${name} -Fh ${out} ${CMAKE_SOURCE_DIR}/throng/${name}.hlsl
        DEPENDS ${CMAKE_SOURCE_DIR}/throng/${name}.hlsl ${INCS}
        COMMENT "kernel ${name}" VERBATIM)
    list(APPEND KERNELS ${out})
endforeach()
add_custom_target(Throng_kernels DEPENDS ${KERNELS})
endif()

if(MSVC)
    add_compile_options(/MP /wd4324)
    add_compile_definitions(_CRT_SECURE_NO_WARNINGS)
endif()

include(FetchContent)
FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.4 GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

if(APPLE)
    add_library(gpu STATIC shared/GpuMac.mm)
    target_compile_options(gpu PRIVATE -fobjc-arc)
    target_link_libraries(gpu PUBLIC "-framework Foundation" "-framework Metal")
    set(KINDS VST3 AU Standalone)
else()
    add_library(gpu STATIC shared/Gpu.cpp)
    set(KINDS VST3 Standalone)
endif()

# the mouths Throng sings with, made by throat/Bake.cpp
juce_add_binary_data(ThrongThroats NAMESPACE throats HEADER_NAME ThrongThroats.h SOURCES throng/throats.bin)
target_compile_definitions(ThrongThroats PRIVATE _CRT_SECURE_NO_WARNINGS)

set(PARTS throng/Plugin.cpp throng/Engine.cpp shared/Ui.cpp)

# JUCE asks the finished plugin what it is, for a small file beside it. An Intel Mac can build this, but not run it
set(CAN_RUN_IT TRUE)
if(APPLE AND NOT CMAKE_HOST_SYSTEM_PROCESSOR IN_LIST CMAKE_OSX_ARCHITECTURES)
    set(CAN_RUN_IT FALSE)
endif()

# the maker's name and the two codes are how a song finds its plugin again: leave them as they are
juce_add_plugin(Throng
    COMPANY_NAME "Thousandfold" PRODUCT_NAME "Throng"
    PLUGIN_MANUFACTURER_CODE Thsf PLUGIN_CODE Thrg
    FORMATS ${KINDS}
    IS_SYNTH TRUE NEEDS_MIDI_INPUT TRUE NEEDS_MIDI_OUTPUT FALSE IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Instrument Synth VST3_AUTO_MANIFEST ${CAN_RUN_IT})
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
# it keeps many whole plugins on its stack
if(APPLE)
    target_link_options(ThrongHost PRIVATE -Wl,-stack_size,0x2000000)
else()
    target_link_options(ThrongHost PRIVATE /STACK:33554432)
endif()

if(WIN32)          # the rest are tools for making it, and only ever ran on Windows

# --- the engine without a plugin around it
foreach(tool TgTest TgSing TgSay)
    add_executable(${tool} tools/${tool}.cpp throng/Engine.cpp)
    target_include_directories(${tool} PRIVATE ${SHADER_OUT})
    target_link_libraries(${tool} PRIVATE gpu)
    add_dependencies(${tool} Throng_kernels)
endforeach()
target_compile_definitions(TgSing PRIVATE TG_MOST=88 TG_THROATS="${CMAKE_SOURCE_DIR}/throng/throats.bin")
target_compile_definitions(TgSay PRIVATE TG_MOST=88 TG_TRIALS=1)

# --- what the throats are made with, and the slow and exact original they were checked against. Only the processor
foreach(tool Bake Say Rings)
    add_executable(${tool} EXCLUDE_FROM_ALL throat/${tool}.cpp)
    target_compile_options(${tool} PRIVATE /O2 /arch:AVX2 /fp:fast /openmp:llvm /EHsc)
endforeach()
endif()
