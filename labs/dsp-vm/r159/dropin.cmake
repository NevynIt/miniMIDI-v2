add_library(mm159 STATIC engine.cpp)
target_include_directories(mm159 PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_compile_features(mm159 PUBLIC cxx_std_17 PRIVATE cxx_std_20)
set_target_properties(mm159 PROPERTIES UNITY_BUILD OFF)
