cmake_minimum_required(VERSION 3.19)
set(PICO_BOARD pico)
set(PICO_DEFAULT_BOOT_STAGE2 boot2_generic_03h)
include($ENV{PICO_SDK_PATH}/external/pico_sdk_import.cmake)
project(gaps C CXX ASM)
set(CMAKE_CXX_STANDARD 17)
pico_sdk_init()
add_executable(gaps build/link.c build/worker.cpp)
target_include_directories(gaps PRIVATE . ../r104 ../../probe-hub/bringup)
target_compile_definitions(gaps PRIVATE USBD_PRODUCT="miniMIDI Halo Link"
    USBD_MANUFACTURER="miniMIDI Labs" PICO_STDIO_USB_ENABLE_RESET_VIA_BAUD_RATE=0
    PICO_STDIO_USB_STDOUT_TIMEOUT_US=10000 PICO_STDIO_USB_CONNECT_WAIT_TIMEOUT_MS=0
    PICO_STACK_SIZE=0x2000 PICO_USE_STACK_GUARDS=1 MM_APP="Gap126")
target_link_libraries(gaps PRIVATE pico_stdlib pico_unique_id hardware_uart hardware_watchdog
    hardware_i2c pico_i2c_slave pico_rand)
include(../../probe-hub/bringup/update/application.cmake)
minimidi_uart_application(gaps)
pico_enable_stdio_uart(gaps 0)
pico_enable_stdio_usb(gaps 1)
pico_add_extra_outputs(gaps)
