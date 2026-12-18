cmake_minimum_required(VERSION 3.16)
# SWD-only RP2040 harness, with the lab's ordinary Pico boot flash support.
set(PICO_BOARD pico)
set(PICO_DEFAULT_BOOT_STAGE2 boot2_generic_03h)
include($ENV{PICO_SDK_PATH}/external/pico_sdk_import.cmake)
project(hub_on_pico LANGUAGES C CXX ASM)
set(CMAKE_CXX_STANDARD 17)
pico_sdk_init()

# Keep TinyUSB's device and class drivers, replace only the physical USB controller.
get_target_property(usb tinyusb_device_base INTERFACE_SOURCES)
list(FILTER usb EXCLUDE REGEX "/(dcd_rp2040|rp2040_usb)\\.c$")
set_property(TARGET tinyusb_device_base PROPERTY INTERFACE_SOURCES "${usb}")
set(src ${CMAKE_CURRENT_LIST_DIR}/../../src)
set(dep "${DEBUGPROBE_PATH}/CMSIS_DAP/CMSIS")
add_executable(onboard controller.cpp load.cpp
    ${src}/main.cpp ${src}/core.cpp ${src}/dap.cpp ${src}/bridge.cpp
    ${src}/get_serial.c ${src}/usb_descriptors.c ${src}/swd.c ${src}/sw_dp_pio.c
    ${dep}/DAP/Firmware/Source/DAP.c)
target_include_directories(onboard PRIVATE ${src} ${DEBUGPROBE_PATH}/include
    ${dep}/DAP/Firmware/Include ${dep}/Core/Include)
target_link_libraries(onboard PRIVATE pico_stdlib tinyusb_device pico_unique_id hardware_pio hardware_uart hardware_watchdog)
target_link_options(onboard PRIVATE "LINKER:--wrap=dcd_event_handler" "LINKER:--wrap=tud_task_ext"
    "LINKER:--wrap=rom_reset_usb_boot" "LINKER:--wrap=watchdog_enable")
target_compile_definitions(onboard PRIVATE HUB_REV="${HUB_REV}" HUB_PROFILE="onboard-${VARIANT}"
    PICO_STACK_SIZE=0x1000 PICO_USE_STACK_GUARDS=1 PICO_NO_BINARY_INFO=1)
if(VARIANT STREQUAL "led")
    target_compile_definitions(onboard PRIVATE HUB_LED=1)
elseif(VARIANT STREQUAL "pio1")
    target_compile_definitions(onboard PRIVATE HUB_PIO1=1)
endif()
target_compile_options(onboard PRIVATE -Wall -fstack-usage)
pico_enable_stdio_uart(onboard 0)
pico_enable_stdio_usb(onboard 0)
pico_set_binary_type(onboard copy_to_ram)
pico_generate_pio_header(onboard ${src}/probe.pio)
pico_generate_pio_header(onboard ${src}/uart.pio)
