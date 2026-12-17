# External engine for the USB descriptor lab kit. Run entirely in SRAM.
pico_set_binary_type(mm_usb no_flash)
set(FM_BITS 15 CACHE STRING "Fixed16 interpolation fraction width, 15 or 24")
option(FM_ROUND "Round interpolation" OFF)
option(FM_PACKED "Store sample/delta pairs" ON)
find_package(Python3 REQUIRED COMPONENTS Interpreter)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${MM_ENGINE}/generate.py")
execute_process(COMMAND "${Python3_EXECUTABLE}" "${MM_ENGINE}/generate.py" "${CMAKE_BINARY_DIR}/fm"
                COMMAND_ERROR_IS_FATAL ANY)
target_include_directories(mm_usb PRIVATE "${CMAKE_BINARY_DIR}/fm")
target_compile_definitions(mm_usb PRIVATE FM_BITS=${FM_BITS} FM_ROUND=$<BOOL:${FM_ROUND}> FM_PACKED=$<BOOL:${FM_PACKED}>)
