# pico_demo_drive(target LABEL page.html [additional files in DOS 8.3 format...])
function(pico_demo_drive target label page)
    find_package(Python3 REQUIRED COMPONENTS Interpreter)
    set(pack "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/pack.py")
    set(out "${CMAKE_CURRENT_BINARY_DIR}/${target}_drive")
    file(MAKE_DIRECTORY "${out}")
    add_custom_command(OUTPUT "${out}/drive_image.h"
        BYPRODUCTS "${out}/drive_image.img"
        COMMAND Python3::Interpreter "${pack}" "${out}/drive_image.h" "${page}" ${ARGN} --label "${label}"
        WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
        DEPENDS "${pack}" "${page}" ${ARGN} VERBATIM)
    target_sources(${target} PRIVATE "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/disk.cpp" "${out}/drive_image.h")
    target_include_directories(${target} PRIVATE "${out}")
endfunction()
