cmake_minimum_required(VERSION 3.22)
project(ABDRS760 VERSION 0.1.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(MSVC)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

set(ABDSHARED_BUILD_AUTOUPDATER OFF CACHE BOOL "" FORCE)
set(ABDSHARED_BUILD_HARDWAREDRIVERS OFF CACHE BOOL "" FORCE)
set(ABDSHARED_BUILD_BANKMANAGER OFF CACHE BOOL "" FORCE)
set(ABDSHARED_BUILD_AUDIOCOMPARATOR OFF CACHE BOOL "" FORCE)
set(ABDSHARED_BUILD_PLUGINWRAPPER ON CACHE BOOL "" FORCE)

if(DEFINED ENV{ABDSHARED_CODE_DIR} AND NOT DEFINED ABDSHARED_CODE_DIR)
    set(ABDSHARED_CODE_DIR "$ENV{ABDSHARED_CODE_DIR}")
endif()
if(NOT DEFINED ABDSHARED_CODE_DIR)
    set(ABDSHARED_CODE_DIR "${CMAKE_CURRENT_LIST_DIR}/../../ABDShared/Code")
endif()
set(ABDSHARED_CODE_DIR "${ABDSHARED_CODE_DIR}" CACHE PATH "Path to ABDShared Code directory")
get_filename_component(ABDSHARED_SOURCE_ROOT "${ABDSHARED_CODE_DIR}" DIRECTORY)
add_subdirectory("${ABDSHARED_CODE_DIR}" "${CMAKE_BINARY_DIR}/ABDShared_build")
set(S760_ROOT "${CMAKE_CURRENT_LIST_DIR}/..")
include("${S760_ROOT}/DspSources.cmake")

add_library(abdrs760_engine STATIC ${ABDRS760_ADAPTER_SOURCES})
target_compile_definitions(abdrs760_engine PRIVATE ABDRS760_HAS_WORKSPACE_SEEDER=1)
target_include_directories(abdrs760_engine PUBLIC "${S760_ROOT}/Source" "${ABDSHARED_CODE_DIR}" "${ABDSHARED_SOURCE_ROOT}/SDKs/choc")
if(MSVC)
    target_compile_options(abdrs760_engine PRIVATE /W4 /wd4324 /permissive- /Zc:__cplusplus /Zc:inline)
else()
    target_compile_options(abdrs760_engine PRIVATE -Wall -Wextra -Wpedantic)
endif()
target_link_libraries(abdrs760_engine PUBLIC ABDShared::RolandS7xxSynth ABDShared::StructuredRompler ABDShared::SynthEngines ABDShared::SynthCore ABDShared::DspCore ABDShared::DspEffects ABDShared::DiagnosticProbe ABDShared::PluginWrapper)

abd_add_synth_plugin(
    TARGET ABDRS760
    OUTPUT_NAME "ABDRS760"
    ENGINE_LIB abdrs760_engine
    WEBUI_DIST_DIR "${S760_ROOT}/WebUI/dist"
    WEBUI_SOURCE_DIR "${S760_ROOT}/WebUI"
    BUNDLE_IDENTIFIER "com.abdsynths.abdrs760"
    BUNDLE_VERSION "0.1.0"
    VST3_TUID "414244535337363053594E5448303031"
    AU_MANUFACTURER_NAME "ABD Synths"
    AU_MANUFACTURER_CODE "ABDS"
    AU_SUBTYPE_CODE "S760"
)

if(WIN32 AND TARGET ABDRS760_Standalone AND EXISTS "${S760_ROOT}/Assets/icons/abdrs760.rc")
    target_sources(ABDRS760_Standalone PRIVATE "${S760_ROOT}/Assets/icons/abdrs760.rc")
endif()

add_executable(ABDRS760_DrySmoke "${S760_ROOT}/Tests/S760DrySmoke.cpp")
target_link_libraries(ABDRS760_DrySmoke PRIVATE abdrs760_engine)
