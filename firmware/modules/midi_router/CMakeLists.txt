add_library(mm1_midi_router STATIC mm1_router.c)
target_compile_features(mm1_midi_router PUBLIC c_std_11)
target_include_directories(mm1_midi_router PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}"
    "${CMAKE_CURRENT_SOURCE_DIR}/../../contracts"
)
