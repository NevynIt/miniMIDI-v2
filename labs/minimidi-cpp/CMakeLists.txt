cmake_minimum_required(VERSION 3.16)
project(miniMIDI LANGUAGES CXX)

add_library(miniMIDI INTERFACE)
add_library(miniMIDI::miniMIDI ALIAS miniMIDI)
target_compile_features(miniMIDI INTERFACE cxx_std_17)
target_include_directories(miniMIDI INTERFACE
    "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>"
    "$<INSTALL_INTERFACE:include>")

install(TARGETS miniMIDI EXPORT miniMIDITargets)
install(EXPORT miniMIDITargets FILE miniMIDIConfig.cmake
    NAMESPACE miniMIDI:: DESTINATION lib/cmake/miniMIDI)
install(DIRECTORY include/ DESTINATION include)
install(FILES starter/CMakeLists.txt starter/main.cpp DESTINATION share/miniMIDI/starter)
install(FILES LICENSE README.md provenance.json DESTINATION share/miniMIDI)

if(CMAKE_SOURCE_DIR STREQUAL PROJECT_SOURCE_DIR)
    set(CPACK_GENERATOR TGZ)
    set(CPACK_PACKAGE_FILE_NAME miniMIDI)
    include(CPack)
endif()
