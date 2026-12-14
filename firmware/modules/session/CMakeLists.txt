add_library(mm1_session STATIC mm1_session.c)
target_compile_features(mm1_session PUBLIC c_std_11)
target_include_directories(mm1_session PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}"
    "${CMAKE_CURRENT_SOURCE_DIR}/../../contracts"
)
