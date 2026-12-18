cmake_minimum_required(VERSION 3.18)
set(PICO_DEFAULT_BOOT_STAGE2 boot2_generic_03h)
include($ENV{PICO_SDK_PATH}/external/pico_sdk_import.cmake)
project(night_ferry C CXX ASM)
set(CMAKE_CXX_STANDARD 20)
pico_sdk_init()
set(PB_CORE_ONLY ON)
set(USB_LAB "${CMAKE_CURRENT_SOURCE_DIR}/../../usb-descriptors")
add_subdirectory(.. core)
target_compile_definitions(patchbay PUBLIC PATCHBAY_FIXED16=1)
find_package(Python3 REQUIRED COMPONENTS Interpreter)
find_program(HOST_CXX NAMES g++ c++ NO_CMAKE_FIND_ROOT_PATH REQUIRED)
add_custom_command(OUTPUT profile.h usb-callbacks.inc
  COMMAND "${HOST_CXX}" -O2 -std=c++17 "${USB_LAB}/src/main.cpp" "${USB_LAB}/src/profile.cpp" -o profile-tool
  COMMAND Python3::Interpreter "${CMAKE_CURRENT_SOURCE_DIR}/usb.py" "${USB_LAB}" "${CMAKE_CURRENT_BINARY_DIR}/profile-tool" "${CMAKE_CURRENT_BINARY_DIR}"
  DEPENDS usb.py "${USB_LAB}/firmware/device.cpp" "${USB_LAB}/src/main.cpp"
          "${USB_LAB}/src/profile.cpp" "${USB_LAB}/src/profile.hpp" VERBATIM)
add_custom_command(OUTPUT ferry-tables.inc
  COMMAND Python3::Interpreter "${CMAKE_CURRENT_SOURCE_DIR}/tables.py" "${CMAKE_CURRENT_BINARY_DIR}/ferry-tables.inc"
  DEPENDS tables.py VERBATIM)
add_executable(night_ferry player.cpp ferry.cpp profile.h usb-callbacks.inc ferry-tables.inc)
include("${USB_LAB}/pico-drive/drive.cmake")
configure_file(../../../LICENSE NOTICE.TXT COPYONLY)
pico_demo_drive(night_ferry FERRY start.html GUIDE.TXT "${CMAKE_CURRENT_BINARY_DIR}/NOTICE.TXT")
target_compile_definitions(night_ferry PRIVATE PICO_RP2040_USB_DEVICE_UFRAME_FIX=1 PICO_STACK_SIZE=4096 PICO_CORE1_STACK_SIZE=4096)
target_include_directories(night_ferry PRIVATE "${CMAKE_CURRENT_BINARY_DIR}" "${USB_LAB}/firmware" "${USB_LAB}/src")
target_link_libraries(night_ferry PRIVATE patchbay pico_stdlib pico_multicore pico_unique_id hardware_clocks tinyusb_device)
pico_set_program_name(night_ferry "miniMIDI Night Ferry")
pico_set_program_version(night_ferry "1.0")
pico_add_extra_outputs(night_ferry)
