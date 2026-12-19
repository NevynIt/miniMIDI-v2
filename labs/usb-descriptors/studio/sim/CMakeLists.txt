cmake_minimum_required(VERSION 3.20)
project(studio_sim LANGUAGES C CXX)

get_filename_component(lab "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
set(band "${lab}/ensemble")
set(studio "${lab}/studio")
set(duet "${lab}/engine/duet")
set(DSP_CORE_ONLY ON)
set(DSP_ARITHMETIC FIXED CACHE STRING "" FORCE)
set(DSP_PRECISION 16 CACHE STRING "" FORCE)
set(DSP_PHASE_BITS 32 CACHE STRING "" FORCE)
set(MM_LUA ON)
set(MM_DSP OFF)
add_compile_definitions(MM_DUET=1 MM_ENSEMBLE=1 MM_STUDIO=1 MM_STUDIO_SIM=1)
add_compile_options(-O3 -fwasm-exceptions -ffp-contract=off)
add_subdirectory("${band}/dsp-vm" dsp-core)
add_subdirectory("${band}/sequencer" seq-core)
include("${duet}/lua/engine.cmake")
target_include_directories(mm PRIVATE "${studio}/parts")
# Match the Pico station's bounded source, output and Lua job sizes.
target_compile_definitions(mm PUBLIC PICO_ON_DEVICE=1)
target_compile_options(upstream PRIVATE -sSUPPORT_LONGJMP=wasm)
add_executable(pico pico.cpp "${studio}/engine.cpp" "${studio}/band.cpp" "${studio}/sessions.cpp"
    "${band}/patchbay/src/engine.cpp" "${band}/sequencer/examples/grooves.cpp")
target_include_directories(pico PRIVATE "${lab}/build/studio" "${lab}/build" "${lab}/src" "${duet}"
    "${studio}" "${studio}/parts" "${band}" "${band}/patchbay/include" "${band}/sequencer/examples")
target_link_libraries(pico PRIVATE dsp mini_sequencer mm)
target_link_options(pico PRIVATE -O3 -fwasm-exceptions --no-entry -sSUPPORT_LONGJMP=wasm -sENVIRONMENT=worker
    -sMODULARIZE=1 -sEXPORT_NAME=StudioModule -sSINGLE_FILE=1 -sWASM_ASYNC_COMPILATION=0
    -sEXPORTED_RUNTIME_METHODS=ccall,UTF8ToString -sFILESYSTEM=0 -sSTACK_SIZE=524288)
