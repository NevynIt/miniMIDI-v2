cmake_minimum_required(VERSION 3.20)
set(labs "${CMAKE_CURRENT_LIST_DIR}/../build-r119/labs")
set(apc "${labs}/apc-emulator")
set(transport "${labs}/audio-buffers/r120")
set(PICO_BOARD_HEADER_DIRS "${labs}/probe-hub/bringup")
if(PICO_BOARD STREQUAL "pico")
    set(PICO_DEFAULT_BOOT_STAGE2 boot2_generic_03h)
endif()
include($ENV{PICO_SDK_PATH}/external/pico_sdk_import.cmake)
project(r119 C CXX ASM)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
pico_sdk_init()

function(panel letter index usb)
    set(t r119_${letter})
    add_executable(${t} "${R119_PINS}/station.cpp")
    target_include_directories(${t} PRIVATE "${R119_PINS}" "${CMAKE_CURRENT_LIST_DIR}"
        "${transport}" "${labs}/patchbay/r117")
    target_compile_definitions(${t} PRIVATE R120_ROLE=${index} R120_USB=${usb}
        PICO_STACK_SIZE=0x1000 PICO_USE_STACK_GUARDS=1
        PICO_STDIO_USB_ENABLE_RESET_VIA_BAUD_RATE=0 PICO_STDIO_USB_STDOUT_TIMEOUT_US=1000
        PICO_STDIO_USB_CONNECT_WAIT_TIMEOUT_MS=0)
    target_compile_options(${t} PRIVATE $<$<COMPILE_LANGUAGE:CXX>:-Wall;-Wextra;-fstack-usage>)
    pico_generate_pio_header(${t} ${transport}/r9.pio
        OUTPUT_DIR ${CMAKE_CURRENT_BINARY_DIR}/${t}_pio)
    target_link_libraries(${t} PRIVATE pico_stdlib pico_unique_id hardware_dma hardware_pio
                          hardware_uart hardware_watchdog)
    if(letter STREQUAL "A")
        set_target_properties(${t} PROPERTIES CXX_STANDARD 20)
        target_sources(${t} PRIVATE "${labs}/patchbay/src/engine.cpp"
            "${labs}/sequencer/src/editor.cpp" "${labs}/sequencer/src/player.cpp"
            "${labs}/sequencer/src/transport.cpp" "${labs}/sequencer/src/record.cpp")
        target_compile_definitions(${t} PRIVATE APC_LIVE_SAMPLES=1 PATCHBAY_FIXED16=1)
        target_include_directories(${t} PRIVATE "${apc}/performance" "${apc}/build/r101"
            "${apc}/r101/r99" "${labs}/patchbay/include" "${labs}/sequencer/include")
    endif()
    pico_enable_stdio_uart(${t} 0)
    pico_enable_stdio_usb(${t} ${usb})
    pico_add_extra_outputs(${t})
endfunction()

if(PICO_BOARD STREQUAL "r9_weact")
    panel(A 0 1)
elseif(PICO_BOARD STREQUAL "pico")
    panel(B 1 0)
    panel(C 2 1)
else()
    message(FATAL_ERROR "Choose r9_weact or pico")
endif()
