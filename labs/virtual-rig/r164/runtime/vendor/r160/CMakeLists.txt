add_library(mm160 STATIC src/editor.cpp src/player.cpp src/transport.cpp src/record.cpp)
target_include_directories(mm160 PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_compile_features(mm160 PUBLIC cxx_std_17)
set_target_properties(mm160 PROPERTIES UNITY_BUILD OFF)
