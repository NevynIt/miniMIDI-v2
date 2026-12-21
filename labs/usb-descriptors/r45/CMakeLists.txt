cmake_minimum_required(VERSION 3.19)
include($ENV{PICO_SDK_PATH}/external/pico_sdk_import.cmake)
project(apc_return C CXX ASM)
set(CMAKE_CXX_STANDARD 17)
pico_sdk_init()
if(NOT PICO_RP2040)
  message(FATAL_ERROR "This SRAM experiment is specific to RP2040 C")
endif()
set(hub "${CMAKE_CURRENT_LIST_DIR}/../../probe-hub")
add_executable(hub_program measure.cpp)
target_include_directories(hub_program PRIVATE ${hub}/experiments ${hub}/src ${CMAKE_CURRENT_BINARY_DIR})
target_compile_definitions(hub_program PRIVATE PICO_STACK_SIZE=0x2000 PICO_USE_STACK_GUARDS=1)
target_link_libraries(hub_program PRIVATE pico_stdlib hardware_uart hardware_watchdog tinyusb_host)
pico_enable_stdio_uart(hub_program 0)
pico_enable_stdio_usb(hub_program 0)
pico_set_binary_type(hub_program no_flash)

# Use the exact Studio device and configuration bytes (Studio changes the
# product string in studio/pack.py). Do not rely on an address or VID/PID alone.
file(READ "${CMAKE_CURRENT_LIST_DIR}/../artifacts/duet.json" duet)
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/expected.hpp" "")
foreach(name device config)
  string(JSON data GET "${duet}" ${name})
  string(REPLACE "[" "{" data "${data}")
  string(REPLACE "]" "}" data "${data}")
  file(APPEND "${CMAKE_CURRENT_BINARY_DIR}/expected.hpp" "constexpr uint8_t expected_${name}[] = ${data};\n")
endforeach()

# Keep Probe Hub's EP0 and warm enumeration fixes local to this build.
include(${hub}/experiments/workbench-usb.cmake)
set(host_copy "${CMAKE_CURRENT_BINARY_DIR}/workbench-usbh.c")
file(READ "${host_copy}" source)
set(marker "tuh_enum_descriptor_device_cb(daddr, desc_device); // callback")
set(filter [=[
      // As in the APC trial, leave unrelated peripherals addressed only.
      if (!(desc_device->idVendor == 0x0bda && desc_device->idProduct == 0x5411) &&
          !(desc_device->idVendor == 0xcafe && desc_device->idProduct == 0x4052) &&
          !(desc_device->idVendor == 0x09e8 && desc_device->idProduct == 0x004e)) {
        enum_full_complete(false); // R45 skips adapter and storage
        break;
      }
]=])
string(REPLACE "${marker}" "${marker}\n${filter}" source "${source}")
if(NOT source MATCHES "R45 skips")
  message(FATAL_ERROR "Unexpected enumeration source")
endif()
file(WRITE "${host_copy}" "${source}")

# Adapt usb-host/iso.c to TinyUSB dae3f9a and the Probe Hub SOF timing.
# Expose only one input at the Studio packet size. No playback entry point.
file(READ "${CMAKE_CURRENT_LIST_DIR}/../usb-host/iso.c" iso)
string(REPLACE "#include \"portable/raspberrypi/rp2040/hcd_rp2040.c\"" "" iso "${iso}")
string(REPLACE "epx.active" "epx->state == EPSTATE_ACTIVE" iso "${iso}")
string(REPLACE "PICO_USB_HOST_INTERRUPT_ENDPOINTS" "USB_HOST_INTERRUPT_ENDPOINTS" iso "${iso}")
string(REPLACE "SIE_CTRL_BASE" "(SIE_CTRL_BASE | USB_SIE_CTRL_SOF_EN_BITS)" iso "${iso}")
string(REPLACE "return usb_hw->sof_rd;" "busy_wait_us_32(6); return usb_hw->sof_rd;" iso "${iso}")
string(REPLACE "int audio_iso(" "static int audio_iso(" iso "${iso}")
if(NOT iso MATCHES "static int audio_iso" OR NOT iso MATCHES "epx->state")
  message(FATAL_ERROR "Unexpected ISO helper")
endif()
file(APPEND "${CMAKE_CURRENT_BINARY_DIR}/workbench-hcd.c" "\n${iso}\nint studio_in(uint8_t addr, uint8_t* buf, uint32_t end) { return audio_iso(addr, 0x81, buf, 196, end); }\n")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_CURRENT_LIST_DIR}/keys.c")
file(READ "${CMAKE_CURRENT_LIST_DIR}/keys.c" poll)
file(APPEND "${CMAKE_CURRENT_BINARY_DIR}/workbench-hcd.c" "\n${poll}\n")
pico_add_extra_outputs(hub_program)
