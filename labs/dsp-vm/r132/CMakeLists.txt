cmake_minimum_required(VERSION 3.20)
set(gen "${CMAKE_CURRENT_LIST_DIR}/../build-r132")
set(os "${gen}/labs/object-store")
set(PICO_BOARD_HEADER_DIRS "${gen}/labs/probe-hub/bringup")
include($ENV{PICO_SDK_PATH}/external/pico_sdk_import.cmake)
project(r132 C CXX ASM)
set(CMAKE_CXX_STANDARD 20)
pico_sdk_init()
if(NOT PICO_BOARD STREQUAL "r9_weact")
    message(FATAL_ERROR "Atlas requires Alpha's RP2350 Arm target")
endif()
set(tls "$ENV{PICO_SDK_PATH}/lib/mbedtls")
add_executable(atlas alpha.cpp snapshot.cpp flash.cpp
    "${gen}/fat/ff.c" "${gen}/fat/ffunicode.c"
    "${tls}/library/sha256.c" "${tls}/library/platform_util.c")
target_include_directories(atlas PRIVATE ../r35 "${gen}" "${gen}/fat"
    "${os}/r65" "${os}/r91" "${tls}/include")
target_compile_definitions(atlas PRIVATE R65_EXTENDED PICO_STACK_SIZE=0x2000 PICO_USE_STACK_GUARDS=1
    PICO_STDIO_USB_ENABLE_RESET_VIA_BAUD_RATE=0 PICO_STDIO_USB_STDOUT_TIMEOUT_US=1000
    PICO_STDIO_USB_CONNECT_WAIT_TIMEOUT_MS=0)
target_compile_options(atlas PRIVATE -fstack-usage)
target_link_libraries(atlas PRIVATE pico_stdlib pico_unique_id hardware_watchdog)
pico_set_mem_ops_implementation(atlas compiler)
pico_enable_stdio_uart(atlas 0)
pico_enable_stdio_usb(atlas 1)
pico_add_extra_outputs(atlas)
