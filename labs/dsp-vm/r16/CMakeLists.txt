cmake_minimum_required(VERSION 3.19)
set(PICO_BOARD_HEADER_DIRS "${CMAKE_CURRENT_LIST_DIR}/../r33")
set(PICO_BOARD r33_usb)
include($ENV{PICO_SDK_PATH}/external/pico_sdk_import.cmake)
project(r16 C CXX ASM)
set(CMAKE_CXX_STANDARD 20)
pico_sdk_init()
set(gen "${CMAKE_CURRENT_BINARY_DIR}")
add_executable(trial "${gen}/recovery.cpp" "${gen}/vm.cpp"
    work.cpp engine.cpp fused.cpp ../src/program.cpp)
target_include_directories(trial PRIVATE "${gen}" . ../include ../include/dsp ../../audio-buffers/src ../r33)
target_link_libraries(trial PRIVATE pico_stdlib pico_unique_id tinyusb_device hardware_dma)
target_compile_definitions(trial PRIVATE PICO_STACK_SIZE=0x2000 PICO_USE_STACK_GUARDS=1
    PICO_EMBED_XIP_SETUP=0 R33_NAME="r16" R33_WORK=1
    DSP_CORE_ONLY=1 DSP_FIXED=1 DSP_PRECISION=16 DSP_PHASE_BITS=32
    DSP_FM_WEIGHT_BITS=15 DSP_FM_ROUND=1 DSP_NATIVE_CHAIN=1)
target_compile_options(trial PRIVATE $<$<COMPILE_LANGUAGE:CXX>:-fstack-usage>)
set_source_files_properties(../src/program.cpp PROPERTIES COMPILE_OPTIONS "-Os")
pico_enable_stdio_usb(trial 0)
pico_enable_stdio_uart(trial 0)
pico_set_binary_type(trial no_flash)
pico_set_linker_script(trial "${gen}/r16.ld")
target_link_options(trial PRIVATE -Wl,-Map=trial.elf.map)
