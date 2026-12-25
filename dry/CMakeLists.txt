cmake_minimum_required(VERSION 3.22)
project(ABDRS760 VERSION 0.1.0 LANGUAGES C CXX)
if(MSVC)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

if(DEFINED ENV{ABDSHARED_CODE_DIR} AND NOT DEFINED ABDSHARED_CODE_DIR)
    set(ABDSHARED_CODE_DIR "$ENV{ABDSHARED_CODE_DIR}")
endif()
if(NOT DEFINED ABDSHARED_CODE_DIR)
    set(ABDSHARED_CODE_DIR "${CMAKE_CURRENT_LIST_DIR}/../../ABDShared/Code")
endif()
set(ABDSHARED_CODE_DIR "${ABDSHARED_CODE_DIR}" CACHE PATH "Path to ABDShared Code directory")

include("${ABDSHARED_CODE_DIR}/PluginWrapper/PluginWrapper.cmake")
abd_init_dry_project()
add_subdirectory("${ABDSHARED_CODE_DIR}" "${CMAKE_BINARY_DIR}/ABDShared_build")
include("${ABDSHARED_CODE_DIR}/PluginWrapper/SynthFactory.cmake")

set(S760_ROOT "${CMAKE_CURRENT_LIST_DIR}/..")
include("${S760_ROOT}/DspSources.cmake")

abd_declare_synth_engine(
    TARGET abdrs760_engine
    ROOT_DIR "${S760_ROOT}"
    SOURCES ${ABDRS760_ADAPTER_SOURCES}
    COMPILE_DEFS ABDRS760_HAS_WORKSPACE_SEEDER=1
    LINK_LIBS ABDShared::RolandS7xxSynth ABDShared::StructuredRompler ABDShared::SynthEngines ABDShared::SynthCore ABDShared::DspCore ABDShared::DspEffects ABDShared::DiagnosticProbe ABDShared::PluginWrapper
)

abd_declare_synth_plugin_from_manifest(
    TARGET ABDRS760
    ROOT_DIR "${S760_ROOT}"
    ENGINE_LIB abdrs760_engine
    VERSION "0.1.0"
)

add_executable(ABDRS760_DrySmoke "${S760_ROOT}/Tests/S760DrySmoke.cpp")
target_link_libraries(ABDRS760_DrySmoke PRIVATE abdrs760_engine)

enable_testing()
add_test(NAME ABDRS760_DrySmoke COMMAND ABDRS760_DrySmoke)
abd_add_synth_tier1_gate(TARGET ABDRS760_Tier1Gate PLUGIN_TARGET ABDRS760 ENGINE_LIB abdrs760_engine GOLDEN_FILE "${S760_ROOT}/Tests/fixtures/golden_audio.json")
