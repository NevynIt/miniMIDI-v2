cmake_minimum_required(VERSION 3.17)
include($ENV{PICO_SDK_PATH}/external/pico_sdk_import.cmake)
project(apc_compare C CXX ASM)
set(CMAKE_CXX_STANDARD 17)
pico_sdk_init()
set(hub ${CMAKE_CURRENT_LIST_DIR}/../../probe-hub)
add_executable(hub_program compare.cpp)
option(APC_R85 "R85 silent chooser and RAM directory on the C bridge" OFF)
if(APC_R85)
  target_compile_definitions(hub_program PRIVATE APC_R85=1 PICO_USE_STACK_GUARDS=1)
endif()
target_include_directories(hub_program PRIVATE ${hub}/experiments ${hub}/src)
target_compile_definitions(hub_program PRIVATE PICO_STACK_SIZE=0x2000)
target_link_libraries(hub_program PRIVATE pico_stdlib hardware_uart hardware_watchdog tinyusb_host)
pico_enable_stdio_uart(hub_program 0)
pico_enable_stdio_usb(hub_program 0)
pico_set_binary_type(hub_program no_flash)
include(${hub}/experiments/workbench-usb.cmake)
pico_add_extra_outputs(hub_program)

# Only the root hub and the APC need configured interfaces for this comparison.
# Use the private source generated above. Leave other peers at an assigned
# address without polling their interfaces or descending into the second hub.
set(host_copy "${CMAKE_CURRENT_BINARY_DIR}/workbench-usbh.c")
file(READ "${host_copy}" source)
set(marker "tuh_enum_descriptor_device_cb(daddr, desc_device); // callback")
set(filter [=[
      if (dev->bus_info.hub_addr != 0 &&
          !(desc_device->idVendor == 0x09e8 && desc_device->idProduct == 0x004e)) {
        enum_full_complete(false); // resume parent status after skipping this peer
        break;
      }
]=])
string(REPLACE "${marker}" "${marker}\n${filter}" source "${source}")
if(NOT source MATCHES "skipping this peer")
  message(FATAL_ERROR "Unexpected enumeration source")
endif()
file(WRITE "${host_copy}" "${source}")

# Local speaker A and meters A+B only. No path to C's DAC.
add_executable(sound audio/sound.cpp)
target_include_directories(sound PRIVATE ${hub}/src)
target_compile_definitions(sound PRIVATE PICO_STACK_SIZE=0x2000)
target_link_libraries(sound PRIVATE pico_stdlib hardware_dma hardware_pio hardware_uart hardware_watchdog)
pico_enable_stdio_uart(sound 0)
pico_enable_stdio_usb(sound 0)
pico_generate_pio_header(sound ${hub}/experiments/transport.pio)
pico_generate_pio_header(sound ${CMAKE_CURRENT_LIST_DIR}/audio/duplex.pio)
pico_set_binary_type(sound no_flash)
pico_add_extra_outputs(sound)
